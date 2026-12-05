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
#include "dwg_table_model_ac1018_candidate.h"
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

thread_local std::size_t dwgReader::m_isoCandidateTestFrameByteLimit = 0u;
thread_local std::size_t dwgReader::m_isoCandidateTestAggregateByteLimit = 0u;

bool dwgReader::isoCandidateFrameWithinLimit(std::size_t bodyBytes,
                                             std::size_t limit) noexcept {
  return bodyBytes <= limit;
}

bool dwgReader::isoCandidateAggregateWithinLimit(
    std::size_t bodyBytes, std::size_t retainedBytes,
    std::size_t limit) noexcept {
  return retainedBytes <= limit && bodyBytes <= limit - retainedBytes;
}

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

namespace {
// Selected TABLE/TABLESTYLE graphs can share this collector with the
// AC1018 STYLE/LTYPE control and record tickets. Keep capacity above the
// selected graph's eight records while the aggregate-byte limits bound input.
constexpr std::size_t maxVerifiedTableCandidateCount = 16u;
constexpr std::size_t maxVerifiedTableCacheSourceBytes = 128u * 1024u;

bool isSpaceBlockRecordName(const std::string &name);
bool isPaperSpaceBlockRecordName(const std::string &name);
bool isModelSpaceBlockRecordName(const std::string &name);

bool requiresAggregateDelivery(std::int16_t type) {
  switch (type) {
  case dwgType::ATTRIB:
  case dwgType::SEQEND:
  case dwgType::INSERT:
  case dwgType::MINSERT:
  case dwgType::VERTEX_2D:
  case dwgType::VERTEX_3D:
  case dwgType::VERTEX_MESH:
  case dwgType::VERTEX_PFACE:
  case dwgType::VERTEX_PFACE_FACE:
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

namespace {
template <typename Callback>
const Callback &asDwgValueCallback(const Callback &callback) {
  return callback;
}

template <typename Member, typename Owner>
auto asDwgValueCallback(Member Owner::*callback) {
  return std::mem_fn(callback);
}

// Prefer the copied value by reference when both forms are callable.
template <typename Callback, typename T>
auto deliverDwgValue(const Callback &callback, DRW_Interface &target,
                     const T &value, int)
    -> decltype(callback(target, value), void()) {
  callback(target, value);
}

template <typename Callback, typename T>
auto deliverDwgValue(const Callback &callback, DRW_Interface &target,
                     const T &value, long)
    -> decltype(callback(target, &value), void()) {
  callback(target, &value);
}
} // namespace

template <typename T, typename Callback>
void dwgReader::DwgEntityOutput::appendValue(const T &value, Callback callback) {
  class ValueEvent final : public Event {
  public:
    ValueEvent(const T &eventValue, Callback eventCallback,
               const std::optional<DwgSourceFrameId> &source)
        : m_value(eventValue), m_callback(eventCallback), m_source(source) {}

    bool replay(dwgReader &, DRW_Interface &target) const override {
      deliverDwgValue(asDwgValueCallback(m_callback), target, m_value, 0);
      return true;
    }

    bool hasSource() const noexcept override { return m_source.has_value(); }

    DwgSourceFrameId source() const noexcept override {
      return m_source.value_or(DwgSourceFrameId{});
    }

    bool completesSource() const noexcept override { return false; }

  private:
    T m_value;
    Callback m_callback;
    std::optional<DwgSourceFrameId> m_source;
  };
  append(std::make_unique<ValueEvent>(value, callback, m_activeSource));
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

class dwgReader::DwgImmediateEntityOutput final : public DwgEntityOutput {
public:
  DwgImmediateEntityOutput(dwgReader &reader, DRW_Interface &target)
      : m_reader(reader), m_target(target) {}

private:
  bool append(std::unique_ptr<Event> event) override {
    return event->replay(m_reader, m_target);
  }

  dwgReader &m_reader;
  DRW_Interface &m_target;
};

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

namespace {

bool projectDwgIsoCandidateEed(const DRW_Variant &source,
                               DwgIsoReaderCandidateRequest::EedItem &target) {
  target.type = source.type();
  target.code = source.code();
  switch (source.type()) {
  case DRW_Variant::STRING:
    if (source.content.s == nullptr)
      return false;
    target.stringValue = *source.content.s;
    target.layerReference = source.isLayerRef();
    target.rawLayerHandle = source.rawDwgLayerReference();
    if (const auto layerRef = source.activeDwgLayerReference()) {
      target.rawLayerHandle = layerRef->reference;
      target.rawLayerVersion = layerRef->sourceVersion;
    }
    return true;
  case DRW_Variant::INTEGER:
    target.integerValue = source.i_val();
    return true;
  case DRW_Variant::INTEGER64:
    target.integer64Value = source.i64_val();
    return true;
  case DRW_Variant::DOUBLE:
    target.realValue = source.d_val();
    return true;
  case DRW_Variant::COORD:
    if (source.content.v == nullptr)
      return false;
    target.coordinate = *source.content.v;
    return true;
  case DRW_Variant::BINARY:
    if (source.content.b == nullptr)
      return false;
    target.binaryValue = *source.content.b;
    return true;
  case DRW_Variant::INVALID:
    return false;
  }
  return false;
}

} // namespace

void dwgReader::clearDwgIsoReaderCandidateFrames() noexcept {
  m_dwgIsoReaderCandidate.reset();
}

void dwgReader::validateDwgIsoReaderCandidateLineOwner(
    std::uint32_t lineHandle, std::uint32_t parentHandle) noexcept {
  DwgIsoReaderCandidate *const candidate = m_dwgIsoReaderCandidate.get();
  if (candidate == nullptr || candidate->captureFailed ||
      lineHandle != candidate->requestedHandles[static_cast<std::size_t>(
                        DwgIsoCandidateFrameKind::Line)])
    return;

  const std::uint32_t expectedOwner =
      candidate->requestedHandles[static_cast<std::size_t>(
          DwgIsoCandidateFrameKind::BlockHeader)];
  if (parentHandle == expectedOwner) {
    candidate->selectedLineOwnerValidated = true;
    return;
  }

  // This is an optional observation path. A wrong or absent selected owner
  // invalidates only the candidate; the parsed LINE keeps its ordinary route.
  for (DwgIsoCandidateFrame &frame : candidate->frames)
    frame = {};
  candidate->retainedBodyBytes = 0u;
  candidate->captureFailure = DwgIsoCandidateCaptureFailure::OwnerMismatch;
  candidate->captureFailed = true;
  candidate->complete = false;
}

void dwgReader::deliverDwgIsoReaderCandidateFrames(
    DRW_Interface &intfa) noexcept {
  // Detach the candidate from reader state before calling out. A callback may
  // re-enter the reader; that must not invalidate the borrowed frame set while
  // the observer is still using it.
  std::unique_ptr<DwgIsoReaderCandidate> candidate =
      std::move(m_dwgIsoReaderCandidate);
  auto *const observer = dynamic_cast<DwgIsoReaderCandidateRequest *>(&intfa);
  if (candidate == nullptr || !candidate->complete ||
      !candidate->selectedLineOwnerValidated || observer == nullptr)
    return;
  try {
    auto &evidence = candidate->evidence;
    const auto hasExactlyOnce = [](const std::vector<std::uint32_t> &values,
                                   std::uint32_t selected) {
      return selected != 0u && selected != DRW::NoHandle &&
          std::count(values.cbegin(), values.cend(), selected) == 1;
    };
    const auto hasExactlyOnceWithRole = [](
        const DwgIsoReaderCandidateRequest::ControlMembership &control,
        std::uint32_t selected, std::uint8_t expectedRole) {
      if (selected == 0u || selected == DRW::NoHandle ||
          control.orderedMemberSlots.size() !=
              control.orderedMemberRoles.size())
        return false;
      std::size_t matches = 0u;
      for (std::size_t i = 0; i < control.orderedMemberSlots.size(); ++i) {
        if (control.orderedMemberSlots[i] == selected) {
          if (control.orderedMemberRoles[i] != expectedRole)
            return false;
          ++matches;
        }
      }
      return matches == 1u;
    };
    const auto hasLineAppId = [&evidence](const std::string &name) {
      return !name.empty() &&
          std::any_of(evidence.line.extendedData.cbegin(),
                      evidence.line.extendedData.cend(),
                      [&name](const DwgIsoReaderCandidateRequest::EedItem &item) {
        return item.code == 1001 && item.type == DRW_Variant::STRING &&
            item.stringValue == name;
      });
    };
    const std::size_t lineIndex = static_cast<std::size_t>(
        DwgIsoCandidateFrameKind::Line);
    const std::size_t blockIndex = static_cast<std::size_t>(
        DwgIsoCandidateFrameKind::BlockHeader);
    const std::size_t appIdIndex = static_cast<std::size_t>(
        DwgIsoCandidateFrameKind::AppId);
    const std::size_t layerIndex = static_cast<std::size_t>(
        DwgIsoCandidateFrameKind::Layer);
    evidence.complete = !candidate->evidenceCaptureFailed &&
        candidate->lineCaptured && candidate->tableEvidenceCaptured &&
        candidate->blockControlCaptured && candidate->appIdControlCaptured &&
        candidate->layerControlCaptured &&
        !evidence.line.extendedData.empty() &&
        evidence.line.handle == candidate->frames[lineIndex].handle &&
        evidence.line.ownerHandle == evidence.blockRecord.identity.handle &&
        evidence.blockRecord.identity.handle ==
            candidate->frames[blockIndex].handle &&
        !evidence.blockRecord.identity.name.empty() &&
        evidence.blockRecord.identity.parentHandle ==
            evidence.blockControl.handle &&
        evidence.blockRecord.blockEntityHandle != 0u &&
        evidence.blockRecord.blockEntityHandle != DRW::NoHandle &&
        evidence.blockRecord.endBlockEntityHandle != 0u &&
        evidence.blockRecord.endBlockEntityHandle != DRW::NoHandle &&
        evidence.blockRecord.blockEntityHandle !=
            evidence.blockRecord.endBlockEntityHandle &&
        evidence.appIdProvider.handle == candidate->frames[appIdIndex].handle &&
        evidence.layerProvider.handle == candidate->frames[layerIndex].handle &&
        !evidence.layerProvider.name.empty() &&
        evidence.line.layerHandle == evidence.layerProvider.handle &&
        evidence.blockControl.handle == candidate->frames[
            static_cast<std::size_t>(DwgIsoCandidateFrameKind::BlockControl)].handle &&
        evidence.appIdControl.handle == candidate->frames[
            static_cast<std::size_t>(DwgIsoCandidateFrameKind::AppIdControl)].handle &&
        evidence.layerControl.handle == candidate->frames[
            static_cast<std::size_t>(DwgIsoCandidateFrameKind::LayerControl)].handle &&
        evidence.blockControl.orderedMemberSlots.size() ==
            evidence.blockControl.orderedMemberRoles.size() &&
        evidence.appIdControl.orderedMemberSlots.size() ==
            evidence.appIdControl.orderedMemberRoles.size() &&
        evidence.layerControl.orderedMemberSlots.size() ==
            evidence.layerControl.orderedMemberRoles.size() &&
        hasExactlyOnce(evidence.blockRecord.orderedMemberHandles,
                       evidence.line.handle) &&
        hasExactlyOnceWithRole(evidence.blockControl,
                               evidence.blockRecord.identity.handle,
                               DRW::DwgSoftOwnership) &&
        hasExactlyOnceWithRole(evidence.appIdControl,
                               evidence.appIdProvider.handle,
                               DRW::DwgSoftOwnership) &&
        hasExactlyOnceWithRole(evidence.layerControl,
                               evidence.layerProvider.handle,
                               DRW::DwgSoftOwnership) &&
        hasLineAppId(evidence.appIdProvider.name);
    observer->observeDwgIsoReaderCandidate(candidate->frames, evidence);
  } catch (...) {
    // Candidate inspection is optional. Do not let an observer allocation
    // or callback failure change the result of the completed DWG read.
  }
  // The local owner releases the bounded frame set when this callback scope
  // ends, including when the observer throws.
}

void dwgReader::failDwgIsoReaderCandidateEvidence() noexcept {
  DwgIsoReaderCandidate *const candidate = m_dwgIsoReaderCandidate.get();
  if (candidate == nullptr)
    return;
  candidate->evidenceCaptureFailed = true;
  candidate->evidence = {};
  candidate->retainedEvidenceBytes = 0u;
  candidate->blockControlCaptured = false;
  candidate->appIdControlCaptured = false;
  candidate->layerControlCaptured = false;
  candidate->lineCaptured = false;
  candidate->tableEvidenceCaptured = false;
}

void dwgReader::captureDwgIsoReaderCandidateControl(
    DwgIsoCandidateFrameKind slot, const objHandle &source,
    const DRW_ObjControl &control) noexcept {
  DwgIsoReaderCandidate *const candidate = m_dwgIsoReaderCandidate.get();
  if (candidate == nullptr || candidate->evidenceCaptureFailed)
    return;
  const std::size_t index = static_cast<std::size_t>(slot);
  if (index >= candidate->requestedHandles.size()) {
    failDwgIsoReaderCandidateEvidence();
    return;
  }
  const std::uint32_t requested = candidate->requestedHandles[index];
  if (source.handle != requested)
    return;
  const DwgIsoCandidateFrame &frame = candidate->frames[index];
  if (source.handle != frame.handle || source.loc != frame.sourceOffset ||
      source.sourceOrdinal != frame.sourceOrdinal ||
      source.sourceOffsetSpace != frame.offsetSpace) {
    failDwgIsoReaderCandidateEvidence();
    return;
  }
  if (control.handle != requested ||
      control.orderedHandleSlots.size() > MaxIsoCandidateEvidenceItems ||
      control.orderedHandleSlots.size() != control.orderedHandleRoles.size()) {
    failDwgIsoReaderCandidateEvidence();
    return;
  }
  const std::size_t slotsBytes =
      control.orderedHandleSlots.size() * sizeof(std::uint32_t);
  if (slotsBytes > MaxIsoCandidateEvidenceBytes ||
      control.orderedHandleRoles.size() > MaxIsoCandidateEvidenceBytes - slotsBytes ||
      candidate->retainedEvidenceBytes > MaxIsoCandidateEvidenceBytes -
          slotsBytes - control.orderedHandleRoles.size()) {
    failDwgIsoReaderCandidateEvidence();
    return;
  }
  try {
    DwgIsoReaderCandidateRequest::ControlMembership *target = nullptr;
    bool *captured = nullptr;
    if (slot == DwgIsoCandidateFrameKind::BlockControl) {
      target = &candidate->evidence.blockControl;
      captured = &candidate->blockControlCaptured;
    } else if (slot == DwgIsoCandidateFrameKind::AppIdControl) {
      target = &candidate->evidence.appIdControl;
      captured = &candidate->appIdControlCaptured;
    } else if (slot == DwgIsoCandidateFrameKind::LayerControl) {
      target = &candidate->evidence.layerControl;
      captured = &candidate->layerControlCaptured;
    } else {
      failDwgIsoReaderCandidateEvidence();
      return;
    }
    if (*captured) {
      failDwgIsoReaderCandidateEvidence();
      return;
    }
    target->handle = control.handle;
    target->orderedMemberSlots = control.orderedHandleSlots;
    target->orderedMemberRoles = control.orderedHandleRoles;
    candidate->retainedEvidenceBytes += slotsBytes +
        control.orderedHandleRoles.size();
    *captured = true;
  } catch (...) {
    failDwgIsoReaderCandidateEvidence();
  }
}

void dwgReader::captureDwgIsoReaderCandidateTableEvidence() noexcept {
  DwgIsoReaderCandidate *const candidate = m_dwgIsoReaderCandidate.get();
  if (candidate == nullptr || candidate->evidenceCaptureFailed)
    return;
  const auto frameFor = [candidate](DwgIsoCandidateFrameKind slot)
      -> const DwgIsoCandidateFrame * {
    const std::size_t index = static_cast<std::size_t>(slot);
    return index < candidate->frames.size() ? &candidate->frames[index]
                                            : nullptr;
  };
  const auto sourceMatches = [this](const DwgIsoCandidateFrame &frame) {
    const auto sourceIndex = m_dwgSourceFrameIndexes.find(frame.handle);
    if (sourceIndex == m_dwgSourceFrameIndexes.end() ||
        sourceIndex->second >= m_dwgSourceFrameLedger.size())
      return false;
    const DRW_DwgFrameCoverageEntry &source =
        m_dwgSourceFrameLedger[sourceIndex->second];
    return source.m_handle == frame.handle &&
        source.m_sourceOffset == frame.sourceOffset &&
        source.m_sourceMapOrdinal == frame.sourceOrdinal &&
        source.m_sourceOffsetSpace == frame.offsetSpace;
  };
  auto addEvidenceBytes = [candidate](std::size_t bytes) {
    if (bytes > MaxIsoCandidateEvidenceBytes -
                    candidate->retainedEvidenceBytes)
      return false;
    candidate->retainedEvidenceBytes += bytes;
    return true;
  };
  const auto copyEed = [&addEvidenceBytes, candidate](
                           const auto &source,
                           std::vector<DwgIsoReaderCandidateRequest::EedItem>
                               &target) {
    if (source.size() > MaxIsoCandidateEvidenceItems ||
        source.size() > MaxIsoCandidateEvidenceBytes /
                            sizeof(DwgIsoReaderCandidateRequest::EedItem))
      return false;
    const std::size_t itemBytes = source.size() *
        sizeof(DwgIsoReaderCandidateRequest::EedItem);
    if (!addEvidenceBytes(itemBytes))
      return false;
    target.reserve(source.size());
    for (const auto *value : source) {
      if (value == nullptr)
        return false;
      std::size_t payloadBytes = 0u;
      if (!value->estimateRetainedPayloadBytes(
              MaxIsoCandidateEvidenceBytes -
                  candidate->retainedEvidenceBytes,
              payloadBytes) || !addEvidenceBytes(payloadBytes))
        return false;
      DwgIsoReaderCandidateRequest::EedItem item;
      if (!projectDwgIsoCandidateEed(*value, item))
        return false;
      target.push_back(std::move(item));
    }
    return true;
  };
  const auto fillIdentity = [&](DwgIsoReaderCandidateRequest::TableIdentity &out,
                                const DRW_TableEntry &record,
                                const DwgIsoCandidateFrame &frame) {
    const std::int32_t reactorCount = record.reactorCount();
    if (record.handle != frame.handle || !sourceMatches(frame) ||
        record.name.size() > MaxIsoCandidateEvidenceBytes ||
        reactorCount < 0 ||
        static_cast<std::size_t>(reactorCount) !=
            record.reactorHandles.size() ||
        record.reactorHandles.size() > MaxIsoCandidateEvidenceItems ||
        record.reactorHandles.size() >
            MaxIsoCandidateEvidenceBytes / sizeof(std::uint32_t))
      return false;
    const std::size_t nameBytes = record.name.size();
    const std::size_t reactorBytes =
        record.reactorHandles.size() * sizeof(std::uint32_t);
    if (nameBytes > MaxIsoCandidateEvidenceBytes - reactorBytes ||
        !addEvidenceBytes(nameBytes + reactorBytes))
      return false;
    out.handle = record.handle;
    out.parentHandle = record.parentHandle;
    out.sourceOffset = frame.sourceOffset;
    out.sourceOrdinal = frame.sourceOrdinal;
    out.offsetSpace = frame.offsetSpace;
    out.extensionDictionaryHandle = record.xDictHandle;
    out.reactorCount = reactorCount;
    out.extensionDictionaryFlag = record.extensionDictionaryFlag();
    out.commonLinkTailValidated = record.hasDwgCommonLinkTail();
    out.flags = record.flags;
    out.name = record.name;
    out.reactorHandles = record.reactorHandles;
    return copyEed(record.extData, out.extendedData);
  };

  try {
    const auto blockFrame = frameFor(DwgIsoCandidateFrameKind::BlockHeader);
    const auto appIdFrame = frameFor(DwgIsoCandidateFrameKind::AppId);
    const auto layerFrame = frameFor(DwgIsoCandidateFrameKind::Layer);
    if (blockFrame == nullptr || appIdFrame == nullptr || layerFrame == nullptr) {
      failDwgIsoReaderCandidateEvidence();
      return;
    }
    const auto blockIt = blockRecordmap.find(blockFrame->handle);
    const auto appIdIt = appIdmap.find(appIdFrame->handle);
    const auto layerIt = layermap.find(layerFrame->handle);
    if (blockIt == blockRecordmap.end() || blockIt->second == nullptr ||
        appIdIt == appIdmap.end() || appIdIt->second == nullptr ||
        layerIt == layermap.end() || layerIt->second == nullptr) {
      failDwgIsoReaderCandidateEvidence();
      return;
    }
    DRW_Block_Record &record = *blockIt->second;
    auto &blockEvidence = candidate->evidence.blockRecord;
    if (!fillIdentity(blockEvidence.identity, record, *blockFrame) ||
        record.entMap.size() > MaxIsoCandidateEvidenceItems ||
        record.previewData.size() > MaxIsoCandidateEvidenceBytes ||
        record.entMap.size() > MaxIsoCandidateEvidenceBytes /
                                   sizeof(std::uint32_t)) {
      failDwgIsoReaderCandidateEvidence();
      return;
    }
    const std::size_t memberBytes =
        record.entMap.size() * sizeof(std::uint32_t);
    if (memberBytes > MaxIsoCandidateEvidenceBytes - record.previewData.size() ||
        !addEvidenceBytes(memberBytes + record.previewData.size())) {
      failDwgIsoReaderCandidateEvidence();
      return;
    }
    for (const std::uint32_t handle : record.entMap) {
      if (handle == 0u || handle == DRW::NoHandle) {
        failDwgIsoReaderCandidateEvidence();
        return;
      }
    }
    blockEvidence.blockEntityHandle = record.block;
    blockEvidence.endBlockEntityHandle = record.endBlock;
    blockEvidence.layoutHandle = record.layoutHandle;
    blockEvidence.orderedMemberHandles = record.entMap;
    blockEvidence.previewData = record.previewData;
    if (!fillIdentity(candidate->evidence.appIdProvider, *appIdIt->second,
                      *appIdFrame) ||
        !fillIdentity(candidate->evidence.layerProvider, *layerIt->second,
                      *layerFrame)) {
      failDwgIsoReaderCandidateEvidence();
      return;
    }
    candidate->tableEvidenceCaptured = true;
  } catch (...) {
    failDwgIsoReaderCandidateEvidence();
  }
}

void dwgReader::captureDwgIsoReaderCandidateLine(
    const objHandle &source, const DRW_Line &line) noexcept {
  DwgIsoReaderCandidate *const candidate = m_dwgIsoReaderCandidate.get();
  if (candidate == nullptr || candidate->evidenceCaptureFailed)
    return;
  const std::size_t index = static_cast<std::size_t>(
      DwgIsoCandidateFrameKind::Line);
  if (source.handle != candidate->requestedHandles[index])
    return;
  const DwgIsoCandidateFrame &frame = candidate->frames[index];
  if (candidate->lineCaptured || line.handle != source.handle ||
      source.handle != frame.handle || source.loc != frame.sourceOffset ||
      source.sourceOrdinal != frame.sourceOrdinal ||
      source.sourceOffsetSpace != frame.offsetSpace ||
      line.parentHandle != candidate->requestedHandles[static_cast<std::size_t>(
          DwgIsoCandidateFrameKind::BlockHeader)] ||
      line.extData.empty() || line.extData.size() > MaxIsoCandidateEvidenceItems ||
      line.extData.size() > MaxIsoCandidateEvidenceBytes /
                                sizeof(DwgIsoReaderCandidateRequest::EedItem) ||
      line.dwgReactorCount() < 0 ||
      static_cast<std::size_t>(line.dwgReactorCount()) !=
          line.reactorHandles.size() ||
      line.reactorHandles.size() > MaxIsoCandidateEvidenceItems ||
      line.reactorHandles.size() > MaxIsoCandidateEvidenceBytes /
                                       sizeof(std::uint32_t)) {
    failDwgIsoReaderCandidateEvidence();
    return;
  }
  const std::size_t itemBytes = line.extData.size() *
      sizeof(DwgIsoReaderCandidateRequest::EedItem);
  const std::size_t reactorBytes =
      line.reactorHandles.size() * sizeof(std::uint32_t);
  if (itemBytes > MaxIsoCandidateEvidenceBytes - reactorBytes ||
      itemBytes + reactorBytes > MaxIsoCandidateEvidenceBytes -
                                     candidate->retainedEvidenceBytes) {
    failDwgIsoReaderCandidateEvidence();
    return;
  }
  try {
    auto &snapshot = candidate->evidence.line;
    snapshot.handle = line.handle;
    snapshot.ownerHandle = line.parentHandle;
    snapshot.layerHandle = line.dwgLayerHandle();
    snapshot.linetypeHandle = line.dwgLinetypeHandle();
    snapshot.extensionDictionaryHandle = line.xDictHandle;
    snapshot.reactorCount = line.dwgReactorCount();
    snapshot.extensionDictionaryFlag = line.dwgXDictionaryFlag();
    snapshot.commonLinkTailValidated = line.hasDwgCommonLinkTail();
    snapshot.reactorHandles = line.reactorHandles;
    snapshot.extendedData.reserve(line.extData.size());
    candidate->retainedEvidenceBytes += itemBytes + reactorBytes;
    for (const auto &value : line.extData) {
      if (!value) {
        failDwgIsoReaderCandidateEvidence();
        return;
      }
      std::size_t payloadBytes = 0u;
      if (!value->estimateRetainedPayloadBytes(
              MaxIsoCandidateEvidenceBytes -
                  candidate->retainedEvidenceBytes,
              payloadBytes) ||
          payloadBytes > MaxIsoCandidateEvidenceBytes -
                             candidate->retainedEvidenceBytes) {
        failDwgIsoReaderCandidateEvidence();
        return;
      }
      candidate->retainedEvidenceBytes += payloadBytes;
      DwgIsoReaderCandidateRequest::EedItem item;
      if (!projectDwgIsoCandidateEed(*value, item)) {
        failDwgIsoReaderCandidateEvidence();
        return;
      }
      snapshot.extendedData.push_back(std::move(item));
    }
    candidate->lineCaptured = true;
  } catch (...) {
    failDwgIsoReaderCandidateEvidence();
  }
}

bool dwgReader::requestDwgIsoReaderCandidateFrames(
    const DwgIsoReaderCandidateRequest::FrameHandles &handles) noexcept {
  if (version != DRW::AC1024 || m_dwgIsoReaderCandidate != nullptr)
    return false;
  for (std::size_t i = 0; i < handles.size(); ++i) {
    if (handles[i] == 0u || handles[i] == DRW::NoHandle)
      return false;
    for (std::size_t j = 0; j < i; ++j) {
      if (handles[i] == handles[j])
        return false;
    }
  }
  try {
    auto candidate = std::make_unique<DwgIsoReaderCandidate>();
    candidate->requestedHandles = handles;
    m_dwgIsoReaderCandidate = std::move(candidate);
    return true;
  } catch (...) {
    return false;
  }
}

void dwgReader::captureDwgIsoReaderCandidateFrames(
    dwgBuffer *dbuf) noexcept {
  DwgIsoReaderCandidate *const candidate = m_dwgIsoReaderCandidate.get();
  if (candidate == nullptr || candidate->complete || candidate->captureFailed)
    return;
  const std::size_t frameByteLimit =
      m_isoCandidateTestFrameByteLimit == 0u
          ? MaxIsoCandidateFrameBytes
          : std::min(m_isoCandidateTestFrameByteLimit,
                     MaxIsoCandidateFrameBytes);
  const std::size_t aggregateByteLimit =
      m_isoCandidateTestAggregateByteLimit == 0u
          ? MaxIsoCandidateAggregateBytes
          : std::min(m_isoCandidateTestAggregateByteLimit,
                     MaxIsoCandidateAggregateBytes);
  const auto discardCandidate =
      [candidate](DwgIsoCandidateCaptureFailure failure =
                      DwgIsoCandidateCaptureFailure::Other) noexcept {
    for (DwgIsoCandidateFrame &frame : candidate->frames)
      frame = {};
    candidate->retainedBodyBytes = 0u;
    candidate->captureFailure = failure;
    candidate->complete = false;
    candidate->captureFailed = true;
  };
  if (version != DRW::AC1024 || dbuf == nullptr ||
      m_dwgSourceFrameLedger.empty() ||
      m_dwgFrameCoverageStatus != DRW_DwgFrameCoverageStatus::InProgress) {
    discardCandidate();
    return;
  }

  try {
    std::array<DwgIsoCandidateFrame,
               static_cast<std::size_t>(DwgIsoCandidateFrameKind::Count)>
        captured{};
    // Match each handle to the resolved type expected by its selected slot.
    static constexpr std::array<
        std::int16_t,
        static_cast<std::size_t>(DwgIsoCandidateFrameKind::Count)>
        expectedResolvedTypes{{
            dwgType::LINE,
            DRW::DwgBlockRecordObjectType,
            DRW::DwgBlockControlObjectType,
            DRW::DwgAppIdObjectType,
            DRW::DwgAppIdControlObjectType,
            DRW::DwgLayerObjectType,
            DRW::DwgLayerControlObjectType,
        }};
    std::size_t retainedBytes = 0u;
    for (std::size_t i = 0; i < candidate->requestedHandles.size(); ++i) {
      const std::uint32_t handle = candidate->requestedHandles[i];
      const auto objectIt = ObjectMap.find(handle);
      const auto sourceIt = m_dwgSourceFrameIndexes.find(handle);
      if (objectIt == ObjectMap.end() ||
          sourceIt == m_dwgSourceFrameIndexes.end() ||
          sourceIt->second >= m_dwgSourceFrameLedger.size()) {
        discardCandidate();
        return;
      }
      const objHandle &object = objectIt->second;
      const DRW_DwgFrameCoverageEntry &source =
          m_dwgSourceFrameLedger[sourceIt->second];
      if (object.handle != handle || source.m_handle != handle ||
          object.loc != source.m_sourceOffset ||
          object.sourceOrdinal != source.m_sourceMapOrdinal ||
          object.sourceOffsetSpace != source.m_sourceOffsetSpace ||
          source.m_sourceOffsetSpace !=
              DRW_DwgFrameOffsetSpace::DecodedBuffer) {
        discardCandidate();
        return;
      }

      dwgBuffer sizeProbe = dbuf->forkIndependent();
      if (!sizeProbe.setPosition(source.m_sourceOffset)) {
        discardCandidate();
        return;
      }
      const std::int32_t encodedBodyBytes = sizeProbe.getModularShort();
      const std::uint64_t encodedHandleBits = sizeProbe.getUModularChar();
      const std::uint64_t bodyStart = sizeProbe.getPosition();
      if (!sizeProbe.isGood() || encodedBodyBytes < 0 ||
          encodedHandleBits > std::numeric_limits<std::uint32_t>::max() ||
          bodyStart > dbuf->size() ||
          static_cast<std::uint64_t>(encodedBodyBytes) >
              dbuf->size() - bodyStart ||
          dbuf->size() - bodyStart -
                  static_cast<std::uint64_t>(encodedBodyBytes) <
              sizeof(std::uint16_t)) {
        discardCandidate();
        return;
      }
      const std::size_t bodyBytes =
          static_cast<std::size_t>(encodedBodyBytes);
      if (!isoCandidateFrameWithinLimit(bodyBytes, frameByteLimit)) {
        candidate->captureFailureBodyBytes = bodyBytes;
        discardCandidate(DwgIsoCandidateCaptureFailure::FrameLimit);
        return;
      }
      if (!isoCandidateAggregateWithinLimit(bodyBytes, retainedBytes,
                                            aggregateByteLimit)) {
        candidate->captureFailureBodyBytes = bodyBytes;
        discardCandidate(DwgIsoCandidateCaptureFailure::AggregateLimit);
        return;
      }

      ++candidate->frameReadCount;
      candidate->frameReadBodyBytes += bodyBytes;
      DwgObjectFrame frame;
      dwgBuffer frameProbe = dbuf->forkIndependent();
      if (!frame.readAt(frameProbe, version, source.m_sourceOffset) ||
          frame.body().size() != bodyBytes ||
          frame.handleStreamBitSize() != encodedHandleBits ||
          frame.objectDataBitSize() + frame.handleStreamBitSize() !=
              bodyBytes * 8u) {
        discardCandidate();
        return;
      }
      dwgBuffer body(frame.body().data(), frame.body().size(), &decoder);
      const std::uint16_t encodedType = body.getObjType(version);
      if (!body.isGood()) {
        discardCandidate();
        return;
      }
      std::uint16_t resolvedType = encodedType;
      const auto classIt = classesmap.find(encodedType);
      if (classIt != classesmap.end() && classIt->second != nullptr &&
          classIt->second->dwgType > 0 &&
          classIt->second->dwgType <=
              std::numeric_limits<std::uint16_t>::max()) {
        resolvedType = static_cast<std::uint16_t>(classIt->second->dwgType);
      }
      if (resolvedType != static_cast<std::uint16_t>(expectedResolvedTypes[i])) {
        discardCandidate();
        return;
      }

      DwgIsoCandidateFrame &receipt = captured[i];
      receipt.handle = handle;
      receipt.sourceOffset = source.m_sourceOffset;
      receipt.sourceOrdinal = source.m_sourceMapOrdinal;
      receipt.offsetSpace = source.m_sourceOffsetSpace;
      receipt.encodedType = encodedType;
      receipt.resolvedType = resolvedType;
      receipt.objectDataBitSize = frame.objectDataBitSize();
      receipt.handleStreamBitSize = frame.handleStreamBitSize();
      receipt.body = std::move(frame.body());
      retainedBytes += bodyBytes;
    }
    candidate->frames = std::move(captured);
    candidate->retainedBodyBytes = retainedBytes;
    candidate->complete = true;
  } catch (...) {
    discardCandidate();
  }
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
  if (!readCompleted) {
    clearDwgIsoReaderCandidateFrames();
  }
  try {
    finalizeDwgFrameCoverage(intfa, readCompleted);
  } catch (...) {
    if (m_dwgFrameCoverageStatus != DRW_DwgFrameCoverageStatus::NotAvailable) {
      m_dwgFrameCoverageIntegrityViolation = true;
      m_dwgFrameCoverageStatus = DRW_DwgFrameCoverageStatus::FinalizedPartial;
      m_dwgFrameCoveragePublished = true;
    }
  }
  if (readCompleted &&
      m_dwgFrameCoverageStatus == DRW_DwgFrameCoverageStatus::FinalizedComplete &&
      !m_dwgFrameCoverageIntegrityViolation)
    deliverDwgIsoReaderCandidateFrames(intfa);
  else
    clearDwgIsoReaderCandidateFrames();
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

struct DwgTableDescriptor {
  std::int16_t controlType;
  std::int16_t recordType;
  const char *controlReceiptName;
};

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
constexpr DwgTableDescriptor kBlockTable{DRW::DwgBlockControlObjectType,
                                         DRW::DwgBlockRecordObjectType,
                                         "BLOCK_CONTROL"};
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

bool isSpaceBlockRecordName(const std::string &name) {
  return isModelSpaceBlockRecordName(name) ||
         isPaperSpaceBlockRecordName(name);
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

// helper function to cleanup pointers in Look Up Tables
template <typename T>
void mapCleanUp(std::unordered_map<std::uint32_t, T *> &table) {
  for (auto &item : table)
    delete item.second;
}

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

// Minimal concrete entity whose only job is to run DRW_Entity's
// class-agnostic common-prologue parser (handle/EED/graphData/layer/…).
// Raw-net custom entities (STDPART2D, AEC_*) are emitted byte-for-byte by
// makeRawEntity and never parsed, so their proxyGraphics is empty; this host
// lets us lift the cached graphData bytes without modelling the unknown
// class body.  parseDwg runs only the common DATA prologue (it does NOT read
// the handle stream), which is exactly the section that carries graphData.
struct ProxyHostEntity : public DRW_Entity {
  void applyExtrusion() override {}
  bool parseDwg(DRW::Version v, dwgBuffer *b, std::uint32_t bsz = 0) override {
    return DRW_Entity::parseDwg(v, b, nullptr, bsz) && b != nullptr &&
           b->isGood();
  }
  bool hasOwnerHandle() const noexcept { return ownerHandle; }
  // R2000 and R2004 store the handle tail after the object-data bits. Read
  // its owner on an independent cursor so an incomplete tail cannot be
  // mistaken for an erased owner record during the recovery sweep.
  bool readLegacyOwnerHandle(dwgBuffer &buffer, std::uint32_t &owner) const {
    const std::uint64_t totalBits =
        static_cast<std::uint64_t>(buffer.size()) * 8u;
    if (!ownerHandle || objSize == 0 || objSize >= totalBits ||
        !buffer.setPosition(objSize >> 3))
      return false;
    buffer.setBitPos(static_cast<std::uint8_t>(objSize & 7u));
    if (!buffer.isGood())
      return false;
    const dwgHandle value = buffer.getOffsetHandle(handle);
    if (!buffer.isGood())
      return false;
    owner = value.ref;
    return true;
  }
};

// The R2007 dynamic-block parameter/grip range has no typed body parser,
// but each record still has the standard entity prologue and handle tail.
// Validate both before publishing its raw bytes for same-version replay.
struct RawEntityShell final : public DRW_Entity {
  void applyExtrusion() override {}
  bool parseDwg(DRW::Version v, dwgBuffer *b, std::uint32_t bsz = 0) override {
    return DRW_Entity::parseDwg(v, b, nullptr, bsz) &&
           DRW_Entity::parseDwgEntHandle(v, b);
  }
};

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

// Fixed opaque OBJECTS records still require the standard header and
// handle tail. Preserve only records that satisfy both framing contracts.
struct RawObjectShell final : public DRW_TableEntry {
  bool parseDwg(DRW::Version v, dwgBuffer *b, std::uint32_t bsz = 0) override {
    if (b == nullptr)
      return false;
    dwgBuffer strings = b->forkIndependent();
    return DRW_TableEntry::parseDwg(v, b, v > DRW::AC1018 ? &strings : nullptr,
                                    bsz) &&
           DRW_TableEntry::parseDwgCommonHandleData(v, b);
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

// Inspect only the selected single physical EED chunk, independently of the
// live parser cursor. The caller supplies the same CRC-checked LINE frame.
// No item payload is allocated or interpreted and no source cursor is moved.
bool singleLineEedAppId(dwgBuffer &source, std::uint64_t endBit,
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

bool readEedBytes(dwgBuffer &buffer, std::uint64_t endBit, std::uint8_t *data,
                  std::size_t size) {
  std::uint64_t bits = 0;
  if (!dwgSafety::multiply(static_cast<std::uint64_t>(size), 8, bits) ||
      !eedHasBits(buffer, endBit, bits))
    return false;
  return size == 0 || (buffer.getBytes(data, size) && buffer.isGood());
}

} // namespace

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

bool dwgReader::reservePendingPolylineOwnerMapForOneMore(
    std::size_t stagedAdditionalBytes) noexcept {
  std::size_t bucketBytesBefore = 0u;
  if (!polylineOwnerMapBucketBytes(bucketBytesBefore) ||
      bucketBytesBefore > m_polylineStagingBytes ||
      !dwgReaderDetail::fitsByteBudget(
          m_polylineStagingBytes, stagedAdditionalBytes,
          dwgSafety::MaxPolylineStagingBytes)) {
    return false;
  }
  const std::size_t availableBucketBytes =
      dwgSafety::MaxPolylineStagingBytes - m_polylineStagingBytes -
      stagedAdditionalBytes;
  std::size_t addedBucketBytes = 0u;
  const bool reserved =
      dwgReaderDetail::reserveUnorderedMapForOneMoreWithinBudget(
          m_pendingPolylineStates,
          static_cast<std::size_t>(dwgSafety::MaxOwnedObjectCount),
          availableBucketBytes, availableBucketBytes, addedBucketBytes);
  if (addedBucketBytes <=
      (std::numeric_limits<std::size_t>::max)() - m_polylineStagingBytes) {
    m_polylineStagingBytes += addedBucketBytes;
  } else {
    m_polylineStagingBytes = (std::numeric_limits<std::size_t>::max)();
    m_dwgFrameCoverageIntegrityViolation = true;
  }
  std::size_t bucketBytesAfter = 0u;
  if (!polylineOwnerMapBucketBytes(bucketBytesAfter) ||
      bucketBytesAfter < bucketBytesBefore ||
      bucketBytesAfter - bucketBytesBefore != addedBucketBytes) {
    m_dwgFrameCoverageIntegrityViolation = true;
    return false;
  }
  if (!reserved || !dwgReaderDetail::fitsByteBudget(
                       m_polylineStagingBytes, stagedAdditionalBytes,
                       dwgSafety::MaxPolylineStagingBytes)) {
    if (m_polylineStagingBytes > dwgSafety::MaxPolylineStagingBytes)
      m_dwgFrameCoverageIntegrityViolation = true;
    return false;
  }
  return true;
}

bool dwgReader::reserveOrphanPolylineOwnerMapForOneMore(
    std::size_t stagedAdditionalBytes) noexcept {
  std::size_t bucketBytesBefore = 0u;
  if (!polylineOwnerMapBucketBytes(bucketBytesBefore) ||
      bucketBytesBefore > m_polylineStagingBytes ||
      !dwgReaderDetail::fitsByteBudget(
          m_polylineStagingBytes, stagedAdditionalBytes,
          dwgSafety::MaxPolylineStagingBytes)) {
    return false;
  }
  const std::size_t availableBucketBytes =
      dwgSafety::MaxPolylineStagingBytes - m_polylineStagingBytes -
      stagedAdditionalBytes;
  std::size_t addedBucketBytes = 0u;
  const bool reserved =
      dwgReaderDetail::reserveUnorderedMapForOneMoreWithinBudget(
          m_orphanPolylineVertexStates,
          static_cast<std::size_t>(dwgSafety::MaxOwnedObjectCount),
          availableBucketBytes, availableBucketBytes, addedBucketBytes);
  if (addedBucketBytes <=
      (std::numeric_limits<std::size_t>::max)() - m_polylineStagingBytes) {
    m_polylineStagingBytes += addedBucketBytes;
  } else {
    m_polylineStagingBytes = (std::numeric_limits<std::size_t>::max)();
    m_dwgFrameCoverageIntegrityViolation = true;
  }
  std::size_t bucketBytesAfter = 0u;
  if (!polylineOwnerMapBucketBytes(bucketBytesAfter) ||
      bucketBytesAfter < bucketBytesBefore ||
      bucketBytesAfter - bucketBytesBefore != addedBucketBytes) {
    m_dwgFrameCoverageIntegrityViolation = true;
    return false;
  }
  if (!reserved || !dwgReaderDetail::fitsByteBudget(
                       m_polylineStagingBytes, stagedAdditionalBytes,
                       dwgSafety::MaxPolylineStagingBytes)) {
    if (m_polylineStagingBytes > dwgSafety::MaxPolylineStagingBytes)
      m_dwgFrameCoverageIntegrityViolation = true;
    return false;
  }
  return true;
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
  const auto reject = [this, insertHandle, &discoveredHandles]() {
    terminalizeInsertGroup(insertHandle,
                           DwgInsertTerminalReason::MalformedGroup);
    for (const std::uint32_t handle : discoveredHandles)
      (void)quarantineMappedDwgSourceFrame(handle);
    return DwgMappedEntityOutcome::Rejected;
  };

  try {
    discoveredHandles.reserve(insert.attribHandles.size() + 1u);
    std::vector<std::uint32_t> declaredAttributeHandles;
    declaredAttributeHandles.reserve(insert.attribHandles.size());
    std::unordered_set<std::uint32_t> declaredAttributes;
    declaredAttributes.reserve(insert.attribHandles.size());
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
      discoveredHandles.push_back(handle);
      DwgFrameClassification classification;
      if (!classifyDwgSourceFrame(dbuf, sourceIt->second, classification) ||
          classification.route != DwgFrameClassification::Route::Entity ||
          classification.resolvedType != dwgType::ATTRIB) {
        return reject();
      }
    }

    const std::uint32_t sequenceHandle = insert.seqendH.ref;
    if (sequenceHandle != DRW::NoHandle) {
      if (declaredAttributes.find(sequenceHandle) != declaredAttributes.end()) {
        return reject();
      }
      const auto sourceIt = ObjectMap.find(sequenceHandle);
      if (sourceIt != ObjectMap.end()) {
        discoveredHandles.push_back(sequenceHandle);
        DwgFrameClassification classification;
        if (!classifyDwgSourceFrame(dbuf, sourceIt->second, classification) ||
            classification.route != DwgFrameClassification::Route::Entity ||
            classification.resolvedType != dwgType::SEQEND) {
          return reject();
        }
      }
    }

    const DwgMappedEntityOutcome parentOutcome =
        stagePendingInsert(std::move(insert), publication, intfa);
    if (parentOutcome == DwgMappedEntityOutcome::Rejected)
      return reject();
    if (parentOutcome == DwgMappedEntityOutcome::CommittedCompound) {
      // A declared child frame still in ObjectMap would duplicate an
      // already committed child-first sequence.
      return discoveredHandles.empty() ? parentOutcome : reject();
    }

    const auto stageMappedChild = [this, dbuf, &intfa,
                                   offsetSpace](DwgFrameMapLease &lease) {
      DwgFrameMapLease *const previousLease = m_activeEntityFrameLease;
      m_activeEntityFrameLease = nullptr;
      bool frameFailure = false;
      bool read = false;
      try {
        read =
            readMappedDwgEntity(dbuf, lease, intfa, &frameFailure, offsetSpace);
      } catch (...) {
        read = false;
        frameFailure = true;
      }
      m_activeEntityFrameLease = previousLease;
      return read && !frameFailure;
    };
    const auto restoreUnstagedLease = [this](DwgFrameMapLease &lease) {
      if (lease.isDetached())
        (void)restoreDwgSourceFrame(lease);
    };
    const auto stageDeclaredChild =
        [this, dbuf, &stageMappedChild,
         &restoreUnstagedLease](std::uint32_t handle) {
          const auto sourceIt = ObjectMap.find(handle);
          if (sourceIt == ObjectMap.end())
            return true;
          DwgFrameClassification classification;
          if (!classifyDwgSourceFrame(dbuf, sourceIt->second, classification)) {
            return false;
          }
          DwgFrameMapLease lease;
          if (!detachDwgSourceFrame(ObjectMap, sourceIt, lease))
            return false;
          lease.classification.emplace(std::move(classification));
          if (stageMappedChild(lease))
            return true;
          restoreUnstagedLease(lease);
          return false;
        };

    // The INSERT handle list defines ATTRIB order. The set above is only
    // for duplicate detection; iterating it would reorder the callback.
    for (const std::uint32_t declared : declaredAttributeHandles) {
      if (!stageDeclaredChild(declared))
        return reject();
    }
    if (sequenceHandle != DRW::NoHandle &&
        !stageDeclaredChild(sequenceHandle)) {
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
  const auto quarantineDiscovered = [this, &discoveredHandles]() {
    for (const std::uint32_t handle : discoveredHandles)
      (void)quarantineMappedDwgSourceFrame(handle);
  };
  const auto reject = [this, insertHandle, &quarantineDiscovered]() {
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
          !isVertexType(classification.resolvedType)) {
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
          classification.resolvedType != dwgType::SEQEND) {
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

    const auto stageMappedChild = [this, dbuf, &intfa,
                                   offsetSpace](DwgFrameMapLease &lease) {
      DwgFrameMapLease *const previousLease = m_activeEntityFrameLease;
      m_activeEntityFrameLease = nullptr;
      bool frameFailure = false;
      bool read = false;
      try {
        read =
            readMappedDwgEntity(dbuf, lease, intfa, &frameFailure, offsetSpace);
      } catch (...) {
        read = false;
        frameFailure = true;
      }
      m_activeEntityFrameLease = previousLease;
      return read && !frameFailure;
    };
    const auto restoreUnstagedLease = [this](DwgFrameMapLease &lease) {
      if (lease.isDetached())
        (void)restoreDwgSourceFrame(lease);
    };
    const auto stageDeclaredChild =
        [this, dbuf, &stageMappedChild,
         &restoreUnstagedLease](std::uint32_t handle) {
          const auto sourceIt = ObjectMap.find(handle);
          if (sourceIt == ObjectMap.end())
            return true;
          DwgFrameClassification classification;
          if (!classifyDwgSourceFrame(dbuf, sourceIt->second, classification)) {
            return false;
          }
          DwgFrameMapLease lease;
          if (!detachDwgSourceFrame(ObjectMap, sourceIt, lease))
            return false;
          lease.classification.emplace(std::move(classification));
          if (stageMappedChild(lease))
            return true;
          restoreUnstagedLease(lease);
          return false;
        };

    for (const std::uint32_t declared : declaredVertexHandles) {
      if (!stageDeclaredChild(declared))
        return reject();
    }
    if (!stageDeclaredChild(sequenceHandle))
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
  const auto quarantineDiscovered = [this, &discoveredHandles]() {
    for (const std::uint32_t handle : discoveredHandles)
      (void)quarantineMappedDwgSourceFrame(handle);
  };
  const auto reject = [this, parentHandle, &restoreLinks,
                       &quarantineDiscovered]() {
    restoreLinks();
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
  std::size_t sourceCount = 0;
  std::uint64_t bodyByteCount = 0;
  const auto chargeFrame = [this, &sourceCount,
                            &bodyByteCount](const DwgStagedFrame &frame) {
    if (!validateStagedFrame(frame) || !frame.lease.has_value() ||
        sourceCount == std::numeric_limits<std::size_t>::max()) {
      return false;
    }
    const std::uint64_t frameBytes =
        frame.lease->classification.has_value()
            ? frame.lease->classification->bodyByteSize
            : frame.lease->bodyByteSize;
    std::uint64_t total = 0;
    if (!dwgSafety::add(bodyByteCount, frameBytes, total))
      return false;
    bodyByteCount = total;
    ++sourceCount;
    return true;
  };
  if (!chargeFrame(pending.frame)) {
    releasePreparedMarkers();
    return DwgMappedEntityOutcome::Rejected;
  }
  for (const StagedVertexState *vertex : prepared.orderedVertices) {
    if (vertex == nullptr || !chargeFrame(vertex->frame)) {
      releasePreparedMarkers();
      return DwgMappedEntityOutcome::Rejected;
    }
  }
  if (prepared.sequenceEnd == nullptr ||
      !chargeFrame(prepared.sequenceEnd->frame) ||
      !transaction.reserveAdmission(sourceCount, sourceCount + 1u,
                                    bodyByteCount)) {
    releasePreparedMarkers();
    return DwgMappedEntityOutcome::Rejected;
  }
  struct TransferredFrame {
    DwgStagedFrame *frame{nullptr};
    DwgSourceFrameId source;
  };
  std::vector<TransferredFrame> transferred;
  try {
    transferred.reserve(sourceCount);
  } catch (...) {
    releasePreparedMarkers();
    return DwgMappedEntityOutcome::Rejected;
  }
  const std::size_t eventStart = transaction.output().size();
  const auto rollback = [&]() {
    transaction.output().truncate(eventStart);
    bool restored = true;
    for (auto it = transferred.rbegin(); it != transferred.rend(); ++it) {
      DwgFrameMapLease restoredLease;
      if (it->frame == nullptr ||
          !transaction.releaseLast(it->source, restoredLease)) {
        restored = false;
        continue;
      }
      it->frame->lease.emplace(std::move(restoredLease));
    }
    releasePreparedMarkers();
    return restored;
  };
  const auto queueFrame = [this, &transaction, &output,
                           &transferred](DwgStagedFrame &frame) {
    if (!validateStagedFrame(frame) || !frame.lease.has_value())
      return false;
    const DwgSourceFrameId source = frame.lease->source;
    if (frame.publication.has_value()) {
      if (!output.appendFramePublication(*this, *frame.publication))
        return false;
    } else {
      auto sourceScope = output.bindSource(source);
      if (!output.appendFrameCompletion())
        return false;
    }
    if (!transaction.adopt(*frame.lease))
      return false;
    transferred.push_back({&frame, source});
    return true;
  };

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
    committed = queueFrame(pending.frame);
    for (StagedVertexState *vertex : prepared.orderedVertices)
      committed = committed && queueFrame(vertex->frame);
    committed = committed && queueFrame(prepared.sequenceEnd->frame);
  } catch (...) {
    committed = false;
  }
  if (!committed) {
    (void)rollback();
    return DwgMappedEntityOutcome::Rejected;
  }

  for (const TransferredFrame &frame : transferred) {
    frame.frame->lease.reset();
    frame.frame->publication.reset();
  }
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
  std::size_t sourceCount = 0;
  std::uint64_t bodyByteCount = 0;
  const auto chargeFrame = [this, &sourceCount,
                            &bodyByteCount](const DwgStagedFrame &frame) {
    if (!validateStagedFrame(frame) || !frame.lease.has_value() ||
        sourceCount == std::numeric_limits<std::size_t>::max()) {
      return false;
    }
    const std::uint64_t frameBytes =
        frame.lease->classification.has_value()
            ? frame.lease->classification->bodyByteSize
            : frame.lease->bodyByteSize;
    std::uint64_t total = 0;
    if (!dwgSafety::add(bodyByteCount, frameBytes, total))
      return false;
    bodyByteCount = total;
    ++sourceCount;
    return true;
  };
  if (!chargeFrame(pending.frame)) {
    releasePreparedMarkers();
    return DwgMappedEntityOutcome::Rejected;
  }
  for (const StagedAttribState *attribute : prepared.orderedAttributes) {
    if (attribute == nullptr || !chargeFrame(attribute->frame)) {
      releasePreparedMarkers();
      return DwgMappedEntityOutcome::Rejected;
    }
  }
  if ((prepared.sequenceEnd != nullptr &&
       !chargeFrame(prepared.sequenceEnd->frame)) ||
      !transaction.reserveAdmission(sourceCount,
                                    sourceCount + (pending.table ? 3u : 1u),
                                    bodyByteCount)) {
    releasePreparedMarkers();
    return DwgMappedEntityOutcome::Rejected;
  }
  struct TransferredFrame {
    DwgStagedFrame *frame{nullptr};
    DwgSourceFrameId source;
  };
  std::vector<TransferredFrame> transferred;
  try {
    transferred.reserve(sourceCount);
  } catch (...) {
    releasePreparedMarkers();
    return DwgMappedEntityOutcome::Rejected;
  }
  const std::size_t eventStart = transaction.output().size();
  const auto rollback = [&]() {
    transaction.output().truncate(eventStart);
    bool restored = true;
    for (auto it = transferred.rbegin(); it != transferred.rend(); ++it) {
      DwgFrameMapLease restoredLease;
      if (it->frame == nullptr ||
          !transaction.releaseLast(it->source, restoredLease)) {
        restored = false;
        continue;
      }
      it->frame->lease.emplace(std::move(restoredLease));
    }
    releasePreparedMarkers();
    return restored;
  };
  const auto queueFrame = [this, &transaction, &output,
                           &transferred](DwgStagedFrame &frame) {
    if (!validateStagedFrame(frame) || !frame.lease.has_value())
      return false;
    const DwgSourceFrameId source = frame.lease->source;
    if (frame.publication.has_value()) {
      if (!output.appendFramePublication(*this, *frame.publication))
        return false;
    } else {
      auto sourceScope = output.bindSource(source);
      if (!output.appendFrameCompletion())
        return false;
    }
    if (!transaction.adopt(*frame.lease))
      return false;
    transferred.push_back({&frame, source});
    return true;
  };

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
    committed = queueFrame(pending.frame);
    for (StagedAttribState *attribute : prepared.orderedAttributes)
      committed = committed && queueFrame(attribute->frame);
    if (prepared.sequenceEnd != nullptr)
      committed = committed && queueFrame(prepared.sequenceEnd->frame);
  } catch (...) {
    committed = false;
  }
  if (!committed) {
    (void)rollback();
    return DwgMappedEntityOutcome::Rejected;
  }

  for (const TransferredFrame &frame : transferred) {
    frame.frame->lease.reset();
    frame.frame->publication.reset();
  }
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

/*********** objects ************************/
/**
 * Reads all the object referenced in the object map section of the DWG file
 * (using their object file offsets)
 */
bool dwgReader::readDwgTables(DRW_Header &hdr, dwgBuffer *dbuf,
                              DwgIntegrityAddressSpace offsetSpace) {
  DRW_DBG("\ndwgReader::readDwgTables start\n");
  // Capture the explicitly selected ISO candidate while all seven requested
  // frames are still in ObjectMap. This table phase extracts and removes its
  // controls and records before readDwgBlocks begins.
  captureDwgIsoReaderCandidateFrames(dbuf);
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
    captureDwgIsoReaderCandidateControl(
        DwgIsoCandidateFrameKind::LayerControl, oc, layControl);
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
    captureDwgIsoReaderCandidateControl(
        DwgIsoCandidateFrameKind::BlockControl, oc, blockControl);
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
    captureDwgIsoReaderCandidateControl(
        DwgIsoCandidateFrameKind::AppIdControl, oc, appIdControl);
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
  captureDwgIsoReaderCandidateTableEvidence();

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

bool dwgReader::publishDeferredTableFramePublications(DRW_Interface &intfa) {
  for (const DRW_DwgFramePublication &publication :
       m_deferredTableFramePublications) {
    if (!publishDwgFramePublication(intfa, publication))
      return false;
  }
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
            ObjectMap.find(entityHandle) == ObjectMap.end() ||
            !ownedHandles.insert(entityHandle).second) {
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
    for (const std::uint32_t handle : bkr->entMap) {
      if (handle == DRW::NoHandle || !handles.insert(handle).second) {
        restoreState();
        return false;
      }
      const auto sourceIt = ObjectMap.find(handle);
      if (sourceIt == ObjectMap.end()) {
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

void dwgReader::linkDataStorage(DRW_Entity &entity) {
  if (version <= DRW::AC1024 || entity.hasDsData == 0)
    return;

  // Linking is normally called once during entity traversal.  Keep the
  // operation idempotent for callers that replay the traversal, rather than
  // turning a second visit into a duplicate-record claim.
  if (entity.hasDataStorageRecord)
    return;

  const bool hasExplicitKey = !entity.dataStorageHandleKey.empty();
  const bool hasExplicitHandle = entity.dataStorageHandle != DRW::NoHandle;

  struct Candidate {
    std::size_t sectionIndex = 0;
    std::size_t recordIndex = 0;
    const DRW_DataStorageRecord *record = nullptr;
  };
  std::vector<Candidate> candidates;

  for (std::size_t sectionIndex = 0;
       sectionIndex < m_dataStorageSections.size(); ++sectionIndex) {
    const DRW_DataStorageSection &section = m_dataStorageSections[sectionIndex];
    if (section.m_version != DRW::UNKNOWNV && section.m_version != version)
      continue;

    const DRW_DataStorageRecord *byKey = nullptr;
    const DRW_DataStorageRecord *byHandle = nullptr;
    if (hasExplicitKey)
      byKey = section.findRecordByHandleKey(entity.dataStorageHandleKey);
    if (hasExplicitHandle)
      byHandle = section.findRecordByHandle(entity.dataStorageHandle);

    // An encoded lexical key and an encoded numeric handle are two views
    // of one identity.  They must agree; never use one to repair the
    // other or silently fall through to a different section.
    if (hasExplicitKey && hasExplicitHandle) {
      if (byKey == nullptr || byHandle == nullptr || byKey != byHandle)
        continue;
      candidates.push_back(
          {sectionIndex,
           static_cast<std::size_t>(byKey - section.records.data()), byKey});
      continue;
    }

    const DRW_DataStorageRecord *record = nullptr;
    if (hasExplicitKey)
      record = byKey;
    else if (hasExplicitHandle)
      record = byHandle;
    else if (entity.handle != DRW::NoHandle)
      record = section.findRecordByHandle(entity.handle);
    if (record == nullptr)
      continue;

    candidates.push_back(
        {sectionIndex,
         static_cast<std::size_t>(record - section.records.data()), record});
  }

  // There must be one section identity and one preferred record.  This is
  // deliberately checked before mutating the entity or link accounting.
  if (candidates.size() != 1u) {
    ++m_dataStorageLinkFailures;
    return;
  }

  const Candidate &candidate = candidates.front();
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

  case DwgMappedEntityOutcome::Rejected:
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
        if (duplicateChild &&
            !ownership.markInvalid(
                parentHandle, ownershipRetainedBytes,
                dwgSafety::MaxPolylineStagingBytes)) {
          return false;
        }

        for (const std::uint32_t child : sortedChildren) {
          if (child == DRW::NoHandle) {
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
        if (sequenceEnd == DRW::NoHandle) {
          if (!ownership.markInvalid(
                  parentHandle, ownershipRetainedBytes,
                  dwgSafety::MaxPolylineStagingBytes)) {
            return false;
          }
        } else {
          const bool sequenceEndAlreadyDeclared = std::binary_search(
              sortedChildren.begin(), sortedChildren.end(), sequenceEnd);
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
    return false;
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

/**
 * Reads a dwg drawing entity (dwg object entity) given its offset in the file
 */
bool dwgReader::addMLinePreviewCharge(std::size_t& total, std::size_t count,
                                     std::size_t width) noexcept {
  if (width != 0u && count > std::numeric_limits<std::size_t>::max() / width)
    return false;
  const auto bytes = count * width;
  if (bytes > std::numeric_limits<std::size_t>::max() - total)
    return false;
  total += bytes;
  return true;
}

// A preview never consumes a map entry, publishes an OBJECTS frame, or
// changes record-level failure accounting. It is deliberately narrower than
// general MLINESTYLE parsing; unsupported or malformed sources return null.
std::shared_ptr<const DRW_MLineStyle> dwgReader::probeMLineStylePreview(
    dwgBuffer *source, std::uint32_t entityHandle, std::uint32_t styleHandle,
    std::uint8_t expectedElements) noexcept {
  constexpr std::size_t kMaxAttempts = 4096u;
  constexpr std::size_t kMaxMisses = 512u;
  constexpr std::int32_t kMaxFrameBytes = 16384;
  if (m_mlineStylePreviewAttempts >= kMaxAttempts)
    return {};
  ++m_mlineStylePreviewAttempts;
  bool missed = false;
  const auto miss = [&]() noexcept {
    if (missed) return true;
    missed = true;
    if (m_mlineStylePreviewMisses >= kMaxMisses) return false;
    ++m_mlineStylePreviewMisses;
    return true;
  };
  const auto unavailable = [&]() noexcept -> std::shared_ptr<const DRW_MLineStyle> {
    (void)miss();
    return {};
  };
  if (source == nullptr || (version != DRW::AC1018 && version != DRW::AC1021 && version != DRW::AC1024
          && version != DRW::AC1027 && version != DRW::AC1032)
      || !styleHandle || styleHandle == DRW::NoHandle || styleHandle == entityHandle
      || expectedElements == 0u)
    return unavailable();
  try {
    const auto first = ObjectMap.find(styleHandle);
    const auto deferred = objObjectMap.find(styleHandle);
    if ((first == ObjectMap.end()) == (deferred == objObjectMap.end()))
      return unavailable();
    const objHandle &object = first != ObjectMap.end() ? first->second : deferred->second;
    if (object.handle != styleHandle) return unavailable();
    auto sizeProbe = source->forkIndependent();
    if (!sizeProbe.setPosition(object.loc)) return unavailable();
    const auto size = sizeProbe.getModularShort();
    if (!sizeProbe.isGood() || size <= 0 || size > kMaxFrameBytes) return unavailable();
    auto probe = source->forkIndependent();
    DwgFrameClassification classification;
    DwgObjectFrame frame;
    if (!classifyDwgSourceFrame(&probe, object, classification)
        || classification.route != DwgFrameClassification::Route::Object
        || classification.resolvedType != dwgObjType::MLINESTYLE
        || !frame.readAt(probe, version, object.loc)) return unavailable();

    // A cache hit never substitutes for classification, a fresh frame CRC,
    // or a byte-for-byte comparison. No cache is used for file-backed or
    // other streams without a stable contiguous backing allocation.
    const auto *backing = source->backingMemoryIdentity();
    const auto byteCodePage = decoder.byteCodePageSelection();
    const auto *byteName = byteCodePage.selectedName ? byteCodePage.selectedName : "";
    // Selected AC1032 profiles have either two non-null hard pointers or
    // five non-null hard pointers sharing one linetype. Recheck each distinct
    // target on every hit.
    // A null is unavailable here; its wire meaning is not decided by this
    // preview profile. No output or complete R2018 graph is implied.
    const auto validAc1032Ltype = [&](const DRW_MLineStyle& style) {
      if (version != DRW::AC1032) return true;
      constexpr std::size_t kMaxLtypeChecks = 1024u;
      if (!backing || backing != m_mlinePreviewTablesBacking
          || source->size() != m_mlinePreviewTablesSize
          || m_mlinePreviewLtypeChecks >= kMaxLtypeChecks
          || (style.elements.size() != 2u && style.elements.size() != 5u)
          || style.getLinetypeHandleSpans().size() != style.elements.size()) return false;
      ++m_mlinePreviewLtypeChecks;
      std::array<std::uint32_t, 5> targets{{0u, 0u, 0u, 0u, 0u}};
      const auto targetCount = style.elements.size();
      for (std::size_t i = 0; i < targetCount; ++i) {
        const auto& span = style.getLinetypeHandleSpans()[i];
        if (!span.m_parseComplete || span.m_version != version
            || span.m_rawHandleCode != DRW::DwgHardPointer
            || span.m_startBit > frame.body().size() * 8u
            || span.m_bitSize > frame.body().size() * 8u - span.m_startBit)
          return false;
        dwgBuffer handles(frame.body().data(), frame.body().size(), &decoder);
        if (!handles.setPosition(span.m_startBit / 8u)) return false;
        handles.setBitPos(static_cast<std::uint8_t>(span.m_startBit % 8u));
        const auto handle = handles.getHandle();
        if (!handles.isGood() || handle.rawCode != DRW::DwgHardPointer
            || handle.ref64 == 0u || handle.ref64 != handle.ref
            || handle.ref != style.elements[i].linetypeHandle
            || handles.getPosition() * 8u + handles.getBitPos()
                != span.m_startBit + span.m_bitSize) return false;
        targets[i] = handle.ref;
      }
      const bool distinct = targets[0] != targets[1];
      if (targetCount == 5u
          && !std::all_of(targets.begin() + 1, targets.end(),
                          [&](std::uint32_t value) { return value == targets[0]; }))
        return false;
      const bool requireControl = distinct || targetCount == 5u;
      const auto& control = m_mlinePreviewLtypeControl;
      if (requireControl) {
        if (!control.handle || control.frame.empty() || control.slots.size() < 2u
            || control.slots.size() != control.roles.size()
            || control.offset > source->size()
            || control.frame.size() > source->size() - control.offset)
          return false;
        auto controlProbe = source->forkIndependent();
        DwgObjectFrame controlFrame;
        if (!controlProbe.setPosition(control.offset)) return false;
        const auto controlSize = controlProbe.getModularShort();
        if (!controlProbe.isGood() || controlSize <= 0 || controlSize > 16384
            || !controlFrame.readAt(controlProbe, version, control.offset)
            || controlProbe.getPosition() < control.offset
            || controlProbe.getPosition() - control.offset != control.frame.size()
            || !std::equal(control.frame.begin(), control.frame.end(),
                           backing + control.offset)) return false;
        dwgBuffer controlType(controlFrame.body().data(), controlFrame.body().size(), &decoder);
        dwgBuffer controlBody(controlFrame.body().data(), controlFrame.body().size(), &decoder);
        DRW_ObjControl observedControl;
        if (controlType.getObjType(version) != DRW::DwgLTypeControlObjectType
            || !controlType.isGood()
            || !observedControl.parseDwg(version, &controlBody, controlFrame.bodyBitSize())
            || !controlBody.isGood() || observedControl.handle != control.handle
            || observedControl.orderedHandleSlots != control.slots
            || observedControl.orderedHandleRoles != control.roles) return false;
        const auto counted = control.slots.size() - 2u;
        // The ordinary table parser stores 32-bit member handles. Walk the
        // physical H stream as well so an overwide handle cannot alias a
        // captured member after truncation. This proof deliberately supports
        // only the observed root-control profile without reactor or xdict
        // tails; other profiles remain unavailable to this preview.
        if (observedControl.reactorCount() != 0
            || observedControl.extensionDictionaryFlag() != 1u) return false;
        const auto controlStart = static_cast<std::uint64_t>(controlFrame.objectDataBitSize());
        const auto controlEnd = static_cast<std::uint64_t>(controlFrame.body().size()) * 8u;
        if (controlStart > controlEnd) return false;
        dwgBuffer controlHandles(controlFrame.body().data(), controlFrame.body().size(), &decoder);
        if (!controlHandles.setPosition(controlStart / 8u)) return false;
        controlHandles.setBitPos(static_cast<std::uint8_t>(controlStart % 8u));
        const auto rootOwner = controlHandles.getHandle();
        if (!controlHandles.isGood()
            || rootOwner.rawCode != DRW::DwgSoftPointer
            || rootOwner.ref64 != 0u) return false;
        for (std::size_t i = 0u; i < control.slots.size(); ++i) {
          const auto member = controlHandles.getHandle();
          const auto expectedRole = i < counted ? DRW::DwgSoftOwnership
                                                : DRW::DwgHardOwnership;
          if (!controlHandles.isGood() || member.rawCode != expectedRole
              || member.rawCode != control.roles[i]
              || member.ref64 != control.slots[i]
              || member.ref != control.slots[i]) return false;
        }
        const auto controlCursor = static_cast<std::uint64_t>(controlHandles.getPosition()) * 8u
            + controlHandles.getBitPos();
        if (controlCursor > controlEnd || controlEnd - controlCursor > 7u) return false;
        for (std::size_t index = 0; index < targetCount; ++index) {
          const auto target = targets[index];
          std::size_t occurrences = 0u;
          for (std::size_t i = 0u; i < control.slots.size(); ++i) {
            if (control.slots[i] != target) continue;
            if (i >= counted || control.roles[i] != DRW::DwgSoftOwnership) return false;
            ++occurrences;
          }
          if (occurrences != 1u) return false;
        }
      }
      for (std::size_t i = 0u; i < targetCount; ++i) {
        if (i != 0u && targets[i] == targets[0]) continue;
        if (i != 0u) {
          if (m_mlinePreviewLtypeChecks >= kMaxLtypeChecks) return false;
          ++m_mlinePreviewLtypeChecks;
        }
        const auto target = targets[i];
        const auto table = ltypemap.find(target);
        const auto sourceIndex = m_dwgSourceFrameIndexes.find(target);
        if (table == ltypemap.end() || !table->second
            || table->second->handle != target || table->second->name.empty()
            || sourceIndex == m_dwgSourceFrameIndexes.end()
            || sourceIndex->second >= m_dwgSourceFrameLedger.size()) return false;
        const auto admitted = m_mlinePreviewLtypeSources.find(target);
        if (admitted == m_mlinePreviewLtypeSources.end()) return false;
        const auto& row = m_dwgSourceFrameLedger[sourceIndex->second];
        if (row.m_handle != target
            || row.m_sourceOffsetSpace != DRW_DwgFrameOffsetSpace::DecodedBuffer
            || row.m_disposition != DRW_DwgFrameDisposition::Published
            || row.m_publicationCount != 1u) return false;
        auto targetProbe = source->forkIndependent();
        if (!targetProbe.setPosition(row.m_sourceOffset)) return false;
        const auto targetSize = targetProbe.getModularShort();
        if (!targetProbe.isGood() || targetSize <= 0 || targetSize > kMaxFrameBytes)
          return false;
        DwgObjectFrame targetFrame;
        if (!targetFrame.readAt(targetProbe, version, row.m_sourceOffset)) return false;
        const auto targetEnd = targetProbe.getPosition();
        if (targetEnd < row.m_sourceOffset
            || targetEnd - row.m_sourceOffset != admitted->second.size()
            || !std::equal(admitted->second.begin(), admitted->second.end(),
                           backing + row.m_sourceOffset)) return false;
        dwgBuffer type(targetFrame.body().data(), targetFrame.body().size(), &decoder);
        if (type.getObjType(version) != DRW::DwgLTypeObjectType || !type.isGood())
          return false;
        dwgBuffer targetBody(targetFrame.body().data(), targetFrame.body().size(), &decoder);
        DRW_LType observed;
        if (!observed.parseDwg(version, &targetBody, targetFrame.bodyBitSize())
            || !targetBody.isGood() || observed.handle != target
            || observed.name != table->second->name) return false;
        if (requireControl) {
          const auto ownerBit = static_cast<std::uint64_t>(targetFrame.objectDataBitSize());
          if (ownerBit > targetFrame.body().size() * 8u) return false;
          dwgBuffer owner(targetFrame.body().data(), targetFrame.body().size(), &decoder);
          if (!owner.setPosition(ownerBit / 8u)) return false;
          owner.setBitPos(static_cast<std::uint8_t>(ownerBit % 8u));
          const auto reference = owner.getHandle();
          if (!owner.isGood() || reference.rawCode != DRW::DwgSoftPointer
              || reference.ref64 != control.handle || reference.ref != control.handle
              || observed.parentHandle != control.handle
              || table->second->parentHandle != control.handle) return false;
        }
      }
      return true;
    };
    const auto found = m_mlineStylePreviewCache.find(styleHandle);
    if (backing && found != m_mlineStylePreviewCache.end()) {
      const auto &saved = found->second;
      if (saved.backing == backing && saved.sourceSize == source->size()
          && saved.offset == object.loc && saved.sourceVersion == version
          && saved.bodyBits == frame.bodyBitSize()
          && saved.objectBits == frame.objectDataBitSize()
          && saved.elementCount == expectedElements
          && saved.codePage == decoder.codePageView()
          && saved.byteCodePageKind == byteCodePage.kind && saved.byteCodePage == byteName
          && saved.body == frame.body() && saved.style)
        return validAc1032Ltype(*saved.style) ? saved.style : unavailable();
    }
    if (!miss()) return {};
    auto style = std::make_shared<DRW_MLineStyle>();
    dwgBuffer body(frame.body().data(), frame.body().size(), &decoder);
    if (!style->parseDwg(version, &body, frame.bodyBitSize()) || !body.isGood()
        || style->handle != styleHandle || style->name.empty() || style->name.size() > 256u
        || style->description.size() > 256u || style->elements.size() != expectedElements
        || !style->extData.empty() || !style->appData.empty()
        || style->reactorHandles.size() > 16u) return {};
    for (const auto &element : style->elements) {
      if (element.colorName.size() > 256u || element.colorBookName.size() > 256u
          || element.linetype.size() > 256u) return {};
    }
    if (!validAc1032Ltype(*style)) return {};
    parseAttribs(style.get());

    // Reserve a conservative cumulative charge before the snapshot can
    // escape into a journal event. It is not refunded when a cache entry is
    // replaced: an earlier event may still own the displaced snapshot. The
    // fixed allowance covers the maximum cached frame and snapshot/cache
    // metadata. Journal event allocations are excluded; the block journal
    // has its own event limit. String capacities overcount short-string data.
    // appData and extData elements were rejected above. DXF-only retained
    // leases must be absent, while DXF masks and all DWG-owned vectors are
    // included even when their current version normally leaves them empty.
    constexpr std::size_t kMaxAccountedBytes = 32u * 1024u * 1024u;
    constexpr std::size_t kFixedAllowance = static_cast<std::size_t>(kMaxFrameBytes) + 1024u;
    std::size_t charge = sizeof(DRW_MLineStyle) + kFixedAllowance;
    const auto addArray = [&charge](std::size_t count, std::size_t size) noexcept {
      return addMLinePreviewCharge(charge,count,size);
    };
    const auto addString = [&charge](const std::string &value) noexcept {
      return addMLinePreviewCharge(charge,value.capacity(),1u)
          && addMLinePreviewCharge(charge,1u,1u);
    };
    if (!addArray(style->elements.capacity(),sizeof(DRW_MLineElement))
        || !addArray(style->reactorHandles.capacity(),sizeof(std::uint32_t))
        || !addArray(style->extData.capacity(),sizeof(DRW_Variant*))
        || !addArray(style->pendingAppIdResolutions.capacity(),sizeof(DRW_TableEntry::PendingHandleRef))
        || !addArray(style->pendingLayerRefResolutions.capacity(),sizeof(DRW_TableEntry::PendingHandleRef))
        || !addArray(style->dxfElementFieldMasks.capacity(),sizeof(std::uint8_t))
        || !addArray(style->getLinetypeHandleSpans().capacity(),sizeof(DRW_DwgSubrecordRange))
        || style->m_dxfRetainedStringLease
        || !addArray(decoder.codePageView().size(),2u)
        || !addArray(std::char_traits<char>::length(byteName),2u)
        || !addString(style->name) || !addString(style->description)
        || !addString(style->fillColorName) || !addString(style->fillColorBookName)) return {};
    for (const auto &element : style->elements)
      if (!addString(element.colorName) || !addString(element.colorBookName)
          || !addString(element.linetype)) return {};
    for (const auto &span : style->getLinetypeHandleSpans())
      if (!addString(span.m_name)) return {};
    if (m_mlineStylePreviewAccountedBytes > kMaxAccountedBytes
        || charge > kMaxAccountedBytes - m_mlineStylePreviewAccountedBytes) return {};
    m_mlineStylePreviewAccountedBytes += charge;
    if (backing) {
      // A cache allocation failure must not change a valid preview.
      try {
        MLinePreviewCacheEntry entry;
        entry.backing=backing; entry.sourceSize=source->size(); entry.offset=object.loc;
        entry.sourceVersion=version; entry.bodyBits=frame.bodyBitSize();
        entry.objectBits=frame.objectDataBitSize(); entry.elementCount=expectedElements;
        entry.codePage=decoder.codePageView(); entry.byteCodePage=byteName;
        entry.byteCodePageKind=byteCodePage.kind; entry.body=frame.body(); entry.style=style;
        const auto existing = m_mlineStylePreviewCache.find(styleHandle);
        if (existing == m_mlineStylePreviewCache.end())
          m_mlineStylePreviewCache.emplace(styleHandle, std::move(entry));
        else
          existing->second = std::move(entry);
      } catch (...) {}
    }
    return style;
  } catch (...) { return unavailable(); }

}

bool dwgReader::readDwgEntity(dwgBuffer *dbuf, objHandle &obj,
                              DRW_Interface &intfa, bool *frameFailure,
                              DwgIntegrityAddressSpace offsetSpace) {
  DwgImmediateEntityOutput output(*this, intfa);
  return readDwgEntityWithOutput(dbuf, obj, intfa, output, frameFailure,
                                 offsetSpace);
}

bool dwgReader::readDwgEntityWithOutput(dwgBuffer *dbuf, objHandle &obj,
                                        DRW_Interface &intfa,
                                        DwgEntityOutput &output,
                                        bool *frameFailure,
                                        DwgIntegrityAddressSpace offsetSpace) {
  bool ret = true;
  m_currentEntityFailurePhase = DwgEntityFailurePhase::None;
  expectedParsedEntityHandle = obj.handle;
  parsedEntityHandleMismatch = false;
  parsedEntityOwnerMismatch = false;
  if (frameFailure)
    *frameFailure = false;

  if (dbuf == nullptr) {
    recordObjectFrameFailure(obj, offsetSpace);
    recordEntityFailure(obj, -1, DwgEntityFailurePhase::Frame);
    if (frameFailure)
      *frameFailure = true;
    return false;
  }

  nextEntLink = prevEntLink = 0; // set to 0 to skip unimplemented entities
  nextEntLinkImplicit = false;
  try {
    DwgObjectFrame frame;
    if (!frame.readAt(*dbuf, version, obj.loc)) {
      recordObjectFrameFailure(obj, offsetSpace);
      recordEntityFailure(obj, -1, DwgEntityFailurePhase::Frame);
      if (frameFailure)
        *frameFailure = true;
      DRW_DBG(" Warning: readDwgEntity, invalid object frame\n");
      return false;
    }
    const std::uint32_t bs = frame.bodyBitSize();
    auto &tmpByteStr = frame.body();
    const std::size_t size = tmpByteStr.size();
    dwgBuffer buff(tmpByteStr.data(), size, &decoder);
    std::int16_t oType = buff.getObjType(version);
    if (!buff.isGood()) {
      recordObjectFrameFailure(obj, offsetSpace);
      recordEntityFailure(obj, -1, DwgEntityFailurePhase::Frame);
      if (frameFailure)
        *frameFailure = true;
      DRW_DBG(" Warning: readDwgEntity, missing object type\n");
      return false;
    }
    const std::int16_t encodedType = oType;
    buff.resetPosition();
    auto makeRawEntity = [&](int rawType, const DRW_Class *cls = nullptr,
                             bool hasDataStorage = false,
                             std::uint32_t parentHandle = DRW::NoHandle,
                             const DRW_Entity *commonEntity = nullptr,
                             bool typedPeer = true,
                             const std::vector<std::uint8_t> *rawFrame =
                                 nullptr) {
      DRW_UnsupportedObject raw;
      raw.m_version = version;
      raw.m_objectType = rawType;
      raw.m_handle = obj.handle;
      // A BLOCK_RECORD walk can establish reachability without proving the
      // entity's common owner link. Keep those facts separate below.
      raw.m_parentHandle = DRW::NoHandle;
      if (commonEntity != nullptr) {
        raw.setCommonLinkEvidence(drwDwgCommonLinkEvidenceForLinks(
            commonEntity->hasDwgCommonLinkTail(), commonEntity->parentHandle,
            commonEntity->reactorHandles, commonEntity->dwgReactorCount(),
            commonEntity->xDictHandle));
        if (raw.m_commonLinkEvidence != DRW_DwgCommonLinkEvidence::Unknown) {
          raw.m_parentHandle = commonEntity->parentHandle;
          raw.m_reactorHandles = commonEntity->reactorHandles;
          raw.m_xDictHandle = commonEntity->xDictHandle;
          raw.m_numReactors = commonEntity->dwgReactorCount();
          raw.m_xDictFlag = commonEntity->dwgXDictionaryFlag();
        }
      }
      raw.m_blockOwnerHandle = rawBlockEntityOwner != DRW::NoHandle
                                   ? rawBlockEntityOwner
                                   : parentHandle;
      raw.m_bodyBitSize = bs;
      raw.m_objectOffset = obj.loc;
      raw.m_objectSize = static_cast<std::uint32_t>(size);
      raw.m_isEntity = true;
      raw.m_isCustomClass = cls != nullptr;
      raw.m_hasDataStorage = hasDataStorage;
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
      raw.m_rawBytes = rawFrame != nullptr ? *rawFrame : tmpByteStr;
      if (m_activeEntityFrameCapture != nullptr &&
          m_activeEntityFrameCapture->publication.m_handle == obj.handle) {
        DRW_DwgFramePublication &publication =
            m_activeEntityFrameCapture->publication;
        publication.setCommonLinkEvidence(raw.m_commonLinkEvidence);
        publication.m_parentHandle = raw.m_parentHandle;
        publication.m_reactorHandles = raw.m_reactorHandles;
        publication.m_xDictHandle = raw.m_xDictHandle;
        publication.m_numReactors = raw.m_numReactors;
        publication.m_xDictFlag = raw.m_xDictFlag;
        m_activeEntityFrameCapture->rawViewIssued = true;
        m_activeEntityFrameCapture->rawViewHasTypedPeer =
            m_activeEntityFrameCapture->rawViewHasTypedPeer || typedPeer;
      }
      return raw;
    };
    auto deferObject = [&](const objHandle &candidate) {
      if (m_activeEntityFrameLease != nullptr) {
        DwgFrameMapLease &activeLease = *m_activeEntityFrameLease;
        if (!activeLease.isDetached() ||
            activeLease.object.handle != candidate.handle ||
            activeLease.source.handle != candidate.handle) {
          ret = false;
          return reportDwgFrameTransitionFailure(activeLease.source,
                                                 activeLease.object.loc, true);
        }
        if (!deferDetachedDwgSourceFrame(activeLease, objObjectMap)) {
          DRW_DBG("duplicate deferred object handle: ");
          DRW_DBGH(candidate.handle);
          DRW_DBG("\n");
          ret = false;
          return false;
        }
        if (m_activeMappedEntityOutcome != nullptr) {
          *m_activeMappedEntityOutcome = DwgMappedEntityOutcome::DeferredObject;
        }
        return true;
      }
      DwgSourceFrameLease lease;
      lease.object = candidate;
      lease.source = sourceFrameId(candidate);
      lease.hasCoverage =
          m_dwgFrameCoverageStatus != DRW_DwgFrameCoverageStatus::NotAvailable;
      if (!deferDwgSourceFrame(lease, objObjectMap)) {
        DRW_DBG("duplicate deferred object handle: ");
        DRW_DBGH(candidate.handle);
        DRW_DBG("\n");
        ret = false;
        return false;
      }
      return true;
    };
    // WIPEOUT and DBCOLOR use fixed DWG types above 499. Other values in
    // that range are file-local CLASSES ordinals and must be resolved before
    // dispatch.
    const DRW_Class *resolvedClass = nullptr;
    const bool fixedEntityShell =
        version >= DRW::AC1021 &&
        DRW_UnsupportedObject::isFixedEntityShellType(oType);
    const bool fixedObjectShell =
        version >= DRW::AC1021 &&
        DRW_UnsupportedObject::isFixedObjectShellType(oType);
    if (oType > dwgObjType::PROXY_OBJECT && !dwgObjType::isFixedObject(oType) &&
        !fixedEntityShell && !fixedObjectShell && oType != dwgType::WIPEOUT) {
      auto it = classesmap.find(oType);
      if (it == classesmap.end()) { // preserve unknown custom objects
        if (expectedBlockEntityOwner == DRW::NoHandle &&
            !(rejectOwnedEntityInSweep && version > DRW::AC1015)) {
          // Without an entity owner, preserve it as an opaque OBJECTS
          // record; a known block owner is handled by the raw entity
          // path below.
          DRW_DBG("Class ");
          DRW_DBG(oType);
          DRW_DBG("not found, defer handle: ");
          DRW_DBG(obj.handle);
          DRW_DBG("\n");
          obj.type = oType;
          return deferObject(obj);
        }
      } else {
        DRW_Class *cl = it->second;
        resolvedClass = cl;
        if (cl->dwgType != 0)
          oType = cl->dwgType;
      }
    }

    // Fixed OBJECTS records are not entity candidates. Defer them before the
    // entity owner probe and before dispatch, including fixed codes above the
    // custom-class range such as BLOCKREPRESENTATION.
    if (dwgObjType::isFixedObject(oType) || fixedObjectShell) {
      obj.type = oType;
      if (!deferObject(obj))
        return false;
      return true;
    }

    // CLASSES item_class_id 0x1F3 identifies an OBJECTS record. Defer it
    // before the entity owner probe: object owners commonly point to the
    // named-object dictionary and must not be mistaken for stray entities.
    if (resolvedClass != nullptr && resolvedClass->entityFlag == 0
        && oType != dwgType::GEOPOSITIONMARKER) {
      obj.type = oType;
      if (!deferObject(obj))
        return false;
      return true;
    }

    // Typed entities validate their owner in entryParse(). Opaque/custom
    // entities have no typed parser, so probe the common entity header and
    // handle stream on an independent cursor. This keeps a valid raw body
    // lossless without publishing it under the wrong BLOCK_RECORD or outside
    // its owner block.
    if (expectedBlockEntityOwner != DRW::NoHandle || ownerlessSpaceWalk ||
        (rejectOwnedEntityInSweep && version > DRW::AC1015)) {
      ProxyHostEntity ownerProbe;
      dwgBuffer ownerBuffer = buff.forkIndependent();
      const bool compoundChild =
          oType == dwgType::ATTRIB || oType == dwgType::SEQEND ||
          oType == dwgType::VERTEX_2D || oType == dwgType::VERTEX_3D ||
          oType == dwgType::VERTEX_MESH || oType == dwgType::VERTEX_PFACE ||
          oType == dwgType::VERTEX_PFACE_FACE;
      if (!compoundChild) {
        const bool parsedCommon =
            ownerProbe.parseDwg(version, &ownerBuffer, bs);
        // R2004 has no independent handle-stream offset after an opaque
        // entity body. Later versions expose the boundary through the
        // object-size/string-stream metadata and can be checked exactly.
        const bool parsedHandles =
            parsedCommon && version > DRW::AC1018 &&
            ownerProbe.parseDwgEntHandle(version, &ownerBuffer) &&
            ownerBuffer.isGood();
        const DwgEntityFailurePhase ownerProbeFailurePhase =
            !parsedCommon ? DwgEntityFailurePhase::TypedBody
                          : (version > DRW::AC1018 && !parsedHandles
                                 ? DwgEntityFailurePhase::CommonHandles
                                 : DwgEntityFailurePhase::Identity);
        if (ownerlessSpaceWalk) {
          const bool ownerMismatch = ownerProbe.hasOwnerHandle();
          const bool identityMismatch =
              expectedParsedEntityHandle != DRW::NoHandle &&
              ownerProbe.handle != expectedParsedEntityHandle;
          if (identityMismatch)
            parsedEntityHandleMismatch = true;
          if (identityMismatch || ownerMismatch) {
            parsedEntityOwnerMismatch = ownerMismatch;
            m_currentEntityFailurePhase = ownerProbeFailurePhase;
            recordObjectFrameFailure(obj, offsetSpace);
            recordEntityFailure(obj, oType, m_currentEntityFailurePhase,
                                DRW::NoHandle, identityMismatch,
                                ownerMismatch);
            if (frameFailure)
              *frameFailure = true;
            return false;
          }
        } else if (expectedBlockEntityOwner != DRW::NoHandle) {
          const bool ownerMismatch =
              !ownerProbe.hasOwnerHandle() ||
              (version > DRW::AC1018 &&
               (!parsedHandles ||
                ownerProbe.parentHandle != expectedBlockEntityOwner));
          const bool identityMismatch =
              expectedParsedEntityHandle != DRW::NoHandle &&
              ownerProbe.handle != expectedParsedEntityHandle;
          if (!parsedCommon || identityMismatch || ownerMismatch) {
            parsedEntityOwnerMismatch = true;
            m_currentEntityFailurePhase = ownerProbeFailurePhase;
            recordObjectFrameFailure(obj, offsetSpace);
            recordEntityFailure(obj, oType, m_currentEntityFailurePhase,
                                DRW::NoHandle, identityMismatch,
                                ownerMismatch);
            if (frameFailure)
              *frameFailure = true;
            return false;
          }
        } else if (parsedCommon && ownerProbe.hasOwnerHandle()) {
          if (rejectOwnedEntityInSweep && ownerProbe.hasOwnerHandle()) {
            // A non-null owner is only safe to publish from the
            // corresponding BLOCK_RECORD walk. The ownership list is
            // authoritative for R2004+; a stale or missing block
            // record must not turn an owned entity into a top-level
            // callback during the recovery sweep.
            std::uint32_t owner = DRW::NoHandle;
            bool ownerKnown = false;
            if (version > DRW::AC1018) {
              ownerKnown = parsedHandles;
              owner = ownerProbe.parentHandle;
            } else {
              dwgBuffer handleBuffer = buff.forkIndependent();
              ownerKnown = ownerProbe.readLegacyOwnerHandle(handleBuffer, owner);
            }
            const bool missingOwnerRecord = ownerKnown &&
                blockRecordmap.find(owner) == blockRecordmap.end();
            if (missingOwnerRecord) {
              if (m_orphanedEntityRejections !=
                  std::numeric_limits<std::uint64_t>::max())
                ++m_orphanedEntityRejections;
              recordOrphanedEntity(obj, owner, offsetSpace);
            } else {
              parsedEntityOwnerMismatch = true;
            }
            m_currentEntityFailurePhase = DwgEntityFailurePhase::Identity;
            recordEntityFailure(obj, oType, m_currentEntityFailurePhase,
                                DRW::NoHandle, parsedEntityHandleMismatch,
                                parsedEntityOwnerMismatch,
                                missingOwnerRecord
                                    ? owner
                                    : static_cast<std::uint32_t>(DRW::NoHandle));
            return false;
          }
        }
      }
    }

    DwgEntityFramePublicationCapture framePublication;
    framePublication.publication.m_version = version;
    framePublication.publication.m_handle = obj.handle;
    framePublication.publication.m_sourceOffset = obj.loc;
    framePublication.publication.m_sourceMapOrdinal = obj.sourceOrdinal;
    framePublication.publication.m_sourceOffsetSpace = obj.sourceOffsetSpace;
    framePublication.publication.m_hasSourceLocation = true;
    framePublication.publication.m_encodedType = encodedType;
    framePublication.publication.m_resolvedType = oType;
    framePublication.publication.m_isEntity = true;
    framePublication.publication.m_isCustomClass = resolvedClass != nullptr;
    if (resolvedClass != nullptr) {
      framePublication.publication.m_recordName = resolvedClass->recName;
      framePublication.publication.m_className = resolvedClass->className;
    }
    m_activeEntityFrameCapture = &framePublication;
    bool framePublicationPublished = false;
    bool compoundFrameHandled = false;
    bool incompleteEntity = false;
    class ProxyOutputSink final : public DRW_ProxyGraphicSink {
    public:
      ProxyOutputSink(DwgEntityOutput &output,
                      std::uint32_t sourceHostHandle) noexcept
          : m_output(output), m_sourceHostHandle(sourceHostHandle) {}

      bool addArc(const DRW_Arc &value) override {
        try {
          m_output.appendValue(value, &DRW_Interface::addArc);
          return true;
        } catch (...) {
          return false;
        }
      }
      bool addCircle(const DRW_Circle &value) override {
        try {
          m_output.appendValue(value, &DRW_Interface::addCircle);
          return true;
        } catch (...) {
          return false;
        }
      }
      bool addEllipse(const DRW_Ellipse &value) override {
        try {
          m_output.appendValue(value, &DRW_Interface::addEllipse);
          return true;
        } catch (...) {
          return false;
        }
      }
      bool addLWPolyline(const DRW_LWPolyline &value) override {
        try {
          m_output.appendValue(value, &DRW_Interface::addLWPolyline);
          return true;
        } catch (...) {
          return false;
        }
      }
      bool addMesh(const DRW_Mesh &value) override {
        try {
          m_output.appendValue(value, &DRW_Interface::addMesh);
          return true;
        } catch (...) {
          return false;
        }
      }
      bool addPolyline(const DRW_Polyline &value) override {
        try {
          m_output.appendValue(value, &DRW_Interface::addPolyline);
          return true;
        } catch (...) {
          return false;
        }
      }
      bool addText(const DRW_Text &value) override {
        try {
          m_output.appendValue(value, &DRW_Interface::addText);
          return true;
        } catch (...) {
          return false;
        }
      }

      bool setSubentityMarker(std::uint32_t marker) override {
        try {
          return m_output.appendProxySubentityMarker(m_sourceHostHandle,
                                                     marker);
        } catch (...) {
          return false;
        }
      }

    private:
      DwgEntityOutput &m_output;
      std::uint32_t m_sourceHostHandle;
    };
    const auto decodeProxyGraphics =
        [this, &output](const DRW_Entity &host,
                        std::size_t carrierAndReceiptEventCount) {
          if (host.proxyGraphics.empty())
            return true;

          const DRW_ProxyGraphicDecodeResult preflight =
              DRW_ProxyGraphicDecoder::inspect(host.proxyGraphics);
          switch (preflight.stopReason) {
          case DRW_ProxyGraphicStopReason::Complete:
          case DRW_ProxyGraphicStopReason::ShortHeader:
          case DRW_ProxyGraphicStopReason::InvalidChunkSize:
          case DRW_ProxyGraphicStopReason::TruncatedChunk:
            break;
          default:
            return false;
          }

          if (m_activeBlockTransaction != nullptr) {
            const std::size_t requiredEventCount =
                preflight.recognizedPrimitiveChunkCount +
                preflight.subentityMarkerCount +
                carrierAndReceiptEventCount;
            // The block walker has already reserved the standard
            // semantic-event plus receipt budget for this source.
            if (requiredEventCount > 3u &&
                !m_activeBlockTransaction->reserveAdmission(
                    0u, requiredEventCount - 3u, 0u)) {
              return false;
            }
          }

          ProxyOutputSink sink(output, host.handle);
          const DRW_ProxyGraphicDecodeResult decoded =
              DRW_ProxyGraphicDecoder::decode(host.proxyGraphics, version, sink,
                                              host, m_layerNameOrder,
                                              m_ltypeNameOrder);
          if (decoded.unresolvedResourceReferenceCount != 0u) {
            DRW_DBG("proxy graphics unresolved layer/linetype references=");
            DRW_DBG(decoded.unresolvedResourceReferenceCount);
            DRW_DBG("; retained the record with rendering fallback\n");
          }
          if (decoded.unhandledSubentityMarkerCount != 0u) {
            DRW_DBG("proxy graphics unhandled subentity markers=");
            DRW_DBG(decoded.unhandledSubentityMarkerCount);
            DRW_DBG("\n");
            return false;
          }
          switch (decoded.stopReason) {
          case DRW_ProxyGraphicStopReason::Complete:
          case DRW_ProxyGraphicStopReason::ShortHeader:
          case DRW_ProxyGraphicStopReason::InvalidChunkSize:
          case DRW_ProxyGraphicStopReason::TruncatedChunk:
            break;
          default:
            return false;
          }
          if (decoded.emittedPrimitiveCount >
              preflight.recognizedPrimitiveChunkCount) {
            return false;
          }
          if (decoded.emittedPrimitiveCount >
              std::numeric_limits<std::size_t>::max() -
                  m_decodedProxyPrimitives) {
            return false;
          }
          m_decodedProxyPrimitives += decoded.emittedPrimitiveCount;
          return true;
        };
    const auto materializeCurrentFramePublication =
        [&framePublication](DRW_DwgFramePublication &publication) {
          if (!framePublication.typedViewParsed &&
              !framePublication.rawViewIssued)
            return false;
          publication = framePublication.publication;
          publication.m_carrier =
              framePublication.rawViewIssued
                  ? (framePublication.rawViewHasTypedPeer
                         ? DRW_DwgFramePublication::Carrier::TypedAndRaw
                         : DRW_DwgFramePublication::Carrier::Raw)
                  : DRW_DwgFramePublication::Carrier::Typed;
          return true;
        };
    obj.type = oType;
    if (fixedEntityShell) {
      RawEntityShell shell;
      if (entryParse(shell, buff, bs, ret)) {
        DRW_UnsupportedObject raw =
            makeRawEntity(oType, nullptr, shell.hasDataStorageBinaryData(),
                          shell.parentHandle, &shell, false);
        raw.m_recordName = DRW_UnsupportedObject::fixedEntityShellName(oType);
        framePublication.publication.m_recordName = raw.m_recordName;
        output.appendValue(raw, &DRW_Interface::addUnsupportedObject);
      }
    }
    if (!fixedEntityShell)
      switch (oType) {
      case dwgType::TEXT: {
        DRW_Text e;
        if (entryParse(e, buff, bs, ret)) {
          diagnoseTextStyleReference(e.styleH, obj, offsetSpace);
          e.style = findTableName(DRW::STYLE, e.styleH.ref);
          output.appendValue(e, &DRW_Interface::addText);
        }
        break;
      }
      case dwgType::ATTRIB: {
        auto a = std::make_shared<DRW_Attrib>();
        bool localRet = true;
        entryParse(*a, buff, bs, localRet);
        const std::uint32_t ownerH = a->parentHandle;
        if (m_activeEntityFrameLease != nullptr) {
          compoundFrameHandled = true;
          if (!localRet) {
            if (ownerH != DRW::NoHandle) {
              abandonPendingInsertState(ownerH);
              terminalizeOrphanAttribOwner(ownerH);
            }
            ret = false;
            break;
          }
          a->style = findTableName(DRW::STYLE, a->styleH.ref);
          if (!a->m_r2018OuterAnnotativeData.empty())
            a->m_r2018OuterAnnotativeAppIdName =
                findAppIdName(a->m_r2018OuterAnnotativeAppHandle);
          DRW_DwgFramePublication attribPublication;
          if (!materializeCurrentFramePublication(attribPublication)) {
            ret = false;
            break;
          }
          const DwgMappedEntityOutcome outcome =
              stagePendingAttribute(std::move(a), attribPublication, intfa);
          ret = outcome != DwgMappedEntityOutcome::Rejected;
          if (!ret)
            parsedEntityOwnerMismatch = true;
          if (m_activeMappedEntityOutcome != nullptr)
            *m_activeMappedEntityOutcome = outcome;
          break;
        }
        // INSERT-owned attributes require a detached HANDLE-map frame.
        // Direct reader calls have no source ownership to stage, so they
        // cannot establish a second compound state machine.
        ret = false;
        break;
      }
      case dwgType::ATTDEF: {
        auto a = std::make_shared<DRW_Attdef>();
        bool localRet = true;
        entryParse(*a, buff, bs, localRet);
        if (localRet) {
          a->style = findTableName(DRW::STYLE, a->styleH.ref);
          if (!a->m_r2018OuterAnnotativeData.empty())
            a->m_r2018OuterAnnotativeAppIdName =
                findAppIdName(a->m_r2018OuterAnnotativeAppHandle);
          // ATTDEF belongs to its BLOCK definition, not to an INSERT's
          // trailing ATTRIB sequence. Routing it through the latter
          // turns valid block text into an orphan and drops it at EOF.
          output.appendValue(*a, &DRW_Interface::addAttDef);
        } else {
          DRW_DBG("[attdef parse failed, handle ");
          DRW_DBG(obj.handle);
          DRW_DBG("]\n");
        }
        ret = localRet;
        break;
      }
      case dwgType::SEQEND: {
        DRW_SeqEnd sequenceEnd;
        if (m_activeEntityFrameLease != nullptr) {
          compoundFrameHandled = true;
          if (m_consumedSeqEndHandles.find(obj.handle) !=
                  m_consumedSeqEndHandles.end() ||
              !entryParse(sequenceEnd, buff, bs, ret)) {
            if (sequenceEnd.parentHandle != DRW::NoHandle)
              abandonPendingInsertState(sequenceEnd.parentHandle);
            ret = false;
            break;
          }
          DRW_DwgFramePublication sequencePublication;
          if (!materializeCurrentFramePublication(sequencePublication)) {
            ret = false;
            break;
          }
          const DwgMappedEntityOutcome outcome = stagePendingSeqEnd(
              obj.handle, sequenceEnd.parentHandle, sequencePublication, intfa);
          ret = outcome != DwgMappedEntityOutcome::Rejected;
          if (!ret)
            parsedEntityOwnerMismatch = true;
          if (!ret) {
            try {
              m_invalidSeqEndHandles.insert(obj.handle);
            } catch (...) {
              // The frame is already rejected; duplicate suppression
              // is best effort when tracking it runs out of memory.
            }
          }
          if (m_activeMappedEntityOutcome != nullptr)
            *m_activeMappedEntityOutcome = outcome;
          break;
        }
        // A SEQEND has no standalone entity meaning. The owning INSERT
        // or POLYLINE must stage it from a bounded source frame.
        ret = false;
        break;
      }
      case dwgType::INSERT:
      case dwgType::MINSERT: {
        DRW_Insert e;
        if (m_activeEntityFrameLease != nullptr) {
          compoundFrameHandled = true;
          if (!entryParse(e, buff, bs, ret)) {
            terminalizeOrphanAttribOwner(obj.handle);
            ret = false;
            break;
          }
          if (m_danglingBlockRecords.find(e.blockRecH.ref) !=
              m_danglingBlockRecords.end()) {
            parsedEntityOwnerMismatch = true;
            m_currentEntityFailurePhase = DwgEntityFailurePhase::Identity;
            recordErasedBlockReference(obj, e.blockRecH.ref, offsetSpace);
            terminalizeOrphanAttribOwner(e.handle);
            ret = false;
            break;
          }
          // Preserve tolerant delivery; diagnostic rows record the selected
          // source defect independently of the existing typed callback.
          if (oType == dwgType::MINSERT)
            diagnoseMInsertBlockReference(e.blockRecH, obj, offsetSpace);
          e.name = findTableName(DRW::BLOCK_RECORD, e.blockRecH.ref);
          DRW_DwgFramePublication insertPublication;
          if (!materializeCurrentFramePublication(insertPublication)) {
            terminalizeOrphanAttribOwner(e.handle);
            ret = false;
            break;
          }
          const DwgMappedEntityOutcome outcome =
              version >= DRW::AC1018
                  ? stageMappedInsertAggregate(std::move(e), insertPublication,
                                               dbuf, intfa, offsetSpace)
                  : stageLegacyInsertAggregate(std::move(e), insertPublication,
                                               dbuf, intfa, offsetSpace);
          ret = outcome != DwgMappedEntityOutcome::Rejected;
          if (!ret)
            parsedEntityOwnerMismatch = true;
          if (m_activeMappedEntityOutcome != nullptr)
            *m_activeMappedEntityOutcome = outcome;
          if (!ret)
            terminalizeOrphanAttribOwner(obj.handle);
          break;
        }
        // INSERT-family frames are admitted only through the mapped
        // aggregate. Parse within the frame boundary, but do not publish
        // or retain source-less ownership state.
        (void)entryParse(e, buff, bs, ret);
        ret = false;
        break;
      }
      case dwgType::VERTEX_2D:
      case dwgType::VERTEX_3D:
      case dwgType::VERTEX_MESH:
      case dwgType::VERTEX_PFACE:
      case dwgType::VERTEX_PFACE_FACE: {
        DRW_Vertex vertex;
        if (m_activeEntityFrameLease == nullptr || version < DRW::AC1018) {
          ret = false;
          break;
        }
        compoundFrameHandled = true;
        if (!vertex.parseDwg(version, &buff, bs, 0.0) || !buff.isGood()) {
          ret = false;
          break;
        }
        if (vertex.handle != expectedParsedEntityHandle) {
          parsedEntityHandleMismatch = true;
          ret = false;
          break;
        }
        // VERTEX ownership is its containing POLYLINE, rather than the
        // surrounding BLOCK_RECORD.  It therefore cannot use entryParse's
        // block-owner check, but still needs the same typed frame capture
        // before the staged aggregate may claim its source frame.
        parseAttribs(&vertex);
        framePublication.publication.setCommonLinkEvidence(
            drwDwgCommonLinkEvidenceForLinks(
                vertex.hasDwgCommonLinkTail(), vertex.parentHandle,
                vertex.reactorHandles, vertex.dwgReactorCount(),
                vertex.xDictHandle));
        framePublication.publication.m_parentHandle = vertex.parentHandle;
        framePublication.publication.m_reactorHandles = vertex.reactorHandles;
        framePublication.publication.m_xDictHandle = vertex.xDictHandle;
        framePublication.publication.m_numReactors = vertex.dwgReactorCount();
        framePublication.publication.m_xDictFlag = vertex.dwgXDictionaryFlag();
        framePublication.typedViewParsed = true;
        DRW_DwgFramePublication vertexPublication;
        if (!materializeCurrentFramePublication(vertexPublication)) {
          ret = false;
          break;
        }
        const DwgMappedEntityOutcome outcome = stagePendingPolylineVertex(
            std::move(vertex), vertexPublication, intfa);
        ret = outcome != DwgMappedEntityOutcome::Rejected;
        if (!ret)
          parsedEntityOwnerMismatch = true;
        if (m_activeMappedEntityOutcome != nullptr)
          *m_activeMappedEntityOutcome = outcome;
        break;
      }
      case dwgType::POLYLINE_2D:
      case dwgType::POLYLINE_3D:
      case dwgType::POLYLINE_PFACE:
      case dwgType::POLYLINE_MESH: {
        DRW_Polyline e;
        if (m_activeEntityFrameLease == nullptr) {
          // A POLYLINE owns VERTEX and SEQEND source frames. Without a
          // detached parent lease there is no transactional authority
          // to claim that aggregate, so direct parser entry is refused.
          ret = false;
          break;
        }
        compoundFrameHandled = true;
        if (!entryParse(e, buff, bs, ret)) {
          ret = false;
          break;
        }
        DRW_DwgFramePublication polylinePublication;
        if (!materializeCurrentFramePublication(polylinePublication)) {
          ret = false;
          break;
        }
        const DwgMappedEntityOutcome outcome =
            version >= DRW::AC1018
                ? stageMappedPolylineAggregate(std::move(e),
                                               polylinePublication, dbuf, intfa,
                                               offsetSpace)
                : stageLegacyPolylineChain(std::move(e), polylinePublication,
                                           dbuf, intfa, offsetSpace);
        ret = outcome != DwgMappedEntityOutcome::Rejected;
        if (!ret)
          parsedEntityOwnerMismatch = true;
        if (m_activeMappedEntityOutcome != nullptr)
          *m_activeMappedEntityOutcome = outcome;
        break;
      }
      case dwgType::ARC: {
        DRW_Arc e;
        if (entryParse(e, buff, bs, ret)) {
          emitWithExtrusion(e, output, &DRW_Interface::addArc);
        }
        break;
      }
      case dwgType::CIRCLE: {
        DRW_Circle e;
        if (entryParse(e, buff, bs, ret)) {
          emitWithExtrusion(e, output, &DRW_Interface::addCircle);
        }
        break;
      }
      case dwgType::LINE: {
        DRW_Line e;
        if (entryParse(e, buff, bs, ret)) {
          validateDwgIsoReaderCandidateLineOwner(obj.handle, e.parentHandle);
          captureDwgIsoReaderCandidateLine(obj, e);
          // Revisit only the CRC-checked frame already parsed into this LINE;
          // a fresh cursor preserves parser/callback and tolerant EED behavior.
          if (version == DRW::AC1024 && !e.extData.empty())
            diagnoseSingleLineEedAppId(frame, obj, offsetSpace);
          stagePlanarSource(obj, frame, e);
          // Optional source evidence must never alter entity admission.
          if (!m_planarSourceFailed && !m_planarSources.empty()
              && m_planarSources.back().kind == DRW_DwgAc1024PlanarSource::Kind::Line
              && m_planarSources.back().source.handle == obj.handle) {
            try {
              DRW_DwgFramePublication publication;
              if (materializeCurrentFramePublication(publication))
                m_planarSources.back().linePublication = std::move(publication);
            } catch (...) { m_planarSourceFailed = true; }
          }
          output.appendValue(e, &DRW_Interface::addLine);
        }
        break;
      }
      case dwgType::THREEDLINE: {
        DRW_3DLine e;
        if (entryParse(e, buff, bs, ret)) {
          output.appendValue(e, &DRW_Interface::add3DLine);
        }
        break;
      }
      case dwgType::DIM_ORDINATE: {
        DRW_DimOrdinate e;
        if (entryParse(e, buff, bs, ret)) {
          resolveDimensionTableReferences(e);
          output.appendValue(e, &DRW_Interface::addDimOrdinate);
        }
        break;
      }
      case dwgType::DIM_LINEAR: {
        DRW_DimLinear e;
        if (entryParse(e, buff, bs, ret)) {
          diagnoseLinearDimensionBlockRole(e.blockH, obj, offsetSpace);
          resolveDimensionTableReferences(e);
          output.appendValue(e, &DRW_Interface::addDimLinear);
        }
        break;
      }
      case dwgType::DIM_ALIGNED: {
        DRW_DimAligned e;
        if (entryParse(e, buff, bs, ret)) {
          resolveDimensionTableReferences(e);
          output.appendValue(e, &DRW_Interface::addDimAlign);
        }
        break;
      }
      case dwgType::DIM_ANGULAR3P: {
        DRW_DimAngular3p e;
        if (entryParse(e, buff, bs, ret)) {
          resolveDimensionTableReferences(e);
          output.appendValue(e, &DRW_Interface::addDimAngular3P);
        }
        break;
      }
      case dwgType::DIM_ANGULAR: {
        DRW_DimAngular e;
        if (entryParse(e, buff, bs, ret)) {
          resolveDimensionTableReferences(e);
          output.appendValue(e, &DRW_Interface::addDimAngular);
        }
        break;
      }
      case dwgType::DIM_RADIAL: {
        DRW_DimRadial e;
        if (entryParse(e, buff, bs, ret)) {
          resolveDimensionTableReferences(e);
          output.appendValue(e, &DRW_Interface::addDimRadial);
        }
        break;
      }
      case dwgType::DIM_DIAMETRIC: {
        DRW_DimDiametric e;
        if (entryParse(e, buff, bs, ret)) {
          resolveDimensionTableReferences(e);
          output.appendValue(e, &DRW_Interface::addDimDiametric);
        }
        break;
      }
      case dwgType::POINT: {
        DRW_Point e;
        if (entryParse(e, buff, bs, ret)) {
          output.appendValue(e, &DRW_Interface::addPoint);
        }
        break;
      }
      case dwgType::FACE3D: {
        DRW_3Dface e;
        if (entryParse(e, buff, bs, ret)) {
          output.appendValue(e, &DRW_Interface::add3dFace);
        }
        break;
      }
      case dwgType::SOLID: {
        DRW_Solid e;
        if (entryParse(e, buff, bs, ret)) {
          emitWithExtrusion(e, output, &DRW_Interface::addSolid);
        }
        break;
      }
      case dwgType::TRACE: {
        DRW_Trace e;
        if (entryParse(e, buff, bs, ret)) {
          emitWithExtrusion(e, output, &DRW_Interface::addTrace);
        }
        break;
      }
      case dwgType::SHAPE: {
        DRW_Shape e;
        if (entryParse(e, buff, bs, ret)) {
          e.m_objectSize = static_cast<std::uint32_t>(size);
          e.m_rawBytes = tmpByteStr;
          e.m_styleName = findTableName(DRW::STYLE, e.m_shapeFileHandle);
          output.appendValue(e, &DRW_Interface::addShape);
          output.appendValue(makeRawEntity(oType, nullptr,
                                           e.hasDataStorageBinaryData(),
                                           DRW::NoHandle, &e),
                             &DRW_Interface::addUnsupportedObject);
        }
        break;
      }
      case dwgType::VIEWPORT: {
        DRW_Viewport e;
        bool hasDataStorage = false;
        if (entryParse(e, buff, bs, ret)) {
          output.appendValue(e, &DRW_Interface::addViewport);
          hasDataStorage = e.hasDataStorageBinaryData();
          // Preserve the validated frame for same-version replay.
          output.appendValue(
              makeRawEntity(oType, nullptr, hasDataStorage, DRW::NoHandle, &e),
              &DRW_Interface::addUnsupportedObject);
        }
        break;
      }
      case dwgType::ELLIPSE: {
        DRW_Ellipse e;
        if (entryParse(e, buff, bs, ret)) {
          // ODA v5.4.1 section 20.4.39: the center and semi-major axis
          // are already WCS, even when the plane normal is non-default.
          output.appendValue(e, &DRW_Interface::addEllipse);
        }
        break;
      }
      case dwgType::SPLINE: {
        DRW_Spline e;
        if (entryParse(e, buff, bs, ret)) {
          output.appendValue(e, &DRW_Interface::addSpline);
        }
        break;
      }
      case dwgType::REGION:
      case dwgType::SOLID3D:
      case dwgType::BODY: {
        const DRW::ETYPE modelerType = oType == dwgType::REGION ? DRW::REGION
            : oType == dwgType::BODY ? DRW::BODY : DRW::E3DSOLID;
        DRW_ModelerGeometry e(modelerType);
        if (entryParse(e, buff, bs, ret)) {
          e.m_objectSize = static_cast<std::uint32_t>(size);
          e.m_rawBytes = std::move(tmpByteStr);
          const bool rawOnly = modelerType != DRW::E3DSOLID
              && !e.m_dwgHistoryHandleFieldSpan.m_parseComplete
              && e.m_dwgHistoryHandleFieldSpan.m_bitSize != 0u;
          if (!rawOnly)
            linkDataStorage(e);
          DRW_UnsupportedObject raw = makeRawEntity(
              oType, nullptr, e.hasDataStorageBinaryData(), DRW::NoHandle, &e,
              !rawOnly, &e.m_rawBytes);
          if (rawOnly) {
            raw.m_typedPayloadValidated = false;
            incompleteEntity = true;
          } else {
            output.appendModelerGeometry(std::move(e));
          }
          output.appendUnsupportedObject(std::move(raw));
        }
        break;
      }
      case dwgType::RAY: {
        DRW_Ray e;
        if (entryParse(e, buff, bs, ret)) {
          output.appendValue(e, &DRW_Interface::addRay);
        }
        break;
      }
      case dwgType::XLINE: {
        DRW_Xline e;
        if (entryParse(e, buff, bs, ret)) {
          output.appendValue(e, &DRW_Interface::addXline);
        }
        break;
      }
      case dwgType::MTEXT: {
        DRW_MText e;
        if (entryParse(e, buff, bs, ret)) {
          e.style = findTableName(DRW::STYLE, e.styleH.ref);
          output.appendValue(e, &DRW_Interface::addMText);
        }
        break;
      }
      case dwgType::LEADER: {
        DRW_Leader e;
        if (entryParse(e, buff, bs, ret)) {
          if (e.dimStyleH.ref == 0u || e.dimStyleH.ref == DRW::NoHandle)
            e.style = "STANDARD";
          else
            e.style = findTableName(DRW::DIMSTYLE, e.dimStyleH.ref);
          output.appendValue(e, &DRW_Interface::addLeader);
        }
        break;
      }
      case dwgType::TOLERANCE: {
        DRW_Tolerance e;
        if (entryParse(e, buff, bs, ret)) {
          // DWG stores a hard pointer to DIMSTYLE; DXF TOLERANCE stores its
          // name in group 3. Resolve while the source table map is live so a
          // custom style is not silently replaced by DRW_Tolerance's STANDARD
          // constructor default.
          e.dimStyleName = findTableName(DRW::DIMSTYLE, e.dimStyleH.ref);
          output.appendValue(e, &DRW_Interface::addTolerance);
        }
        break;
      }
      case dwgType::MLINE: {
        DRW_MLine e;
        bool rawOnly = false;
        if (entryParse(e, buff, bs, ret, rawOnly)) {
          if (rawOnly) {
            DRW_UnsupportedObject raw = makeRawEntity(
                oType, nullptr, e.hasDataStorageBinaryData(), DRW::NoHandle,
                &e, false);
            raw.m_typedPayloadValidated = false;
            incompleteEntity = true;
            output.appendUnsupportedObject(std::move(raw));
            break;
          }
          if (e.styleHandle != 0) {
            auto it = mlineStyleNameMap.find(e.styleHandle);
            if (it != mlineStyleNameMap.end() && e.styleName.empty()) {
              e.styleName = it->second;
            }
          }
          if (auto *preview = dynamic_cast<DRW_DwgMLineStylePreviewHandler*>(&intfa)) {
            if (preview->wantsDwgMLineStylePreview()) {
              struct Preview {
                std::uint32_t entity, style;
                std::shared_ptr<const DRW_MLineStyle> value;
              };
              Preview event{e.handle, e.styleHandle,
                  probeMLineStylePreview(dbuf, e.handle, e.styleHandle, e.numLines)};
              // The preview belongs to this entity's existing journal lease;
              // it does not publish or consume the style OBJECTS frame.
              output.appendValue(event, [](DRW_Interface &consumer, const Preview &value) {
                auto *sink = dynamic_cast<DRW_DwgMLineStylePreviewHandler*>(&consumer);
                if (sink) sink->previewDwgMLineStyle(value.entity, value.style, value.value.get());
              });
            }
          }
          output.appendValue(e, &DRW_Interface::addMLine);
        }
        break;
      }
      case dwgType::OLE2FRAME: {
        DRW_Ole2Frame e;
        if (entryParse(e, buff, bs, ret)) {
          e.m_objectSize = static_cast<std::uint32_t>(size);
          e.m_rawBytes = tmpByteStr;
          output.appendValue(e, &DRW_Interface::addOle2Frame);
          output.appendValue(makeRawEntity(oType, nullptr,
                                           e.hasDataStorageBinaryData(),
                                           DRW::NoHandle, &e),
                             &DRW_Interface::addUnsupportedObject);
        }
        break;
      }
      case dwgType::OLEFRAME: {
        DRW_OleFrame e;
        if (entryParse(e, buff, bs, ret)) {
          e.m_objectSize = static_cast<std::uint32_t>(size);
          e.m_rawBytes = tmpByteStr;
          output.appendValue(e, &DRW_Interface::addOleFrame);
          output.appendValue(makeRawEntity(oType, nullptr,
                                           e.hasDataStorageBinaryData(),
                                           DRW::NoHandle, &e),
                             &DRW_Interface::addUnsupportedObject);
        }
        break;
      }
      case dwgType::LWPOLYLINE: {
        DRW_LWPolyline e;
        if (entryParse(e, buff, bs, ret)) {
          emitWithExtrusion(e, output, &DRW_Interface::addLWPolyline);
        }
        break;
      }
      case dwgType::HATCH: {
        DRW_Hatch e;
        if (entryParse(e, buff, bs, ret)) {
          output.appendValue(e, &DRW_Interface::addHatch);
        }
        break;
      }
      case dwgType::IMAGE: {
        DRW_Image e;
        if (entryParse(e, buff, bs, ret)) {
          output.appendValue(e, &DRW_Interface::addImage);
        }
        break;
      }
      case dwgType::WIPEOUT: {
        DRW_Wipeout e;
        if (entryParse(e, buff, bs, ret)) {
          output.appendValue(e, &DRW_Interface::addWipeout);
        }
        break;
      }
      case dwgType::GEOPOSITIONMARKER: {
        DRW_GeoPositionMarker e;
        if (entryParse(e, buff, bs, ret)) {
          output.appendValue(e, &DRW_Interface::addGeoPositionMarker);
          output.appendValue(makeRawEntity(oType, nullptr,
                                           e.hasDataStorageBinaryData(),
                                           DRW::NoHandle, &e),
                             &DRW_Interface::addUnsupportedObject);
        }
        break;
      }
      case dwgType::NAVISWORKSMODEL: {
        DRW_NavisworksModel e;
        if (entryParse(e, buff, bs, ret)) {
          output.appendValue(e, &DRW_Interface::addNavisworksModel);
        }
        break;
      }
      case dwgObjType::PROXY_ENTITY: {
        DRW_ProxyEntity e;
        if (entryParse(e, buff, bs, ret)) {
          ret = decodeProxyGraphics(e, 3u);
          if (ret) {
            output.appendValue(e, &DRW_Interface::addProxyEntity);
            DRW_UnsupportedObject raw =
                makeRawEntity(oType, nullptr, false, DRW::NoHandle, &e);
            raw.m_recordName = "ACAD_PROXY_ENTITY";
            raw.m_className = "AcDbProxyEntity";
            raw.m_hasDataStorage = e.hasDataStorageBinaryData();
            output.appendValue(raw, &DRW_Interface::addUnsupportedObject);
          }
        }
        break;
      }
      case dwgObjType::DBCOLOR:
        // Fixed OBJECT type 1004 is collected for the OBJECTS pass. It
        // is above the custom-class numeric range but is not an entity.
        if (!deferObject(obj))
          ret = false;
        break;

      default:
        if (oType >= 500) {
          // Custom-class object (typically AutoCAD Mechanical AcDbAm*,
          // AcDbAssoc*, or vendor proxy entity).  Rendering proxy
          // graphics requires an ODA v5.4.1 chapter 29 decoder, which is
          // out of scope here; emit a distinct token so diagnostic
          // tools can distinguish "missing dispatch case" from
          // "intentionally-skipped custom class".
          if (resolvedClass != nullptr &&
              (resolvedClass->recName == "GEOPOSITIONMARKER" ||
               resolvedClass->recName == "POSITIONMARKER" ||
               resolvedClass->className == "AcDbGeoPositionMarker")) {
            DRW_GeoPositionMarker e;
            if (entryParse(e, buff, bs, ret)) {
              output.appendValue(e, &DRW_Interface::addGeoPositionMarker);
              output.appendValue(makeRawEntity(oType, resolvedClass,
                                               e.hasDataStorageBinaryData(),
                                               DRW::NoHandle, &e),
                                 &DRW_Interface::addUnsupportedObject);
            }
            break;
          }
          auto cit = classesmap.find(oType);
          if (cit != classesmap.end() && cit->second &&
              (cit->second->recName == "ARC_DIMENSION" ||
               cit->second->className == "AcDbArcDimension")) {
            DRW_DimArc e;
            if (entryParse(e, buff, bs, ret)) {
              resolveDimensionTableReferences(e);
              output.appendValue(e, &DRW_Interface::addDimArc);
            }
            break;
          }
          if (cit != classesmap.end() && cit->second &&
              (cit->second->recName == "LARGE_RADIAL_DIMENSION" ||
               cit->second->className == "AcDbRadialDimensionLarge")) {
            // Jogged radius dimension (ODA §20.4.20). Delivered via the
            // existing addDimRadial callback (DRW_DimLargeRadial is-a
            // DRW_DimRadial); the jog point/angle ride along on the object.
            DRW_DimLargeRadial e;
            if (entryParse(e, buff, bs, ret)) {
              resolveDimensionTableReferences(e);
              output.appendValue(e, &DRW_Interface::addDimRadial);
            }
            break;
          }
          if (cit != classesmap.end() && cit->second &&
              cit->second->recName == "WIPEOUT") {
            DRW_Wipeout e;
            if (entryParse(e, buff, bs, ret)) {
              output.appendValue(e, &DRW_Interface::addWipeout);
            }
            break;
          }
          if (cit != classesmap.end() && cit->second &&
              cit->second->recName == "POINTCLOUD") {
            DRW_PointCloud e;
            if (entryParse(e, buff, bs, ret)) {
              output.appendValue(e, &DRW_Interface::addPointCloud);
            }
            break;
          }
          if (cit != classesmap.end() && cit->second &&
              cit->second->recName == "POINTCLOUDEX") {
            DRW_PointCloudEx e;
            if (entryParse(e, buff, bs, ret)) {
              output.appendValue(e, &DRW_Interface::addPointCloudEx);
            }
            break;
          }
          if (cit != classesmap.end() && cit->second &&
              (cit->second->recName == "NAVISWORKSMODEL" ||
               cit->second->className == "AcDbNavisworksModel")) {
            DRW_NavisworksModel e;
            if (entryParse(e, buff, bs, ret)) {
              output.appendValue(e, &DRW_Interface::addNavisworksModel);
            }
            break;
          }
          if (cit != classesmap.end() && cit->second &&
              cit->second->recName == "PLANESURFACE") {
            DRW_PlaneSurface e;
            if (entryParse(e, buff, bs, ret)) {
              linkDataStorage(e);
              output.appendValue(e, &DRW_Interface::addSurface);
              output.appendValue(makeRawEntity(oType, cit->second,
                                               e.hasDataStorageBinaryData(),
                                               DRW::NoHandle, &e),
                                 &DRW_Interface::addUnsupportedObject);
            }
            break;
          }
          if (cit != classesmap.end() && cit->second &&
              cit->second->recName == "EXTRUDEDSURFACE") {
            DRW_ExtrudedSurface e;
            if (entryParse(e, buff, bs, ret)) {
              linkDataStorage(e);
              output.appendValue(e, &DRW_Interface::addSurface);
              output.appendValue(makeRawEntity(oType, cit->second,
                                               e.hasDataStorageBinaryData(),
                                               DRW::NoHandle, &e),
                                 &DRW_Interface::addUnsupportedObject);
            }
            break;
          }
          if (cit != classesmap.end() && cit->second &&
              cit->second->recName == "REVOLVEDSURFACE") {
            DRW_RevolvedSurface e;
            if (entryParse(e, buff, bs, ret)) {
              linkDataStorage(e);
              output.appendValue(e, &DRW_Interface::addSurface);
              output.appendValue(makeRawEntity(oType, cit->second,
                                               e.hasDataStorageBinaryData(),
                                               DRW::NoHandle, &e),
                                 &DRW_Interface::addUnsupportedObject);
            }
            break;
          }
          if (cit != classesmap.end() && cit->second &&
              cit->second->recName == "SWEPTSURFACE") {
            DRW_SweptSurface e;
            if (entryParse(e, buff, bs, ret)) {
              linkDataStorage(e);
              output.appendValue(e, &DRW_Interface::addSurface);
              output.appendValue(makeRawEntity(oType, cit->second,
                                               e.hasDataStorageBinaryData(),
                                               DRW::NoHandle, &e),
                                 &DRW_Interface::addUnsupportedObject);
            }
            break;
          }
          if (cit != classesmap.end() && cit->second &&
              cit->second->recName == "LOFTEDSURFACE") {
            DRW_LoftedSurface e;
            if (entryParse(e, buff, bs, ret)) {
              linkDataStorage(e);
              output.appendValue(e, &DRW_Interface::addSurface);
              output.appendValue(makeRawEntity(oType, cit->second,
                                               e.hasDataStorageBinaryData(),
                                               DRW::NoHandle, &e),
                                 &DRW_Interface::addUnsupportedObject);
            }
            break;
          }
          if (cit != classesmap.end() && cit->second &&
              cit->second->recName == "NURBSURFACE") {
            DRW_NurbsSurface e;
            if (entryParse(e, buff, bs, ret)) {
              linkDataStorage(e);
              output.appendValue(e, &DRW_Interface::addSurface);
              output.appendValue(makeRawEntity(oType, cit->second,
                                               e.hasDataStorageBinaryData(),
                                               DRW::NoHandle, &e),
                                 &DRW_Interface::addUnsupportedObject);
            }
            break;
          }
          if (cit != classesmap.end() && cit->second &&
              cit->second->recName == "MULTILEADER") {
            // MULTILEADER (AcDbMLeader, ODA spec §20.4.48).
            // DRW_MLeader::parseDwg fully decodes the entity: the
            // embedded MLeaderAnnotContext (roots, leader lines, text/
            // block content), the entity-level fields, and the handle
            // stream.  The DXF read path (dxfRW::processMultiLeader)
            // decodes the same nested CONTEXT_DATA{} block via
            // DRW_MLeader::parseDxfContextCode (drw_entities.cpp).
            DRW_MLeader e;
            if (entryParse(e, buff, bs, ret)) {
              output.appendValue(e, &DRW_Interface::addMLeader);
            }
            break;
          }
          if (cit != classesmap.end() && cit->second &&
              (cit->second->recName == "MPOLYGON" ||
               cit->second->className == "AcDbMPolygon")) {
            // AcDbMPolygon (hatch-derived filled polygon). addMPolygon
            // defaults to addHatch, so it renders as a filled hatch.
            DRW_MPolygon e;
            if (entryParse(e, buff, bs, ret)) {
              output.appendValue(e, &DRW_Interface::addMPolygon);
            }
            break;
          }
          if (cit != classesmap.end() && cit->second &&
              (cit->second->recName == "RTEXT" ||
               cit->second->className == "RText" ||
               cit->second->className == "AcDbRText")) {
            // RTEXT (AutoCAD Express Tools reactive text, ODA type 1159).
            // Mapped onto DRW_Text and delivered via addText — the
            // literal text if present, else the raw DIESEL/xref string.
            DRW_RText e;
            if (entryParse(e, buff, bs, ret)) {
              e.style = findTableName(DRW::STYLE, e.styleH.ref);
              output.appendValue(e, &DRW_Interface::addText);
            }
            break;
          }
          if (cit != classesmap.end() && cit->second &&
              (cit->second->recName == "ARCALIGNEDTEXT" ||
               cit->second->recName == "ARC_ALIGNED_TEXT" ||
               cit->second->className == "AcDbArcAlignedText")) {
            // ARCALIGNEDTEXT (Express Tools arc-aligned text, ODA type
            // 1163).  Mapped onto DRW_Text as a 2D approximation placed
            // at the arc mid-point (see DRW_ArcAlignedText).  The style
            // is a name string in the DWG body, so it is NOT resolved
            // from a handle here.
            DRW_ArcAlignedText e;
            if (entryParse(e, buff, bs, ret)) {
              output.appendValue(e, &DRW_Interface::addText);
            }
            break;
          }
          if (cit != classesmap.end() && cit->second &&
              (cit->second->recName == "CAMERA" ||
               cit->second->className == "AcDbCamera")) {
            DRW_Camera e;
            if (entryParse(e, buff, bs, ret)) {
              output.appendValue(e, &DRW_Interface::addCamera);
              output.appendValue(
                  makeRawEntity(oType, cit->second, false, DRW::NoHandle, &e),
                  &DRW_Interface::addUnsupportedObject);
            }
            break;
          }
          if (cit != classesmap.end() && cit->second &&
              (cit->second->recName == "GEOPOSITIONMARKER" ||
               cit->second->recName == "POSITIONMARKER" ||
               cit->second->className == "AcDbGeoPositionMarker")) {
            DRW_GeoPositionMarker e;
            if (entryParse(e, buff, bs, ret)) {
              output.appendValue(e, &DRW_Interface::addGeoPositionMarker);
              output.appendValue(makeRawEntity(oType, cit->second,
                                               e.hasDataStorageBinaryData(),
                                               DRW::NoHandle, &e),
                                 &DRW_Interface::addUnsupportedObject);
            }
            break;
          }
          if (cit != classesmap.end() && cit->second &&
              (cit->second->recName == "ACAD_TABLE" ||
               cit->second->className == "AcDbTable")) {
            DRW_DBG("ACAD_TABLE object type trace: encoded=");
            DRW_DBG(encodedType);
            DRW_DBG(" resolved=");
            DRW_DBG(oType);
            DRW_DBG(" class=");
            DRW_DBG(cit->second->className);
            DRW_DBG("\n");
            DRW_Table e;
            const auto* gridHandler =
                dynamic_cast<const DRW_DwgLegacyTableGridHandler*>(&intfa);
            const bool wantsLegacyGrid = version < DRW::AC1015
                && gridHandler && gridHandler->wantsDwgLegacyTableGrid();
            if (entryParse(e, buff, bs, ret, wantsLegacyGrid)) {
              e.name = findTableName(DRW::BLOCK_RECORD, e.blockRecH.ref);
              if (version <= DRW::AC1015 && !e.attribHandles.empty()) {
                compoundFrameHandled = true;
                if (m_activeEntityFrameLease == nullptr ||
                    ((m_activeBlockTransaction == nullptr) !=
                     (m_activeBlockOutput == nullptr)) ||
                    m_danglingBlockRecords.find(e.blockRecH.ref) !=
                        m_danglingBlockRecords.end()) {
                  terminalizeOrphanAttribOwner(e.handle);
                  ret = false;
                  break;
                }
                auto table = std::make_shared<LegacyTableDelivery>();
                table->entity = e;
                table->splitGrid = version < DRW::AC1015 &&
                    !e.m_content.m_columns.empty() && !e.m_content.m_rows.empty();
                table->gridRequested = table->splitGrid && wantsLegacyGrid;
                if (e.m_hasSemanticContent && !e.m_semanticContentComplete) {
                  table->raw = makeRawEntity(oType, cit->second, false,
                                             DRW::NoHandle, &e);
                  table->raw->m_typedPayloadValidated = false;
                }
                DRW_DwgFramePublication publication;
                if (!materializeCurrentFramePublication(publication)) {
                  terminalizeOrphanAttribOwner(e.handle);
                  ret = false;
                  break;
                }
                DRW_Insert owner = e;
                DwgBlockScopeTransaction localTransaction(*this);
                const bool standalone = m_activeBlockTransaction == nullptr;
                struct RestoreJournal {
                  DwgBlockScopeTransaction *&transaction;
                  DwgEntityOutput *&output;
                  bool active;
                  ~RestoreJournal() {
                    if (active) {
                      transaction = nullptr;
                      output = nullptr;
                    }
                  }
                } restore{m_activeBlockTransaction, m_activeBlockOutput,
                          standalone};
                if (standalone) {
                  m_activeBlockTransaction = &localTransaction;
                  m_activeBlockOutput = &localTransaction.output();
                }
                const DwgMappedEntityOutcome outcome =
                    stageLegacyInsertAggregate(std::move(owner), publication,
                                               dbuf, intfa, offsetSpace, table);
                ret = outcome != DwgMappedEntityOutcome::Rejected;
                if (standalone && ret)
                  ret = outcome == DwgMappedEntityOutcome::CommittedCompound &&
                        localTransaction.replay(intfa);
                if (m_activeMappedEntityOutcome != nullptr)
                  *m_activeMappedEntityOutcome = outcome;
                if (!ret)
                  terminalizeOrphanAttribOwner(obj.handle);
                break;
              }
              // This snapshot is private and provisional until the later
              // committed-ledger/CRC reread and whole-read completion. Its
              // allocation failure never alters the ordinary TABLE callback.
              auto* sink=dynamic_cast<DwgVerifiedTableCandidateSink*>(&intfa);
              if(sink && sink->wantsVerifiedTableEntityModel()
                  && sink->verifiedTableEntitySelection()==obj.handle) {
                try {
                  constexpr std::size_t maxTotal=2u*1024u*1024u;
                  constexpr auto modelBytes=DwgTableModelAc1018Candidate::ModelReservation;
                  if(m_verifiedTableParsedModel || m_verifiedTableCandidateFailed
                      || version!=DRW::AC1018 || cit->second->recName!="ACAD_TABLE"
                      || cit->second->className!="AcDbTable" || encodedType!=oType
                      || obj.sourceOffsetSpace!=DRW_DwgFrameOffsetSpace::DecodedBuffer
                      || tmpByteStr.size()>65536u || !DwgTableModelAc1018Candidate::bounded(e)
                      || m_verifiedXRecordPendingBytes>maxTotal
                      || m_verifiedTableCandidateBytes>maxTotal-m_verifiedXRecordPendingBytes
                      || modelBytes>maxTotal-m_verifiedXRecordPendingBytes-m_verifiedTableCandidateBytes
                      || tmpByteStr.size()>maxTotal-m_verifiedXRecordPendingBytes-m_verifiedTableCandidateBytes-modelBytes)
                    m_verifiedTableCandidateFailed=true;
                  else {
                    auto model=std::make_shared<const DRW_Table>(e);
                    auto body=tmpByteStr;
                    m_verifiedTableParsedHandle=obj.handle;m_verifiedTableParsedOffset=obj.loc;
                    m_verifiedTableParsedOrdinal=obj.sourceOrdinal;m_verifiedTableParsedSpace=obj.sourceOffsetSpace;
                    m_verifiedTableParsedClass=static_cast<std::uint16_t>(encodedType);
                    m_verifiedTableParsedModel=std::move(model);m_verifiedTableParsedBody=std::move(body);
                    m_verifiedTableCandidateBytes+=modelBytes+tmpByteStr.size();
                  }
                } catch(...) {m_verifiedTableCandidateFailed=true;}
              }
              if (version < DRW::AC1015 && !e.m_content.m_columns.empty()
                  && !e.m_content.m_rows.empty()) {
                // Existing 2D consumers render any nonempty TABLE grid, even
                // when its cells are incomplete. Keep their callback as a
                // single INSERT-like prefix; a separate opt-in side channel
                // can inspect the bounded grid without changing that path.
                auto partialGrid = std::move(e.m_content);
                output.appendValue(e, &DRW_Interface::addTable);
                e.m_content = std::move(partialGrid);
                if (wantsLegacyGrid) {
                  output.appendValue(e, [](DRW_Interface& target,
                                           const DRW_Table& table) {
                    auto* handler =
                        dynamic_cast<DRW_DwgLegacyTableGridHandler*>(&target);
                    if (handler && handler->wantsDwgLegacyTableGrid())
                      handler->addDwgLegacyTableGrid(table);
                  });
                }
              } else {
                output.appendValue(e, &DRW_Interface::addTable);
              }
              if (e.m_hasSemanticContent && !e.m_semanticContentComplete) {
                // Keep the usable 2D TABLE prefix for existing consumers and
                // retain the complete decompressed object body and frame
                // metadata beside it. The raw peer is
                // explicitly unvalidated: an unknown cell/schema tail must
                // not be replayed as complete TABLE semantics.
                DRW_UnsupportedObject raw = makeRawEntity(
                    oType, cit->second, false, DRW::NoHandle, &e);
                raw.m_typedPayloadValidated = false;
                output.appendValue(raw,
                                   &DRW_Interface::addUnsupportedObject);
                DRW_DBG("[acad-table-incomplete-raw handle=");
                DRW_DBG(obj.handle);
                DRW_DBG(" semantic-tail=unvalidated]\n");
              }
            }
            break;
          }
          if (cit != classesmap.end() && cit->second) {
            const std::string &rn = cit->second->recName;
            const std::string &cn = cit->second->className;
            if (rn == "HELIX" || cn == "AcDbHelix") {
              DRW_Helix e;
              if (entryParse(e, buff, bs, ret)) {
                output.appendValue(e, &DRW_Interface::addHelix);
              }
              break;
            }
            if (rn == "MESH" || cn == "AcDbSubDMesh") {
              DRW_Mesh e;
              if (entryParse(e, buff, bs, ret)) {
                output.appendValue(e, &DRW_Interface::addMesh);
                // LibreCAD renders MESH as a 2D fallback and therefore does
                // not retain the typed payload. Keep the validated source
                // frame as a raw peer so OBJECTS references such as
                // SORTENTSTABLE can still target the entity on replay.
                output.appendValue(
                    makeRawEntity(oType, cit->second, false, DRW::NoHandle, &e),
                    &DRW_Interface::addUnsupportedObject);
              }
              break;
            }
            if (rn == "LIGHT" || cn == "AcDbLight") {
              DRW_Light e;
              if (entryParse(e, buff, bs, ret)) {
                output.appendValue(e, &DRW_Interface::addLight);
                output.appendValue(
                    makeRawEntity(oType, cit->second, false, DRW::NoHandle, &e),
                    &DRW_Interface::addUnsupportedObject);
              }
              break;
            }
            if (rn == "SECTIONOBJECT" || cn == "AcDbSection") {
              // SECTIONOBJECT (AcDbSection) live-section plane — typed
              // decode restores the section geometry + metadata + the
              // section_settings reference for dwgTs parity. Keep the
              // raw shelf only when the frame passes entryParse.
              DRW_SectionObject e;
              if (entryParse(e, buff, bs, ret)) {
                output.appendValue(e, &DRW_Interface::addSectionObject);
                output.appendValue(
                    makeRawEntity(oType, cit->second, false, DRW::NoHandle, &e),
                    &DRW_Interface::addUnsupportedObject);
              }
              break;
            }
            // NOTE: the AcDbSurface family (SURFACE / EXTRUDED / REVOLVED /
            // LOFTED / SWEPT / PLANE / NURB) is dispatched by the typed
            // DRW_Surface arms above (intfa.addSurface); a bare AcDbSurface
            // with no concrete subtype falls through to the generic
            // custom-class handler (raw round-trip + proxy-graphics decode).
            if (rn == "PDFUNDERLAY" || rn == "DGNUNDERLAY" ||
                rn == "DWFUNDERLAY" || cn == "AcDbPdfReference" ||
                cn == "AcDbDgnReference" || cn == "AcDbDwfReference") {
              DRW_Underlay e;
              if (rn == "DGNUNDERLAY" || cn == "AcDbDgnReference")
                e.kind = DRW_Underlay::DGN;
              else if (rn == "DWFUNDERLAY" || cn == "AcDbDwfReference")
                e.kind = DRW_Underlay::DWF;
              // else default PDF
              if (entryParse(e, buff, bs, ret)) {
                output.appendValue(e, &DRW_Interface::addUnderlay);
              }
              break;
            }
          }
          if (cit != classesmap.end() && cit->second &&
              cit->second->entityFlag == 0) {
            if (deferObject(obj)) {
              DRW_DBG("[entity-pass-defer-custom-object ");
              DRW_DBG(oType);
              DRW_DBG(" ");
              DRW_DBG(cit->second->recName.c_str());
              DRW_DBG("]\n");
            }
            break;
          }
          const char *className = (cit != classesmap.end() && cit->second)
                                      ? cit->second->recName.c_str()
                                      : "(unknown)";
          const DRW_Class *customClass =
              (cit != classesmap.end() && cit->second) ? cit->second : nullptr;
          // The post-block sweep is only a recovery pass for records
          // that were not claimed by a BLOCK_RECORD. A known entity
          // class without a validated block walk is therefore
          // malformed, even when its common header happens to parse.
          // Model/paper-space walks and direct block reads have already
          // set the owner context and are intentionally unaffected.
          if (rejectOwnedEntityInSweep && version > DRW::AC1015 &&
              customClass != nullptr && !ownerlessSpaceWalk) {
            parsedEntityOwnerMismatch = true;
            ret = false;
            break;
          }
          // R2007+ exposes the entity handle stream at objSize. Do not
          // raw-publish an opaque custom entity, or decode its proxy
          // graphics, until the common entity header and detached tail
          // both parse on an isolated cursor. R2000/R2004 opaque custom
          // bodies have no generic safe handle-stream boundary.
          if (version > DRW::AC1018 && customClass != nullptr) {
            RawEntityShell shell;
            dwgBuffer validationBuffer = buff.forkIndependent();
            ret = shell.parseDwg(version, &validationBuffer, bs) &&
                  validationBuffer.isGood();
            if (ret && shell.handle != obj.handle) {
              parsedEntityHandleMismatch = true;
              ret = false;
            }
            if (!ret)
              break;

            DRW_UnsupportedObject raw = makeRawEntity(
                oType, customClass, shell.hasDataStorageBinaryData(),
                shell.parentHandle, &shell, false);
            // Recover proxy graphics only after structural framing is
            // valid; a truncated tail must not produce child callbacks.
            ProxyHostEntity host;
            dwgBuffer proxyBuffer = buff.forkIndependent();
            if (host.parseDwg(version, &proxyBuffer, bs) &&
                proxyBuffer.isGood()) {
              host.parentHandle = shell.parentHandle;
              if (!decodeProxyGraphics(host, 2u)) {
                ret = false;
                break;
              }
            }
            output.appendValue(raw, &DRW_Interface::addUnsupportedObject);
            DRW_DBG("[custom-class-skipped ");
            DRW_DBG(oType);
            DRW_DBG(" ");
            DRW_DBG(className);
            DRW_DBG("]\n");
            ++m_skippedCustomClasses[className];
            break;
          }
          DRW_UnsupportedObject raw;
          // The raw carrier still needs the common identity fields
          // checked.  This is the only handle available before an
          // unknown AC1018 body reaches its unbounded tail.
          ProxyHostEntity identityHost;
          dwgBuffer identityBuffer = buff.forkIndependent();
          if (!identityHost.parseDwg(version, &identityBuffer, bs) ||
              !identityBuffer.isGood() || identityHost.handle != obj.handle) {
            parsedEntityHandleMismatch = true;
            recordObjectFrameFailure(obj, offsetSpace);
            if (frameFailure)
              *frameFailure = true;
            ret = false;
            break;
          }
          const std::uint32_t rawOwner =
              expectedBlockEntityOwner != DRW::NoHandle
                  ? expectedBlockEntityOwner
                  : identityHost.parentHandle;
          raw = makeRawEntity(oType, customClass, false, rawOwner, nullptr,
                              false);
          if (cit != classesmap.end() && cit->second) {
            raw.m_recordName = cit->second->recName;
            raw.m_className = cit->second->className;
          }
          // Recover cached PROXY GRAPHICS before raw-netting: this class is
          // unmodelled, but it may carry a self-contained primitive stream
          // (STDPART2D, AEC_WALL/WINDOW/DOOR, …) that any reader can render.
          // makeRawEntity never parses, so proxyGraphics is empty here; run
          // the class-agnostic common prologue on a throwaway host purely to
          // lift the graphData bytes (buff is unconsumed at this fall-through
          // — every typed arm above breaks), then decode them into render
          // primitives.  The raw object is STILL emitted below for lossless
          // round-trip; decoding only adds extra renderable geometry.
          {
            ProxyHostEntity host;
            dwgBuffer proxyBuffer = buff.forkIndependent();
            if (host.parseDwg(version, &proxyBuffer, bs) &&
                proxyBuffer.isGood()) {
              host.parentHandle = rawOwner;
              if (!decodeProxyGraphics(host, 2u)) {
                ret = false;
                break;
              }
            }
          }
          output.appendValue(raw, &DRW_Interface::addUnsupportedObject);
          DRW_DBG("[custom-class-skipped ");
          DRW_DBG(oType);
          DRW_DBG(" ");
          DRW_DBG(className);
          DRW_DBG("]\n");
          ++m_skippedCustomClasses[className];
        } else {
          if (!deferObject(obj))
            break;
          // Fixed oType (<500) not handled by the entity-pass switch
          // but queued in objObjectMap for the OBJECTS pass; the
          // OBJECTS switch dispatches case 42 DICTIONARY, 73 MLINESTYLE,
          // 82 LAYOUT, 102 IMAGEDEF etc.  Older code logged this as
          // "unhandled" which was misleading.
          DRW_DBG("[entity-pass-defer ");
          DRW_DBG(oType);
          DRW_DBG("]\n");
        }
        break;
      }
    if (!ret && !compoundFrameHandled) {
      // A frame only establishes byte bounds. A known typed record whose
      // body parser fails is malformed for that record and must not escape
      // through the raw callback as if it were a validated opaque shell.
      // Explicit fixed/custom shell routes publish raw data only after their
      // own complete parser succeeds.
      DRW_DBG("Warning: Entity type ");
      DRW_DBG(oType);
      DRW_DBG("has failed, handle: ");
      DRW_DBG(obj.handle);
      DRW_DBG("\n");
      markDwgFrameOutcome(sourceFrameId(obj), DRW_DwgFrameDisposition::Failed);
    }

    if (ret && !framePublicationPublished && !compoundFrameHandled &&
        (framePublication.typedViewParsed || framePublication.rawViewIssued)) {
      framePublication.publication.m_carrier =
          framePublication.rawViewIssued
              ? (framePublication.rawViewHasTypedPeer
                     ? DRW_DwgFramePublication::Carrier::TypedAndRaw
                     : DRW_DwgFramePublication::Carrier::Raw)
              : DRW_DwgFramePublication::Carrier::Typed;
      if (!output.appendFramePublication(*this, framePublication.publication,
                                         DwgFramePublicationArtifacts(),
                                         incompleteEntity))
        ret = false;
    }
    if (!ret) {
      DwgEntityFailurePhase phase = m_currentEntityFailurePhase;
      if (parsedEntityHandleMismatch || parsedEntityOwnerMismatch)
        phase = DwgEntityFailurePhase::Identity;
      else if (phase == DwgEntityFailurePhase::None)
        phase = compoundFrameHandled ? DwgEntityFailurePhase::Aggregate
                                     : DwgEntityFailurePhase::TypedBody;
      recordEntityFailure(obj, oType, phase, DRW::NoHandle,
                          parsedEntityHandleMismatch,
                          parsedEntityOwnerMismatch);
    }
    m_activeEntityFrameCapture = nullptr;
    return ret;
  } catch (...) {
    m_activeEntityFrameCapture = nullptr;
    nextEntLink = prevEntLink = 0;
    nextEntLinkImplicit = false;
    if (m_dwgFrameCoverageStatus != DRW_DwgFrameCoverageStatus::NotAvailable) {
      (void)markDwgFrameOutcome(sourceFrameId(obj),
                                DRW_DwgFrameDisposition::Failed,
                                DRW_DwgFrameCoverageReason::CallbackException);
    }
    if (frameFailure)
      *frameFailure = true;
    recordEntityFailure(obj,
                        obj.type > std::numeric_limits<std::int16_t>::max()
                            ? -1
                            : static_cast<std::int16_t>(obj.type),
                        m_currentEntityFailurePhase ==
                                DwgEntityFailurePhase::None
                            ? DwgEntityFailurePhase::TypedBody
                            : m_currentEntityFailurePhase,
                        DRW::NoHandle, parsedEntityHandleMismatch,
                        parsedEntityOwnerMismatch);
    return false;
  }
}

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
            // Reader-owned exact wire + typed publication match; size alone
            // never grants the generated-source output capability.
            read->generatedLineProfile_ = item.linePublication
                && item.line->matchesAc1024PlanarDwgSourceExact(source, *item.linePublication);
            if (read->generatedLineProfile_) {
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
            read->generatedBlockCandidate_ = read->generatedLineProfile_
                && read->block_.present && read->block_.generated;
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

static bool matchesAc1024LayerControlFrameImpl(
    const DRW_DwgAc1024LayerControlSource &source,
    const DRW_DwgFramePublication &publication, bool missingDictionary) noexcept {
  constexpr std::size_t maxBodyBytes = 4096u;
  const auto &raw = source.m_raw;
  if (raw.m_version != DRW::AC1024
      || raw.m_objectType != DRW::DwgLayerControlObjectType
      || raw.m_handle == 0u || raw.m_handle == DRW::NoHandle
      || raw.m_isEntity || raw.m_isCustomClass || raw.m_hasClassDefinition
      || raw.m_hasDataStorage || raw.m_typedPayloadValidated
      || !raw.m_recordName.empty() || !raw.m_className.empty() || !raw.m_classAppName.empty()
      || raw.m_parentHandle != DRW::NoHandle || raw.m_blockOwnerHandle != DRW::NoHandle
      || raw.m_numReactors != 0 || !raw.m_reactorHandles.empty()
      || raw.m_commonHandleDataValidated
      || raw.m_commonLinkEvidence != DRW_DwgCommonLinkEvidence::Unknown
      || (missingDictionary ? (raw.m_xDictFlag > 1u || raw.m_xDictHandle != 0u)
                            : (raw.m_xDictFlag != 0u || raw.m_xDictHandle == 0u
                               || raw.m_xDictHandle == DRW::NoHandle))
      || raw.m_rawBytes.empty()
      || raw.m_rawBytes.size() > maxBodyBytes || raw.m_rawBytes.size() != raw.m_objectSize
      || raw.m_objectOffset != source.m_sourceOffset
      || raw.m_bodyBitSize >= static_cast<std::uint64_t>(raw.m_objectSize) * 8u
      || (source.m_sourceOffsetSpace != DRW_DwgFrameOffsetSpace::PhysicalFile
          && source.m_sourceOffsetSpace != DRW_DwgFrameOffsetSpace::DecodedBuffer))
    return false;
  if (publication.m_version != raw.m_version || publication.m_handle != raw.m_handle
      || !publication.m_hasSourceLocation || publication.m_sourceOffset != source.m_sourceOffset
      || publication.m_sourceMapOrdinal != source.m_sourceMapOrdinal
      || publication.m_sourceOffsetSpace != source.m_sourceOffsetSpace
      || publication.m_encodedType != raw.m_objectType
      || publication.m_resolvedType != raw.m_objectType
      || publication.m_isEntity || publication.m_isCustomClass
      || publication.m_recordName != "LAYER_CONTROL" || !publication.m_className.empty()
      || publication.m_classStreamOrdinal.has_value()
      || publication.m_carrier != DRW_DwgFramePublication::Carrier::Control
      || publication.m_commonLinkEvidence != DRW_DwgCommonLinkEvidence::NotApplicable
      || publication.m_commonHandleDataValidated
      || publication.m_parentHandle != DRW::NoHandle
      || publication.m_numReactors != 0 || !publication.m_reactorHandles.empty()
      || publication.m_xDictFlag != raw.m_xDictFlag
      || publication.m_xDictHandle != raw.m_xDictHandle
      || publication.m_controlHandles.size()
          > static_cast<std::size_t>(dwgSafety::MaxOwnedObjectCount))
    return false;
  try {
    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1024, false);
    codec.resetAccumulatedDecodeIssues();
    dwgBuffer body(raw.m_rawBytes.data(), raw.m_rawBytes.size(), &codec);
    dwgBuffer type = body.forkIndependent();
    if (type.getObjType(DRW::AC1024) != DRW::DwgLayerControlObjectType || !type.isGood())
      return false;
    DRW_ObjControl parsed;
    if (!parsed.parseDwg(DRW::AC1024, &body, raw.m_bodyBitSize) || !body.isGood()
        || codec.accumulatedDecodeIssues() != 0u || parsed.handle != raw.m_handle
        || parsed.reactorCount() != 0 || !parsed.reactorHandles.empty()
        || parsed.extensionDictionaryFlag() != raw.m_xDictFlag || parsed.xDictHandle != raw.m_xDictHandle
        || parsed.hasDataStorageBinaryData() || !parsed.appData.empty() || !parsed.extData.empty()
        || !parsed.pendingAppIdResolutions.empty() || !parsed.pendingLayerRefResolutions.empty()
        || parsed.orderedHandleSlots != publication.m_controlHandles
        || parsed.orderedHandleRoles.size() != publication.m_controlHandles.size())
      return false;
    // Independently inspect the raw role nibbles: the ordinary control
    // parser retains the xdictionary value but does not validate its role.
    dwgBuffer handles(raw.m_rawBytes.data(), raw.m_rawBytes.size(), &codec);
    const std::uint64_t total = static_cast<std::uint64_t>(raw.m_rawBytes.size()) * 8u;
    const std::uint64_t start = total - raw.m_bodyBitSize;
    if (!handles.setPosition(start >> 3u)) return false;
    handles.setBitPos(static_cast<std::uint8_t>(start & 7u));
    const dwgHandle owner = handles.getHandle();
    if (!handles.isGood() || owner.code != DRW::DwgSoftPointer
        || owner.size != 0u || owner.ref != 0u
        || owner.ref64 != 0u || owner.rawCode != DRW::DwgSoftPointer)
      return false;
    if (raw.m_xDictFlag == 0u) {
      const dwgHandle dictionary = handles.getHandle();
      if (!handles.isGood() || dictionary.code != DRW::DwgHardOwnership
          || dictionary.rawCode != DRW::DwgHardOwnership
          || dictionary.ref != raw.m_xDictHandle || dictionary.ref64 != raw.m_xDictHandle)
        return false;
    }
    for (std::size_t i = 0u;
         i < publication.m_controlHandles.size(); ++i) {
      const std::uint32_t expected = publication.m_controlHandles[i];
      if (expected == 0u || expected == DRW::NoHandle
          || parsed.orderedHandleRoles[i] != DRW::DwgSoftOwnership)
        return false;
      const dwgHandle layer = handles.getHandle();
      if (!handles.isGood() || layer.code != DRW::DwgSoftOwnership
          || layer.rawCode != DRW::DwgSoftOwnership
          || layer.ref != expected || layer.ref64 != expected)
        return false;
    }
    const std::uint64_t end = static_cast<std::uint64_t>(handles.getPosition()) * 8u
        + handles.getBitPos();
    return handles.isGood() && end <= total && total - end <= 7u;
  } catch (...) {
    return false;
  }
}

bool DRW_DwgAc1024LayerControlSource::matchesAc1024LayerControlFrame(
    const DRW_DwgFramePublication &publication) const noexcept {
  return matchesAc1024LayerControlFrameImpl(*this, publication, false);
}

bool DRW_DwgAc1024LayerControlSource::matchesAc1024LayerControlWithoutDictionaryFrame(
    const DRW_DwgFramePublication &publication) const noexcept {
  return matchesAc1024LayerControlFrameImpl(*this, publication, true);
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
