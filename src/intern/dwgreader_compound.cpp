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
#include <type_traits>
#include <utility>

#include "dwgreader_detail.h"

using drw_detail::isExpectedAttribute;
using drw_detail::mapCleanUp;
using drw_detail::singleLineEedAppId;

namespace {
// The compound forms publish the same staged frames through one block journal.
// Keep reservation, transfer and rollback together so both forms restore leases
// and output in the same order when publication fails.
template <typename Frame, typename Reader, typename Transaction, typename Output,
          typename Validate, typename Release>
class CompoundJournal {
public:
  CompoundJournal(Frame *, Reader &reader, Transaction &transaction,
                  Output &output, Validate validate, Release release)
      : reader(reader), transaction(transaction), output(output),
        validate(validate), release(release) {}

  bool charge(const Frame &frame) {
    if (!validate(frame) || !frame.lease.has_value() ||
        sourceCount == std::numeric_limits<std::size_t>::max())
      return false;
    const auto bytes = frame.lease->classification.has_value()
        ? frame.lease->classification->bodyByteSize : frame.lease->bodyByteSize;
    std::uint64_t total = 0;
    if (!dwgSafety::add(bodyByteCount, bytes, total)) return false;
    bodyByteCount = total;
    ++sourceCount;
    return true;
  }

  bool reserve(std::size_t extraEvents) {
    if (!transaction.reserveAdmission(sourceCount, sourceCount + extraEvents,
                                      bodyByteCount)) return false;
    try {
      transferred.reserve(sourceCount);
    } catch (...) {
      return false;
    }
    eventStart = transaction.output().size();
    return true;
  }

  bool queue(Frame &frame) {
    if (!validate(frame) || !frame.lease.has_value()) return false;
    const DwgSourceFrameId source = frame.lease->source;
    if (frame.publication.has_value()) {
      if (!output.appendFramePublication(reader, *frame.publication)) return false;
    } else {
      auto sourceScope = output.bindSource(source);
      if (!output.appendFrameCompletion()) return false;
    }
    if (!transaction.adopt(*frame.lease)) return false;
    transferred.emplace_back(&frame, source);
    return true;
  }

  void rollback() {
    transaction.output().truncate(eventStart);
    for (auto it = transferred.rbegin(); it != transferred.rend(); ++it) {
      std::decay_t<decltype(*std::declval<Frame &>().lease)> restoredLease;
      if (it->first && transaction.releaseLast(it->second, restoredLease))
        it->first->lease.emplace(std::move(restoredLease));
    }
    release();
  }

  void finish() {
    for (const auto &entry : transferred) {
      entry.first->lease.reset();
      entry.first->publication.reset();
    }
  }

private:
  Reader &reader;
  Transaction &transaction;
  Output &output;
  Validate validate;
  Release release;
  std::size_t sourceCount{0};
  std::uint64_t bodyByteCount{0};
  std::size_t eventStart{0};
  std::vector<std::pair<Frame *, DwgSourceFrameId>> transferred;
};
} // namespace

bool dwgReader::preparePolylineCommit(std::uint32_t handle,
                                      PendingPolylineState &pending,
                                      DwgPreparedPolylineCommit &prepared) {
  if (!validateStagedFrame(pending.frame) || pending.entity.handle != handle ||
      !prepared.orderedVertices.empty() ||
      !prepared.claimedChildHandles.empty() ||
      prepared.sequenceEnd != nullptr || prepared.claimedSeqEnd ||
      pending.vertices.size() != pending.entity.hadlesList.size()) {
    return false;
  }
  const std::uint32_t sequenceHandle = pending.entity.seqEndH.ref;
  const auto sequenceIt = m_stagedSeqEnds.find(sequenceHandle);
  if (sequenceHandle == DRW::NoHandle || sequenceIt == m_stagedSeqEnds.end() ||
      sequenceIt->second.owner != handle ||
      !validateStagedFrame(sequenceIt->second.frame)) {
    return false;
  }
  prepared.sequenceEnd = &sequenceIt->second;
  if (consumePolylinePrepareFailurePointForTest(
          DwgPolylinePrepareFailurePoint::BeforeReservation)) {
    return false;
  }
  if (m_polylineStagingBytes > dwgSafety::MaxPolylineStagingBytes)
    return false;
  const std::size_t availablePreparationBytes = std::min(
      dwgSafety::MaxPolylinePreparationScratchBytes,
      dwgSafety::MaxPolylineStagingBytes - m_polylineStagingBytes);
  constexpr std::size_t minimumScratchBytesPerVertex =
      sizeof(std::pair<std::uint32_t, std::size_t>) + sizeof(std::size_t) +
      sizeof(std::uint8_t) + sizeof(StagedVertexState *) +
      sizeof(std::uint32_t);
  const std::size_t vertexCount = pending.vertices.size();
  if (vertexCount >
      availablePreparationBytes / minimumScratchBytesPerVertex) {
    return false;
  }
  try {
    prepared.orderedVertices.reserve(vertexCount);
    prepared.claimedChildHandles.reserve(vertexCount);
  } catch (...) {
    return false;
  }
  std::size_t additionalScratchBytes = 0u;
  const auto chargeOutputCapacity = [&additionalScratchBytes,
                                     availablePreparationBytes](
                                        std::size_t capacity,
                                        std::size_t elementBytes) {
    if (elementBytes != 0u &&
        capacity >
            (availablePreparationBytes - additionalScratchBytes) /
                elementBytes) {
      return false;
    }
    additionalScratchBytes += capacity * elementBytes;
    return true;
  };
  if (!chargeOutputCapacity(prepared.orderedVertices.capacity(),
                            sizeof(StagedVertexState *)) ||
      !chargeOutputCapacity(prepared.claimedChildHandles.capacity(),
                            sizeof(std::uint32_t))) {
    return false;
  }
  std::vector<std::size_t> orderedIndices;
  const auto handleOf = [](const StagedVertexState &vertex) {
    return vertex.entity.handle;
  };
  const auto lessHandle = [](std::uint32_t lhs, std::uint32_t rhs) {
    return lhs < rhs;
  };
  if (!dwgReaderDetail::buildPolylineVertexOrder(
          pending.entity.hadlesList, pending.vertices, handleOf, lessHandle,
          orderedIndices, additionalScratchBytes,
          availablePreparationBytes)) {
    return false;
  }
  for (const std::size_t vertexIndex : orderedIndices) {
    if (vertexIndex >= pending.vertices.size())
      return false;
    StagedVertexState &vertex = pending.vertices[vertexIndex];
    if (vertex.entity.parentHandle != handle ||
        !validateStagedFrame(vertex.frame)) {
      return false;
    }
    inheritCompoundEntitySpace(vertex.entity, pending.entity);
    prepared.orderedVertices.push_back(&vertex);
  }
  const auto rollbackMarkers = [this, &prepared, sequenceHandle]() {
    for (const std::uint32_t child : prepared.claimedChildHandles)
      m_consumedCompoundChildHandles.erase(child);
    prepared.claimedChildHandles.clear();
    if (prepared.claimedSeqEnd) {
      m_consumedSeqEndHandles.erase(sequenceHandle);
      prepared.claimedSeqEnd = false;
    }
  };
  try {
    for (const StagedVertexState *vertex : prepared.orderedVertices) {
      if (consumePolylinePrepareFailurePointForTest(
              DwgPolylinePrepareFailurePoint::BeforeChildMarker)) {
        rollbackMarkers();
        return false;
      }
      if (!m_consumedCompoundChildHandles.insert(vertex->entity.handle)
               .second) {
        rollbackMarkers();
        return false;
      }
      prepared.claimedChildHandles.push_back(vertex->entity.handle);
    }
    if (consumePolylinePrepareFailurePointForTest(
            DwgPolylinePrepareFailurePoint::BeforeSeqEndMarker)) {
      rollbackMarkers();
      return false;
    }
    if (!m_consumedSeqEndHandles.insert(sequenceHandle).second) {
      rollbackMarkers();
      return false;
    }
    prepared.claimedSeqEnd = true;
  } catch (...) {
    rollbackMarkers();
    return false;
  }
  return true;
}

dwgReader::DwgMappedEntityOutcome
dwgReader::journalPreparedPolylineCommit(std::uint32_t handle,
                                         PendingPolylineState &pending,
                                         DwgPreparedPolylineCommit &prepared) {
  if (m_activeBlockTransaction == nullptr || m_activeBlockOutput == nullptr ||
      &m_activeBlockTransaction->output() != m_activeBlockOutput ||
      pending.frame.lease == std::nullopt) {
    return DwgMappedEntityOutcome::Rejected;
  }

  DwgBlockScopeTransaction &transaction = *m_activeBlockTransaction;
  DwgEntityOutput &output = *m_activeBlockOutput;
  const std::uint32_t sequenceHandle = pending.entity.seqEndH.ref;
  const auto releasePreparedMarkers = [this, &prepared, sequenceHandle]() {
    for (const std::uint32_t child : prepared.claimedChildHandles)
      m_consumedCompoundChildHandles.erase(child);
    prepared.claimedChildHandles.clear();
    if (prepared.claimedSeqEnd) {
      m_consumedSeqEndHandles.erase(sequenceHandle);
      prepared.claimedSeqEnd = false;
    }
  };
  CompoundJournal journal(
      static_cast<DwgStagedFrame *>(nullptr), *this, transaction, output,
      [this](const DwgStagedFrame &frame) { return validateStagedFrame(frame); },
      releasePreparedMarkers);
  if (!journal.charge(pending.frame)) {
    releasePreparedMarkers();
    return DwgMappedEntityOutcome::Rejected;
  }
  for (const StagedVertexState *vertex : prepared.orderedVertices) {
    if (vertex == nullptr || !journal.charge(vertex->frame)) {
      releasePreparedMarkers();
      return DwgMappedEntityOutcome::Rejected;
    }
  }
  if (prepared.sequenceEnd == nullptr ||
      !journal.charge(prepared.sequenceEnd->frame) || !journal.reserve(1u)) {
    releasePreparedMarkers();
    return DwgMappedEntityOutcome::Rejected;
  }

  DRW_Polyline delivery;
  {
    try {
      delivery = pending.entity;
      for (const StagedVertexState *vertex : prepared.orderedVertices)
        delivery.addVertex(vertex->entity);
    } catch (...) {
      releasePreparedMarkers();
      return DwgMappedEntityOutcome::Rejected;
    }
  }
  bool committed = false;
  try {
    const DwgSourceFrameId parentSource = pending.frame.lease->source;
    {
      auto sourceScope = output.bindSource(parentSource);
      output.appendValue(delivery, &DRW_Interface::addPolyline);
    }
    committed = journal.queue(pending.frame);
    for (StagedVertexState *vertex : prepared.orderedVertices)
      committed = committed && journal.queue(vertex->frame);
    committed = committed && journal.queue(prepared.sequenceEnd->frame);
  } catch (...) {
    committed = false;
  }
  if (!committed) {
    journal.rollback();
    return DwgMappedEntityOutcome::Rejected;
  }

  journal.finish();
  m_stagedSeqEnds.erase(sequenceHandle);
  removePolylineDeclaredClaims(handle, pending.declaredChildIndex);
  releasePolylineStagingBytes(pending.retainedBytes);
  m_pendingPolylineStates.erase(handle);
  return DwgMappedEntityOutcome::CommittedCompound;
}

dwgReader::DwgMappedEntityOutcome dwgReader::deliverPreparedPolylineCommit(
    std::uint32_t handle, PendingPolylineState &pending,
    DwgPreparedPolylineCommit &prepared, DRW_Interface &intfa) {
  if (m_activeBlockTransaction != nullptr || m_activeBlockOutput != nullptr)
    return journalPreparedPolylineCommit(handle, pending, prepared);

  const std::uint32_t sequenceHandle = pending.entity.seqEndH.ref;
  const auto publishFrame = [this, &intfa](DwgStagedFrame &frame) {
    if (!validateStagedFrame(frame))
      return false;
    if (frame.lease->hasCoverage &&
        (!frame.publication.has_value() ||
         !publishDwgFramePublication(intfa, *frame.publication))) {
      return false;
    }
    if (!discardDetachedDwgSourceFrame(*frame.lease))
      return false;
    frame.lease.reset();
    frame.publication.reset();
    return true;
  };

  for (const StagedVertexState *vertex : prepared.orderedVertices)
    pending.entity.addVertex(vertex->entity);
  try {
    intfa.addPolyline(pending.entity);
  } catch (...) {
    terminalizePendingPolylineState(handle,
                                    DwgInsertTerminalReason::CallbackException);
    return DwgMappedEntityOutcome::Rejected;
  }
  if (!publishFrame(pending.frame)) {
    terminalizePendingPolylineState(handle,
                                    DwgInsertTerminalReason::ReceiptFailure);
    return DwgMappedEntityOutcome::Rejected;
  }
  for (StagedVertexState *vertex : prepared.orderedVertices) {
    if (!publishFrame(vertex->frame)) {
      terminalizePendingPolylineState(handle,
                                      DwgInsertTerminalReason::ReceiptFailure);
      return DwgMappedEntityOutcome::Rejected;
    }
  }
  if (!publishFrame(prepared.sequenceEnd->frame)) {
    terminalizePendingPolylineState(handle,
                                    DwgInsertTerminalReason::ReceiptFailure);
    return DwgMappedEntityOutcome::Rejected;
  }
  m_stagedSeqEnds.erase(sequenceHandle);
  removePolylineDeclaredClaims(handle, pending.declaredChildIndex);
  releasePolylineStagingBytes(pending.retainedBytes);
  m_pendingPolylineStates.erase(handle);
  return DwgMappedEntityOutcome::CommittedCompound;
}

dwgReader::DwgMappedEntityOutcome
dwgReader::tryCommitPendingPolyline(std::uint32_t handle,
                                    DRW_Interface &intfa) {
  const auto pendingIt = m_pendingPolylineStates.find(handle);
  if (pendingIt == m_pendingPolylineStates.end())
    return DwgMappedEntityOutcome::StagedCompound;
  PendingPolylineState &pending = pendingIt->second;
  if (!validateStagedFrame(pending.frame) || pending.entity.handle != handle) {
    terminalizePendingPolylineState(handle,
                                    DwgInsertTerminalReason::MalformedGroup);
    return DwgMappedEntityOutcome::Rejected;
  }
  if (pending.vertices.size() != pending.entity.hadlesList.size() ||
      pending.entity.seqEndH.ref == DRW::NoHandle ||
      m_stagedSeqEnds.find(pending.entity.seqEndH.ref) ==
          m_stagedSeqEnds.end()) {
    return DwgMappedEntityOutcome::StagedCompound;
  }
  DwgPreparedPolylineCommit prepared;
  if (!preparePolylineCommit(handle, pending, prepared)) {
    terminalizePendingPolylineState(handle,
                                    DwgInsertTerminalReason::MalformedGroup);
    return DwgMappedEntityOutcome::Rejected;
  }
  return deliverPreparedPolylineCommit(handle, pending, prepared, intfa);
}

bool dwgReader::prepareInsertCommit(std::uint32_t handle,
                                    PendingInsertState &pending,
                                    DwgPreparedInsertCommit &prepared) {
  if (!validateStagedFrame(pending.frame) || pending.entity.handle != handle ||
      pending.entity.attlist.size() != pending.attributes.size() ||
      !prepared.orderedAttributes.empty() ||
      !prepared.orderedEntities.empty() ||
      !prepared.claimedChildHandles.empty() ||
      prepared.sequenceEnd != nullptr || prepared.claimedSeqEnd) {
    return false;
  }

  const std::uint32_t sequenceHandle = pending.entity.seqendH.ref;
  if (sequenceHandle != DRW::NoHandle) {
    const auto sequenceIt = m_stagedSeqEnds.find(sequenceHandle);
    if (sequenceIt == m_stagedSeqEnds.end() ||
        sequenceIt->second.owner != handle ||
        !validateStagedFrame(sequenceIt->second.frame)) {
      return false;
    }
    prepared.sequenceEnd = &sequenceIt->second;
  }

  try {
    prepared.orderedAttributes.reserve(pending.attributes.size());
    prepared.orderedEntities.reserve(pending.attributes.size());
    prepared.claimedChildHandles.reserve(pending.attributes.size());
  } catch (...) {
    return false;
  }

  const auto appendAttribute = [this, handle, &pending,
                                &prepared](std::size_t index) {
    if (index >= pending.attributes.size())
      return false;
    StagedAttribState &attribute = pending.attributes[index];
    if (attribute.entity == nullptr ||
        attribute.entity->parentHandle != handle ||
        !validateStagedFrame(attribute.frame)) {
      return false;
    }
    const auto indexed =
        m_stagedAttributeIndex.find(attribute.entity->handle);
    if (indexed == m_stagedAttributeIndex.end() ||
        indexed->second.owner != handle || indexed->second.index != index) {
      return false;
    }
    inheritCompoundEntitySpace(*attribute.entity, pending.entity);
    prepared.orderedAttributes.push_back(&attribute);
    prepared.orderedEntities.push_back(attribute.entity);
    return true;
  };
  try {
    if (version < DRW::AC1018 && pending.entity.attribHandles.size() == 2u) {
      const std::uint32_t last = pending.entity.attribHandles.back().ref;
      std::uint32_t current = pending.entity.attribHandles.front().ref;
      while (current != DRW::NoHandle) {
        if (prepared.orderedAttributes.size() >= pending.attributes.size())
          return false;
        const auto indexed = m_stagedAttributeIndex.find(current);
        if (indexed == m_stagedAttributeIndex.end() ||
            indexed->second.owner != handle ||
            indexed->second.index >= pending.attributes.size())
          return false;
        const std::size_t index = indexed->second.index;
        const StagedAttribState &attribute = pending.attributes[index];
        if (attribute.entity == nullptr ||
            !isExpectedAttribute(pending.entity,
                                 pending.expectedAttributeHandles,
                                 *attribute.entity, version) ||
            !appendAttribute(index)) {
          return false;
        }
        if (current == last)
          break;
        current = attribute.entity->nextEntLink;
      }
      if ((last != DRW::NoHandle && current != last) ||
          prepared.orderedAttributes.size() != pending.attributes.size())
        return false;
    } else {
      if (pending.expectedAttributeHandles.size() !=
          pending.entity.attribHandles.size()) {
        return false;
      }
      for (const dwgHandle &expected : pending.entity.attribHandles) {
        if (expected.ref == DRW::NoHandle)
          return false;
        const auto indexed = m_stagedAttributeIndex.find(expected.ref);
        if (indexed == m_stagedAttributeIndex.end() ||
            indexed->second.owner != handle ||
            !appendAttribute(indexed->second.index)) {
          return false;
        }
      }
    }
  } catch (...) {
    return false;
  }

  const auto rollbackMarkers = [this, &prepared, sequenceHandle]() {
    for (const std::uint32_t childHandle : prepared.claimedChildHandles)
      m_consumedCompoundChildHandles.erase(childHandle);
    prepared.claimedChildHandles.clear();
    if (prepared.claimedSeqEnd) {
      m_consumedSeqEndHandles.erase(sequenceHandle);
      prepared.claimedSeqEnd = false;
    }
  };
  try {
    for (const StagedAttribState *attribute : prepared.orderedAttributes) {
      const auto inserted =
          m_consumedCompoundChildHandles.insert(attribute->entity->handle);
      if (!inserted.second) {
        rollbackMarkers();
        return false;
      }
      prepared.claimedChildHandles.push_back(attribute->entity->handle);
    }
    if (prepared.sequenceEnd != nullptr) {
      const auto inserted = m_consumedSeqEndHandles.insert(sequenceHandle);
      if (!inserted.second) {
        rollbackMarkers();
        return false;
      }
      prepared.claimedSeqEnd = true;
    }
  } catch (...) {
    rollbackMarkers();
    return false;
  }
  return true;
}

dwgReader::DwgMappedEntityOutcome
dwgReader::journalPreparedInsertCommit(std::uint32_t handle,
                                       PendingInsertState &pending,
                                       DwgPreparedInsertCommit &prepared) {
  if (m_activeBlockTransaction == nullptr || m_activeBlockOutput == nullptr ||
      &m_activeBlockTransaction->output() != m_activeBlockOutput ||
      pending.frame.lease == std::nullopt) {
    return DwgMappedEntityOutcome::Rejected;
  }

  DwgBlockScopeTransaction &transaction = *m_activeBlockTransaction;
  DwgEntityOutput &output = *m_activeBlockOutput;
  const std::uint32_t sequenceHandle = pending.entity.seqendH.ref;
  const auto releasePreparedMarkers = [this, &prepared, sequenceHandle]() {
    for (const std::uint32_t child : prepared.claimedChildHandles)
      m_consumedCompoundChildHandles.erase(child);
    prepared.claimedChildHandles.clear();
    if (prepared.claimedSeqEnd) {
      m_consumedSeqEndHandles.erase(sequenceHandle);
      prepared.claimedSeqEnd = false;
    }
  };
  CompoundJournal journal(
      static_cast<DwgStagedFrame *>(nullptr), *this, transaction, output,
      [this](const DwgStagedFrame &frame) { return validateStagedFrame(frame); },
      releasePreparedMarkers);
  if (!journal.charge(pending.frame)) {
    releasePreparedMarkers();
    return DwgMappedEntityOutcome::Rejected;
  }
  for (const StagedAttribState *attribute : prepared.orderedAttributes) {
    if (attribute == nullptr || !journal.charge(attribute->frame)) {
      releasePreparedMarkers();
      return DwgMappedEntityOutcome::Rejected;
    }
  }
  if ((prepared.sequenceEnd != nullptr &&
       !journal.charge(prepared.sequenceEnd->frame)) ||
      !journal.reserve(pending.table ? 3u : 1u)) {
    releasePreparedMarkers();
    return DwgMappedEntityOutcome::Rejected;
  }

  DRW_Insert delivery;
  {
    try {
      delivery = pending.entity;
      delivery.attlist = prepared.orderedEntities;
    } catch (...) {
      releasePreparedMarkers();
      return DwgMappedEntityOutcome::Rejected;
    }
  }
  bool committed = false;
  try {
    const DwgSourceFrameId parentSource = pending.frame.lease->source;
    {
      auto sourceScope = output.bindSource(parentSource);
      if (pending.table) {
        DRW_Table table = pending.table->entity;
        static_cast<DRW_Insert &>(table) = delivery;
        if (pending.table->splitGrid) {
          auto grid = std::move(table.m_content);
          output.appendValue(table, &DRW_Interface::addTable);
          table.m_content = std::move(grid);
        } else {
          output.appendValue(table, &DRW_Interface::addTable);
        }
        if (pending.table->gridRequested) {
          output.appendValue(table, [](DRW_Interface &target,
                                       const DRW_Table &value) {
            auto *handler = dynamic_cast<DRW_DwgLegacyTableGridHandler *>(&target);
            if (handler && handler->wantsDwgLegacyTableGrid())
              handler->addDwgLegacyTableGrid(value);
          });
        }
        if (pending.table->raw)
          output.appendValue(*pending.table->raw,
                             &DRW_Interface::addUnsupportedObject);
      } else {
        output.appendValue(delivery, &DRW_Interface::addInsert);
      }
    }
    committed = journal.queue(pending.frame);
    for (StagedAttribState *attribute : prepared.orderedAttributes)
      committed = committed && journal.queue(attribute->frame);
    if (prepared.sequenceEnd != nullptr)
      committed = committed && journal.queue(prepared.sequenceEnd->frame);
  } catch (...) {
    committed = false;
  }
  if (!committed) {
    journal.rollback();
    return DwgMappedEntityOutcome::Rejected;
  }

  journal.finish();
  if (version < DRW::AC1018 && prepared.sequenceEnd != nullptr &&
      pending.entity.haveNextLinks != 0 && sequenceHandle != DRW::NoHandle &&
      sequenceHandle != std::numeric_limits<std::uint32_t>::max()) {
    nextEntLink = sequenceHandle + 1u;
  }
  if (prepared.sequenceEnd != nullptr)
    m_stagedSeqEnds.erase(sequenceHandle);
  eraseStagedAttributeIndex(handle, pending.attributes);
  releaseInsertExpectedAttributeCount(pending);
  m_pendingInsertStates.erase(handle);
  return DwgMappedEntityOutcome::CommittedCompound;
}

dwgReader::DwgMappedEntityOutcome dwgReader::deliverPreparedInsertCommit(
    std::uint32_t handle, PendingInsertState &pending,
    DwgPreparedInsertCommit &prepared, DRW_Interface &intfa) {
  if (m_activeBlockTransaction != nullptr || m_activeBlockOutput != nullptr)
    return journalPreparedInsertCommit(handle, pending, prepared);

  // TABLE publishes its typed projection, optional grid and raw peer as one
  // block journal transaction; an immediate callback cannot roll them back.
  if (pending.table) {
    terminalizeInsertGroup(handle, DwgInsertTerminalReason::MalformedGroup);
    return DwgMappedEntityOutcome::Rejected;
  }

  const std::uint32_t sequenceHandle = pending.entity.seqendH.ref;
  pending.entity.attlist.swap(prepared.orderedEntities);

  const auto publishFrame = [this, &intfa](DwgStagedFrame &frame) {
    if (!validateStagedFrame(frame))
      return false;
    if (frame.lease->hasCoverage &&
        (!frame.publication.has_value() ||
         !publishDwgFramePublication(intfa, *frame.publication))) {
      return false;
    }
    if (!discardDetachedDwgSourceFrame(*frame.lease))
      return false;
    frame.lease.reset();
    frame.publication.reset();
    return true;
  };

  try {
    intfa.addInsert(pending.entity);
  } catch (...) {
    terminalizeInsertGroup(handle, DwgInsertTerminalReason::CallbackException);
    return DwgMappedEntityOutcome::Rejected;
  }
  if (!publishFrame(pending.frame)) {
    terminalizeInsertGroup(handle, DwgInsertTerminalReason::ReceiptFailure);
    return DwgMappedEntityOutcome::Rejected;
  }
  for (StagedAttribState *attribute : prepared.orderedAttributes) {
    if (!publishFrame(attribute->frame)) {
      terminalizeInsertGroup(handle, DwgInsertTerminalReason::ReceiptFailure);
      return DwgMappedEntityOutcome::Rejected;
    }
  }
  if (prepared.sequenceEnd != nullptr &&
      !publishFrame(prepared.sequenceEnd->frame)) {
    terminalizeInsertGroup(handle, DwgInsertTerminalReason::ReceiptFailure);
    return DwgMappedEntityOutcome::Rejected;
  }

  if (version < DRW::AC1018 && prepared.sequenceEnd != nullptr &&
      pending.entity.haveNextLinks != 0 && sequenceHandle != DRW::NoHandle &&
      sequenceHandle != std::numeric_limits<std::uint32_t>::max()) {
    nextEntLink = sequenceHandle + 1;
  }
  if (prepared.sequenceEnd != nullptr)
    m_stagedSeqEnds.erase(sequenceHandle);
  eraseStagedAttributeIndex(handle, pending.attributes);
  releaseInsertExpectedAttributeCount(pending);
  m_pendingInsertStates.erase(handle);
  return DwgMappedEntityOutcome::CommittedCompound;
}

dwgReader::DwgMappedEntityOutcome
dwgReader::tryCommitPendingInsert(std::uint32_t handle, DRW_Interface &intfa) {
  const auto pendingIt = m_pendingInsertStates.find(handle);
  if (pendingIt == m_pendingInsertStates.end())
    return DwgMappedEntityOutcome::StagedCompound;

  PendingInsertState &pending = pendingIt->second;
  if (!validateStagedFrame(pending.frame) || pending.entity.handle != handle ||
      pending.entity.attlist.size() != pending.attributes.size()) {
    abandonPendingInsertState(handle);
    return DwgMappedEntityOutcome::Rejected;
  }
  if (pending.deferCommit)
    return DwgMappedEntityOutcome::StagedCompound;
  bool completeAttributeList = false;
  if (version < DRW::AC1018 && pending.entity.attribHandles.size() == 2u) {
    const std::uint32_t first = pending.entity.attribHandles.front().ref;
    const std::uint32_t last = pending.entity.attribHandles.back().ref;
    if (first == DRW::NoHandle || last == DRW::NoHandle) {
      completeAttributeList = first == last && pending.attributes.empty();
    } else if (first == last) {
      const auto indexed = m_stagedAttributeIndex.find(first);
      completeAttributeList =
          pending.attributes.size() == 1u &&
          indexed != m_stagedAttributeIndex.end() &&
          indexed->second.owner == handle;
    } else {
      const auto firstIndexed = m_stagedAttributeIndex.find(first);
      const auto lastIndexed = m_stagedAttributeIndex.find(last);
      completeAttributeList =
          pending.attributes.size() >= 2u &&
          firstIndexed != m_stagedAttributeIndex.end() &&
          firstIndexed->second.owner == handle &&
          lastIndexed != m_stagedAttributeIndex.end() &&
          lastIndexed->second.owner == handle;
    }
  } else {
    // Staging admits only unique handles present in the prebuilt declared
    // membership index. With duplicate/invalid declarations rejected when the
    // parent is staged, equal cardinality proves complete membership without
    // rescanning all staged attributes after each child arrives.
    completeAttributeList =
        pending.attributes.size() == pending.entity.attribHandles.size() &&
        pending.expectedAttributeHandles.size() ==
            pending.entity.attribHandles.size();
  }
  if (!completeAttributeList)
    return DwgMappedEntityOutcome::StagedCompound;

  const std::uint32_t sequenceHandle = pending.entity.seqendH.ref;
  if (sequenceHandle != DRW::NoHandle &&
      m_stagedSeqEnds.find(sequenceHandle) == m_stagedSeqEnds.end()) {
    return DwgMappedEntityOutcome::StagedCompound;
  }

  DwgPreparedInsertCommit prepared;
  if (!prepareInsertCommit(handle, pending, prepared)) {
    abandonPendingInsertState(handle);
    return DwgMappedEntityOutcome::Rejected;
  }
  return deliverPreparedInsertCommit(handle, pending, prepared, intfa);
}

dwgReader::~dwgReader() {
  mapCleanUp(ltypemap);
  mapCleanUp(layermap);
  mapCleanUp(blockmap);
  mapCleanUp(stylemap);
  mapCleanUp(dimstylemap);
  mapCleanUp(vportmap);
  mapCleanUp(classesmap);
  mapCleanUp(blockRecordmap);
  mapCleanUp(appIdmap);
  mapCleanUp(viewmap);
  mapCleanUp(ucsmap);
}

bool dwgReader::dwgClassBitPosition(const dwgBuffer &buffer,
                                    std::uint64_t &position) noexcept {
  std::uint64_t bytePosition = 0;
  return buffer.isGood() &&
         dwgSafety::multiply(buffer.getPosition(), 8, bytePosition) &&
         dwgSafety::add(bytePosition, buffer.getBitPos(), position);
}

bool dwgReader::prepareDwgClassStringStream(
    dwgBuffer &strings, const std::uint8_t *data, std::uint64_t sectionEndBit,
    std::uint64_t footerEndBit, std::int32_t sectionId,
    std::uint64_t &stringDataEndBit) {
  const auto fail = [&](DwgIntegrityCheckKind kind) {
    recordIntegrityDiagnostic(
        DwgIntegritySeverity::Error, DwgIntegrityAddressSpace::DecodedBuffer,
        DwgIntegrityPhase::SectionParser, kind, secEnum::CLASSES, sectionId,
        "AcDb:Classes");
    return false;
  };
  std::uint64_t stringStartBit = 0, stringSize = 0;
  if (!readDwgClassStringFooter(strings, footerEndBit, stringStartBit,
                                 stringSize))
    return fail(DwgIntegrityCheckKind::PageRange);
  if (!dwgSafety::add(stringStartBit, stringSize, stringDataEndBit) ||
      stringDataEndBit > sectionEndBit ||
      stringDataEndBit > std::numeric_limits<std::uint64_t>::max() - 7)
    return fail(DwgIntegrityCheckKind::PageGeometry);
  const std::uint64_t size = (stringDataEndBit + 7) / 8;
  if (!size || size > std::numeric_limits<std::size_t>::max() ||
      size > std::numeric_limits<int>::max())
    return fail(DwgIntegrityCheckKind::PageGeometry);

  // The string-only view ends before the footer and CRC.
  strings = dwgBuffer(data, size, &decoder);
  DRW_DBG("\nclass string start bit: ");
  DRW_DBG(static_cast<unsigned long long>(stringStartBit));
  DRW_DBG("\nclass string size: ");
  DRW_DBG(static_cast<unsigned long long>(stringSize));
  if (!strings.setPosition(stringStartBit >> 3))
    return fail(DwgIntegrityCheckKind::PageRange);
  strings.setBitPos(static_cast<std::uint8_t>(stringStartBit & 7));
  std::uint64_t position = 0;
  if (!dwgClassBitPosition(strings, position) || position > stringDataEndBit)
    return fail(DwgIntegrityCheckKind::PageGeometry);
  return true;
}

bool dwgReader::finishPagedDwgClasses(
    dwgBuffer &data, const dwgBuffer *strings, const dwgSectionInfo &section,
    std::uint64_t crcPosition, std::vector<DwgStagedClass> &stagedClasses) {
  const auto fail = [&](DwgIntegrityCheckKind kind) {
    recordIntegrityDiagnostic(
        DwgIntegritySeverity::Error, DwgIntegrityAddressSpace::DecodedBuffer,
        DwgIntegrityPhase::SectionParser, kind, secEnum::CLASSES, section.Id,
        "AcDb:Classes");
    return false;
  };
  if (!data.setPosition(crcPosition))
    return fail(DwgIntegrityCheckKind::PageRange);
  const std::uint16_t stored = data.getRawShort16();
  if (!data.isGood())
    return fail(DwgIntegrityCheckKind::PageRange);
  const std::uint16_t calculated =
      data.crc8(0xc0c1, 16, static_cast<std::int32_t>(crcPosition));
  if (stored && calculated != stored) {
    reportDwgClassesCrcMismatch(section, stored, calculated, false);
    DRW_DBG("\nWARNING DWG CLASSES CRC mismatch: calc=");
    DRW_DBGH(calculated); DRW_DBG(" read="); DRW_DBGH(stored); DRW_DBG("\n");
  }
  DRW_DBG("\nCRC: "); DRW_DBGH(stored);
  bool hasSentinel = false;
  if (!readDwgClassesTail(data, hasSentinel))
    return fail(DwgIntegrityCheckKind::PageRange);
  // End-sentinel mismatches remain warnings for paged readers.
  if (hasSentinel)
    checkSentinel(&data, secEnum::CLASSES, false);
  if (!data.isGood() || (strings && !strings->isGood()))
    return fail(DwgIntegrityCheckKind::PageRange);
  if (!publishDwgClasses(stagedClasses))
    return fail(DwgIntegrityCheckKind::PageGeometry);
  return true;
}

// Older class sections share the data cursor with strings. Later versions
// provide a separately bounded string stream. Stage every record before publication.
bool dwgReader::stageDwgClassRecords(
    dwgBuffer &data, dwgBuffer &strings, std::uint64_t dataEndBit,
    std::uint64_t stringEndBit, std::uint32_t maxClassNum,
    std::int32_t sectionId, std::vector<DwgStagedClass> &stagedClasses) {
    const auto recordFailure = [this](DwgIntegrityCheckKind kind,
                                      std::int32_t id) {
        recordIntegrityDiagnostic(
            DwgIntegritySeverity::Error, DwgIntegrityAddressSpace::DecodedBuffer,
            DwgIntegrityPhase::SectionParser, kind, secEnum::CLASSES,
            id, "AcDb:Classes");
    };
    const auto within = [](const dwgBuffer &buffer, std::uint64_t end) {
        std::uint64_t position = 0;
        return dwgReader::dwgClassBitPosition(buffer, position) && position <= end;
    };
    if (maxClassNum < 499)
        return false;
    const std::uint32_t endDataPos = maxClassNum - 499;
    std::unordered_map<std::uint32_t, DRW_Class*> stagedMap;
    if (endDataPos > static_cast<std::uint32_t>(std::numeric_limits<int>::max())
        || !DRW::reserve(stagedClasses, static_cast<int>(endDataPos))
        || !DRW::reserve(stagedMap, static_cast<int>(endDataPos))) {
        recordFailure(DwgIntegrityCheckKind::PageGeometry, sectionId);
        return false;
    }
    for (std::uint32_t i = 0; i < endDataPos; ++i) {
        std::uint64_t dataRangeStart = 0;
        std::uint64_t stringRangeStart = 0;
        if (!within(data, dataEndBit)
            || !dwgClassBitPosition(data, dataRangeStart)
            || !dwgClassBitPosition(strings, stringRangeStart)) {
            DRW_DwgClassCoverageEntry failed;
            failed.m_sectionDescriptorId = sectionId;
            recordDwgClassCoverageFailure(
                std::move(failed), DRW_DwgClassCoverageReason::Bounds);
            recordFailure(DwgIntegrityCheckKind::PageGeometry, sectionId);
            return false;
        }
        auto cl = std::make_unique<DRW_Class>();
        const bool parsed = cl->parseDwg(version, &data, &strings);
        const bool classNumberValid = cl->classNum >= 500;
        const bool classIsNew = classesmap.find(cl->classNum) == classesmap.end()
            && stagedMap.find(cl->classNum) == stagedMap.end();
        const bool dataCursorValid = within(data, dataEndBit);
        const bool stringCursorValid = within(strings, stringEndBit);
        std::uint64_t dataRangeEnd = 0;
        std::uint64_t stringRangeEnd = 0;
        if (!parsed || !dataCursorValid || !stringCursorValid
            || !dwgClassBitPosition(data, dataRangeEnd)
            || !dwgClassBitPosition(strings, stringRangeEnd)) {
            DRW_DwgClassCoverageEntry failed;
            failed.m_sectionDescriptorId = sectionId;
            recordDwgClassCoverageFailure(
                std::move(failed), DRW_DwgClassCoverageReason::Parse);
            recordFailure(DwgIntegrityCheckKind::PageGeometry, sectionId);
            return false;
        }
        DRW_DwgClassCoverageEntry coverage;
        try {
            coverage = makeDwgClassCoverageEntry(*cl, sectionId);
        } catch (...) {
            m_dwgClassCoverageCaptureFailed = true;
            recordFailure(DwgIntegrityCheckKind::PageGeometry, sectionId);
            return false;
        }
        if (!setDwgClassBitRange(
                coverage.m_dataRange, dataRangeStart, dataRangeEnd,
                DRW_DwgFrameOffsetSpace::DecodedBuffer, true)
            || !setDwgClassBitRange(
                coverage.m_stringRange, stringRangeStart, stringRangeEnd,
                DRW_DwgFrameOffsetSpace::DecodedBuffer, true)) {
            recordDwgClassCoverageFailure(
                std::move(coverage), DRW_DwgClassCoverageReason::Bounds);
            recordFailure(DwgIntegrityCheckKind::PageGeometry, sectionId);
            return false;
        }
        if (!classNumberValid) {
            recordDwgClassCoverageFailure(
                std::move(coverage), DRW_DwgClassCoverageReason::Parse);
            recordFailure(DwgIntegrityCheckKind::PageGeometry, sectionId);
            return false;
        }
        if (!classIsNew) {
            recordDwgClassCoverageFailure(
                std::move(coverage), DRW_DwgClassCoverageReason::Duplicate);
            recordFailure(DwgIntegrityCheckKind::PageGeometry, sectionId);
            return false;
        }
        try {
            stagedMap.emplace(cl->classNum, cl.get());
        } catch (...) {
            recordDwgClassCoverageFailure(
                std::move(coverage), DRW_DwgClassCoverageReason::Publish);
            recordFailure(DwgIntegrityCheckKind::PageGeometry, sectionId);
            return false;
        }
        if (!stageDwgClass(stagedClasses, std::move(cl), std::move(coverage))) {
            recordFailure(DwgIntegrityCheckKind::PageGeometry, sectionId);
            return false;
        }
        DRW_DBG("\nbuff.getPosition: "); DRW_DBG(data.getPosition());
    }
    return true;
}

bool dwgReader::setDwgClassBitRange(DRW_DwgClassBitRange &range,
                                    std::uint64_t start, std::uint64_t end,
                                    DRW_DwgFrameOffsetSpace offsetSpace,
                                    bool sectionRelative) noexcept {
  if (end < start)
    return false;
  range.m_startBit = start;
  range.m_endBit = end;
  range.m_present = true;
  range.m_sectionRelative = sectionRelative;
  range.m_offsetSpace = offsetSpace;
  return true;
}

void dwgReader::beginDwgClassCoverage() noexcept {
  m_dwgClassCoverageReport.m_entries.clear();
  m_dwgClassCoverageReport.m_status = DRW_DwgClassCoverageStatus::InProgress;
  m_dwgClassCoverageReport.m_complete = false;
  m_dwgClassNumberOrdinals.clear();
  m_dwgClassCoveragePublished = false;
  m_dwgClassCoverageCaptureFailed = false;
  m_dwgClassSourceReport = {};
  m_dwgClassSourceReport.m_version = version;
  m_dwgClassSourceReport.m_status = m_dwgClassSourceRequestFailed
      ? DRW_DwgClassSourceStatus::RequestFailed
      : m_dwgClassSourceRequested ? DRW_DwgClassSourceStatus::NotCaptured
                                 : DRW_DwgClassSourceStatus::NotRequested;
  m_dwgClassSourceDelivered = false;
}

void dwgReader::prepareDwgClassSource(DRW_DwgClassSourceHandler *handler) noexcept {
  m_dwgClassSourceHandler = handler;
  m_dwgClassSourceRequested = false;
  m_dwgClassSourceRequestFailed = false;
  if (handler != nullptr) {
    try { m_dwgClassSourceRequested = handler->wantsDwgClassSource(); }
    catch (...) { m_dwgClassSourceRequestFailed = true; }
  }
}

void dwgReader::prepareDwgStyleEedSource(
    DRW_DwgStyleEedSourceHandler *handler) noexcept {
  m_dwgStyleEedSourceHandler = handler;
  m_dwgStyleEedSourceReferences.clear();
}

void dwgReader::prepareVerifiedTableCandidateSink(
    DwgVerifiedTableCandidateSink *sink) noexcept {
  m_verifiedTableCandidateSink = sink;
}

void dwgReader::publishDwgStyleEedSource(const DRW_Textstyle &style) noexcept {
  if (m_dwgStyleEedSourceHandler == nullptr)
    return;
  const auto source = m_dwgStyleEedSourceReferences.find(style.handle);
  if (source == m_dwgStyleEedSourceReferences.end())
    return;
  m_dwgStyleEedSourceHandler->addDwgStyleEedSource(
      version, style.handle, source->second.appIds,
      source->second.allAppIdsResolve);
}

std::shared_ptr<std::vector<std::uint8_t>> dwgReader::allocateDwgClassSource(
    std::uint64_t size, std::int32_t descriptor, DRW_DwgFrameOffsetSpace space,
    std::uint64_t base, std::uint64_t declaredSize, bool backingValid) noexcept {
  if (!m_dwgClassSourceRequested || m_dwgClassSourceDelivered
      || m_dwgClassSourceReport.m_status != DRW_DwgClassSourceStatus::NotCaptured)
    return {};
  auto &report = m_dwgClassSourceReport;
  report.m_version = version;
  report.m_appMaintenanceVersion = appMaintenanceVersion;
  report.m_codePageId = getSourceCodePageId();
  report.m_codePagePresent = hasSourceCodePageField();
  report.m_codePageRecognized = hasSourceCodePage();
  report.m_sectionDescriptorId = descriptor;
  report.m_offsetSpace = space;
  report.m_baseByteOffset = base;
  report.m_declaredSectionSize = declaredSize;
  report.m_byteCount = size;
  const auto cap = std::min(m_dwgClassSourceByteLimit, DRW::kMaxDwgClassSourceBytes);
  if (size > cap) {
    report.m_status = DRW_DwgClassSourceStatus::TooLarge;
    return {};
  }
  if (!backingValid || size == 0u || descriptor < 0 || declaredSize == 0u
      || (space != DRW_DwgFrameOffsetSpace::PhysicalFile
          && space != DRW_DwgFrameOffsetSpace::DecodedBuffer)
      || (space == DRW_DwgFrameOffsetSpace::DecodedBuffer && base != 0u)
      || base > (std::numeric_limits<std::uint64_t>::max)() - size) {
    report.m_status = DRW_DwgClassSourceStatus::InvalidRange;
    return {};
  }
  try {
    auto bytes = std::make_shared<std::vector<std::uint8_t>>(static_cast<std::size_t>(size));
    if (bytes->capacity() > cap) {
      report.m_status = DRW_DwgClassSourceStatus::TooLarge;
      return {};
    }
    return bytes;
  } catch (...) {
    report.m_status = DRW_DwgClassSourceStatus::CaptureFailed;
    return {};
  }
}

void dwgReader::captureDwgClassSource(const std::uint8_t *data, std::uint64_t size,
    std::int32_t descriptor, std::uint64_t declaredSize) noexcept {
  auto bytes = allocateDwgClassSource(size, descriptor,
      DRW_DwgFrameOffsetSpace::DecodedBuffer, 0u, declaredSize, data != nullptr);
  if (!bytes) return;
  std::copy(data, data + bytes->size(), bytes->begin());
  m_dwgClassSourceReport.m_bytes = std::move(bytes);
  m_dwgClassSourceReport.m_status = DRW_DwgClassSourceStatus::Captured;
}

void dwgReader::capturePhysicalDwgClassSource(dwgBuffer &buffer,
    std::uint64_t base, std::uint64_t size, std::int32_t descriptor) noexcept {
  auto bytes = allocateDwgClassSource(size, descriptor,
      DRW_DwgFrameOffsetSpace::PhysicalFile, base, size,
      buffer.isGood() && dwgSafety::range(base, size, buffer.size()));
  if (!bytes) return;
  try {
    // Independent cursor/error state. File-stream clones seek from their own
    // position on every read, so the original cursor/cache remains untouched.
    auto probe = buffer.forkIndependent();
    if (!probe.setPosition(base) || !probe.getBytes(bytes->data(), size) || !probe.isGood()) {
      m_dwgClassSourceReport.m_status = DRW_DwgClassSourceStatus::CaptureFailed;
      return;
    }
    m_dwgClassSourceReport.m_bytes = std::move(bytes);
    m_dwgClassSourceReport.m_status = DRW_DwgClassSourceStatus::Captured;
  } catch (...) {
    m_dwgClassSourceReport.m_status = DRW_DwgClassSourceStatus::CaptureFailed;
  }
}

void dwgReader::finalizeDwgClassSourceNoThrow(bool classReadCompleted) noexcept {
  if (m_dwgClassSourceDelivered) return;
  m_dwgClassSourceDelivered = true;
  m_dwgClassSourceReport.m_classReadCompleted = classReadCompleted;
  m_dwgClassSourceReport.m_parserCoverageComplete = m_dwgClassCoverageReport.m_complete;
  if (m_dwgClassSourceHandler != nullptr) {
    try { m_dwgClassSourceHandler->addDwgClassSourceReport(m_dwgClassSourceReport); }
    catch (...) {
      m_dwgClassSourceReport.m_status = DRW_DwgClassSourceStatus::DeliveryFailed;
      m_dwgClassSourceReport.m_bytes.reset();
    }
  }
}

DRW_DwgClassCoverageEntry
dwgReader::makeDwgClassCoverageEntry(const DRW_Class &value,
                                     std::int32_t sectionDescriptorId) const {
  DRW_DwgClassCoverageEntry entry;
  entry.m_classNumber = value.classNum;
  entry.m_recordName = value.recName;
  entry.m_className = value.className;
  entry.m_appName = value.appName;
  entry.m_proxyFlag = value.proxyFlag;
  entry.m_wasAProxyFlag = value.wasaProxyFlag;
  entry.m_entityFlagRaw = value.entityFlagRaw;
  entry.m_entityFlag = value.entityFlag;
  entry.m_instanceCount = value.instanceCount;
  entry.m_dwgVersion = value.dwgVersion;
  entry.m_maintenanceVersion = value.maintenanceVersion;
  entry.m_unknown1 = value.unknown1;
  entry.m_unknown2 = value.unknown2;
  entry.m_sectionDescriptorId = sectionDescriptorId;
  return entry;
}

// A class CRC mismatch is diagnostic only. Keep the physical-file offset
// for R2000 and the decoded-buffer address space for paged readers.
void dwgReader::reportDwgClassesCrcMismatch(
    const dwgSectionInfo &section, std::uint16_t expected,
    std::uint16_t observed, bool physical, std::uint64_t offset) noexcept {
  ++m_classesCrcMismatch;
  try {
    DwgIntegrityDiagnostic diagnostic;
    diagnostic.severity = DwgIntegritySeverity::Warning;
    diagnostic.offsetSpace = physical ? DwgIntegrityAddressSpace::PhysicalFile
                                      : DwgIntegrityAddressSpace::DecodedBuffer;
    diagnostic.phase = DwgIntegrityPhase::SectionParser;
    diagnostic.kind = DwgIntegrityCheckKind::ClassesCrc;
    diagnostic.logicalSectionId = secEnum::CLASSES;
    diagnostic.sectionDescriptorId = section.Id;
    diagnostic.sectionName = physical ? "AcDb:Classes" : section.name;
    if (physical) {
      diagnostic.fileOffset = offset;
      diagnostic.hasFileOffset = true;
    }
    diagnostic.expected = expected;
    diagnostic.observed = observed;
    diagnostic.hasExpected = true;
    diagnostic.hasObserved = true;
    addIntegrityDiagnostic(std::move(diagnostic));
  } catch (...) {
    // Diagnostics must not alter class parsing.
  }
}

void dwgReader::recordDwgClassCoverageFailure(
    DRW_DwgClassCoverageEntry coverage,
    DRW_DwgClassCoverageReason reason) noexcept {
  coverage.m_streamOrdinal = m_dwgClassCoverageReport.m_entries.size();
  coverage.m_state = DRW_DwgClassCoverageState::Failed;
  coverage.m_reason = reason;
  try {
    m_dwgClassCoverageReport.m_entries.push_back(std::move(coverage));
  } catch (...) {
    m_dwgClassCoverageCaptureFailed = true;
  }
}

bool dwgReader::stageDwgClass(std::vector<DwgStagedClass> &stagedClasses,
                              std::unique_ptr<DRW_Class> value,
                              DRW_DwgClassCoverageEntry coverage) {
  if (value == nullptr) {
    m_dwgClassCoverageCaptureFailed = true;
    return false;
  }
  coverage.m_streamOrdinal = m_dwgClassCoverageReport.m_entries.size();
  coverage.m_state = DRW_DwgClassCoverageState::Parsed;
  coverage.m_reason = DRW_DwgClassCoverageReason::None;
  try {
    m_dwgClassCoverageReport.m_entries.push_back(std::move(coverage));
    const std::size_t coverageIndex =
        m_dwgClassCoverageReport.m_entries.size() - 1;
    try {
      stagedClasses.push_back(DwgStagedClass{std::move(value), coverageIndex});
    } catch (...) {
      DRW_DwgClassCoverageEntry &entry =
          m_dwgClassCoverageReport.m_entries[coverageIndex];
      entry.m_state = DRW_DwgClassCoverageState::Failed;
      entry.m_reason = DRW_DwgClassCoverageReason::Publish;
      m_dwgClassCoverageCaptureFailed = true;
      return false;
    }
  } catch (...) {
    m_dwgClassCoverageCaptureFailed = true;
    return false;
  }
  return true;
}

void dwgReader::finalizeDwgClassCoverage(DRW_Interface &intfa,
                                         bool classReadCompleted) {
  if (m_dwgClassCoverageReport.m_status ==
          DRW_DwgClassCoverageStatus::NotAvailable ||
      m_dwgClassCoveragePublished) {
    return;
  }

  m_dwgClassCoverageReport.m_complete =
      classReadCompleted && !m_dwgClassCoverageCaptureFailed &&
      std::all_of(m_dwgClassCoverageReport.m_entries.cbegin(),
                  m_dwgClassCoverageReport.m_entries.cend(),
                  [](const DRW_DwgClassCoverageEntry &entry) {
                    return entry.m_state ==
                           DRW_DwgClassCoverageState::Published;
                  });
  m_dwgClassCoverageReport.m_status =
      m_dwgClassCoverageReport.m_complete
          ? DRW_DwgClassCoverageStatus::FinalizedComplete
          : DRW_DwgClassCoverageStatus::FinalizedPartial;

  m_dwgClassCoveragePublished = true;
  try {
    intfa.addDwgClassCoverageReport(m_dwgClassCoverageReport);
  } catch (...) {
    m_dwgClassCoverageReport.m_complete = false;
    m_dwgClassCoverageReport.m_status =
        DRW_DwgClassCoverageStatus::FinalizedPartial;
    for (DRW_DwgClassCoverageEntry &entry :
         m_dwgClassCoverageReport.m_entries) {
      if (entry.m_state == DRW_DwgClassCoverageState::Published)
        entry.m_reason = DRW_DwgClassCoverageReason::Callback;
    }
  }
}

void dwgReader::finalizeDwgClassCoverageNoThrow(
    DRW_Interface &intfa, bool classReadCompleted) noexcept {
  try {
    finalizeDwgClassCoverage(intfa, classReadCompleted);
  } catch (...) {
    m_dwgClassCoverageReport.m_complete = false;
    m_dwgClassCoverageReport.m_status =
        DRW_DwgClassCoverageStatus::FinalizedPartial;
  }
  finalizeDwgClassSourceNoThrow(classReadCompleted);
}

bool dwgReader::publishDwgClasses(std::vector<DwgStagedClass> &stagedClasses) {
  const std::size_t maxCount =
      static_cast<std::size_t>(std::numeric_limits<int>::max());
  if (classesmap.size() > maxCount || stagedClasses.size() > maxCount ||
      stagedClasses.size() > maxCount - classesmap.size()) {
    m_dwgClassCoverageCaptureFailed = true;
    return false;
  }
  for (const auto &staged : stagedClasses) {
    if (staged.m_value == nullptr ||
        staged.m_coverageIndex >= m_dwgClassCoverageReport.m_entries.size()) {
      m_dwgClassCoverageCaptureFailed = true;
      return false;
    }
  }
  if (!DRW::reserve(classesmap, static_cast<int>(classesmap.size() +
                                                 stagedClasses.size())) ||
      !DRW::reserve(m_dwgClassNumberOrdinals,
                    static_cast<int>(stagedClasses.size()))) {
    m_dwgClassCoverageCaptureFailed = true;
    return false;
  }

  std::vector<std::uint32_t> published;
  if (!DRW::reserve(published, static_cast<int>(stagedClasses.size()))) {
    m_dwgClassCoverageCaptureFailed = true;
    return false;
  }
  const auto rollback = [&published, this] {
    for (const std::uint32_t classNumber : published) {
      classesmap.erase(classNumber);
      m_dwgClassNumberOrdinals.erase(classNumber);
    }
  };

  try {
    for (auto &staged : stagedClasses) {
      DRW_DwgClassCoverageEntry &coverage =
          m_dwgClassCoverageReport.m_entries[staged.m_coverageIndex];
      const auto result =
          classesmap.emplace(staged.m_value->classNum, staged.m_value.get());
      if (!result.second) {
        coverage.m_state = DRW_DwgClassCoverageState::Failed;
        coverage.m_reason = DRW_DwgClassCoverageReason::Publish;
        rollback();
        return false;
      }
      // `published` is pre-reserved and stores a trivially movable
      // value, so register the map insertion before the second map can
      // allocate. Any exception below can then roll this pointer back.
      published.push_back(staged.m_value->classNum);
      const auto ordinalResult = m_dwgClassNumberOrdinals.emplace(
          staged.m_value->classNum, coverage.m_streamOrdinal);
      if (!ordinalResult.second) {
        coverage.m_state = DRW_DwgClassCoverageState::Failed;
        coverage.m_reason = DRW_DwgClassCoverageReason::Publish;
        rollback();
        return false;
      }
    }
    for (DwgStagedClass &staged : stagedClasses) {
      m_dwgClassCoverageReport.m_entries[staged.m_coverageIndex].m_state =
          DRW_DwgClassCoverageState::Published;
      staged.m_value.release();
    }
  } catch (...) {
    rollback();
    m_dwgClassCoverageCaptureFailed = true;
    return false;
  }
  return true;
}

void dwgReader::resolveLayerLineTypeReference(DRW_Layer *layer) noexcept {
  if (layer == nullptr)
    return;
  const std::uint32_t reference = layer->lTypeH.ref;
  const auto target = ltypemap.find(reference);
  if (target != ltypemap.end() && target->second != nullptr)
    layer->lineType = target->second->name;

  const bool truncated = layer->lTypeH.ref64 != reference;
  if (truncated || (reference != 0u &&
                    (target == ltypemap.end() || target->second == nullptr))) {
    recordIntegrityDiagnostic(
        DwgIntegritySeverity::Error, DwgIntegrityAddressSpace::None,
        DwgIntegrityPhase::SectionParser,
        DwgIntegrityCheckKind::LayerLineTypeReference, -1, -1, nullptr, 0u,
        false, 0u, false, layer->handle, layer->handle != DRW::NoHandle,
        layer->lTypeH.ref64, 0u, true);
  }
  if (reference != 0u && layer->lTypeH.rawCode != DRW::DwgHardPointer) {
    recordIntegrityDiagnostic(
        DwgIntegritySeverity::Error, DwgIntegrityAddressSpace::None,
        DwgIntegrityPhase::SectionParser,
        DwgIntegrityCheckKind::LayerLineTypeHandleRole, -1, -1, nullptr, 0u,
        false, 0u, false, layer->handle, layer->handle != DRW::NoHandle,
        DRW::DwgHardPointer, layer->lTypeH.rawCode, true);
  }
}

namespace {
DRW_Variant* eedLayerVariant(DRW_Variant* value) noexcept { return value; }
DRW_Variant* eedLayerVariant(const std::shared_ptr<DRW_Variant>& value) noexcept {
  return value.get();
}

// The raw value stores the original bytes in little-endian integer order.
// Only an explicit caller-selected big-endian profile permits reversing it;
// table identity is still required, and wide/missing references remain raw.
template <typename Values, typename Layers>
void resolveBigEndianEedLayers(Values& values, const Layers& layers) {
  for (auto& holder : values) {
    DRW_Variant* value = eedLayerVariant(holder);
    if (!value || value->code() != 1003 || !value->isLayerRef()) continue;
    const auto handle = dwgEed::layerHandle(value->rawDwgLayerReference(),
                                            DRW::DwgEedLayerByteOrder::BigEndian);
    if (!handle || handle > (std::numeric_limits<std::uint32_t>::max)()) continue;
    const auto layer = layers.find(static_cast<std::uint32_t>(handle));
    if (layer != layers.end() && layer->second && !layer->second->name.empty())
      value->setLayerRefName(layer->second->name);
  }
}
} // namespace

void dwgReader::diagnoseMInsertBlockReference(
    const dwgHandle& reference, const objHandle& object,
    DwgIntegrityAddressSpace space) noexcept {
  // AC1024 producer MINSERT one-byte absolute reference and selected
  // two-byte role-4 reference, ODA 5.4.1 sections 2.13 and 20.4.10.
  // Relative, null, other wider and other-version profiles remain unchanged.
  // This does not suppress the parsed record or infer a complete source graph.
  if (version != DRW::AC1024) return;
  if (reference.ref == 0u || reference.ref64 != reference.ref
      || (reference.size != 1u && !(reference.size == 2u
          && reference.ref > 0xffu && reference.ref <= 0xffffu
          && reference.rawCode == DRW::DwgSoftPointer))) return;
  if (reference.rawCode == DRW::DwgHardPointer) {
    const auto block = blockRecordmap.find(reference.ref);
    if (block == blockRecordmap.end() || !block->second ||
        block->second->handle != reference.ref) {
      recordIntegrityDiagnostic(DwgIntegritySeverity::Error, space,
          DwgIntegrityPhase::SectionParser,
          DwgIntegrityCheckKind::MInsertBlockRecordReference,
          secEnum::OBJECTS, -1, nullptr, 0u, false, object.loc, true,
          object.handle, true, reference.ref64, 0u, true);
    }
  } else if (reference.rawCode == DRW::DwgSoftPointer) {
    recordIntegrityDiagnostic(DwgIntegritySeverity::Error, space,
        DwgIntegrityPhase::SectionParser,
        DwgIntegrityCheckKind::MInsertBlockRecordHandleRole,
        secEnum::OBJECTS, -1, nullptr, 0u, false, object.loc, true,
        object.handle, true, DRW::DwgHardPointer, reference.rawCode, true);
  }
}

void dwgReader::diagnoseSingleLineEedAppId(
    const DwgObjectFrame& frame, const objHandle& object,
    DwgIntegrityAddressSpace space) noexcept {
  try {
    // readAt already checked this exact frame's bounds and CRC; replay the
    // body independently and preserve the successful entity's callback.
    const auto& body = frame.body();
    dwgBuffer source(body.data(), body.size(), &decoder);
    std::uint32_t appId = 0u;
    if (!singleLineEedAppId(source, frame.objectDataBitSize(), object.handle, appId))
      return;
    const auto app = appIdmap.find(appId);
    if (app == appIdmap.end() || app->second == nullptr
        || app->second->handle != appId) {
      recordIntegrityDiagnostic(DwgIntegritySeverity::Error, space,
          DwgIntegrityPhase::SectionParser, DwgIntegrityCheckKind::LineEedAppIdReference,
          secEnum::OBJECTS, -1, nullptr, 0u, false, object.loc, true,
          object.handle, true, appId, 0u, true);
    }
  } catch (...) {
    // A missed optional observation must not suppress the typed callback, but
    // strict output must see that diagnostic evidence is incomplete.
    if (m_integrityDiagnosticsDropped != std::numeric_limits<std::size_t>::max())
      ++m_integrityDiagnosticsDropped;
  }
}

void dwgReader::diagnoseTextStyleReference(
    const dwgHandle& reference, const objHandle& object,
    DwgIntegrityAddressSpace space) noexcept {
  // AC1024 TEXT, one-byte absolute hard pointer, ODA 5.4.1 section 20.4.3.
  // Other roles, null, wider and relative tokens remain outside this profile.
  if (version != DRW::AC1024 || reference.size != 1u || reference.ref == 0u
      || reference.ref64 != reference.ref
      || reference.rawCode != DRW::DwgHardPointer) return;
  const auto style = stylemap.find(reference.ref);
  if (style == stylemap.end() || !style->second
      || style->second->handle != reference.ref) {
    recordIntegrityDiagnostic(DwgIntegritySeverity::Error, space,
        DwgIntegrityPhase::SectionParser,
        DwgIntegrityCheckKind::TextStyleReference,
        secEnum::OBJECTS, -1, nullptr, 0u, false, object.loc, true,
        object.handle, true, reference.ref64, 0u, true);
  }
}

void dwgReader::diagnoseLinearDimensionBlockRole(
    const dwgHandle& reference, const objHandle& object,
    DwgIntegrityAddressSpace space) noexcept {
  // ODA 5.4.1 sections 2.13 and 20.4.24: the independently observed
  // one-byte absolute picture-block edge must be a hard pointer. Preserve
  // tolerant typed callbacks; relative/null/wide profiles remain unqualified.
  if (version != DRW::AC1024 || reference.size != 1u || reference.ref == 0u
      || reference.ref64 != reference.ref
      || reference.rawCode != DRW::DwgSoftPointer) return;
  recordIntegrityDiagnostic(DwgIntegritySeverity::Error, space,
      DwgIntegrityPhase::SectionParser,
      DwgIntegrityCheckKind::DimensionBlockRecordHandleRole,
      secEnum::OBJECTS, -1, nullptr, 0u, false, object.loc, true,
      object.handle, true, DRW::DwgHardPointer, reference.rawCode, true);
}

void dwgReader::parseAttribs(DRW_Entity *e) {
  if (nullptr == e) {
    return;
  }

  std::uint32_t ltref = e->lTypeH.ref;
  std::uint32_t lyref = e->layerH.ref;
  auto lt_it = ltypemap.find(ltref);
  if (lt_it != ltypemap.end() && lt_it->second != nullptr)
    e->lineType = (lt_it->second)->name;
  const bool ltWide = e->lTypeH.ref64 != static_cast<std::uint64_t>(ltref);
  if (e->ltFlags == 3u && (ltWide || (ltref != 0u &&
      (lt_it == ltypemap.end() || lt_it->second == nullptr)))) {
    // Preserve tolerant callback names, but report an unresolved or truncated
    // explicit edge. No section-name allocation precedes the bounded ledger.
    recordIntegrityDiagnostic(DwgIntegritySeverity::Error,
        DwgIntegrityAddressSpace::None, DwgIntegrityPhase::SectionParser,
        DwgIntegrityCheckKind::EntityLineTypeReference, -1, -1, nullptr,
        0u, false, 0u, false, e->handle, e->handle != DRW::NoHandle,
        e->lTypeH.ref64, 0u, true);
  }
  if (e->ltFlags == 3u && ltref != 0u &&
      e->lTypeH.rawCode != DRW::DwgHardPointer) {
    recordIntegrityDiagnostic(
        DwgIntegritySeverity::Error, DwgIntegrityAddressSpace::None,
        DwgIntegrityPhase::SectionParser,
        DwgIntegrityCheckKind::EntityLineTypeHandleRole, -1, -1, nullptr,
        0u, false, 0u, false, e->handle, e->handle != DRW::NoHandle,
        DRW::DwgHardPointer, e->lTypeH.rawCode, true);
  }
  auto ly_it = layermap.find(lyref);
  if (ly_it != layermap.end() && ly_it->second != nullptr)
    e->layer = (ly_it->second)->name;
  const bool lyWide = e->layerH.ref64 != static_cast<std::uint64_t>(lyref);
  if (lyWide || (lyref != 0u && (ly_it == layermap.end() || ly_it->second == nullptr))) {
    recordIntegrityDiagnostic(DwgIntegritySeverity::Error,
        DwgIntegrityAddressSpace::None, DwgIntegrityPhase::SectionParser,
        DwgIntegrityCheckKind::EntityLayerReference, -1, -1, nullptr,
        0u, false, 0u, false, e->handle, e->handle != DRW::NoHandle,
        e->layerH.ref64, 0u, true);
  }
  if (lyref != 0u && e->layerH.rawCode != DRW::DwgHardPointer) {
    recordIntegrityDiagnostic(
        DwgIntegritySeverity::Error, DwgIntegrityAddressSpace::None,
        DwgIntegrityPhase::SectionParser,
        DwgIntegrityCheckKind::EntityLayerHandleRole, -1, -1, nullptr, 0u,
        false, 0u, false, e->handle, e->handle != DRW::NoHandle,
        DRW::DwgHardPointer, e->layerH.rawCode, true);
  }

  // Drain any deferred EED handle lookups now that the symbol tables
  // are populated. parseDwg() pushed placeholder DRW_Variants for
  // APPID names (DXF 1001) and layer-table refs (DXF 1003 with the
  // isLayerRef flag); fill in their string content here.
  for (const auto &p : e->pendingAppIdResolutions) {
    if (p.indexInExtData >= e->extData.size())
      continue;
    auto &v = e->extData[p.indexInExtData];
    if (!v)
      continue;
    auto it = appIdmap.find(p.handleRef);
    if (it != appIdmap.end() && it->second != nullptr) {
      v->addString(1001, it->second->name);
    } else {
      char fallback[24];
      std::snprintf(fallback, sizeof(fallback), "ACAD_%X", p.handleRef);
      v->addString(1001, std::string{fallback});
    }
  }
  e->pendingAppIdResolutions.clear();

  if (m_eedLayerByteOrder == DRW::DwgEedLayerByteOrder::BigEndian)
    resolveBigEndianEedLayers(e->extData, layermap);
  else for (const auto &p : e->pendingLayerRefResolutions) {
    if (p.indexInExtData >= e->extData.size())
      continue;
    auto &v = e->extData[p.indexInExtData];
    if (!v)
      continue;
    const std::string name = findTableName(DRW::LAYER, p.handleRef);
    if (!name.empty())
      v->setLayerRefName(name);
  }
  e->pendingLayerRefResolutions.clear();
}

void dwgReader::parseAttribs(DRW_TableEntry *e) {
  if (e == nullptr)
    return;

  for (const auto &p : e->pendingAppIdResolutions) {
    if (p.indexInExtData >= e->extData.size() ||
        e->extData[p.indexInExtData] == nullptr)
      continue;
    auto it = appIdmap.find(p.handleRef);
    char fallback[24];
    std::snprintf(fallback, sizeof(fallback), "ACAD_%X", p.handleRef);
    e->extData[p.indexInExtData]->addString(1001, it != appIdmap.end() &&
                                                          it->second != nullptr
                                                      ? it->second->name
                                                      : std::string{fallback});
  }
  e->pendingAppIdResolutions.clear();

  if (m_eedLayerByteOrder == DRW::DwgEedLayerByteOrder::BigEndian)
    resolveBigEndianEedLayers(e->extData, layermap);
  else for (const auto &p : e->pendingLayerRefResolutions) {
    if (p.indexInExtData >= e->extData.size() ||
        e->extData[p.indexInExtData] == nullptr)
      continue;
    const std::string name = findTableName(DRW::LAYER, p.handleRef);
    if (!name.empty())
      e->extData[p.indexInExtData]->setLayerRefName(name);
  }
  e->pendingLayerRefResolutions.clear();
}

std::string dwgReader::findTableName(DRW::TTYPE table, std::int32_t handle) {
  std::string name;
  switch (table) {
  case DRW::STYLE: {
    auto st_it = stylemap.find(handle);
    if (st_it != stylemap.end())
      name = (st_it->second)->name;
    break;
  }
  case DRW::DIMSTYLE: {
    auto ds_it = dimstylemap.find(handle);
    if (ds_it != dimstylemap.end())
      name = (ds_it->second)->name;
    break;
  }
  case DRW::BLOCK_RECORD: {
    // readDwgBlocks normalizes each BLOCK_RECORD name from its matching BLOCK
    // delimiter before entity delivery, so this is the canonical DXF name.
    auto bk_it = blockRecordmap.find(handle);
    if (bk_it != blockRecordmap.end())
      name = (bk_it->second)->name;
    break;
  }
    /*    case DRW::VPORT:{
            auto vp_it = vportmap.find(handle);
            if (vp_it != vportmap.end())
                name = (vp_it->second)->name;
            break;}*/
  case DRW::LAYER: {
    auto ly_it = layermap.find(handle);
    if (ly_it != layermap.end())
      name = (ly_it->second)->name;
    break;
  }
  case DRW::LTYPE: {
    auto lt_it = ltypemap.find(handle);
    if (lt_it != ltypemap.end())
      name = (lt_it->second)->name;
    break;
  }
  default:
    break;
  }
  return name;
}

void dwgReader::resolveDimensionTableReferences(DRW_Dimension &dimension) {
  if (dimension.dimStyleH.ref == 0u
      || dimension.dimStyleH.ref == DRW::NoHandle) {
    // Match the dimension encoder's null-handle default. A missing non-null
    // target below remains empty so strict DXF output can refuse it instead
    // of silently changing the source association to STANDARD.
    dimension.style = "STANDARD";
  } else {
    dimension.style = findTableName(DRW::DIMSTYLE, dimension.dimStyleH.ref);
  }
  // DWG dimensions store a hard pointer to their anonymous BLOCK_RECORD;
  // DXF represents that relationship by the dimension's group-2 block name.
  // Resolve it while the source BLOCK_RECORD map is available so downstream
  // 2D consumers and DXF output receive the complete picture-block link.
  dimension.name = findTableName(DRW::BLOCK_RECORD, dimension.blockH.ref);
}

std::string dwgReader::findAppIdName(std::uint32_t handle) const {
  if (handle == DRW::DwgAcadAppIdHandle)
    return "ACAD";
  const auto appId = appIdmap.find(handle);
  if (appId == appIdmap.end() || appId->second == nullptr)
    return {};
  return appId->second->name;
}

bool dwgReader::readDwgHeader(DRW_Header &hdr, dwgBuffer *buf,
                              dwgBuffer *hBuf,
                              DwgIntegrityAddressSpace offsetSpace,
                              std::int32_t sectionId,
                              std::uint64_t sectionOffset) {
  m_dwgNodReference.reset();
  m_haveDwgHeaderCurrentReferences = false;
  m_dwgHeaderMaterialCrcValidated = false;
  m_ac1024HeaderLayerWitness = {};
  m_dwgHeaderCurrentReferences = {};
  m_dwgHeaderCurrentMLineStyle.reset();
  mlineStyleNameMap.clear();
  m_mlinePreviewTablesBacking = nullptr;
  m_mlinePreviewTablesSize = 0u;
  m_mlinePreviewLtypeChecks = 0u;
  m_mlinePreviewLtypeSourceBytes = 0u;
  m_mlinePreviewLtypeSources.clear();
  m_mlinePreviewLtypeControl = {};
  m_mlineStylePreviewAttempts = 0u;
  m_mlineStylePreviewMisses = 0u;
  m_mlineStylePreviewAccountedBytes = 0u;
  m_mlineStylePreviewCache.clear();
  m_dwgNodPublished = false;
  m_dwgNodFailureReported = false;
  hdr.m_dwgNamedObjectDictionaryReference.reset();
  if (buf == nullptr || hBuf == nullptr)
    return false;

  const auto report = [&](DwgIntegrityCheckKind kind,
                          DwgIntegritySeverity severity,
                          const DwgHeaderEnvelope &envelope,
                          std::uint64_t expected, std::uint64_t observed,
                          bool hasValues) noexcept {
    std::uint64_t location = 0;
    const bool hasLocation = dwgSafety::add(
        sectionOffset, envelope.offset, location);
    recordIntegrityDiagnostic(
        severity, offsetSpace, DwgIntegrityPhase::SectionParser, kind,
        secEnum::HEADER, sectionId, "AcDb:Header", 0u, false,
        location, hasLocation, 0u, false, expected, observed, hasValues);
  };
  const auto clearHeader = [&hdr]() noexcept {
    hdr.clearVars();
    hdr.curr = nullptr;
    hdr.name.clear();
  };
  try {
    DRW_DBG("HEADER section envelope input size=");
    DRW_DBG(static_cast<unsigned long long>(buf->size()));
    DRW_DBG(" start=");
    DRW_DBG(static_cast<unsigned long long>(buf->getPosition()));
    DRW_DBG(" version=");
    DRW_DBG(static_cast<int>(version));
    DRW_DBG(" app maintenance=");
    DRW_DBG(static_cast<unsigned int>(appMaintenanceVersion));
    dwgBuffer envelopeProbe = buf->forkIndependent();
    const std::uint32_t declaredSize = envelopeProbe.getRawLong32();
    DRW_DBG(" declared size=");
    DRW_DBG(static_cast<unsigned long long>(declaredSize));
    if (dwgHeaderHasHighSizeWord(version, appMaintenanceVersion)) {
      const std::uint32_t highSize = envelopeProbe.getRawLong32();
      DRW_DBG(" high size word=");
      DRW_DBG(static_cast<unsigned long long>(highSize));
    }
    DRW_DBG("\n");
    // The R2010/R2013 optional word is selected by APP maintenance version
    // (file byte 0x12), not the maintenance value at byte 0x0B.
    const auto envelope = inspectDwgHeaderEnvelope(
        *buf, version, appMaintenanceVersion);
    DRW_DBG("HEADER section envelope result error=");
    DRW_DBG(static_cast<int>(envelope.error));
    DRW_DBG(" payload end=");
    DRW_DBG(static_cast<unsigned long long>(envelope.payloadEnd));
    DRW_DBG(" trailer end=");
    DRW_DBG(static_cast<unsigned long long>(envelope.trailerEnd));
    DRW_DBG(" unclaimed bytes=");
    DRW_DBG(static_cast<unsigned long long>(envelope.unclaimedBytes));
    DRW_DBG("\n");
    if (envelope.error != DwgHeaderEnvelopeError::None) {
      const bool sentinel = envelope.error == DwgHeaderEnvelopeError::BeginSentinel
          || envelope.error == DwgHeaderEnvelopeError::EndSentinel;
      clearHeader();
      report(sentinel ? DwgIntegrityCheckKind::HeaderSectionSentinel
                      : DwgIntegrityCheckKind::HeaderSectionBounds,
             DwgIntegritySeverity::Error, envelope,
             envelope.expected, envelope.observed, envelope.hasValues);
      return false;
    }
    std::array<dwgHandle, 20> currentReferences{};
    const bool ret = hdr.parseDwgForReader(
        version, buf, hBuf, appMaintenanceVersion, &currentReferences);
    if (!ret) {
      clearHeader();
      report(DwgIntegrityCheckKind::HeaderSectionBounds,
             DwgIntegritySeverity::Error, envelope, 0u, 0u, false);
      return false;
    }
    if (envelope.excludesHighSizeWord) {
      auto compatibility = envelope;
      compatibility.offset = envelope.start;
      report(DwgIntegrityCheckKind::HeaderSectionCompatibility,
             DwgIntegritySeverity::Warning, compatibility,
             envelope.payloadEnd - 4u, envelope.payloadEnd, true);
    }
    if (envelope.unclaimedBytes != 0u) {
      auto unclaimed = envelope;
      unclaimed.offset = envelope.trailerEnd;
      report(DwgIntegrityCheckKind::HeaderSectionUnclaimedData,
             DwgIntegritySeverity::Warning, unclaimed,
             envelope.trailerEnd, buf->size(), true);
    }
    if (!envelope.compact) {
      auto probe = buf->forkIndependent();
      const auto calculated = probe.crc8(0xC0C1u,
          static_cast<std::int32_t>(envelope.start),
          static_cast<std::int32_t>(envelope.payloadEnd));
      if (!probe.isGood()) {
        hdr.clearVars();
        hdr.curr = nullptr;
        hdr.name.clear();
        report(DwgIntegrityCheckKind::HeaderSectionBounds,
               DwgIntegritySeverity::Error, envelope, 0u, 0u, false);
        return false;
      }
      DRW_DBG("\nHEADER envelope CRC stored=");
      DRW_DBGH(envelope.storedCrc);
      DRW_DBG(" calculated=");
      DRW_DBGH(calculated);
      DRW_DBG("\n");
      if (calculated == envelope.storedCrc)
        m_dwgHeaderMaterialCrcValidated = true;
      if (calculated != envelope.storedCrc) {
        auto crcEnvelope = envelope;
        crcEnvelope.offset = envelope.payloadEnd;
        report(DwgIntegrityCheckKind::HeaderSectionCrc,
               DwgIntegritySeverity::Warning, crcEnvelope,
               envelope.storedCrc, calculated, true);
      }
    }
    m_dwgNodReference = hdr.dwgNamedObjectDictionaryReference();
    if (m_dwgNodReference && !hasUsableDwgNodReference()) {
      const bool wide = m_dwgNodReference->ref64
          > (std::numeric_limits<std::uint32_t>::max)();
      // The H value is retained, but its exact byte/bit position is not.
      // Do not label the envelope's sentinel/check position as that field.
      recordIntegrityDiagnostic(DwgIntegritySeverity::Warning, offsetSpace,
             DwgIntegrityPhase::SectionParser,
             DwgIntegrityCheckKind::NamedObjectDictionaryReference,
             secEnum::HEADER, sectionId, "AcDb:Header", 0u, false,
             0u, false, 0u, false,
             wide ? (std::numeric_limits<std::uint32_t>::max)()
                  : static_cast<std::uint64_t>(DRW::DwgHardOwnership),
             wide ? m_dwgNodReference->ref64 : m_dwgNodReference->code, true);
      m_dwgNodFailureReported = true;
    }
    // Selected ODA AC1024 profile: the first HEADER handle is CLAYER.
    // Keep this optional source observation separate from output admission.
    // Re-read from the same CRC-checked decoded section and compare the
    // parser-captured handle; no adapter-supplied cursor or bytes are used.
    if (version == DRW::AC1024 && appMaintenanceVersion == 55u
        && offsetSpace == DwgIntegrityAddressSpace::DecodedBuffer
        && sectionOffset == 0u && buf->size() == 1582u
        && buf->backingMemoryIdentity()
        && buf->backingMemoryIdentity() == hBuf->backingMemoryIdentity()
        && envelope.trailerEnd == 843u && envelope.payloadEnd == 825u
        && envelope.excludesHighSizeWord && m_dwgHeaderMaterialCrcValidated) {
      auto physical = buf->forkIndependent();
      if (physical.setPosition(16u)) {
        (void)physical.getRawLong32();
        const auto high = physical.getRawLong32();
        const auto dataBits = physical.getRawLong32();
        const std::uint64_t handleBit = 192u + static_cast<std::uint64_t>(dataBits);
        if (physical.isGood() && high == 0u && handleBit == 739u * 8u
            && physical.setPosition(handleBit / 8u)) {
          physical.setBitPos(static_cast<std::uint8_t>(handleBit % 8u));
          const auto handle = physical.getHandle();
          const auto& parsed = currentReferences[0];
          if (physical.isGood() && handle.code == DRW::DwgHardPointer
              && handle.size == 1u && handle.ref == 0x27u
              && handle.ref64 == handle.ref && parsed.code == handle.code
              && parsed.size == handle.size && parsed.ref64 == handle.ref64) {
            m_ac1024HeaderLayerWitness = {true, handleBit, handle.ref,
                                          envelope.storedCrc};
          }
        }
      }
    }
    m_dwgHeaderCurrentReferences = currentReferences;
    m_haveDwgHeaderCurrentReferences = true;
    return true;
  } catch (...) {
    hdr.clearVars();
    hdr.curr = nullptr;
    hdr.name.clear();
    report(DwgIntegrityCheckKind::HeaderSectionBounds,
           DwgIntegritySeverity::Error, {}, 0u, 0u, false);
    return false;
  }
}

void dwgReader::resolveDwgHeaderCurrentReferences(DRW_Header& hdr) {
  if (!m_haveDwgHeaderCurrentReferences)
    return; // Legacy readers did not parse this R13+ handle stream.

  const auto equalName = [](const std::string& a, const std::string& b) {
    if (a.size() != b.size())
      return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
      if (std::toupper(static_cast<unsigned char>(a[i]))
          != std::toupper(static_cast<unsigned char>(b[i])))
        return false;
    }
    return true;
  };
  const auto asciiName = [](const std::string& name) {
    return std::all_of(name.begin(), name.end(), [](unsigned char c) {
      return c < 0x80u;
    });
  };
  const auto resolve = [&](std::size_t index, const char* key, int group,
                           DwgIntegrityCheckKind kind, const auto& table) {
    const dwgHandle& source = m_dwgHeaderCurrentReferences[index];
    const bool narrow = source.ref64 <= (std::numeric_limits<std::uint32_t>::max)();
    bool valid = source.code == DRW::DwgHardPointer && source.ref64 != 0u
        && narrow && source.ref == source.ref64;
    const auto found = valid ? table.find(source.ref) : table.end();
    valid = valid && found != table.end() && found->second != nullptr;
    std::string sourceName;
    bool uniqueName = true;
    if (valid) {
      const auto* record = found->second;
      sourceName = record->name;
      valid = record->handle == source.ref && !sourceName.empty()
          && sourceName.find('\0') == std::string::npos;
      if (valid) {
        for (const auto& entry : table) {
          if (entry.first == source.ref || entry.second == nullptr)
            continue;
          const std::string& other = entry.second->name;
          // The table writer uses bytewise case conversion, not proven
          // Unicode collation. Keep the exact source name visible, but do
          // not qualify its uniqueness when non-ASCII variants exist.
          if (!asciiName(sourceName) || !asciiName(other)
              || equalName(other, sourceName)) {
            uniqueName = false;
            break;
          }
        }
      }
    }
    const std::string dollar = std::string("$") + key;
    const auto bare = hdr.vars.find(key);
    const auto qualified = hdr.vars.find(dollar);
    if (bare != hdr.vars.end() && qualified != hdr.vars.end())
      valid = false;
    const auto existing = bare != hdr.vars.end() ? bare : qualified;
    if (existing != hdr.vars.end()) {
      const DRW_Variant* value = existing->second;
      valid = valid && value != nullptr && value->type() == DRW_Variant::STRING
          && value->code() == group && value->content.s != nullptr
          && *value->content.s == sourceName;
      if (valid && uniqueName)
        return; // Repeated resolution of the same source is idempotent.
    }
    if (valid && existing == hdr.vars.end())
      hdr.addStr(key, sourceName, group);
    if (valid && uniqueName)
      return;
    // A record-level inconsistency remains a tolerant read, but must block
    // strict-complete output rather than silently selecting a default.
    recordIntegrityDiagnostic(
        DwgIntegritySeverity::Error, DwgIntegrityAddressSpace::None,
        DwgIntegrityPhase::SectionParser, kind, secEnum::HEADER, -1,
        "AcDb:Header", 0u, false, 0u, false, source.ref, narrow,
        DRW::DwgHardPointer, source.code, source.code != DRW::DwgHardPointer);
  };
  resolve(0u, "CLAYER", 8, DwgIntegrityCheckKind::HeaderCurrentLayerReference,
          layermap);
  resolve(1u, "TEXTSTYLE", 7,
          DwgIntegrityCheckKind::HeaderCurrentTextStyleReference, stylemap);
  resolve(2u, "CELTYPE", 6,
          DwgIntegrityCheckKind::HeaderCurrentLineTypeReference, ltypemap);
  resolve(3u, "DIMSTYLE", 2,
          DwgIntegrityCheckKind::HeaderCurrentDimensionStyleReference,
          dimstylemap);
  const auto isNullPointer = [](const dwgHandle& reference) {
    return reference.size <= sizeof(reference.ref64)
        && reference.ref == 0u && reference.ref64 == 0u
        && (reference.code == DRW::DwgNullReference
            || reference.code == DRW::DwgHardPointer);
  };
  if (!isNullPointer(m_dwgHeaderCurrentReferences[5]))
    resolve(5u, "DIMTXSTY", 7,
            DwgIntegrityCheckKind::HeaderDimensionTextStyleReference, stylemap);
  // R2000+ stores these as optional BLOCK_RECORD pointers; earlier versions
  // store arrow names directly. Preserve an explicit empty leader arrow
  // instead of letting the DXF writer invent its historical STANDARD default.
  if (version > DRW::AC1014) {
    const std::array<const char*, 4> names{{"DIMBLK", "DIMBLK1", "DIMBLK2", "DIMLDRBLK"}};
    for (std::size_t offset = 0; offset < names.size(); ++offset) {
      const auto& reference = m_dwgHeaderCurrentReferences[offset + 6u];
      if (isNullPointer(reference)) {
        const auto bare = hdr.vars.find(names[offset]);
        const auto dollar = hdr.vars.find(std::string("$") + names[offset]);
        if (bare == hdr.vars.end() && dollar == hdr.vars.end()) {
          hdr.addStr(names[offset], "", 1);
          continue;
        }
        const auto existing = bare != hdr.vars.end() ? bare : dollar;
        if ((bare == hdr.vars.end() || dollar == hdr.vars.end())
            && existing->second != nullptr
            && existing->second->type() == DRW_Variant::STRING
            && existing->second->code() == 1 && existing->second->c_str() != nullptr
            && *existing->second->c_str() == '\0')
          continue;
      }
      resolve(offset + 6u, names[offset], 1,
              DwgIntegrityCheckKind::HeaderDimensionArrowBlockReference, blockRecordmap);
    }
  }
  if (version > DRW::AC1018) {
    const std::array<const char*, 3> names{{"DIMLTYPE", "DIMLTEX1", "DIMLTEX2"}};
    for (std::size_t offset = 0; offset < names.size(); ++offset) {
      const auto& reference = m_dwgHeaderCurrentReferences[offset + 10u];
      if (!isNullPointer(reference))
        resolve(offset + 10u, names[offset], 6,
                DwgIntegrityCheckKind::HeaderDimensionLineTypeReference, ltypemap);
    }
  }
  if (!isNullPointer(m_dwgHeaderCurrentReferences[19])) {
    std::unordered_map<std::uint32_t, DRW_MLineStyle*> selected;
    if (m_dwgHeaderCurrentMLineStyle != nullptr)
      selected.emplace(m_dwgHeaderCurrentMLineStyle->handle,
                       m_dwgHeaderCurrentMLineStyle.get());
    resolve(19u, "CMLSTYLE", 2,
            DwgIntegrityCheckKind::HeaderCurrentMLineStyleReference, selected);
  }
  const std::array<const char*, 6> ucsNames{{
      "PUCSNAME", "PUCSORTHOREF", "PUCSBASE", "UCSNAME", "UCSORTHOREF", "UCSBASE"}};
  for (std::size_t offset = 0; offset < ucsNames.size(); ++offset) {
    if (version <= DRW::AC1014 && offset != 0u && offset != 3u)
      continue;
    const auto& reference = m_dwgHeaderCurrentReferences[offset + 13u];
    if (!isNullPointer(reference))
      resolve(offset + 13u, ucsNames[offset], 2,
              DwgIntegrityCheckKind::HeaderUcsReference, ucsmap);
  }
}

void dwgReader::validateDwgHeaderMLineStyle() {
  // The selected record was probed before HEADER publication. Complete the
  // name-uniqueness check only after the normal object pass, which owns all
  // MLINESTYLE callbacks and remains authoritative for object failures.
  if (m_dwgHeaderCurrentMLineStyle != nullptr) {
    const auto& selected = *m_dwgHeaderCurrentMLineStyle;
    const auto found = mlineStyleNameMap.find(selected.handle);
    bool valid = found != mlineStyleNameMap.end() && found->second == selected.name;
    const auto ascii = [](const std::string& name) {
      return std::all_of(name.begin(), name.end(), [](unsigned char c) { return c < 0x80u; });
    };
    for (const auto& entry : mlineStyleNameMap) {
      if (entry.first == selected.handle)
        continue;
      if (!ascii(selected.name) || !ascii(entry.second)
          || (entry.second.size() == selected.name.size()
              && std::equal(entry.second.begin(), entry.second.end(), selected.name.begin(),
                  [](char a, char b) {
                    return std::toupper(static_cast<unsigned char>(a))
                        == std::toupper(static_cast<unsigned char>(b));
                  }))) {
        valid = false;
        break;
      }
    }
    if (!valid) {
      const auto& source = m_dwgHeaderCurrentReferences[19];
      recordIntegrityDiagnostic(
          DwgIntegritySeverity::Error, DwgIntegrityAddressSpace::None,
          DwgIntegrityPhase::SectionParser,
          DwgIntegrityCheckKind::HeaderCurrentMLineStyleReference,
          secEnum::HEADER, -1, "AcDb:Header", 0u, false, 0u, false,
          source.ref, true, DRW::DwgHardPointer, source.code, false);
    }
  }
}
