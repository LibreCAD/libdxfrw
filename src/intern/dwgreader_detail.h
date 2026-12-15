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

#ifndef DWGREADER_DETAIL_H
#define DWGREADER_DETAIL_H

#include "dwgreader.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace drw_detail {

// Selected TABLE/TABLESTYLE graphs can share this collector with the
// AC1018 STYLE/LTYPE control and record tickets. Keep capacity above the
// selected graph's eight records while the aggregate-byte limits bound input.
inline constexpr std::size_t maxVerifiedTableCandidateCount = 16u;
inline constexpr std::size_t maxVerifiedTableCacheSourceBytes = 128u * 1024u;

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

struct DwgTableDescriptor {
  std::int16_t controlType;
  std::int16_t recordType;
  const char *controlReceiptName;
};

inline constexpr DwgTableDescriptor kBlockTable{DRW::DwgBlockControlObjectType,
                                         DRW::DwgBlockRecordObjectType,
                                         "BLOCK_CONTROL"};

template <typename T>
static inline void mapCleanUp(std::unordered_map<std::uint32_t, T *> &table) {
  for (auto &item : table)
    delete item.second;
}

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

bool isSpaceBlockRecordName(const std::string &name);

void stampRawClass(DRW_UnsupportedObject &raw, const DRW_Class *cls);

DRW_DwgFramePublication
makeTypedEntityFramePublication(DRW::Version version, const objHandle &object,
                                int type, const DRW_Entity &entity);

bool isExpectedAttribute(const DRW_Insert &insert,
                         const std::vector<std::uint32_t> &sortedExpected,
                         std::uint32_t handle, DRW::Version version);

bool isExpectedAttribute(
    const DRW_Insert &insert,
    const std::vector<std::uint32_t> &sortedExpected,
    const DRW_Attrib &attribute, DRW::Version version);

bool singleLineEedAppId(dwgBuffer &source, std::uint64_t endBit,
                        std::uint32_t expectedHandle,
                        std::uint32_t &appId);

} // namespace drw_detail

using drw_detail::asDwgValueCallback;
using drw_detail::deliverDwgValue;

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

#endif
