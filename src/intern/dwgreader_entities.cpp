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

namespace {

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

} // namespace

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
          // Revisit only the CRC-checked frame already parsed into this LINE;
          // a fresh cursor preserves parser/callback and tolerant EED behavior.
          if (version == DRW::AC1024 && !e.extData.empty())
            diagnoseSingleLineEedAppId(frame, obj, offsetSpace);
          stagePlanarSource(obj, frame, e);
          // Capture the already materialized typed publication for the
          // converter's independent source check. This evidence does not
          // change ordinary entity admission.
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
