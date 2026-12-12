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

bool dwgReader::missingDwgTemplate() {
    if (version >= DRW::AC1018) {
        // ODA requires this section, but known producers omit it. Retain the
        // compatible read while making absence distinguishable from explicit0.
        recordIntegrityDiagnostic(
            DwgIntegritySeverity::Warning, DwgIntegrityAddressSpace::None,
            DwgIntegrityPhase::SectionParser,
            DwgIntegrityCheckKind::TemplateMissing, secEnum::TEMPLATE,
            -1, "AcDb:Template");
    }
    return true;
}

bool dwgReader::decodeDwgTemplate(DRW_Header& hdr, const std::uint8_t* data,
                                  std::size_t size, std::int32_t sectionId) {
    std::uint16_t measurement = 0;
    std::string rawDescription;
    const bool captureDescription = parent != nullptr && parent->iface != nullptr;
    dwgTemplate::DecodeResult result = dwgTemplate::DecodeResult::Malformed;
    try {
        result = dwgTemplate::decode(
            data, size, version, measurement,
            captureDescription ? &rawDescription : nullptr);
    } catch (...) {
        // The frame and MEASUREMENT are validated before the bounded byte
        // string is copied. If retaining the optional description runs out of
        // memory, keep the tolerant read and publish only MEASUREMENT; the
        // warning also keeps strict-complete DXF output closed.
        recordIntegrityDiagnostic(
            DwgIntegritySeverity::Warning,
            DwgIntegrityAddressSpace::DecodedBuffer,
            DwgIntegrityPhase::SectionParser,
            DwgIntegrityCheckKind::TemplateDescriptionUnsupported,
            secEnum::TEMPLATE, sectionId, "AcDb:Template");
        hdr.addInt("MEASUREMENT", measurement, 70);
        return true;
    }
    if (result == dwgTemplate::DecodeResult::Malformed) {
        recordIntegrityDiagnostic(
            DwgIntegritySeverity::Error,
            DwgIntegrityAddressSpace::DecodedBuffer,
            DwgIntegrityPhase::SectionParser,
            DwgIntegrityCheckKind::TemplateMalformed,
            secEnum::TEMPLATE, sectionId, "AcDb:Template");
        return false;
    }
    if (result == dwgTemplate::DecodeResult::UnsupportedDescription) {
        recordIntegrityDiagnostic(
            DwgIntegritySeverity::Warning,
            DwgIntegrityAddressSpace::DecodedBuffer,
            DwgIntegrityPhase::SectionParser,
            DwgIntegrityCheckKind::TemplateDescriptionUnsupported,
            secEnum::TEMPLATE, sectionId, "AcDb:Template");
        // LibreDWG's R2007+ TU16 profile can move the trailing measurement
        // beyond the ODA byte-count offset. Keep the read tolerant, but do not
        // guess which bytes encode MEASUREMENT until a producer sample resolves
        // the conflict.
        return true;
    }
    if (result == dwgTemplate::DecodeResult::DescriptionPresent) {
        recordIntegrityDiagnostic(
            DwgIntegritySeverity::Warning,
            DwgIntegrityAddressSpace::DecodedBuffer,
            DwgIntegrityPhase::SectionParser,
            DwgIntegrityCheckKind::TemplateDescriptionUnsupported,
            secEnum::TEMPLATE, sectionId, "AcDb:Template");
        const bool asciiDescription = std::all_of(
            rawDescription.begin(), rawDescription.end(), [](unsigned char byte) {
                return byte < 0x80u;
            });
        if (parent != nullptr && parent->iface != nullptr
            && (hasSourceCodePage() || asciiDescription)) {
            try {
                if (!rawDescription.empty() && rawDescription.back() == '\0')
                    rawDescription.pop_back();
                std::string description = decoder.toUtf8CP8(rawDescription);
                if (DRW_TextCodec::isUtf8ScalarText(description))
                    parent->iface->addDwgTemplateDescription(description);
            } catch (...) {
                return false;
            }
        }
    }
    // The description has no DXF HEADER equivalent. Publish the independently
    // framed MEASUREMENT value for tolerant consumers, while the warning keeps
    // strict-complete conversion from silently dropping the description.
    hdr.addInt("MEASUREMENT", measurement, 70);
    return true;
}

dwgReader::DwgEntityOutput::~DwgEntityOutput() = default;

dwgReader::DwgEntityOutput::SourceScope::SourceScope(
    DwgEntityOutput &output, const DwgSourceFrameId &source) noexcept
    : m_output(output), m_previous(output.m_activeSource) {
  m_output.m_activeSource = source;
}

dwgReader::DwgEntityOutput::SourceScope::~SourceScope() {
  m_output.m_activeSource = std::move(m_previous);
}

dwgReader::DwgEntityOutput::SourceScope dwgReader::DwgEntityOutput::bindSource(
    const DwgSourceFrameId &source) noexcept {
  return SourceScope(*this, source);
}

void dwgReader::DwgEntityOutput::appendValue(
    const DRW_UnsupportedObject &value,
    void (DRW_Interface::*callback)(const DRW_UnsupportedObject &)) {
  appendValue<DRW_UnsupportedObject,
              void (DRW_Interface::*)(const DRW_UnsupportedObject &)>(
      value, callback);
}

void dwgReader::DwgEntityOutput::appendUnsupportedObject(
    DRW_UnsupportedObject &&value) {
  class MoveValueEvent final : public Event {
  public:
    MoveValueEvent(DRW_UnsupportedObject &&eventValue,
                   const std::optional<DwgSourceFrameId> &source)
        : m_value(std::move(eventValue)), m_source(source) {}

    bool replay(dwgReader &, DRW_Interface &target) const override {
      if (m_delivered)
        return false;
      m_delivered = true;
      target.addUnsupportedObject(std::move(m_value));
      return true;
    }

    bool hasSource() const noexcept override { return m_source.has_value(); }

    DwgSourceFrameId source() const noexcept override {
      return m_source.value_or(DwgSourceFrameId{});
    }

    bool completesSource() const noexcept override { return false; }

  private:
    mutable DRW_UnsupportedObject m_value;
    mutable bool m_delivered{false};
    std::optional<DwgSourceFrameId> m_source;
  };

  append(std::make_unique<MoveValueEvent>(std::move(value), m_activeSource));
}

void dwgReader::DwgEntityOutput::appendModelerGeometry(
    DRW_ModelerGeometry &&value) {
  class MoveEvent final : public Event {
  public:
    MoveEvent(DRW_ModelerGeometry &&eventValue,
              const std::optional<DwgSourceFrameId> &source)
        : m_value(std::move(eventValue)), m_source(source) {}

    bool replay(dwgReader &, DRW_Interface &target) const override {
      if (m_delivered)
        return false;
      m_delivered = true;
      target.addModelerGeometry(std::move(m_value));
      return true;
    }

    bool hasSource() const noexcept override { return m_source.has_value(); }

    DwgSourceFrameId source() const noexcept override {
      return m_source.value_or(DwgSourceFrameId{});
    }

    bool completesSource() const noexcept override { return false; }

  private:
    mutable DRW_ModelerGeometry m_value;
    mutable bool m_delivered{false};
    std::optional<DwgSourceFrameId> m_source;
  };

  append(std::make_unique<MoveEvent>(std::move(value), m_activeSource));
}

bool dwgReader::DwgEntityOutput::appendProxySubentityMarker(
    std::uint32_t sourceHostHandle, std::uint32_t marker) {
  class MarkerEvent final : public Event {
  public:
    MarkerEvent(std::uint32_t host, std::uint32_t value,
                const std::optional<DwgSourceFrameId> &source)
        : m_host(host), m_marker(value), m_source(source) {}

    bool replay(dwgReader &, DRW_Interface &target) const override {
      target.addProxySubentityMarker(m_host, m_marker);
      return true;
    }

    bool hasSource() const noexcept override { return m_source.has_value(); }

    DwgSourceFrameId source() const noexcept override {
      return m_source.value_or(DwgSourceFrameId{});
    }

    bool completesSource() const noexcept override { return false; }

  private:
    std::uint32_t m_host;
    std::uint32_t m_marker;
    std::optional<DwgSourceFrameId> m_source;
  };

  if (sourceHostHandle == 0u || sourceHostHandle == DRW::NoHandle)
    return false;
  return append(std::make_unique<MarkerEvent>(
      sourceHostHandle, marker, m_activeSource));
}

bool dwgReader::DwgEntityOutput::appendEndBlock(const DRW_Block &data) {
  class EndBlockEvent final : public Event {
  public:
    EndBlockEvent(const DRW_Block &data,
                  const std::optional<DwgSourceFrameId> &source)
        : m_data(data), m_source(source) {}

    bool replay(dwgReader &, DRW_Interface &target) const override {
      bool success = true;
      try {
        target.addBlockEnd(m_data);
      } catch (...) {
        success = false;
      }
      try {
        target.endBlock();
      } catch (...) {
        success = false;
      }
      return success;
    }

    bool hasSource() const noexcept override { return m_source.has_value(); }

    DwgSourceFrameId source() const noexcept override {
      return m_source.value_or(DwgSourceFrameId{});
    }

    bool completesSource() const noexcept override { return false; }

  private:
    DRW_Block m_data;
    std::optional<DwgSourceFrameId> m_source;
  };
  return append(std::make_unique<EndBlockEvent>(data, m_activeSource));
}

bool dwgReader::DwgEntityOutput::appendFramePublication(
    dwgReader &reader, const DRW_DwgFramePublication &publication,
    DwgFramePublicationArtifacts artifacts, bool incompleteEntity) {
  class FramePublicationEvent final : public Event {
  public:
    explicit FramePublicationEvent(
        const DRW_DwgFramePublication &eventPublication,
        DwgFramePublicationArtifacts eventArtifacts, bool eventIncompleteEntity)
        : m_publication(eventPublication), m_incompleteEntity(eventIncompleteEntity) {
      if (eventArtifacts.dictionaryMembership != nullptr)
        m_dictionaryMembership.emplace(*eventArtifacts.dictionaryMembership);
      if (eventArtifacts.typedReference != nullptr)
        m_typedReference.emplace(*eventArtifacts.typedReference);
      if (eventArtifacts.blockReachability != nullptr)
        m_blockReachability.emplace(*eventArtifacts.blockReachability);
      if (eventArtifacts.groupMembership != nullptr)
        m_groupMembership.emplace(*eventArtifacts.groupMembership);
      if (eventArtifacts.sortEntsMembership != nullptr)
        m_sortEntsMembership.emplace(*eventArtifacts.sortEntsMembership);
      if (eventArtifacts.fieldListMembership != nullptr)
        m_fieldListMembership.emplace(*eventArtifacts.fieldListMembership);
      if (eventArtifacts.dictionaryWithDefaultMembership != nullptr)
        m_dictionaryWithDefaultMembership.emplace(
            *eventArtifacts.dictionaryWithDefaultMembership);
    }

    bool replay(dwgReader &eventReader, DRW_Interface &target) const override {
      const bool published = eventReader.publishDwgFramePublication(
          target, m_publication,
          {m_dictionaryMembership.has_value() ? &*m_dictionaryMembership
                                              : nullptr,
           m_typedReference.has_value() ? &*m_typedReference : nullptr,
           m_blockReachability.has_value() ? &*m_blockReachability : nullptr,
           m_groupMembership.has_value() ? &*m_groupMembership : nullptr,
           m_sortEntsMembership.has_value() ? &*m_sortEntsMembership : nullptr,
           m_fieldListMembership.has_value() ? &*m_fieldListMembership
                                             : nullptr,
           m_dictionaryWithDefaultMembership.has_value()
               ? &*m_dictionaryWithDefaultMembership
               : nullptr});
      if (published && m_incompleteEntity && !m_counted) {
        m_counted = true;
        if (eventReader.m_entityParseFailures != std::numeric_limits<std::size_t>::max())
          ++eventReader.m_entityParseFailures;
      }
      return published;
    }

    bool hasSource() const noexcept override { return true; }

    DwgSourceFrameId source() const noexcept override {
      return DwgSourceFrameId{
          m_publication.m_handle, m_publication.m_sourceOffset,
          m_publication.m_sourceMapOrdinal, m_publication.m_sourceOffsetSpace};
    }

    bool completesSource() const noexcept override { return true; }

  private:
    DRW_DwgFramePublication m_publication;
    bool m_incompleteEntity;
    mutable bool m_counted{false};
    std::optional<DRW_DwgDictionaryMembership> m_dictionaryMembership;
    std::optional<DRW_DwgTypedReference> m_typedReference;
    std::optional<DRW_DwgBlockReachability> m_blockReachability;
    std::optional<DRW_DwgGroupMembership> m_groupMembership;
    std::optional<DRW_DwgSortEntsMembership> m_sortEntsMembership;
    std::optional<DRW_DwgFieldListMembership> m_fieldListMembership;
    std::optional<DRW_DwgDictionaryWithDefaultMembership>
        m_dictionaryWithDefaultMembership;
  };
  (void)reader;
  return append(
      std::make_unique<FramePublicationEvent>(publication, artifacts, incompleteEntity));
}

bool dwgReader::DwgEntityOutput::appendFrameCompletion() {
  class FrameCompletionEvent final : public Event {
  public:
    explicit FrameCompletionEvent(const std::optional<DwgSourceFrameId> &source)
        : m_source(source) {}

    bool replay(dwgReader &, DRW_Interface &) const override { return true; }

    bool hasSource() const noexcept override { return m_source.has_value(); }

    DwgSourceFrameId source() const noexcept override {
      return m_source.value_or(DwgSourceFrameId{});
    }

    bool completesSource() const noexcept override { return true; }

  private:
    std::optional<DwgSourceFrameId> m_source;
  };
  return append(std::make_unique<FrameCompletionEvent>(m_activeSource));
}

dwgReader::DwgBlockJournalOutput::DwgBlockJournalOutput(dwgReader &reader)
    : m_reader(reader) {}

bool dwgReader::DwgBlockJournalOutput::replay(DRW_Interface &target,
                                              DwgSourceFrameId *activeSource) {
  for (std::size_t index = 0; index < m_events.size(); ++index) {
    if (!replayEvent(index, target, activeSource, nullptr))
      return false;
  }
  return true;
}

bool dwgReader::DwgBlockJournalOutput::replayEvent(
    std::size_t index, DRW_Interface &target, DwgSourceFrameId *activeSource,
    bool *completesSource) {
  if (index >= m_events.size())
    return false;
  const Event &event = *m_events[index];
  if (activeSource != nullptr && event.hasSource())
    *activeSource = event.source();
  if (completesSource != nullptr)
    *completesSource = event.completesSource();
  return event.replay(m_reader, target);
}

bool dwgReader::DwgBlockJournalOutput::reserve(std::size_t eventCount) {
  if (eventCount >
      static_cast<std::size_t>(dwgSafety::MaxBlockJournalEventCount) -
          m_events.size()) {
    return false;
  }
  try {
    // Same reason as reserveAdmissionImpl: an exact reserve sets capacity to
    // precisely what was asked for, so reserving size()+eventCount once per
    // admitted object reallocates and copies the whole event vector every
    // time.  This is the journal the enclosing transaction is named for, and
    // it is on the same per-object path.
    const std::size_t needed = m_events.size() + eventCount;
    if (needed > m_events.capacity()) {
      m_events.reserve(std::min(
          std::max(needed, m_events.capacity() * 2u),
          static_cast<std::size_t>(dwgSafety::MaxBlockJournalEventCount)));
    }
  } catch (...) {
    return false;
  }
  return true;
}

void dwgReader::DwgBlockJournalOutput::truncate(
    std::size_t eventCount) noexcept {
  if (eventCount <= m_events.size())
    m_events.resize(eventCount);
}

bool dwgReader::DwgBlockJournalOutput::empty() const noexcept {
  return m_events.empty();
}

std::size_t dwgReader::DwgBlockJournalOutput::size() const noexcept {
  return m_events.size();
}

bool dwgReader::DwgBlockJournalOutput::append(std::unique_ptr<Event> event) {
  if (event == nullptr ||
      m_events.size() >=
          static_cast<std::size_t>(dwgSafety::MaxBlockJournalEventCount)) {
    throw std::length_error("DWG block journal event limit exceeded");
  }
  m_events.push_back(std::move(event));
  return true;
}

dwgReader::DwgBlockScopeTransaction::DwgBlockScopeTransaction(dwgReader &reader)
    : m_reader(reader), m_output(reader) {}

dwgReader::DwgBlockScopeTransaction::~DwgBlockScopeTransaction() {
  if (!m_finished)
    (void)abort();
}

dwgReader::DwgBlockJournalOutput &
dwgReader::DwgBlockScopeTransaction::output() noexcept {
  return m_output;
}

bool dwgReader::DwgBlockScopeTransaction::reserveAdmission(
    std::size_t sourceCount, std::size_t eventCount,
    std::uint64_t bodyByteCount) {
  return reserveAdmissionImpl(sourceCount, eventCount, bodyByteCount, true);
}

bool dwgReader::DwgBlockScopeTransaction::reserveAdmissionImpl(
    std::size_t sourceCount, std::size_t eventCount,
    std::uint64_t bodyByteCount, bool consumeFailurePoint) {
  const std::size_t maxSources =
      static_cast<std::size_t>(dwgSafety::MaxOwnedObjectCount) + 2u;
  if (m_finished ||
      (consumeFailurePoint &&
       m_reader.consumeBlockJournalReservationFailurePointForTest()) ||
      sourceCount > maxSources - m_leases.size() ||
      bodyByteCount > dwgSafety::MaxBufferSize - m_validatedBodyBytes ||
      !m_output.reserve(eventCount)) {
    return false;
  }
  try {
    // Reserving exactly size()+sourceCount defeats geometric growth: this runs
    // once per admitted object, so every admission reallocated and copied the
    // whole vector, making a block's admission quadratic in its object count.
    // Grow by at least a factor of two once the exact request exceeds what is
    // already allocated, and leave the container alone otherwise.
    const std::size_t neededLeases = m_leases.size() + sourceCount;
    if (neededLeases > m_leases.capacity()) {
      // Doubling is clamped to the ceiling this function already enforces, so
      // growth cannot reserve for more objects than a block is allowed to own.
      m_leases.reserve(
          std::min(std::max(neededLeases, m_leases.capacity() * 2u), maxSources));
    }

    // unordered_map::reserve takes an element count, so the comparison has to
    // be against the element capacity -- bucket_count() is buckets, and the two
    // differ by the load factor.
    const std::size_t indexCapacity = static_cast<std::size_t>(
        m_leaseIndexes.bucket_count() * m_leaseIndexes.max_load_factor());
    const std::size_t neededIndexes = m_leaseIndexes.size() + sourceCount;
    if (neededIndexes > indexCapacity) {
      m_leaseIndexes.reserve(
          std::min(std::max(neededIndexes, indexCapacity * 2u), maxSources));
    }
  } catch (...) {
    return false;
  }
  return true;
}

bool dwgReader::DwgBlockScopeTransaction::adopt(DwgFrameMapLease &lease) {
  if (m_finished || !lease.isDetached() ||
      lease.object.handle != lease.source.handle ||
      lease.source.handle == DRW::NoHandle ||
      m_leaseIndexes.find(lease.source.handle) != m_leaseIndexes.end()) {
    return false;
  }
  const std::uint64_t bodyByteCount = lease.classification.has_value()
                                          ? lease.classification->bodyByteSize
                                          : lease.bodyByteSize;
  if (!reserveAdmissionImpl(1u, 0u, bodyByteCount, false))
    return false;
  if (lease.hasCoverage) {
    const auto sourceIt =
        m_reader.m_dwgSourceFrameIndexes.find(lease.source.handle);
    if (sourceIt == m_reader.m_dwgSourceFrameIndexes.end() ||
        sourceIt->second >= m_reader.m_dwgSourceFrameLedger.size()) {
      return false;
    }
    const DRW_DwgFrameCoverageEntry &entry =
        m_reader.m_dwgSourceFrameLedger[sourceIt->second];
    const DwgSourceFrameId expected{entry.m_handle, entry.m_sourceOffset,
                                    entry.m_sourceMapOrdinal,
                                    entry.m_sourceOffsetSpace};
    if (!(lease.source == expected) ||
        entry.m_disposition != DRW_DwgFrameDisposition::Staged ||
        entry.m_publicationCount != 0) {
      return false;
    }
  }
  if (m_reader.consumeBlockJournalAdoptFailurePointForTest())
    return false;
  const std::uint32_t sourceHandle = lease.source.handle;
  try {
    const auto inserted = m_leaseIndexes.emplace(sourceHandle, m_leases.size());
    if (!inserted.second)
      return false;
    m_leases.emplace_back(std::move(lease));
  } catch (...) {
    m_leaseIndexes.erase(sourceHandle);
    return false;
  }
  m_validatedBodyBytes += bodyByteCount;
  return true;
}

bool dwgReader::DwgBlockScopeTransaction::replay(DRW_Interface &target) {
  if (m_finished)
    return false;

  for (std::size_t index = 0; index < m_output.size(); ++index) {
    DwgSourceFrameId activeSource;
    bool completesSource = false;
    bool replayed = false;
    try {
      replayed =
          m_output.replayEvent(index, target, &activeSource, &completesSource);
    } catch (...) {
      (void)failLease(activeSource);
      (void)abort();
      return false;
    }
    if (!replayed || activeSource.handle == DRW::NoHandle ||
        findLease(activeSource) == nullptr) {
      (void)abort();
      return false;
    }
    if (completesSource && !retireLease(activeSource)) {
      (void)abort();
      return false;
    }
  }

  for (const DwgFrameMapLease &lease : m_leases) {
    if (lease.isDetached()) {
      (void)abort();
      return false;
    }
  }
  m_finished = true;
  return true;
}

bool dwgReader::DwgBlockScopeTransaction::abort() noexcept {
  if (m_finished)
    return false;

  bool success = true;
  try {
    for (DwgFrameMapLease &lease : m_leases) {
      if (!lease.isDetached())
        continue;
      if (lease.hasCoverage) {
        const auto sourceIt =
            m_reader.m_dwgSourceFrameIndexes.find(lease.source.handle);
        if (sourceIt == m_reader.m_dwgSourceFrameIndexes.end() ||
            sourceIt->second >= m_reader.m_dwgSourceFrameLedger.size()) {
          success = false;
        } else {
          const DRW_DwgFrameDisposition disposition =
              m_reader.m_dwgSourceFrameLedger[sourceIt->second].m_disposition;
          if (disposition == DRW_DwgFrameDisposition::Pending ||
              disposition == DRW_DwgFrameDisposition::Deferred ||
              disposition == DRW_DwgFrameDisposition::Staged) {
            success = m_reader.quarantineDwgFrame(lease.source) && success;
          }
        }
      } else {
        success = m_reader.suppressDwgFrame(lease.source, false) && success;
      }
      success = m_reader.discardDetachedDwgSourceFrame(lease) && success;
    }
  } catch (...) {
    success = false;
  }
  m_finished = true;
  return success;
}

std::size_t dwgReader::DwgBlockScopeTransaction::sourceCount() const noexcept {
  return m_leases.size();
}

dwgReader::DwgFrameMapLease *dwgReader::DwgBlockScopeTransaction::findLease(
    const DwgSourceFrameId &source) noexcept {
  const auto index = m_leaseIndexes.find(source.handle);
  if (index == m_leaseIndexes.end() || index->second >= m_leases.size())
    return nullptr;
  DwgFrameMapLease &lease = m_leases[index->second];
  return lease.source == source ? &lease : nullptr;
}

bool dwgReader::DwgBlockScopeTransaction::retireLease(
    const DwgSourceFrameId &source) noexcept {
  DwgFrameMapLease *const lease = findLease(source);
  return lease != nullptr && lease->isDetached() &&
         m_reader.discardDetachedDwgSourceFrame(*lease);
}

bool dwgReader::DwgBlockScopeTransaction::releaseLast(
    const DwgSourceFrameId &expected, DwgFrameMapLease &lease) noexcept {
  if (m_finished || m_leases.empty())
    return false;
  DwgFrameMapLease &last = m_leases.back();
  if (!last.isDetached() || !(last.source == expected) ||
      last.object.handle != last.source.handle) {
    return false;
  }
  const std::uint64_t bodyByteCount = last.classification.has_value()
                                          ? last.classification->bodyByteSize
                                          : last.bodyByteSize;
  if (bodyByteCount > m_validatedBodyBytes)
    return false;
  const auto index = m_leaseIndexes.find(last.source.handle);
  if (index == m_leaseIndexes.end() || index->second + 1u != m_leases.size())
    return false;
  lease = std::move(last);
  m_leases.pop_back();
  m_leaseIndexes.erase(index);
  m_validatedBodyBytes -= bodyByteCount;
  return true;
}

bool dwgReader::DwgBlockScopeTransaction::failLease(
    const DwgSourceFrameId &source) noexcept {
  DwgFrameMapLease *const lease = findLease(source);
  if (lease == nullptr || !lease->isDetached())
    return false;
  if (!lease->hasCoverage)
    return m_reader.suppressDwgFrame(lease->source, false);
  return m_reader.markDwgFrameOutcome(
      lease->source, DRW_DwgFrameDisposition::Failed,
      DRW_DwgFrameCoverageReason::CallbackException);
}

void dwgReader::addIntegrityDiagnostic(
    DwgIntegrityDiagnostic diagnostic) noexcept {
  if (diagnostic.version == DRW::UNKNOWNV)
    diagnostic.version = version;
  if (m_integrityDiagnostics.size() >= dwgSafety::MaxIntegrityDiagnostics) {
    if (m_integrityDiagnosticsDropped !=
        std::numeric_limits<std::size_t>::max())
      ++m_integrityDiagnosticsDropped;
    return;
  }
  try {
    m_integrityDiagnostics.push_back(std::move(diagnostic));
  } catch (...) {
    // Diagnostics must never change the established read result when the
    // process cannot allocate the optional reporting record.
    if (m_integrityDiagnosticsDropped !=
        std::numeric_limits<std::size_t>::max())
      ++m_integrityDiagnosticsDropped;
  }
}

void dwgReader::recordIntegrityDiagnostic(
    DwgIntegritySeverity severity, DwgIntegrityAddressSpace offsetSpace,
    DwgIntegrityPhase phase, DwgIntegrityCheckKind kind,
    std::int32_t logicalSectionId, std::int32_t sectionDescriptorId,
    const char *sectionName, std::uint64_t pageId, bool hasPageId,
    std::uint64_t offset, bool hasOffset, std::uint32_t logicalHandle,
    bool hasHandle, std::uint64_t expected, std::uint64_t observed,
    bool hasValues) noexcept {
  try {
    DwgIntegrityDiagnostic diagnostic;
    diagnostic.severity = severity;
    diagnostic.offsetSpace = offsetSpace;
    diagnostic.phase = phase;
    diagnostic.kind = kind;
    diagnostic.logicalSectionId = logicalSectionId;
    diagnostic.sectionDescriptorId = sectionDescriptorId;
    if (sectionName != nullptr)
      diagnostic.sectionName = sectionName;
    diagnostic.pageId = pageId;
    diagnostic.hasPageId = hasPageId;
    diagnostic.fileOffset = offset;
    diagnostic.hasFileOffset = hasOffset;
    diagnostic.logicalHandle = logicalHandle;
    diagnostic.hasLogicalHandle = hasHandle;
    diagnostic.expected = expected;
    diagnostic.observed = observed;
    diagnostic.hasExpected = hasValues;
    diagnostic.hasObserved = hasValues;
    addIntegrityDiagnostic(std::move(diagnostic));
  } catch (...) {
    // Construction can fail before addIntegrityDiagnostic() has a chance to
    // account for the missing row. Preserve tolerant reads while ensuring a
    // strict consumer cannot mistake a truncated ledger for complete evidence.
    if (m_integrityDiagnosticsDropped != std::numeric_limits<std::size_t>::max())
      ++m_integrityDiagnosticsDropped;
  }
}

void dwgReader::recordObjectFrameFailure(
    const objHandle &object, DwgIntegrityAddressSpace offsetSpace) noexcept {
  recordIntegrityDiagnostic(
      DwgIntegritySeverity::Error, offsetSpace, DwgIntegrityPhase::ObjectFrame,
      DwgIntegrityCheckKind::ObjectFrameBounds, secEnum::OBJECTS, -1, nullptr,
      0, false, object.loc, true, object.handle,
      object.handle != DRW::NoHandle);
}

void dwgReader::recordDanglingControlHandle(
    std::uint32_t controlHandle, std::uint32_t recordHandle) noexcept {
  try {
    DwgIntegrityDiagnostic diagnostic;
    diagnostic.severity = DwgIntegritySeverity::Warning;
    diagnostic.phase = DwgIntegrityPhase::SectionParser;
    diagnostic.kind = DwgIntegrityCheckKind::TableControlDanglingHandle;
    diagnostic.logicalSectionId = secEnum::OBJECTS;
    diagnostic.sectionName = "AcDb:AcDbObjects";
    diagnostic.logicalHandle = recordHandle;
    diagnostic.hasLogicalHandle = true;
    diagnostic.expected = controlHandle;
    diagnostic.hasExpected = true;
    addIntegrityDiagnostic(std::move(diagnostic));
  } catch (...) {
    // Diagnostics must not change the established read result.
  }
}

void dwgReader::recordLtypeControlMemberRoleError(
    const objHandle &source, const DRW_ObjControl &control,
    DwgIntegrityAddressSpace offsetSpace) noexcept {
  const std::vector<std::uint32_t> &slots = control.orderedHandleSlots;
  const std::vector<std::uint8_t> &roles = control.orderedHandleRoles;
  if (slots.size() != roles.size() || slots.size() < 2u) {
    recordIntegrityDiagnostic(
        DwgIntegritySeverity::Error, offsetSpace,
        DwgIntegrityPhase::SectionParser,
        DwgIntegrityCheckKind::TableControlHandleRole, secEnum::OBJECTS, -1,
        "LTYPE_CONTROL", 0u, false, source.loc, true, source.handle,
        source.handle != DRW::NoHandle, slots.size(), roles.size(), true);
    return;
  }

  // ODA §20.4.57's counted entries are soft owners; the final BYBLOCK and
  // BYLAYER phantom members are hard owners. The reader still accepts the
  // historical all-soft libdxfrw layout, but strict consumers must see that
  // its source roles do not match the documented/witnessed profile.
  const std::size_t countedEntries = slots.size() - 2u;
  for (std::size_t index = 0; index < slots.size(); ++index) {
    const std::uint32_t member = slots[index];
    const std::uint8_t expected = static_cast<std::uint8_t>(
        index < countedEntries ? DRW::DwgSoftOwnership
                               : DRW::DwgHardOwnership);
    if (member == 0u) {
      const bool countedEntry = index < countedEntries;
      recordIntegrityDiagnostic(
          countedEntry ? DwgIntegritySeverity::Warning
                       : DwgIntegritySeverity::Error,
          offsetSpace,
          DwgIntegrityPhase::SectionParser,
          DwgIntegrityCheckKind::TableControlNullMember, secEnum::OBJECTS,
          -1, "LTYPE_CONTROL", 0u, false, source.loc, true, source.handle,
          source.handle != DRW::NoHandle, expected, roles[index], true);
      if (!countedEntry)
        return;
      // ODA §20.4.57 explicitly lists NULL soft-pointer values among the
      // counted LTYPE_CONTROL references. Their table/proxy ordinal mapping
      // is not established, so keep output membership fail-closed elsewhere.
      if (roles[index] == expected)
        continue;
    }
    if (roles[index] == expected)
      continue;
    recordIntegrityDiagnostic(
        DwgIntegritySeverity::Error, offsetSpace,
        DwgIntegrityPhase::SectionParser,
        DwgIntegrityCheckKind::TableControlHandleRole, secEnum::OBJECTS, -1,
        "LTYPE_CONTROL", 0u, false, source.loc, true, member,
        member != DRW::NoHandle, expected, roles[index], true);
    return;
  }
}

void dwgReader::recordBlockControlMemberRoleError(
    const objHandle &source, const DRW_ObjControl &control,
    DwgIntegrityAddressSpace offsetSpace) noexcept {
  const std::vector<std::uint32_t> &slots = control.orderedHandleSlots;
  const std::vector<std::uint8_t> &roles = control.orderedHandleRoles;
  if (slots.size() != roles.size() || slots.size() < 2u) {
    recordIntegrityDiagnostic(
        DwgIntegritySeverity::Error, offsetSpace,
        DwgIntegrityPhase::SectionParser,
        DwgIntegrityCheckKind::TableControlHandleRole, secEnum::OBJECTS, -1,
        "BLOCK_CONTROL", 0u, false, source.loc, true, source.handle,
        source.handle != DRW::NoHandle, slots.size(), roles.size(), true);
    return;
  }

  const std::size_t ownedEntries = slots.size() - 2u;
  bool missingCountedEntryReported = false;
  for (std::size_t index = 0; index < slots.size(); ++index) {
    const std::uint8_t expected = static_cast<std::uint8_t>(
        index < ownedEntries ? DRW::DwgSoftOwnership
                             : DRW::DwgHardOwnership);
    if (slots[index] == DRW::NoHandle) {
      const bool countedEntry = index < ownedEntries;
      if (!countedEntry || !missingCountedEntryReported) {
        recordIntegrityDiagnostic(
            countedEntry ? DwgIntegritySeverity::Warning
                         : DwgIntegritySeverity::Error,
            offsetSpace, DwgIntegrityPhase::SectionParser,
            DwgIntegrityCheckKind::TableControlNullMember, secEnum::OBJECTS,
            -1, "BLOCK_CONTROL", 0u, false, source.loc, true, source.handle,
            source.handle != DRW::NoHandle, expected, roles[index], true);
      }
      if (countedEntry) {
        // LibreDWG skips null counted entries, and an Autodesk AC1024 sample
        // contains them. Continue so required model/paper-space slots
        // and later role mismatches still receive their own disposition.
        missingCountedEntryReported = true;
        continue;
      }
      return;
    }
    if (roles[index] == expected)
      continue;
    recordIntegrityDiagnostic(
        DwgIntegritySeverity::Error, offsetSpace,
        DwgIntegrityPhase::SectionParser,
        DwgIntegrityCheckKind::TableControlHandleRole, secEnum::OBJECTS, -1,
        "BLOCK_CONTROL", 0u, false, source.loc, true, slots[index],
        slots[index] != DRW::NoHandle, expected, roles[index], true);
    return;
  }
}

void dwgReader::recordOrphanedEntity(
    const objHandle &object, std::uint32_t ownerHandle,
    DwgIntegrityAddressSpace offsetSpace) noexcept {
  try {
    DwgIntegrityDiagnostic diagnostic;
    diagnostic.severity = DwgIntegritySeverity::Warning;
    diagnostic.offsetSpace = offsetSpace;
    diagnostic.phase = DwgIntegrityPhase::ObjectFrame;
    diagnostic.kind = DwgIntegrityCheckKind::EntityOwnerRecordMissing;
    diagnostic.logicalSectionId = secEnum::OBJECTS;
    diagnostic.fileOffset = object.loc;
    diagnostic.hasFileOffset = true;
    diagnostic.logicalHandle = object.handle;
    diagnostic.hasLogicalHandle = true;
    diagnostic.expected = ownerHandle;
    diagnostic.hasExpected = true;
    addIntegrityDiagnostic(std::move(diagnostic));
  } catch (...) {
    // Diagnostics must not change the established read result.
  }
}

void dwgReader::recordErasedBlockReference(
    const objHandle &object, std::uint32_t blockRecordHandle,
    DwgIntegrityAddressSpace offsetSpace) noexcept {
  try {
    DwgIntegrityDiagnostic diagnostic;
    diagnostic.severity = DwgIntegritySeverity::Error;
    diagnostic.offsetSpace = offsetSpace;
    diagnostic.phase = DwgIntegrityPhase::ObjectFrame;
    diagnostic.kind = DwgIntegrityCheckKind::EntityBlockRecordErased;
    diagnostic.logicalSectionId = secEnum::OBJECTS;
    diagnostic.fileOffset = object.loc;
    diagnostic.hasFileOffset = true;
    diagnostic.logicalHandle = object.handle;
    diagnostic.hasLogicalHandle = true;
    diagnostic.expected = blockRecordHandle;
    diagnostic.hasExpected = true;
    addIntegrityDiagnostic(std::move(diagnostic));
  } catch (...) {
    // Diagnostics must not change the established read result.
  }
}

void dwgReader::recordEntityFailure(const objHandle &object, std::int16_t type,
                                    DwgEntityFailurePhase phase,
                                    std::uint32_t blockRecordHandle,
                                    bool handleMismatch,
                                    bool ownerMismatch,
                                    std::uint32_t missingOwnerRecordHandle)
    noexcept {
  if (phase == DwgEntityFailurePhase::None ||
      m_entityFailureDiagnostics.size() >=
          dwgSafety::MaxEntityFailureDiagnostics) {
    return;
  }
  try {
    m_entityFailureDiagnostics.push_back({object.handle, type,
                                          blockRecordHandle != DRW::NoHandle
                                              ? blockRecordHandle
                                              : rawBlockEntityOwner,
                                          phase, handleMismatch,
                                          ownerMismatch,
                                          missingOwnerRecordHandle});
    // Keep a bounded, source-identifying trace for -d investigations. The
    // failure count alone cannot distinguish a typed-body defect from a
    // common-link or identity rejection in a real drawing.
    DRW_DBG("DWG entity-failure: handle=");
    DRW_DBGH(object.handle);
    DRW_DBG(" loc=");
    DRW_DBG(object.loc);
    DRW_DBG(" type=");
    DRW_DBG(type);
    DRW_DBG(" phase=");
    DRW_DBG(static_cast<unsigned>(phase));
    DRW_DBG(" block=");
    DRW_DBGH(blockRecordHandle != DRW::NoHandle
                 ? blockRecordHandle : rawBlockEntityOwner);
    if (handleMismatch || ownerMismatch ||
        missingOwnerRecordHandle != DRW::NoHandle) {
      DRW_DBG(" identity=");
      if (handleMismatch)
        DRW_DBG("handle");
      if (handleMismatch && ownerMismatch)
        DRW_DBG(",");
      if (ownerMismatch)
        DRW_DBG("owner");
      if ((handleMismatch || ownerMismatch) &&
          missingOwnerRecordHandle != DRW::NoHandle)
        DRW_DBG(",");
      if (missingOwnerRecordHandle != DRW::NoHandle) {
        DRW_DBG("missing-owner-record=");
        DRW_DBGH(missingOwnerRecordHandle);
      }
    }
    DRW_DBG("\n");
  } catch (...) {
    // Fixture attribution must never turn an existing parse failure into
    // a different observable result when reporting cannot allocate.
  }
}

bool dwgReader::classifyDwgSourceFrame(dwgBuffer *dbuf, const objHandle &object,
                                       DwgFrameClassification &classification) {
  classification = {};
  if (dbuf == nullptr)
    return false;

  DwgObjectFrame frame;
  if (!frame.readAt(*dbuf, version, object.loc))
    return false;
  if (frame.body().size() > std::numeric_limits<std::uint32_t>::max())
    return false;
  classification.bodyByteSize = static_cast<std::uint32_t>(frame.body().size());

  std::vector<std::uint8_t> &body = frame.body();
  dwgBuffer buffer(body.data(), body.size(), &decoder);
  const std::int16_t encodedType = buffer.getObjType(version);
  if (!buffer.isGood() || encodedType < 0)
    return false;

  classification.encodedType = encodedType;
  classification.resolvedType = encodedType;
  if (encodedType == dwgType::BLOCK || encodedType == dwgType::ENDBLK) {
    classification.route = DwgFrameClassification::Route::BlockDelimiter;
    return true;
  }

  classification.fixedObjectShell =
      version >= DRW::AC1021 &&
      DRW_UnsupportedObject::isFixedObjectShellType(encodedType);
  const bool fixedEntityShell =
      version >= DRW::AC1021 &&
      DRW_UnsupportedObject::isFixedEntityShellType(encodedType);
  const bool fixedObject = dwgObjType::isFixedObject(encodedType);
  if (encodedType > dwgObjType::PROXY_OBJECT && !fixedObject &&
      !classification.fixedObjectShell && !fixedEntityShell &&
      encodedType != dwgType::WIPEOUT) {
    const auto classIt = classesmap.find(encodedType);
    if (classIt != classesmap.end() && classIt->second != nullptr) {
      classification.resolvedClass = classIt->second;
      if (classIt->second->dwgType != 0) {
        classification.resolvedType =
            static_cast<std::int16_t>(classIt->second->dwgType);
      }
    }
  }

  if (classification.fixedObjectShell || fixedObject) {
    classification.route = DwgFrameClassification::Route::Object;
  } else if (encodedType == dwgType::GEOPOSITIONMARKER) {
    // GEOPOSITIONMARKER uses a fixed entity type (1164) without a
    // CLASSES ordinal in the writer's target-compatible wire form.
    classification.route = DwgFrameClassification::Route::Entity;
  } else if (classification.resolvedClass != nullptr) {
    classification.route = classification.resolvedClass->entityFlag == 0
                               ? DwgFrameClassification::Route::Object
                               : DwgFrameClassification::Route::Entity;
  } else if (encodedType > dwgObjType::PROXY_OBJECT && !fixedEntityShell &&
             encodedType != dwgType::WIPEOUT) {
    // Unregistered class ids have no on-disk entity/object discriminator.
    // The entity pass only defers ownerless instances, which are preserved
    // as opaque OBJECTS records here.
    classification.route = DwgFrameClassification::Route::Object;
  } else {
    classification.route = DwgFrameClassification::Route::Entity;
  }
  return true;
}

bool dwgReader::classificationsMatch(
    const DwgFrameClassification &expected,
    const DwgFrameClassification &observed) noexcept {
  return expected.encodedType == observed.encodedType &&
         expected.resolvedType == observed.resolvedType &&
         expected.resolvedClass == observed.resolvedClass &&
         expected.bodyByteSize == observed.bodyByteSize &&
         expected.fixedObjectShell == observed.fixedObjectShell &&
         expected.route == observed.route;
}

void dwgReader::recordDwgFramePhaseSnapshot(
    const DwgFrameMapLease &lease,
    DwgFramePhaseSnapshot::Destination destination,
    DRW_DwgFrameDisposition disposition) noexcept {
  if (!lease.hasCoverage || !lease.classification.has_value())
    return;
  try {
    m_dwgFramePhaseSnapshots.push_back({lease.source, *lease.classification,
                                        lease.origin, destination,
                                        disposition});
  } catch (...) {
    // Routing evidence is optional and must never influence parsing.
  }
}

bool dwgReader::reportDwgFrameTransitionFailure(const DwgSourceFrameId &source,
                                                std::uint64_t offset,
                                                bool hasOffset) noexcept {
  m_dwgFrameCoverageIntegrityViolation = true;
  recordIntegrityDiagnostic(
      DwgIntegritySeverity::Error, DwgIntegrityAddressSpace::None,
      DwgIntegrityPhase::ObjectMap,
      DwgIntegrityCheckKind::FrameLedgerTransition, secEnum::HANDLES, -1,
      nullptr, 0, false, offset, hasOffset, source.handle,
      source.handle != DRW::NoHandle);
  return false;
}

DwgSourceFrameId
dwgReader::sourceFrameIdForHandle(std::uint32_t handle) const noexcept {
  DwgSourceFrameId source;
  source.handle = handle;
  const auto it = m_dwgSourceFrameIndexes.find(handle);
  if (it == m_dwgSourceFrameIndexes.end() ||
      it->second >= m_dwgSourceFrameLedger.size()) {
    return source;
  }
  const DRW_DwgFrameCoverageEntry &entry = m_dwgSourceFrameLedger[it->second];
  source.offset = entry.m_sourceOffset;
  source.ordinal = entry.m_sourceMapOrdinal;
  source.offsetSpace = entry.m_sourceOffsetSpace;
  return source;
}

bool dwgReader::borrowDwgSourceFrame(DwgObjectMap &map,
                                     DwgObjectMap::iterator it,
                                     DwgSourceFrameLease &lease) {
  if (it == map.end())
    return false;

  const objHandle object = it->second;
  const DwgSourceFrameId source = sourceFrameId(object);
  if (object.handle != it->first)
    return reportDwgFrameTransitionFailure(source, object.loc, true);
  if ((&map == &ObjectMap &&
       objObjectMap.find(object.handle) != objObjectMap.end()) ||
      (&map == &objObjectMap &&
       ObjectMap.find(object.handle) != ObjectMap.end())) {
    return reportDwgFrameTransitionFailure(source, object.loc, true);
  }

  const bool hasCoverage =
      m_dwgFrameCoverageStatus != DRW_DwgFrameCoverageStatus::NotAvailable;
  if (hasCoverage) {
    const auto sourceIt = m_dwgSourceFrameIndexes.find(object.handle);
    if (sourceIt == m_dwgSourceFrameIndexes.end() ||
        sourceIt->second >= m_dwgSourceFrameLedger.size()) {
      return reportDwgFrameTransitionFailure(source, object.loc, true);
    }
    DRW_DwgFrameCoverageEntry &entry = m_dwgSourceFrameLedger[sourceIt->second];
    const DwgSourceFrameId expected{entry.m_handle, entry.m_sourceOffset,
                                    entry.m_sourceMapOrdinal,
                                    entry.m_sourceOffsetSpace};
    if (!(source == expected) ||
        (entry.m_disposition != DRW_DwgFrameDisposition::Pending &&
         entry.m_disposition != DRW_DwgFrameDisposition::Deferred) ||
        entry.m_publicationCount != 0) {
      return reportDwgFrameTransitionFailure(source, entry.m_sourceOffset,
                                             true);
    }
  }

  lease.object = object;
  lease.source = source;
  lease.hasCoverage = hasCoverage;
  return true;
}

bool dwgReader::takeDwgSourceFrame(DwgObjectMap &map, DwgObjectMap::iterator it,
                                   DwgSourceFrameLease &lease) {
  if (!borrowDwgSourceFrame(map, it, lease))
    return false;
  map.erase(it);
  return true;
}

bool dwgReader::detachDwgSourceFrame(DwgObjectMap &map,
                                     DwgObjectMap::iterator it,
                                     DwgFrameMapLease &lease) {
  if (lease.isDetached())
    return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                           true);

  DwgSourceFrameLease borrowed;
  if (!borrowDwgSourceFrame(map, it, borrowed))
    return false;

  DwgFrameMapLease::Origin origin = DwgFrameMapLease::Origin::None;
  if (&map == &ObjectMap)
    origin = DwgFrameMapLease::Origin::ObjectMap;
  else if (&map == &objObjectMap)
    origin = DwgFrameMapLease::Origin::DeferredObjectMap;
  else
    return reportDwgFrameTransitionFailure(borrowed.source, borrowed.object.loc,
                                           true);

  DwgObjectMap::node_type node = map.extract(it);
  if (node.empty())
    return reportDwgFrameTransitionFailure(borrowed.source, borrowed.object.loc,
                                           true);

  lease.object = borrowed.object;
  lease.source = borrowed.source;
  lease.origin = origin;
  lease.hasCoverage = borrowed.hasCoverage;
  lease.classification.reset();
  if (origin == DwgFrameMapLease::Origin::DeferredObjectMap) {
    const auto classificationIt =
        m_deferredFrameClassifications.find(lease.object.handle);
    if (classificationIt != m_deferredFrameClassifications.end())
      lease.classification.emplace(classificationIt->second);
  }
  lease.node.emplace(std::move(node));
  return true;
}

bool dwgReader::stageDetachedDwgSourceFrame(DwgFrameMapLease &lease) {
  if (!lease.isDetached() || lease.object.handle != lease.source.handle ||
      lease.origin == DwgFrameMapLease::Origin::None) {
    return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                           true);
  }
  if (ObjectMap.find(lease.object.handle) != ObjectMap.end() ||
      objObjectMap.find(lease.object.handle) != objObjectMap.end()) {
    return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                           true);
  }
  if (!lease.hasCoverage)
    return true;

  const auto sourceIt = m_dwgSourceFrameIndexes.find(lease.source.handle);
  if (sourceIt == m_dwgSourceFrameIndexes.end() ||
      sourceIt->second >= m_dwgSourceFrameLedger.size()) {
    return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                           true);
  }
  const DRW_DwgFrameCoverageEntry &entry =
      m_dwgSourceFrameLedger[sourceIt->second];
  const DwgSourceFrameId expected{entry.m_handle, entry.m_sourceOffset,
                                  entry.m_sourceMapOrdinal,
                                  entry.m_sourceOffsetSpace};
  if (!(lease.source == expected) ||
      entry.m_disposition != DRW_DwgFrameDisposition::Pending ||
      entry.m_publicationCount != 0) {
    return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                           true);
  }
  return markDwgFrameOutcome(lease.source, DRW_DwgFrameDisposition::Staged,
                             DRW_DwgFrameCoverageReason::CompoundStaged);
}

bool dwgReader::restoreDwgSourceFrame(DwgFrameMapLease &lease) {
  if (!lease.isDetached() || lease.object.handle != lease.source.handle) {
    return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                           true);
  }

  DwgObjectMap *sourceMap = nullptr;
  DwgObjectMap *otherMap = nullptr;
  if (lease.origin == DwgFrameMapLease::Origin::ObjectMap) {
    sourceMap = &ObjectMap;
    otherMap = &objObjectMap;
  } else if (lease.origin == DwgFrameMapLease::Origin::DeferredObjectMap) {
    sourceMap = &objObjectMap;
    otherMap = &ObjectMap;
  } else {
    return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                           true);
  }

  if (sourceMap->find(lease.object.handle) != sourceMap->end() ||
      otherMap->find(lease.object.handle) != otherMap->end()) {
    return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                           true);
  }
  DRW_DwgFrameCoverageEntry *stagedEntry = nullptr;
  if (lease.hasCoverage) {
    const auto sourceIt = m_dwgSourceFrameIndexes.find(lease.source.handle);
    if (sourceIt == m_dwgSourceFrameIndexes.end() ||
        sourceIt->second >= m_dwgSourceFrameLedger.size()) {
      return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                             true);
    }
    DRW_DwgFrameCoverageEntry &entry = m_dwgSourceFrameLedger[sourceIt->second];
    const DwgSourceFrameId expected{entry.m_handle, entry.m_sourceOffset,
                                    entry.m_sourceMapOrdinal,
                                    entry.m_sourceOffsetSpace};
    if (!(lease.source == expected) ||
        (entry.m_disposition != DRW_DwgFrameDisposition::Pending &&
         entry.m_disposition != DRW_DwgFrameDisposition::Deferred &&
         entry.m_disposition != DRW_DwgFrameDisposition::Staged) ||
        entry.m_publicationCount != 0) {
      return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                             true);
    }
    if (entry.m_disposition == DRW_DwgFrameDisposition::Staged)
      stagedEntry = &entry;
  }

  DwgObjectMap::insert_return_type inserted;
  try {
    inserted = sourceMap->insert(std::move(*lease.node));
  } catch (...) {
    return false;
  }
  if (!inserted.inserted) {
    lease.node = std::move(inserted.node);
    return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                           true);
  }
  lease.node.reset();
  if (lease.origin == DwgFrameMapLease::Origin::DeferredObjectMap)
    m_deferredFrameClassifications.erase(lease.object.handle);
  lease.origin = DwgFrameMapLease::Origin::None;
  if (stagedEntry != nullptr) {
    stagedEntry->m_disposition = DRW_DwgFrameDisposition::Pending;
    stagedEntry->m_reason = DRW_DwgFrameCoverageReason::None;
  }
  return true;
}

bool dwgReader::deferDetachedDwgSourceFrame(DwgFrameMapLease &lease,
                                            DwgObjectMap &target) {
  if (!lease.isDetached() ||
      lease.origin != DwgFrameMapLease::Origin::ObjectMap ||
      &target != &objObjectMap || lease.object.handle != lease.source.handle) {
    return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                           true);
  }
  if (ObjectMap.find(lease.object.handle) != ObjectMap.end() ||
      objObjectMap.find(lease.object.handle) != objObjectMap.end()) {
    return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                           true);
  }
  if (lease.hasCoverage) {
    const auto sourceIt = m_dwgSourceFrameIndexes.find(lease.source.handle);
    if (sourceIt == m_dwgSourceFrameIndexes.end() ||
        sourceIt->second >= m_dwgSourceFrameLedger.size()) {
      return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                             true);
    }
    const DRW_DwgFrameCoverageEntry &entry =
        m_dwgSourceFrameLedger[sourceIt->second];
    const DwgSourceFrameId expected{entry.m_handle, entry.m_sourceOffset,
                                    entry.m_sourceMapOrdinal,
                                    entry.m_sourceOffsetSpace};
    if (!(lease.source == expected) ||
        (entry.m_disposition != DRW_DwgFrameDisposition::Pending &&
         entry.m_disposition != DRW_DwgFrameDisposition::Deferred) ||
        entry.m_publicationCount != 0) {
      return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                             true);
    }
  }
  bool storedClassification = false;
  if (lease.classification.has_value()) {
    if (m_deferredFrameClassifications.find(lease.object.handle) !=
        m_deferredFrameClassifications.end()) {
      return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                             true);
    }
    try {
      const auto inserted = m_deferredFrameClassifications.emplace(
          lease.object.handle, *lease.classification);
      if (!inserted.second) {
        return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                               true);
      }
      storedClassification = true;
    } catch (...) {
      return false;
    }
  }
  try {
    target.reserve(target.size() + 1u);
  } catch (...) {
    if (storedClassification)
      m_deferredFrameClassifications.erase(lease.object.handle);
    return false;
  }

  DwgObjectMap::node_type node = std::move(*lease.node);
  lease.node.reset();
  DwgObjectMap::insert_return_type inserted;
  try {
    inserted = target.insert(std::move(node));
  } catch (...) {
    if (storedClassification)
      m_deferredFrameClassifications.erase(lease.object.handle);
    lease.node.emplace(std::move(node));
    return false;
  }
  if (!inserted.inserted) {
    if (storedClassification)
      m_deferredFrameClassifications.erase(lease.object.handle);
    lease.node.emplace(std::move(inserted.node));
    return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                           true);
  }
  if (!lease.hasCoverage ||
      markDwgFrameOutcome(lease.source, DRW_DwgFrameDisposition::Deferred)) {
    recordDwgFramePhaseSnapshot(
        lease, DwgFramePhaseSnapshot::Destination::DeferredObjectMap,
        DRW_DwgFrameDisposition::Deferred);
    lease.origin = DwgFrameMapLease::Origin::None;
    return true;
  }

  lease.node.emplace(target.extract(lease.object.handle));
  if (storedClassification)
    m_deferredFrameClassifications.erase(lease.object.handle);
  return false;
}

bool dwgReader::discardDetachedDwgSourceFrame(DwgFrameMapLease &lease) {
  if (!lease.isDetached() || lease.object.handle != lease.source.handle ||
      lease.origin == DwgFrameMapLease::Origin::None) {
    return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                           true);
  }
  if (ObjectMap.find(lease.object.handle) != ObjectMap.end() ||
      objObjectMap.find(lease.object.handle) != objObjectMap.end()) {
    return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                           true);
  }
  if (lease.hasCoverage) {
    const auto sourceIt = m_dwgSourceFrameIndexes.find(lease.source.handle);
    if (sourceIt == m_dwgSourceFrameIndexes.end() ||
        sourceIt->second >= m_dwgSourceFrameLedger.size()) {
      return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                             true);
    }
    const DRW_DwgFrameCoverageEntry &entry =
        m_dwgSourceFrameLedger[sourceIt->second];
    const DwgSourceFrameId expected{entry.m_handle, entry.m_sourceOffset,
                                    entry.m_sourceMapOrdinal,
                                    entry.m_sourceOffsetSpace};
    if (!(lease.source == expected) || entry.m_publicationCount > 1 ||
        (entry.m_disposition != DRW_DwgFrameDisposition::Published &&
         entry.m_disposition != DRW_DwgFrameDisposition::Failed &&
         entry.m_disposition != DRW_DwgFrameDisposition::Quarantined &&
         entry.m_disposition != DRW_DwgFrameDisposition::Unresolved)) {
      return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                             true);
    }
  }
  lease.node.reset();
  if (lease.origin == DwgFrameMapLease::Origin::DeferredObjectMap)
    m_deferredFrameClassifications.erase(lease.object.handle);
  lease.origin = DwgFrameMapLease::Origin::None;
  return true;
}

bool dwgReader::deferDwgSourceFrame(const DwgSourceFrameLease &lease,
                                    DwgObjectMap &target) {
  if (lease.object.handle != lease.source.handle)
    return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                           true);

  const auto validateLease = [&]() {
    if (!lease.hasCoverage)
      return true;
    const auto sourceIt = m_dwgSourceFrameIndexes.find(lease.source.handle);
    if (sourceIt == m_dwgSourceFrameIndexes.end() ||
        sourceIt->second >= m_dwgSourceFrameLedger.size()) {
      return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                             true);
    }
    const DRW_DwgFrameCoverageEntry &entry =
        m_dwgSourceFrameLedger[sourceIt->second];
    const DwgSourceFrameId expected{entry.m_handle, entry.m_sourceOffset,
                                    entry.m_sourceMapOrdinal,
                                    entry.m_sourceOffsetSpace};
    if (!(lease.source == expected) ||
        (entry.m_disposition != DRW_DwgFrameDisposition::Pending &&
         entry.m_disposition != DRW_DwgFrameDisposition::Deferred) ||
        entry.m_publicationCount != 0) {
      return reportDwgFrameTransitionFailure(lease.source, entry.m_sourceOffset,
                                             true);
    }
    return true;
  };
  if (!validateLease())
    return false;

  const auto sourceObjectIt = ObjectMap.find(lease.object.handle);
  const auto sourceDeferredIt = objObjectMap.find(lease.object.handle);
  const bool inObjectMap = sourceObjectIt != ObjectMap.end();
  const bool inDeferredMap = sourceDeferredIt != objObjectMap.end();
  if (inObjectMap && inDeferredMap) {
    return reportDwgFrameTransitionFailure(
        sourceFrameId(sourceObjectIt->second), sourceObjectIt->second.loc,
        true);
  }

  const auto matchesLease = [&](const objHandle &object) {
    return object.handle == lease.object.handle &&
           sourceFrameId(object) == lease.source;
  };
  if ((inObjectMap && !matchesLease(sourceObjectIt->second)) ||
      (inDeferredMap && !matchesLease(sourceDeferredIt->second))) {
    const objHandle &mapped =
        inObjectMap ? sourceObjectIt->second : sourceDeferredIt->second;
    return reportDwgFrameTransitionFailure(sourceFrameId(mapped), mapped.loc,
                                           true);
  }

  if (target.find(lease.object.handle) != target.end()) {
    return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                           true);
  }

  // Reserve before extracting a source node so allocation failure cannot
  // leave a covered frame detached from both parser maps.
  try {
    target.reserve(target.size() + 1u);
  } catch (...) {
    return false;
  }

  DwgObjectMap *sourceMap = nullptr;
  DwgObjectMap::iterator sourceIt;
  if (inObjectMap) {
    sourceMap = &ObjectMap;
    sourceIt = sourceObjectIt;
  } else if (inDeferredMap) {
    sourceMap = &objObjectMap;
    sourceIt = sourceDeferredIt;
  }

  if (sourceMap != nullptr) {
    if (sourceMap == &target) {
      return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                             true);
    }

    DwgObjectMap::node_type node = sourceMap->extract(sourceIt);
    DwgObjectMap::insert_return_type inserted;
    try {
      inserted = target.insert(std::move(node));
    } catch (...) {
      sourceMap->insert(std::move(node));
      return false;
    }
    if (!inserted.inserted) {
      sourceMap->insert(std::move(inserted.node));
      return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                             true);
    }
    if (!lease.hasCoverage ||
        markDwgFrameOutcome(lease.source, DRW_DwgFrameDisposition::Deferred)) {
      return true;
    }

    DwgObjectMap::node_type rollback = target.extract(lease.object.handle);
    sourceMap->insert(std::move(rollback));
    return false;
  }

  try {
    const auto inserted = target.emplace(lease.object.handle, lease.object);
    if (!inserted.second) {
      return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                             true);
    }
  } catch (...) {
    return false;
  }

  if (!lease.hasCoverage ||
      markDwgFrameOutcome(lease.source, DRW_DwgFrameDisposition::Deferred)) {
    return true;
  }

  target.erase(lease.object.handle);
  return false;
}

bool dwgReader::discardDwgSourceFrame(DwgObjectMap &map,
                                      DwgObjectMap::iterator it) {
  if (it == map.end())
    return false;

  const objHandle object = it->second;
  const DwgSourceFrameId source = sourceFrameId(object);
  if (object.handle != it->first)
    return reportDwgFrameTransitionFailure(source, object.loc, true);
  if ((&map == &ObjectMap &&
       objObjectMap.find(object.handle) != objObjectMap.end()) ||
      (&map == &objObjectMap &&
       ObjectMap.find(object.handle) != ObjectMap.end())) {
    return reportDwgFrameTransitionFailure(source, object.loc, true);
  }

  if (&map == &ObjectMap &&
      objObjectMap.find(object.handle) != objObjectMap.end()) {
    return reportDwgFrameTransitionFailure(source, object.loc, true);
  }
  if (&map == &objObjectMap &&
      ObjectMap.find(object.handle) != ObjectMap.end()) {
    return reportDwgFrameTransitionFailure(source, object.loc, true);
  }

  if (m_dwgFrameCoverageStatus == DRW_DwgFrameCoverageStatus::NotAvailable) {
    try {
      m_quarantinedEntityHandles.insert(object.handle);
    } catch (...) {
      // The source-less marker only suppresses later recovery sweeps.
    }
    map.erase(it);
    return true;
  }

  if (!quarantineDwgFrame(source))
    return false;
  map.erase(it);
  return true;
}

bool dwgReader::quarantineMappedDwgSourceFrame(std::uint32_t handle) {
  const auto objectIt = ObjectMap.find(handle);
  const auto deferredIt = objObjectMap.find(handle);
  if (objectIt != ObjectMap.end() && deferredIt != objObjectMap.end()) {
    return reportDwgFrameTransitionFailure(sourceFrameId(objectIt->second),
                                           objectIt->second.loc, true);
  }

  if (m_dwgFrameCoverageStatus == DRW_DwgFrameCoverageStatus::NotAvailable) {
    if (objectIt == ObjectMap.end() && deferredIt == objObjectMap.end()) {
      return false;
    }
    try {
      m_quarantinedEntityHandles.insert(handle);
    } catch (...) {
      // Source-less recovery has no ledger. The marker is a best-effort
      // guard against later standalone child dispatch.
    }
    return true;
  }

  if (objectIt != ObjectMap.end())
    return quarantineDwgFrame(sourceFrameId(objectIt->second));

  if (deferredIt != objObjectMap.end())
    return quarantineDwgFrame(sourceFrameId(deferredIt->second));

  return false;
}

bool dwgReader::stageCurrentEntityFrame(
    DwgStagedFrame &frame, const DRW_DwgFramePublication &publication) {
  if (frame.publication.has_value())
    return reportDwgFrameTransitionFailure(
        DwgSourceFrameId{publication.m_handle});
  if (!frame.lease.has_value())
    return reportDwgFrameTransitionFailure(
        DwgSourceFrameId{publication.m_handle});
  if (!frame.hasDetachedLease())
    return reportDwgFrameTransitionFailure(frame.lease->source,
                                           frame.lease->object.loc, true);

  const DwgFrameMapLease &lease = *frame.lease;
  const DwgSourceFrameId source{
      publication.m_handle, publication.m_sourceOffset,
      publication.m_sourceMapOrdinal, publication.m_sourceOffsetSpace};
  if (!lease.hasCoverage || !publication.m_hasSourceLocation ||
      !(lease.source == source)) {
    return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                           true);
  }

  try {
    frame.publication.emplace(publication);
  } catch (...) {
    return false;
  }
  return true;
}

bool dwgReader::validateStagedFrame(const DwgStagedFrame &frame) {
  if (!frame.lease.has_value()) {
    if (!frame.publication.has_value())
      return true;
    return reportDwgFrameTransitionFailure(
        DwgSourceFrameId{frame.publication->m_handle});
  }

  const DwgFrameMapLease &lease = *frame.lease;
  if (!lease.isDetached() || lease.origin == DwgFrameMapLease::Origin::None ||
      lease.object.handle != lease.source.handle) {
    return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                           true);
  }
  if (ObjectMap.find(lease.object.handle) != ObjectMap.end() ||
      objObjectMap.find(lease.object.handle) != objObjectMap.end()) {
    return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                           true);
  }
  if (!lease.hasCoverage) {
    if (!frame.publication.has_value())
      return true;
    return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                           true);
  }
  if (!frame.publication.has_value() ||
      m_dwgFrameCoverageStatus == DRW_DwgFrameCoverageStatus::NotAvailable) {
    return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                           true);
  }

  const DRW_DwgFramePublication &publication = *frame.publication;
  const DwgSourceFrameId publicationSource{
      publication.m_handle, publication.m_sourceOffset,
      publication.m_sourceMapOrdinal, publication.m_sourceOffsetSpace};
  if (!publication.m_hasSourceLocation ||
      !(lease.source == publicationSource)) {
    return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                           true);
  }
  const auto sourceIt = m_dwgSourceFrameIndexes.find(lease.source.handle);
  if (sourceIt == m_dwgSourceFrameIndexes.end() ||
      sourceIt->second >= m_dwgSourceFrameLedger.size()) {
    return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                           true);
  }
  const DRW_DwgFrameCoverageEntry &entry =
      m_dwgSourceFrameLedger[sourceIt->second];
  const DwgSourceFrameId expected{entry.m_handle, entry.m_sourceOffset,
                                  entry.m_sourceMapOrdinal,
                                  entry.m_sourceOffsetSpace};
  if (!(lease.source == expected) ||
      entry.m_disposition != DRW_DwgFrameDisposition::Staged ||
      entry.m_publicationCount != 0) {
    return reportDwgFrameTransitionFailure(lease.source, lease.object.loc,
                                           true);
  }
  return true;
}

bool dwgReader::validateStagedCompoundState() {
  if (m_pendingInsertStates.empty() && m_orphanAttribStates.empty() &&
      m_pendingPolylineStates.empty() && m_orphanPolylineVertexStates.empty() &&
      m_stagedSeqEnds.empty() && m_stagedAttributeIndex.empty() &&
      m_stagedInsertExpectedAttributeCount == 0u) {
    std::size_t ownerMapBucketBytes = 0u;
    return polylineOwnerMapBucketBytes(ownerMapBucketBytes) &&
           ownerMapBucketBytes <= dwgSafety::MaxPolylineStagingBytes &&
           m_polylineStagingBytes == ownerMapBucketBytes &&
           m_polylineDeclaredClaims.empty() &&
           m_polylineDeclaredClaims.validateAccounting() &&
           m_polylineOrphanClaims.empty() &&
           m_polylineOrphanClaims.validateAccounting();
  }

  const auto fail = [this](std::uint32_t handle) {
    const DwgSourceFrameId source = sourceFrameIdForHandle(handle);
    return reportDwgFrameTransitionFailure(source, source.offset, true);
  };
  std::size_t observedPolylineBytes = 0u;
  constexpr std::size_t declaredHandleChargeBytes =
      sizeof(std::uint32_t) + 3u * sizeof(void *);
  const auto chargeCapacity = [](std::size_t count, std::size_t elementBytes,
                                 std::size_t &total) {
    if (elementBytes != 0u &&
        count > (dwgSafety::MaxPolylineStagingBytes - total) /
                    elementBytes) {
      return false;
    }
    total += count * elementBytes;
    return true;
  };
  for (const auto &item : m_pendingPolylineStates) {
    std::size_t measuredBytes = 0u;
    const PendingPolylineState &pending = item.second;
    constexpr std::size_t pendingOwnerNodeChargeBytes =
        sizeof(std::pair<const std::uint32_t, PendingPolylineState>) +
        3u * sizeof(void *);
    if (!chargeCapacity(pending.declaredChildIndex.capacity(),
                        sizeof(std::pair<std::uint32_t, std::size_t>),
                        measuredBytes) ||
        !chargeCapacity(pending.stagedChildSlots.capacity(),
                        sizeof(std::uint8_t), measuredBytes) ||
        !chargeCapacity(pending.entity.hadlesList.size(),
                        declaredHandleChargeBytes, measuredBytes) ||
        !chargeCapacity(pending.vertices.capacity(),
                        sizeof(StagedVertexState), measuredBytes) ||
        !chargeCapacity(1u, pendingOwnerNodeChargeBytes, measuredBytes) ||
        measuredBytes != pending.retainedBytes) {
      return fail(item.first);
    }
    if (!dwgReaderDetail::fitsByteBudget(
            observedPolylineBytes, measuredBytes,
            dwgSafety::MaxPolylineStagingBytes)) {
      return fail(item.first);
    }
    observedPolylineBytes += measuredBytes;
  }
  for (const auto &item : m_orphanPolylineVertexStates) {
    std::size_t measuredBytes = 0u;
    constexpr std::size_t orphanOwnerNodeChargeBytes =
        sizeof(std::pair<const std::uint32_t, OrphanPolylineVertexState>) +
        3u * sizeof(void *);
    if (!chargeCapacity(item.second.vertices.capacity(),
                        sizeof(StagedVertexState), measuredBytes) ||
        !chargeCapacity(item.second.childHandles.size(),
                        dwgReaderDetail::PolylineClaimOwnerNodeChargeBytes,
                        measuredBytes) ||
        !chargeCapacity(1u, orphanOwnerNodeChargeBytes, measuredBytes) ||
        item.second.childHandles.size() != item.second.vertices.size() ||
        measuredBytes != item.second.retainedBytes) {
      return fail(item.first);
    }
    for (const StagedVertexState &vertex : item.second.vertices) {
      if (item.second.childHandles.find(vertex.entity.handle) ==
              item.second.childHandles.end() ||
          !m_polylineOrphanClaims.containsOwner(item.first,
                                                vertex.entity.handle)) {
        return fail(item.first);
      }
    }
    if (!dwgReaderDetail::fitsByteBudget(
            observedPolylineBytes, measuredBytes,
            dwgSafety::MaxPolylineStagingBytes)) {
      return fail(item.first);
    }
    observedPolylineBytes += measuredBytes;
  }
  if (!m_polylineDeclaredClaims.validateAccounting() ||
      !m_polylineOrphanClaims.validateAccounting() ||
      !dwgReaderDetail::fitsByteBudget(
          observedPolylineBytes, m_polylineDeclaredClaims.bytes(),
          dwgSafety::MaxPolylineStagingBytes) ||
      !dwgReaderDetail::fitsByteBudget(
          observedPolylineBytes, m_polylineOrphanClaims.bytes(),
          dwgSafety::MaxPolylineStagingBytes)) {
    return fail(DRW::NoHandle);
  }
  for (const auto &claim : m_polylineDeclaredClaims.entries()) {
    for (const std::uint32_t owner : claim.second) {
      const auto pending = m_pendingPolylineStates.find(owner);
      std::size_t slot = 0u;
      if (pending == m_pendingPolylineStates.end() ||
          !dwgReaderDetail::findPolylineDeclaredChildSlot(
              pending->second.declaredChildIndex, claim.first, slot, false,
              [](std::uint32_t lhs, std::uint32_t rhs) {
                return lhs < rhs;
              })) {
        return fail(owner);
      }
    }
  }
  observedPolylineBytes += m_polylineDeclaredClaims.bytes();
  for (const auto &claim : m_polylineOrphanClaims.entries()) {
    if (claim.second.size() != 1u)
      return fail(claim.first);
    for (const std::uint32_t owner : claim.second) {
      const auto orphan = m_orphanPolylineVertexStates.find(owner);
      if (orphan == m_orphanPolylineVertexStates.end() ||
          orphan->second.childHandles.find(claim.first) ==
              orphan->second.childHandles.end()) {
        return fail(owner);
      }
    }
  }
  observedPolylineBytes += m_polylineOrphanClaims.bytes();
  std::size_t ownerMapBucketBytes = 0u;
  if (!polylineOwnerMapBucketBytes(ownerMapBucketBytes) ||
      !dwgReaderDetail::fitsByteBudget(
          observedPolylineBytes, ownerMapBucketBytes,
          dwgSafety::MaxPolylineStagingBytes)) {
    return fail(DRW::NoHandle);
  }
  observedPolylineBytes += ownerMapBucketBytes;
  if (observedPolylineBytes != m_polylineStagingBytes ||
      observedPolylineBytes > dwgSafety::MaxPolylineStagingBytes) {
    return fail(DRW::NoHandle);
  }
  std::size_t observedAttributeCount = 0u;
  std::size_t observedExpectedAttributeCount = 0u;
  for (const auto &item : m_pendingInsertStates) {
    const std::uint32_t handle = item.first;
    const PendingInsertState &pending = item.second;
    const bool legacyEndpointList =
        version < DRW::AC1018 && pending.entity.attribHandles.size() == 2u;
    if (handle == DRW::NoHandle || pending.entity.handle != handle ||
        pending.entity.attlist.size() != pending.attributes.size() ||
        pending.entity.attribHandles.size() >
            dwgSafety::MaxOwnedObjectCount ||
        pending.expectedAttributeHandles.capacity() >
            dwgSafety::MaxDwgReadObjectCount ||
        (legacyEndpointList
             ? !pending.expectedAttributeHandles.empty()
             : pending.expectedAttributeHandles.size() !=
                   pending.entity.attribHandles.size()) ||
        !std::is_sorted(pending.expectedAttributeHandles.cbegin(),
                        pending.expectedAttributeHandles.cend()) ||
        std::adjacent_find(pending.expectedAttributeHandles.cbegin(),
                           pending.expectedAttributeHandles.cend()) !=
            pending.expectedAttributeHandles.cend() ||
        !validateStagedFrame(pending.frame)) {
      return fail(handle);
    }
    if (!legacyEndpointList) {
      if (pending.expectedAttributeHandles.size() >
              dwgSafety::MaxDwgReadObjectCount -
                  observedExpectedAttributeCount) {
        return fail(handle);
      }
      observedExpectedAttributeCount +=
          pending.expectedAttributeHandles.size();
    }
    if (!legacyEndpointList) {
      for (const dwgHandle &expected : pending.entity.attribHandles) {
        if (expected.ref == DRW::NoHandle ||
            !std::binary_search(pending.expectedAttributeHandles.cbegin(),
                                pending.expectedAttributeHandles.cend(),
                                expected.ref)) {
          return fail(handle);
        }
      }
    }
    for (std::size_t index = 0; index < pending.attributes.size(); ++index) {
      const StagedAttribState &attribute = pending.attributes[index];
      const auto indexed = attribute.entity == nullptr
                               ? m_stagedAttributeIndex.end()
                               : m_stagedAttributeIndex.find(
                                     attribute.entity->handle);
      if (attribute.entity == nullptr ||
          attribute.entity->parentHandle != handle ||
          pending.entity.attlist[index] != attribute.entity ||
          indexed == m_stagedAttributeIndex.end() ||
          indexed->second.owner != handle || indexed->second.index != index ||
          !validateStagedFrame(attribute.frame)) {
        return fail(handle);
      }
      if (observedAttributeCount >= dwgSafety::MaxDwgReadObjectCount)
        return fail(handle);
      ++observedAttributeCount;
    }
  }
  for (const auto &item : m_orphanAttribStates) {
    const std::uint32_t owner = item.first;
    if (owner == DRW::NoHandle ||
        m_pendingInsertStates.find(owner) != m_pendingInsertStates.end()) {
      return fail(owner);
    }
    for (std::size_t index = 0u;
         index < item.second.attributes.size(); ++index) {
      const StagedAttribState &attribute = item.second.attributes[index];
      const auto indexed = attribute.entity == nullptr
                               ? m_stagedAttributeIndex.end()
                               : m_stagedAttributeIndex.find(
                                     attribute.entity->handle);
      if (attribute.entity == nullptr ||
          attribute.entity->parentHandle != owner ||
          indexed == m_stagedAttributeIndex.end() ||
          indexed->second.owner != owner || indexed->second.index != index ||
          !validateStagedFrame(attribute.frame)) {
        return fail(owner);
      }
      if (observedAttributeCount >= dwgSafety::MaxDwgReadObjectCount)
        return fail(owner);
      ++observedAttributeCount;
    }
  }
  if (m_stagedAttributeIndex.size() != observedAttributeCount ||
      observedAttributeCount > dwgSafety::MaxDwgReadObjectCount ||
      observedExpectedAttributeCount !=
          m_stagedInsertExpectedAttributeCount ||
      observedExpectedAttributeCount > dwgSafety::MaxDwgReadObjectCount) {
    return fail(DRW::NoHandle);
  }
  std::vector<std::uint32_t> vertexHandles;
  for (const auto &item : m_pendingPolylineStates) {
    const std::uint32_t handle = item.first;
    const PendingPolylineState &pending = item.second;
    if (handle == DRW::NoHandle || pending.entity.handle != handle ||
        pending.declaredChildIndex.size() !=
            pending.entity.hadlesList.size() ||
        pending.stagedChildSlots.size() != pending.entity.hadlesList.size() ||
        m_invalidPolylineOwners.find(handle) != m_invalidPolylineOwners.end() ||
        !validateStagedFrame(pending.frame)) {
      return fail(handle);
    }
    bool havePreviousDeclaredHandle = false;
    std::uint32_t previousDeclaredHandle = DRW::NoHandle;
    for (const auto &declared : pending.declaredChildIndex) {
      if (havePreviousDeclaredHandle &&
          declared.first == previousDeclaredHandle) {
        continue;
      }
      havePreviousDeclaredHandle = true;
      previousDeclaredHandle = declared.first;
      if (!m_polylineDeclaredClaims.containsParent(handle, declared.first))
        return fail(handle);
    }
    for (const StagedVertexState &vertex : pending.vertices) {
      std::size_t slot = 0u;
      if (vertex.entity.handle == DRW::NoHandle ||
          vertex.entity.parentHandle != handle ||
          !dwgReaderDetail::findPolylineDeclaredChildSlot(
              pending.declaredChildIndex, vertex.entity.handle, slot, true,
              [](std::uint32_t lhs, std::uint32_t rhs) {
                return lhs < rhs;
              }) ||
          slot >= pending.stagedChildSlots.size() ||
          pending.stagedChildSlots[slot] == 0u ||
          std::find(vertexHandles.cbegin(), vertexHandles.cend(),
                    vertex.entity.handle) != vertexHandles.cend() ||
          !validateStagedFrame(vertex.frame)) {
        return fail(handle);
      }
      vertexHandles.push_back(vertex.entity.handle);
    }
  }
  for (const auto &item : m_orphanPolylineVertexStates) {
    const std::uint32_t owner = item.first;
    if (owner == DRW::NoHandle ||
        m_pendingPolylineStates.find(owner) != m_pendingPolylineStates.end() ||
        m_invalidPolylineOwners.find(owner) != m_invalidPolylineOwners.end()) {
      return fail(owner);
    }
    for (const StagedVertexState &vertex : item.second.vertices) {
      if (vertex.entity.handle == DRW::NoHandle ||
          vertex.entity.parentHandle != owner ||
          std::find(vertexHandles.cbegin(), vertexHandles.cend(),
                    vertex.entity.handle) != vertexHandles.cend() ||
          !validateStagedFrame(vertex.frame)) {
        return fail(owner);
      }
      vertexHandles.push_back(vertex.entity.handle);
    }
  }
  for (const auto &item : m_stagedSeqEnds) {
    const std::uint32_t handle = item.first;
    const StagedSeqEndState &sequenceEnd = item.second;
    if (handle == DRW::NoHandle || sequenceEnd.owner == DRW::NoHandle ||
        m_invalidSeqEndHandles.find(handle) != m_invalidSeqEndHandles.end() ||
        m_consumedSeqEndHandles.find(handle) != m_consumedSeqEndHandles.end() ||
        !validateStagedFrame(sequenceEnd.frame)) {
      return fail(handle);
    }
  }
  return true;
}

bool dwgReader::hasPendingCompoundState() const noexcept {
  return !m_pendingInsertStates.empty() || !m_orphanAttribStates.empty() ||
         !m_pendingPolylineStates.empty() ||
         !m_orphanPolylineVertexStates.empty() || !m_stagedSeqEnds.empty() ||
         !m_polylineDeclaredClaims.empty() ||
         !m_polylineOrphanClaims.empty();
}

bool dwgReader::abandonStagedCompoundState() {
  std::vector<std::uint32_t> pendingHandles;
  std::vector<std::uint32_t> orphanOwners;
  std::vector<std::uint32_t> polylineHandles;
  std::vector<std::uint32_t> polylineOrphanOwners;
  std::vector<std::uint32_t> sequenceHandles;
  try {
    pendingHandles.reserve(m_pendingInsertStates.size());
    orphanOwners.reserve(m_orphanAttribStates.size());
    polylineHandles.reserve(m_pendingPolylineStates.size());
    polylineOrphanOwners.reserve(m_orphanPolylineVertexStates.size());
    sequenceHandles.reserve(m_stagedSeqEnds.size());
    for (const auto &item : m_pendingInsertStates)
      pendingHandles.push_back(item.first);
    for (const auto &item : m_orphanAttribStates)
      orphanOwners.push_back(item.first);
    for (const auto &item : m_pendingPolylineStates)
      polylineHandles.push_back(item.first);
    for (const auto &item : m_orphanPolylineVertexStates)
      polylineOrphanOwners.push_back(item.first);
    for (const auto &item : m_stagedSeqEnds)
      sequenceHandles.push_back(item.first);
  } catch (...) {
    return false;
  }
  std::sort(pendingHandles.begin(), pendingHandles.end());
  std::sort(orphanOwners.begin(), orphanOwners.end());
  std::sort(polylineHandles.begin(), polylineHandles.end());
  std::sort(polylineOrphanOwners.begin(), polylineOrphanOwners.end());
  std::sort(sequenceHandles.begin(), sequenceHandles.end());

  for (const std::uint32_t handle : pendingHandles) {
    abandonPendingInsertState(handle);
    if (m_pendingInsertStates.find(handle) != m_pendingInsertStates.end())
      return false;
  }
  for (const std::uint32_t owner : orphanOwners) {
    terminalizeOrphanAttribOwner(owner);
    if (m_orphanAttribStates.find(owner) != m_orphanAttribStates.end())
      return false;
  }
  for (const std::uint32_t handle : polylineHandles) {
    terminalizePendingPolylineState(handle,
                                    DwgInsertTerminalReason::MalformedGroup);
    if (m_pendingPolylineStates.find(handle) != m_pendingPolylineStates.end()) {
      return false;
    }
  }
  for (const std::uint32_t owner : polylineOrphanOwners) {
    terminalizeOrphanPolylineVertexOwner(owner);
    if (m_orphanPolylineVertexStates.find(owner) !=
        m_orphanPolylineVertexStates.end()) {
      return false;
    }
  }
  for (const std::uint32_t handle : sequenceHandles) {
    const auto sequenceIt = m_stagedSeqEnds.find(handle);
    if (sequenceIt == m_stagedSeqEnds.end())
      continue;
    bool insertedMarker = false;
    if (!claimInvalidSeqEndTerminalizerMarker(handle, insertedMarker))
      return false;
    if (!abandonStagedFrame(sequenceIt->second.frame))
      return false;
    m_stagedSeqEnds.erase(sequenceIt);
  }
  std::size_t ownerMapBucketBytes = 0u;
  return m_pendingInsertStates.empty() && m_orphanAttribStates.empty() &&
         m_pendingPolylineStates.empty() &&
         m_orphanPolylineVertexStates.empty() && m_stagedSeqEnds.empty() &&
         m_polylineDeclaredClaims.empty() && m_polylineOrphanClaims.empty() &&
         polylineOwnerMapBucketBytes(ownerMapBucketBytes) &&
         ownerMapBucketBytes <= dwgSafety::MaxPolylineStagingBytes &&
         m_polylineStagingBytes == ownerMapBucketBytes;
}
