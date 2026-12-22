// SPDX-License-Identifier: GPL-2.0-or-later
#include "dx_ac1027_material_wire.h"
#include "intern/drw_textcodec.h"
#include "intern/dwgbufferw.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgobjectframe.h"
#include "intern/dwg_ac1024_ltype_control_wire.h"
#include "intern/dwg_ac1024_planar_line_wire.h"
#include "intern/dwg_ac1024_oda_line_source.h"
#include "intern/dwgwriter24.h"
#include "drw_entities.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <new>
#include <utility>

namespace {
long allocationCountdown = -1;
bool allocationTriggered = false;
}

void* operator new(std::size_t size) {
  if (allocationCountdown >= 0) {
    if (allocationCountdown-- == 0) {
      allocationCountdown = -1;
      allocationTriggered = true;
      throw std::bad_alloc();
    }
  }
  if (void* ptr = std::malloc(size == 0u ? 1u : size)) return ptr;
  throw std::bad_alloc();
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* ptr) noexcept { std::free(ptr); }
void operator delete[](void* ptr) noexcept { std::free(ptr); }
void operator delete(void* ptr, std::size_t) noexcept { std::free(ptr); }
void operator delete[](void* ptr, std::size_t) noexcept { std::free(ptr); }

class DwgBlockRecordXrefWireTestAccess {
public:
  static void armAfterEmptyGroupFrame(dwgWriter15& writer) {
    writer.setWriteFailurePointForTest(dwgWriter15::kAfterEmptyGroupFrame);
  }
  static void armAfterSelectedPlanarLineFrame(dwgWriter15& writer) {
    writer.setWriteFailurePointForTest(dwgWriter15::kAfterSelectedPlanarLineFrame);
  }
  static void armAfterSelectedLtypeControlFrame(dwgWriter15& writer) {
    writer.setWriteFailurePointForTest(dwgWriter15::kAfterSelectedLtypeControlFrame);
  }
  static void armAfterSelectedBlockRecordFrame(dwgWriter15& writer) {
    writer.setWriteFailurePointForTest(dwgWriter15::kAfterSelectedBlockRecordFrame);
  }
  static bool consumed(const dwgWriter15& writer) {
    return writer.m_writeFailurePointForTest == 0u;
  }
};

class DrwEntityEncodeTestAccess {
public:
  static std::uint8_t flags(const DRW_Entity &entity) { return entity.ltFlags; }
  static void setFlags(DRW_Entity &entity, std::uint8_t flags) { entity.ltFlags = flags; }
  static dwgHandle wire(const DRW_Entity &entity) { return entity.lTypeH; }
  static void setWire(DRW_Entity &entity, const dwgHandle &wire) { entity.lTypeH = wire; }
  static void configureNativeLine(DRW_Line& line) {
    line.ltFlags=2u;line.xDictFlag=1u;line.commonLinkTailValidated=true;
    line.layerH.code=DRW::DwgHardPointer;line.layerH.rawCode=DRW::DwgHardPointer;
    line.layerH.size=1u;line.layerH.ref=39u;line.layerH.ref64=39u;
  }
};

namespace {
void appendBits(dwgBufferW &out, const dwgBufferW &source) {
  for (std::uint64_t bit = 0; bit < source.bitCount(); ++bit)
    out.putBit((source.data()[bit / 8u] >> (7u - (bit & 7u))) & 1u);
}
void putHandle(dwgBufferW &out, std::uint8_t code, std::uint32_t ref) {
  dwgHandle h;
  h.code = code;
  h.ref = ref;
  h.ref64 = ref;
  out.putHandle(h);
}
struct Generated {
  DRW_UnsupportedObject raw;
  std::uint64_t stringStart{0u};
  std::array<std::uint64_t, 5> handles{};
};
Generated material(DRW::Version version, DRW_Material &typed) {
  DRW_TextCodec codec;
  codec.setVersion(version, false);
  dwgBufferW out(&codec);
  out.putObjType(version, 503u);
  putHandle(out, 0u, 33u);
  out.putBitShort(0u);
  out.putBitLong(1);
  out.putBit(1u);
  if (version > DRW::AC1024)
    out.putBit(0u);
  out.putBit(0u); // bounded body payload; this observer checks the common links
  const auto bodyBits = out.bitCount();
  Generated result;
  result.handles[0] = out.bitCount();
  putHandle(out, 4u, 14u);
  result.handles[1] = out.bitCount();
  putHandle(out, 4u, 14u);
  out.alignToByte();
  auto &raw = result.raw;
  raw.m_rawBytes = out.data();
  raw.m_bodyBitSize = static_cast<std::uint32_t>(out.bitCount() - bodyBits);
  raw.m_version = version;
  raw.m_handle = 33u;
  raw.m_parentHandle = 14u;
  raw.m_isCustomClass = true;
  raw.m_objectType = 503;
  raw.m_recordName = "MATERIAL";
  raw.m_className = "AcDbMaterial";
  raw.m_numReactors = 1;
  raw.m_reactorHandles = {14u};
  raw.m_xDictFlag = 1u;
  typed.handle = 33u;
  typed.parentHandle = 14u;
  typed.reactorHandles = {14u};
  typed.setDwgCommonObjectState(1, 1u, false);
  return result;
}
Generated dictionary(DRW::Version version, DRW_Dictionary &typed) {
  DRW_TextCodec codec;
  codec.setVersion(version, false);
  dwgBufferW out(&codec), strings(&codec);
  out.putObjType(version, 42u);
  putHandle(out, 0u, 14u);
  out.putBitShort(0u);
  out.putBitLong(version == DRW::AC1024 ? 0 : 1);
  out.putBit(1u);
  if (version > DRW::AC1024)
    out.putBit(0u);
  out.putBitLong(3);
  out.putBitShort(1u);
  out.putRawChar8(0u);
  typed.handle = 14u;
  typed.parentHandle = 10u;
  typed.cloning = 1;
  typed.hardOwner = 0;
  typed.m_entries = {{"ByBlock", 31u}, {"ByLayer", 32u}, {"Global", 33u}};
  for (const auto &entry : typed.m_entries) {
    strings.putBitShort(static_cast<std::uint16_t>(entry.m_name.size()));
    for (const unsigned char c : entry.m_name)
      strings.putRawShort16(c);
  }
  Generated result;
  result.stringStart = out.bitCount();
  appendBits(out, strings);
  out.putRawShort16(static_cast<std::uint16_t>(strings.bitCount()));
  out.putBit(1u);
  const auto bodyBits = out.bitCount();
  result.handles[0] = out.bitCount();
  putHandle(out, 4u, 10u);
  std::size_t at = 1u;
  if (version > DRW::AC1024) {
    result.handles[at++] = out.bitCount();
    putHandle(out, 4u, 10u);
  }
  for (const auto &entry : typed.m_entries) {
    result.handles[at++] = out.bitCount();
    putHandle(out, 2u, entry.m_handle);
  }
  out.alignToByte();
  auto &raw = result.raw;
  raw.m_rawBytes = out.data();
  raw.m_bodyBitSize = static_cast<std::uint32_t>(out.bitCount() - bodyBits);
  raw.m_version = version;
  raw.m_handle = 14u;
  raw.m_parentHandle = 10u;
  raw.m_objectType = 42;
  raw.m_xDictFlag = 1u;
  if (version > DRW::AC1024) {
    raw.m_numReactors = 1;
    raw.m_reactorHandles = {10u};
  }
  return result;
}
void flip(std::vector<std::uint8_t> &bytes, std::uint64_t bit) {
  bytes[bit / 8u] ^= static_cast<std::uint8_t>(1u << (7u - (bit & 7u)));
}

class DictionaryFrameWriter final : public dwgWriter24 {
public:
  DictionaryFrameWriter(std::ofstream *stream, DRW_Header *header,
                        DRW::Version version)
      : dwgWriter24(stream, header) { m_version = version; }

  bool resolvedLinetype(DRW_Entity &entity, std::uint8_t flags, std::uint32_t handle) {
    ScopedEntityLinetype restore(entity);
    return resolveEntityLinetype(entity) && DrwEntityEncodeTestAccess::flags(entity) == flags
        && entity.dwgLinetypeHandle() == handle;
  }

  void seedLinetype(const std::string &name, std::uint32_t handle) {
    m_writingCtx.ltypeMap[name] = handle;
  }

  bool emit(std::uint32_t self, std::uint32_t owner, std::uint16_t cloning,
            std::uint8_t ownerRole, bool withEntry = false,
            long failAllocation = -1, bool failAfterFrame = false) {
    beginObject(self);
    m_objectBody.putObjType(m_version, DRW_Dictionary::kDwgFixedType);
    putHandle(m_objectBody, 0u, self);
    m_objectBody.putBitShort(0u); // no EED
    m_objectBody.putBitLong(0);   // no reactors
    m_objectBody.putBit(1u);      // no extension dictionary
    if (m_version > DRW::AC1024) m_objectBody.putBit(0u);
    m_objectBody.putBitLong(withEntry ? 1 : 0);
    m_objectBody.putBitShort(cloning);
    m_objectBody.putRawChar8(0u);
    if (withEntry) {
      m_objectStrings.putVariableText(m_version, "ENTRY");
    }
    putHandle(m_objectHandles, ownerRole, owner);
    if (withEntry) putHandle(m_objectHandles, 2u, 0x31u);
    if (failAfterFrame)
      DwgBlockRecordXrefWireTestAccess::armAfterEmptyGroupFrame(*this);
    allocationCountdown = failAllocation;
    allocationTriggered = false;
    finishObject();
    allocationCountdown = -1;
    return !objectWriteFailed();
  }

  bool emitObservedPlanarLine(unsigned nearMiss = 0u, bool failAfterFrame = false,
                              long failAllocation = -1, bool implicitByLayer = false) {
    static constexpr std::array<std::uint8_t, 41> witnessedBody{{
      0x04, 0xc0, 0x4d, 0xa5, 0x37, 0x00, 0x01, 0x0e, 0xc0, 0x00, 0x00,
      0x00, 0x00, 0x00, 0x3c, 0x0f, 0xf0, 0x00, 0x00, 0x00, 0x00, 0x00,
      0x01, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x0c,
      0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x51, 0x03}};
    static constexpr std::array<std::uint8_t, 5> witnessedHandles{{0x30, 0x51, 0x12, 0x51, 0x10}};
    auto body = witnessedBody;
    std::vector<std::uint8_t> handles(witnessedHandles.begin(), witnessedHandles.end());
    if (implicitByLayer) {
      body[4] &= 0xfcu; // common linetype flags 00: BYLAYER
      handles.resize(3u); // no linetype handle for flags 00
    }
    switch (nearMiss) {
    case 1u: body[5] ^= 0x10u; break; // changed common material flag
    case 2u: handles[0] ^= 0x10u; break; // xdict role
    case 3u: handles[1] ^= 0x10u; break; // layer role
    case 4u: handles[2] ^= 0x01u; break; // layer target
    case 5u: handles[3] ^= 0x10u; break; // linetype role
    case 6u: handles[4] ^= 0x01u; break; // linetype target
    case 7u: handles[1] = 0x52u; handles.insert(handles.begin() + 2, 0u); break;
    case 8u: body[8] ^= 0x40u; break; // nonzero-Z flag
    case 9u: body[3] ^= 0x40u; break; // self token mismatches current handle
    case 10u: body[4] ^= 0x40u; break; // missing-xdict flag
    default: break;
    }
    beginObject(0x36u);
    m_objectBody.putBytes(body.data(), body.size());
    m_objectHandles.putBytes(handles.data(), handles.size());
    if (failAfterFrame)
      DwgBlockRecordXrefWireTestAccess::armAfterSelectedPlanarLineFrame(*this);
    allocationCountdown = failAllocation;
    allocationTriggered = false;
    finishObject();
    allocationCountdown = -1;
    return !objectWriteFailed();
  }

  bool emitObservedLtypeControl(unsigned nearMiss = 0u, bool failAfterFrame = false,
                                long failAllocation = -1) {
    std::array<std::uint8_t, 6> body{{0x0e,0x00,0x41,0x68,0x80,0x80}};
    std::vector<std::uint8_t> handles{0x40,0x30,0x21,0x11,0x31,0x10,0x31,0x0f};
    const auto flipBody = [&](unsigned bit) { body[bit / 8u] ^= 0x80u >> (bit % 8u); };
    switch (nearMiss) {
    case 1u: flipBody(2u); break;   // type
    case 2u: flipBody(18u); break;  // self
    case 3u: flipBody(26u); break;  // EED
    case 4u: flipBody(28u); break;  // reactors
    case 5u: flipBody(30u); break;  // xdict flag
    case 6u: flipBody(40u); break;  // count
    case 7u: flipBody(41u); break;  // no-string flag
    case 8u: handles[0] ^= 0x10u; break; // owner role
    case 9u: handles[1] ^= 0x10u; break; // xdict role
    case 10u: handles[2] ^= 0x10u; break; // counted role
    case 11u: handles[3] ^= 0x01u; break; // counted target
    case 12u: handles[4] ^= 0x10u; break; // BYLAYER role
    case 13u: handles[5] ^= 0x01u; break; // BYLAYER target
    case 14u: handles[6] ^= 0x10u; break; // BYBLOCK role
    case 15u: handles[7] ^= 0x01u; break; // BYBLOCK target
    case 16u: handles[2] = 0x22u; handles.insert(handles.begin() + 3, 0u); break;
    default: break;
    }
    beginObject(nearMiss == 19u ? DRW::DwgViewControlHandle : DRW::DwgLtypeControlHandle);
    for (unsigned bit = 0; bit < 42u; ++bit)
      m_objectBody.putBit((body[bit / 8u] >> (7u - bit % 8u)) & 1u);
    if (nearMiss == 17u) m_objectStrings.putBit(1u);
    if (nearMiss == 18u) m_objectBody.putBit(0u);
    m_objectHandles.putBytes(handles.data(), handles.size());
    if (failAfterFrame)
      DwgBlockRecordXrefWireTestAccess::armAfterSelectedLtypeControlFrame(*this);
    allocationCountdown = failAllocation;
    allocationTriggered = false;
    finishObject();
    allocationCountdown = -1;
    return !objectWriteFailed();
  }

  bool emitSelectedControl(bool initializer, bool injectFailure, long failAllocation = -1) {
    if (injectFailure)
      DwgBlockRecordXrefWireTestAccess::armAfterSelectedLtypeControlFrame(*this);
    const std::vector<std::uint32_t> children{
      DRW::DwgLtypeContinuousHandle, DRW::DwgLtypeByLayerHandle, DRW::DwgLtypeByBlockHandle};
    allocationCountdown = failAllocation;
    allocationTriggered = false;
    const bool emitted = initializer
      ? emitControlObject(DRW::DwgLTypeControlObjectType, DRW::DwgLtypeControlHandle, 1u,
                          {DRW::DwgLtypeContinuousHandle, DRW::DwgLtypeByLayerHandle,
                           DRW::DwgLtypeByBlockHandle})
      : emitControlObject(DRW::DwgLTypeControlObjectType, DRW::DwgLtypeControlHandle, 1u, children);
    allocationCountdown = -1;
    return emitted;
  }

  bool emitObservedBlockRecord(bool model, unsigned nearMiss = 0u,
                               bool failAfterFrame = false, long failAllocation = -1) {
    std::array<std::uint8_t, 10> body = model
      ? std::array<std::uint8_t, 10>{{0x0c,0x40,0x45,0xe9,0x01,0x01,0xa8,0x02,0x80,0x08}}
      : std::array<std::uint8_t, 10>{{0x0c,0x40,0x46,0x29,0x02,0xa8,0x02,0x80,0x08,0x00}};
    std::vector<std::uint8_t> handles = model
      ? std::vector<std::uint8_t>{0x41,0x01,0x30,0x50,0x31,0x1b,0x31,0x36,0x31,0x1c,0x50}
      : std::vector<std::uint8_t>{0x41,0x01,0x30,0x50,0x31,0x1d,0x31,0x1e,0x50};
    const unsigned bodyBits = model ? 75u : 67u;
    if (nearMiss == 1u) body[0] ^= 0x20u; // type
    if (nearMiss == 2u) body[2] ^= 0x20u; // self
    if (nearMiss == 3u) body[3] ^= 0x10u; // common EED/header
    if (nearMiss == 4u) body[4] ^= 0x01u; // scalar state/count
    if (nearMiss == 5u) handles[0] ^= 0x10u; // owner role
    if (nearMiss == 6u) handles[2] ^= 0x10u; // xdict role
    if (nearMiss == 7u) handles[3] ^= 0x10u; // xref role
    if (nearMiss == 8u) handles[4] ^= 0x10u; // block role
    if (nearMiss == 9u) handles[5] ^= 0x01u; // block target
    if (nearMiss == 10u) handles[6] ^= 0x10u; // owned/end role
    if (nearMiss == 11u) handles.back() ^= 0x10u; // layout role
    beginObject(nearMiss == 12u ? 0x19u : (model ? 0x17u : 0x18u));
    for (unsigned bit = 0; bit < bodyBits; ++bit)
      m_objectBody.putBit((body[bit / 8u] >> (7u - bit % 8u)) & 1u);
    m_objectStrings.putVariableText(m_version,
        nearMiss == 13u ? "*Other_Space" : model ? "*Model_Space" : "*Paper_Space");
    m_objectStrings.putVariableText(m_version, nearMiss == 14u ? "x" : "");
    m_objectStrings.putVariableText(m_version, nearMiss == 15u ? "x" : "");
    if (nearMiss == 16u) m_objectStrings.data()[1] ^= 0x01u; // name bytes
    if (nearMiss == 17u) m_objectBody.putBit(0u); // different scalar width
    m_objectHandles.putBytes(handles.data(), handles.size());
    if (failAfterFrame)
      DwgBlockRecordXrefWireTestAccess::armAfterSelectedBlockRecordFrame(*this);
    allocationCountdown = failAllocation;
    allocationTriggered = false;
    finishObject();
    allocationCountdown = -1;
    return !objectWriteFailed();
  }

  bool emitSelectedBlockRecord(bool model, bool failAfterFrame, long failAllocation = -1,
                               bool withMetadata = false) {
    const std::vector<std::uint32_t> entities = model ? std::vector<std::uint32_t>{0x36u}
                                                      : std::vector<std::uint32_t>{};
    DwgBlockRecordWriteMetadata metadata;
    metadata.flags = 32; // not serialized by the modern block-record body
    metadata.xrefIndex = 5; // ignored by this version
    metadata.canExplode = false;
    if (failAfterFrame)
      DwgBlockRecordXrefWireTestAccess::armAfterSelectedBlockRecordFrame(*this);
    allocationCountdown = failAllocation;
    allocationTriggered = false;
    const bool emitted = emitBlockRecord(model ? 0x17u : 0x18u,
        model ? "*Model_Space" : "*Paper_Space", DRW_Coord{0.,0.,0.},
        model ? 0x1bu : 0x1du, model ? 0x1cu : 0x1eu, entities, {}, 0,
        withMetadata ? &metadata : nullptr);
    allocationCountdown = -1;
    return emitted;
  }

  std::size_t objectCount() const { return m_objectMap.size(); }
  std::uint64_t nextGeneration() const { return m_nextDwgObjectFrameGeneration; }
  bool hasEmitted(std::uint32_t handle) const {
    return m_emittedDwgObjectHandles.count(handle) != 0u;
  }
  bool receiptValid() const {
    DRW::DwgObjectFrameReceipt receipt;
    return getLastDwgObjectFrame(receipt);
  }
  bool receiptPointsTo(std::uint32_t handle) const {
    DRW::DwgObjectFrameReceipt receipt;
    return getLastDwgObjectFrame(receipt) && receipt.objectHandle == handle;
  }
  bool selectedBlockOccurrences(bool model) const {
    DRW::DwgObjectFrameReceipt receipt;
    if (!getLastDwgObjectFrame(receipt) || receipt.objectHandle != (model ? 0x17u : 0x18u)) return false;
    struct Expected { std::uint8_t code; std::uint32_t ref; std::uint64_t bits; };
    std::vector<Expected> expected{{4,1,16},{3,0,8},{5,0,8},
        {3,model ? 0x1bu : 0x1du,16}};
    if (model) expected.push_back({3,0x36,16});
    expected.push_back({3,model ? 0x1cu : 0x1eu,16});
    expected.push_back({5,0,8});
    std::uint64_t offset = model ? 298u : 290u;
    std::size_t index = 0;
    bool foundSelf = false;
    for (const auto &occurrence : receipt.occurrences) {
      if (occurrence.stream == DRW::DwgObjectHandleStream::Data) {
        if (foundSelf || occurrence.serializedSegment != DRW::DwgObjectSerializedSegment::Data ||
            occurrence.segmentOrdinal != 0u || occurrence.token.code != 0u ||
            occurrence.token.reference != receipt.objectHandle || occurrence.token.startBit != 10u ||
            occurrence.token.endBit != 26u) return false;
        foundSelf = true;
      }
      if (occurrence.stream != DRW::DwgObjectHandleStream::Handles) continue;
      if (index >= expected.size() || occurrence.serializedSegment != DRW::DwgObjectSerializedSegment::Data ||
          occurrence.objectHandle != receipt.objectHandle || occurrence.segmentOrdinal != index + 1u ||
          occurrence.token.code != expected[index].code || occurrence.token.reference != expected[index].ref ||
          occurrence.token.startBit != offset || occurrence.token.endBit != offset + expected[index].bits)
        return false;
      offset += expected[index++].bits;
    }
    return foundSelf && index == expected.size() && offset == (model ? 386u : 362u);
  }
  void reserveClassHandle(std::uint32_t handle) {
    m_dwgClassInstanceHandleOwners.emplace(handle, 500u);
  }
  bool hasReservedClassHandle(std::uint32_t handle) const {
    return m_dwgClassInstanceHandleOwners.count(handle) != 0u;
  }
  bool hasControl(std::uint32_t handle) const {
    return m_emittedDwgTableControlHandles.count(handle) != 0u;
  }
  std::size_t blockRecordCount() const { return m_emittedDwgBlockRecords.size(); }
};

bool ltypeControlFrameAssembly() {
  struct Trace {
    int stage{0};
    unsigned index{0};
    bool success{false};
    ~Trace() { if (!success) std::cerr << "LTYPE control stage=" << stage << " index=" << index << '\n'; }
  } trace;
  std::ofstream stream;
  DRW_Header header;
  DictionaryFrameWriter writer(&stream, &header, DRW::AC1024);
  trace.stage = 1;
  if (!writer.emitObservedLtypeControl()) return false;
  const auto followingOffset = writer.buffer().size();
  if (!writer.emit(0x44u, 0x34u, 1u, 4u)) return false;
  dwgBuffer bytes(writer.buffer().data(), writer.buffer().size());
  DwgObjectFrame control, following;
  // ODA §20.4.57 assigns the last two roles in BYLAYER/BYBLOCK order.
  // LibreDWG 0.14 labels the same physical slots in the opposite order.
  static const std::vector<std::uint8_t> expected{
    0x0e,0x00,0x41,0x68,0x80,0x90,0x0c,0x08,0x44,0x4c,0x44,0x0c,0x43,0xc0};
  trace.stage = 2;
  if (!control.readAt(bytes, DRW::AC1024, 0u) || control.body() != expected ||
      control.handleStreamBitSize() != 70u ||
      !following.readAt(bytes, DRW::AC1024, followingOffset)) return false;
  for (unsigned nearMiss = 1u; nearMiss <= 19u; ++nearMiss) {
    trace.stage = 3; trace.index = nearMiss;
    DictionaryFrameWriter other(&stream, &header, DRW::AC1024);
    if (!other.emitObservedLtypeControl(nearMiss)) return false;
    dwgBuffer oldBytes(other.buffer().data(), other.buffer().size());
    DwgObjectFrame oldFrame;
    if (!oldFrame.readAt(oldBytes, DRW::AC1024, 0u) ||
        oldFrame.body().size() != (nearMiss == 16u ? 18u : nearMiss == 17u ? 16u : 17u) ||
        oldFrame.handleStreamBitSize() != (nearMiss == 16u ? 72u : 64u)) return false;
  }
  DictionaryFrameWriter newer(&stream, &header, DRW::AC1027);
  trace.stage = 4;
  if (!newer.emitObservedLtypeControl()) return false;
  dwgBuffer newerBytes(newer.buffer().data(), newer.buffer().size());
  DwgObjectFrame newerFrame;
  if (!newerFrame.readAt(newerBytes, DRW::AC1027, 0u) ||
      newerFrame.body().size() != 17u || newerFrame.handleStreamBitSize() != 64u) return false;
  for (const bool initializer : {false, true}) {
    trace.stage = 5; trace.index = initializer ? 1u : 0u;
    DictionaryFrameWriter injected(&stream, &header, DRW::AC1024);
    if (!injected.emit(0x44u, 0x34u, 1u, 4u)) return false;
    const auto before = injected.buffer();
    const auto generation = injected.nextGeneration();
    if (injected.emitSelectedControl(initializer, true) ||
        !DwgBlockRecordXrefWireTestAccess::consumed(injected) ||
        injected.buffer() != before || injected.objectCount() != 1u ||
        !injected.hasEmitted(0x44u) || injected.hasEmitted(DRW::DwgLtypeControlHandle) ||
        injected.hasControl(DRW::DwgLtypeControlHandle) ||
        injected.receiptValid() || injected.nextGeneration() != generation) return false;
    unsigned failures = 0u;
    bool completed = false;
    for (long offset = 0; offset < 256; ++offset) {
      trace.stage = 6; trace.index = static_cast<unsigned>(offset);
      DictionaryFrameWriter candidate(&stream, &header, DRW::AC1024);
      if (!candidate.emit(0x44u, 0x34u, 1u, 4u)) return false;
      const auto snapshot = candidate.buffer();
      const auto beforeGeneration = candidate.nextGeneration();
      const bool emitted = candidate.emitSelectedControl(initializer, false, offset);
      const bool triggered = allocationTriggered;
      allocationCountdown = -1;
      if (!triggered) {
        completed = emitted && candidate.objectCount() == 2u &&
            candidate.hasEmitted(DRW::DwgLtypeControlHandle) &&
            candidate.hasControl(DRW::DwgLtypeControlHandle) && candidate.receiptValid();
        break;
      }
      ++failures;
      if (emitted || candidate.buffer() != snapshot || candidate.objectCount() != 1u ||
          !candidate.hasEmitted(0x44u) || candidate.hasEmitted(DRW::DwgLtypeControlHandle) ||
          candidate.hasControl(DRW::DwgLtypeControlHandle) ||
          (candidate.receiptValid() && !candidate.receiptPointsTo(0x44u)) ||
          candidate.nextGeneration() != beforeGeneration) return false;
    }
    if (!completed || failures == 0u) return false;
  }
  DictionaryFrameWriter conflict(&stream, &header, DRW::AC1024);
  trace.stage = 7;
  if (!conflict.emit(0x44u, 0x34u, 1u, 4u)) return false;
  const auto prior = conflict.buffer();
  const auto generation = conflict.nextGeneration();
  conflict.reserveClassHandle(DRW::DwgLtypeControlHandle);
  trace.success = !conflict.emitObservedLtypeControl() && conflict.buffer() == prior &&
      conflict.objectCount() == 1u && conflict.hasEmitted(0x44u) &&
      !conflict.hasEmitted(DRW::DwgLtypeControlHandle) &&
      conflict.hasReservedClassHandle(DRW::DwgLtypeControlHandle) &&
      !conflict.receiptValid() && conflict.nextGeneration() == generation;
  return trace.success;
}

bool blockRecordFrameAssembly() {
  struct Trace {
    int stage{0}; unsigned index{0}; bool success{false};
    ~Trace() { if (!success) std::cerr << "BLOCK record stage=" << stage << " index=" << index << '\n'; }
  } trace;
  std::ofstream stream;
  DRW_Header header;
  for (const bool model : {true, false}) {
    trace.stage = 1; trace.index = model ? 1u : 0u;
    DictionaryFrameWriter writer(&stream, &header, DRW::AC1024);
    if (!writer.emitObservedBlockRecord(model)) return false;
    const auto followingOffset = writer.buffer().size();
    if (!writer.emit(0x44u, 0x34u, 1u, 4u)) return false;
    dwgBuffer bytes(writer.buffer().data(), writer.buffer().size());
    DwgObjectFrame block, following;
    const std::vector<std::uint8_t> expected = model
      ? std::vector<std::uint8_t>{0x0c,0x40,0x45,0xe9,0x01,0x01,0xa8,0x02,0x80,0x08,
          0x61,0x50,0x02,0x68,0x03,0x78,0x03,0x20,0x03,0x28,0x03,0x60,0x02,0xf8,
          0x02,0x98,0x03,0x80,0x03,0x08,0x03,0x18,0x03,0x28,0x05,0x67,0x00,0x50,
          0x40,0x4c,0x14,0x0c,0x46,0xcc,0x4d,0x8c,0x47,0x14,0x00}
      : std::vector<std::uint8_t>{0x0c,0x40,0x46,0x29,0x02,0xa8,0x02,0x80,0x08,0x61,
          0x50,0x02,0x80,0x03,0x08,0x03,0x80,0x03,0x28,0x03,0x90,0x02,0xf8,0x02,
          0x98,0x03,0x80,0x03,0x08,0x03,0x18,0x03,0x28,0x05,0x67,0x00,0x50,0x40,
          0x4c,0x14,0x0c,0x47,0x4c,0x47,0x94,0x00};
    if (!block.readAt(bytes, DRW::AC1024, 0u) || block.body() != expected ||
        block.handleStreamBitSize() != (model ? 94u : 78u) ||
        !following.readAt(bytes, DRW::AC1024, followingOffset)) return false;
    for (unsigned nearMiss = 1u; nearMiss <= 17u; ++nearMiss) {
      trace.stage = 2; trace.index = nearMiss;
      DictionaryFrameWriter other(&stream, &header, DRW::AC1024);
      if (!other.emitObservedBlockRecord(model, nearMiss)) return false;
      dwgBuffer oldBytes(other.buffer().data(), other.buffer().size());
      DwgObjectFrame oldFrame;
      if (!oldFrame.readAt(oldBytes, DRW::AC1024, 0u) ||
          oldFrame.handleStreamBitSize() != (model ? 88u : 72u) ||
          oldFrame.body() == expected) return false;
    }
    trace.stage = 3;
    DictionaryFrameWriter newer(&stream, &header, DRW::AC1027);
    if (!newer.emitObservedBlockRecord(model)) return false;
    dwgBuffer newerBytes(newer.buffer().data(), newer.buffer().size());
    DwgObjectFrame newerFrame;
    if (!newerFrame.readAt(newerBytes, DRW::AC1027, 0u) ||
        newerFrame.handleStreamBitSize() != (model ? 88u : 72u)) return false;
    for (const bool withMetadata : {false, true}) {
    trace.stage = 4; trace.index = withMetadata ? 1u : 0u;
    DictionaryFrameWriter actual(&stream, &header, DRW::AC1024);
    if (!actual.emit(0x44u, 0x34u, 1u, 4u)) return false;
    const auto blockOffset = actual.buffer().size();
    if (!actual.emitSelectedBlockRecord(model, false, -1, withMetadata) ||
        !actual.selectedBlockOccurrences(model)) return false;
    const auto nextOffset = actual.buffer().size();
    if (!actual.emit(0x45u, 0x34u, 1u, 4u)) return false;
    dwgBuffer actualBytes(actual.buffer().data(), actual.buffer().size());
    DwgObjectFrame previous, actualBlock, next;
    if (!previous.readAt(actualBytes, DRW::AC1024, 0u) ||
        !actualBlock.readAt(actualBytes, DRW::AC1024, blockOffset) ||
        actualBlock.body() != expected || !next.readAt(actualBytes, DRW::AC1024, nextOffset)) return false;
    DictionaryFrameWriter injected(&stream, &header, DRW::AC1024);
    if (!injected.emit(0x44u, 0x34u, 1u, 4u)) return false;
    const auto prior = injected.buffer();
    const auto generation = injected.nextGeneration();
    if (injected.emitSelectedBlockRecord(model, true, -1, withMetadata) ||
        !DwgBlockRecordXrefWireTestAccess::consumed(injected) ||
        injected.buffer() != prior || injected.objectCount() != 1u ||
        !injected.hasEmitted(0x44u) || injected.hasEmitted(model ? 0x17u : 0x18u) ||
        injected.blockRecordCount() != 0u || injected.receiptValid() ||
        injected.nextGeneration() != generation) return false;
    unsigned failures = 0u; bool completed = false;
    for (long offset = 0; offset < 256; ++offset) {
      trace.stage = 5; trace.index = static_cast<unsigned>(offset);
      DictionaryFrameWriter candidate(&stream, &header, DRW::AC1024);
      if (!candidate.emit(0x44u, 0x34u, 1u, 4u)) return false;
      const auto snapshot = candidate.buffer();
      const auto beforeGeneration = candidate.nextGeneration();
      const bool emitted = candidate.emitSelectedBlockRecord(model, false, offset, withMetadata);
      const bool triggered = allocationTriggered;
      allocationCountdown = -1;
      if (!triggered) {
        completed = emitted && candidate.objectCount() == 2u &&
          candidate.hasEmitted(model ? 0x17u : 0x18u) &&
          candidate.blockRecordCount() == 1u && candidate.receiptValid();
        break;
      }
      ++failures;
      if (emitted || candidate.buffer() != snapshot || candidate.objectCount() != 1u ||
          !candidate.hasEmitted(0x44u) || candidate.hasEmitted(model ? 0x17u : 0x18u) ||
          candidate.blockRecordCount() != 0u ||
          (candidate.receiptValid() && !candidate.receiptPointsTo(0x44u)) ||
          candidate.nextGeneration() != beforeGeneration) return false;
    }
    if (!completed || failures == 0u) return false;
    }
    trace.stage = 6;
    DictionaryFrameWriter conflict(&stream, &header, DRW::AC1024);
    if (!conflict.emit(0x44u, 0x34u, 1u, 4u)) return false;
    const auto snapshot = conflict.buffer();
    conflict.reserveClassHandle(model ? 0x17u : 0x18u);
    if (conflict.emitObservedBlockRecord(model) || conflict.buffer() != snapshot ||
        conflict.objectCount() != 1u || !conflict.hasEmitted(0x44u) ||
        conflict.hasEmitted(model ? 0x17u : 0x18u) || conflict.receiptValid()) return false;
  }
  trace.success = true;
  return true;
}

bool entityLinetypeResolution() {
  std::ofstream stream;
  DRW_Header header;
  DictionaryFrameWriter writer(&stream, &header, DRW::AC1024);
  writer.seedLinetype("BYLAYER", DRW::DwgLtypeByLayerHandle);
  writer.seedLinetype("BYBLOCK", DRW::DwgLtypeByBlockHandle);
  writer.seedLinetype("CONTINUOUS", DRW::DwgLtypeContinuousHandle);
  writer.seedLinetype("USER_DASH", 0x62u);
  struct Example { const char *name; std::uint8_t flags; std::uint32_t handle; };
  const Example examples[] = {{"", 0u, 0u}, {"ByLayer", 0u, 0u},
      {"ByBlock", 1u, 0u}, {"Continuous", 2u, 0u}, {"user_dash", 3u, 0x62u}};
  for (const auto &example : examples) {
    DRW_Line line;
    line.lineType = example.name;
    if (!writer.resolvedLinetype(line, example.flags, example.handle)
        || line.dwgLinetypeHandle() != 0u || DrwEntityEncodeTestAccess::flags(line) != 0u)
      return false;
  }
  for (const auto *name : {"BYLAYER", "BYBLOCK", "CONTINUOUS"}) {
    DRW_Line line;
    line.lineType = name;
    line.setDwgLinetypeHandle(0x63u);
    if (!writer.resolvedLinetype(line, 3u, 0x63u)
        || line.dwgLinetypeHandle() != 0x63u || DrwEntityEncodeTestAccess::flags(line) != 0u)
      return false;
  }
  DRW_Line sourceFlags;
  sourceFlags.lineType = "BYBLOCK";
  sourceFlags.setDwgLinetypeHandle(0x63u);
  DrwEntityEncodeTestAccess::setFlags(sourceFlags, 1u);
  if (!writer.resolvedLinetype(sourceFlags, 3u, 0x63u)
      || sourceFlags.dwgLinetypeHandle() != 0x63u
      || DrwEntityEncodeTestAccess::flags(sourceFlags) != 1u) return false;
  DRW_Line missing;
  missing.lineType = "MISSING_DASH";
  if (writer.resolvedLinetype(missing, 3u, 0u)
      || missing.dwgLinetypeHandle() != 0u || DrwEntityEncodeTestAccess::flags(missing) != 0u)
    return false;
  DRW_Line stale;
  stale.lineType = "BYLAYER";
  DrwEntityEncodeTestAccess::setFlags(stale, 3u);
  if (writer.resolvedLinetype(stale, 3u, 0u)
      || stale.dwgLinetypeHandle() != 0u || DrwEntityEncodeTestAccess::flags(stale) != 3u)
    return false;
  DRW_Line named;
  named.lineType = "user_dash";
  DrwEntityEncodeTestAccess::setFlags(named, 3u);
  if (!writer.resolvedLinetype(named, 3u, 0x62u)
      || named.dwgLinetypeHandle() != 0u || DrwEntityEncodeTestAccess::flags(named) != 3u)
    return false;
  DRW_Line retargeted;
  retargeted.lineType = "BYLAYER";
  dwgHandle oldWire;
  oldWire.ref = 0x10u; oldWire.ref64 = (std::uint64_t{1} << 32u) | 0x10u;
  oldWire.code = 4u; oldWire.rawCode = 10u; oldWire.size = 5u;
  DrwEntityEncodeTestAccess::setWire(retargeted, oldWire);
  DrwEntityEncodeTestAccess::setFlags(retargeted, 3u);
  retargeted.setDwgLinetypeHandle(0x63u);
  auto wire = DrwEntityEncodeTestAccess::wire(retargeted);
  if (wire.ref != 0x63u || wire.ref64 != 0x63u || wire.code != DRW::DwgHardPointer
      || wire.rawCode != DRW::DwgHardPointer || wire.size != 0u
      || !writer.resolvedLinetype(retargeted, 3u, 0x63u)) return false;
  retargeted.setDwgLinetypeHandle(0u);
  wire = DrwEntityEncodeTestAccess::wire(retargeted);
  if (wire.ref != 0u || wire.ref64 != 0u || wire.code != 0u || wire.rawCode != 0u || wire.size != 0u
      || DrwEntityEncodeTestAccess::flags(retargeted) != 0u
      || !writer.resolvedLinetype(retargeted, 0u, 0u)) return false;
  retargeted.lineType = "user_dash";
  if (!writer.resolvedLinetype(retargeted, 3u, 0x62u)) return false;
  for (const auto& item : {std::pair<const char*, std::uint8_t>{"BYBLOCK", 1u},
                           {"CONTINUOUS", 2u}}) {
    retargeted.lineType = item.first;
    DrwEntityEncodeTestAccess::setFlags(retargeted, 3u);
    retargeted.setDwgLinetypeHandle(0x63u);
    retargeted.setDwgLinetypeHandle(0u);
    if (DrwEntityEncodeTestAccess::flags(retargeted) != 0u
        || !writer.resolvedLinetype(retargeted, item.second, 0u)
        || DrwEntityEncodeTestAccess::flags(retargeted) != 0u) return false;
  }
  missing.setDwgLinetypeHandle(0x63u);
  return writer.resolvedLinetype(missing, 3u, 0x63u)
      && missing.dwgLinetypeHandle() == 0x63u && DrwEntityEncodeTestAccess::flags(missing) == 0u;
}

bool planarLineFrameAssembly() {
  std::ofstream stream;
  DRW_Header header;
  DictionaryFrameWriter writer(&stream, &header, DRW::AC1024);
  if (!writer.emitObservedPlanarLine()) return false;
  const auto followingOffset = writer.buffer().size();
  if (!writer.emit(0x44u, 0x34u, 1u, 4u)) return false;
  dwgBuffer bytes(writer.buffer().data(), writer.buffer().size());
  DwgObjectFrame line, following;
  static const std::vector<std::uint8_t> expected{
    0x04,0xc0,0x4d,0xa5,0x37,0x00,0x01,0x0e,0xc0,0x00,0x00,0x00,0x00,0x00,
    0x3c,0x0f,0xf0,0x00,0x00,0x00,0x00,0x00,0x01,0x04,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x04,0x0c,0x00,0x00,0x00,0x00,0x00,0x00,0x51,0x03,0x18,
    0x28,0x89,0x28,0x88,0x00};
  if (!line.readAt(bytes, DRW::AC1024, 0u) || line.body() != expected
      || line.handleStreamBitSize() != 47u
      || !following.readAt(bytes, DRW::AC1024, followingOffset)
      || following.handleStreamBitSize() != 20u)
    return false;
  DictionaryFrameWriter implicit(&stream, &header, DRW::AC1024);
  if (!implicit.emitObservedPlanarLine(0u, false, -1, true)) return false;
  dwgBuffer implicitBytes(implicit.buffer().data(), implicit.buffer().size());
  DwgObjectFrame implicitFrame;
  if (!implicitFrame.readAt(implicitBytes, DRW::AC1024, 0u)
      || implicitFrame.body().size() != 45u || implicitFrame.handleStreamBitSize() != 31u)
    return false;
  // Common flags, handle roles/targets/width, geometry and self mismatches
  // must all stay outside the selected path.
  for (unsigned nearMiss = 1u; nearMiss <= 10u; ++nearMiss) {
    DictionaryFrameWriter other(&stream, &header, DRW::AC1024);
    if (!other.emitObservedPlanarLine(nearMiss)) return false;
    dwgBuffer oldBytes(other.buffer().data(), other.buffer().size());
    DwgObjectFrame oldFrame;
    if (!oldFrame.readAt(oldBytes, DRW::AC1024, 0u)
        || oldFrame.body().size() != (nearMiss == 7u ? 50u : 49u)
        || oldFrame.handleStreamBitSize() != (nearMiss == 7u ? 48u : 40u))
      return false;
  }
  DictionaryFrameWriter newer(&stream, &header, DRW::AC1027);
  if (!newer.emitObservedPlanarLine()) return false;
  dwgBuffer newerBytes(newer.buffer().data(), newer.buffer().size());
  DwgObjectFrame newerFrame;
  if (!newerFrame.readAt(newerBytes, DRW::AC1027, 0u)
      || newerFrame.body().size() != 49u || newerFrame.handleStreamBitSize() != 40u)
    return false;
  DictionaryFrameWriter injected(&stream, &header, DRW::AC1024);
  if (!injected.emit(0x44u, 0x34u, 1u, 4u)) return false;
  const auto before = injected.buffer();
  const auto generation = injected.nextGeneration();
  if (injected.emitObservedPlanarLine(0u, true)
      || !DwgBlockRecordXrefWireTestAccess::consumed(injected)
      || injected.buffer() != before || injected.objectCount() != 1u
      || !injected.hasEmitted(0x44u) || injected.hasEmitted(0x36u)
      || injected.receiptValid() || injected.nextGeneration() != generation)
    return false;
  unsigned failures = 0u;
  bool completed = false;
  for (long offset = 0; offset < 64; ++offset) {
    DictionaryFrameWriter candidate(&stream, &header, DRW::AC1024);
    if (!candidate.emit(0x44u, 0x34u, 1u, 4u)) return false;
    const auto beforeFailure = candidate.buffer();
    const auto beforeGeneration = candidate.nextGeneration();
    const bool emitted = candidate.emitObservedPlanarLine(0u, false, offset);
    const bool triggered = allocationTriggered;
    allocationCountdown = -1;
    if (!triggered) {
      completed = emitted && candidate.objectCount() == 2u
          && candidate.hasEmitted(0x36u) && candidate.receiptValid();
      break;
    }
    ++failures;
    if (emitted || candidate.buffer() != beforeFailure
        || candidate.objectCount() != 1u || !candidate.hasEmitted(0x44u)
        || candidate.hasEmitted(0x36u) || candidate.receiptValid()
        || candidate.nextGeneration() != beforeGeneration)
      return false;
  }
  if (!completed || failures == 0u) return false;
  std::cout << "selected LINE frame allocation failures rolled back: "
            << failures << '\n';
  DictionaryFrameWriter conflict(&stream, &header, DRW::AC1024);
  if (!conflict.emit(0x44u, 0x34u, 1u, 4u)) return false;
  const auto prior = conflict.buffer();
  const auto priorGeneration = conflict.nextGeneration();
  conflict.reserveClassHandle(0x36u);
  return !conflict.emitObservedPlanarLine()
      && DwgBlockRecordXrefWireTestAccess::consumed(injected)
      && conflict.buffer() == prior && conflict.objectCount() == 1u
      && conflict.hasEmitted(0x44u) && !conflict.hasEmitted(0x36u)
      && conflict.hasReservedClassHandle(0x36u) && !conflict.receiptValid()
      && conflict.nextGeneration() == priorGeneration;
}

bool dictionaryFrameRollback() {
  std::ofstream stream;
  DRW_Header header;
  unsigned failureCount = 0;
  bool reachedSuccess = false;
  for (long offset = 0; offset < 64; ++offset) {
    DictionaryFrameWriter writer(&stream, &header, DRW::AC1024);
    if (!writer.emit(0x44u, 0x34u, 1u, 4u)) return false;
    const auto prior = writer.buffer();
    const auto generation = writer.nextGeneration();
    if (!writer.receiptValid() || writer.objectCount() != 1u) return false;
    const bool emitted = writer.emit(0x45u, 0x34u, 1u, 4u, false, offset);
    const bool triggered = allocationTriggered;
    allocationCountdown = -1;
    if (!triggered) {
      reachedSuccess = emitted && writer.objectCount() == 2u
          && writer.hasEmitted(0x45u) && writer.receiptValid();
      break;
    }
    ++failureCount;
    if (emitted || writer.buffer() != prior || writer.objectCount() != 1u
        || !writer.hasEmitted(0x44u) || writer.hasEmitted(0x45u)
        || writer.receiptValid() || writer.nextGeneration() != generation)
      return false;
  }
  if (!reachedSuccess || failureCount == 0u) return false;
  std::cout << "empty dictionary frame allocation failures rolled back: "
            << failureCount << '\n';
  DictionaryFrameWriter injected(&stream, &header, DRW::AC1024);
  if (!injected.emit(0x44u, 0x34u, 1u, 4u)) return false;
  const auto beforeInjected = injected.buffer();
  const auto injectedGeneration = injected.nextGeneration();
  if (injected.emit(DRW::DwgAcadGroupDictionaryHandle,
                    DRW::DwgNamedObjectsDictionaryHandle,
                    1u, 4u, false, -1, true)
      || !DwgBlockRecordXrefWireTestAccess::consumed(injected)
      || injected.buffer() != beforeInjected || injected.objectCount() != 1u
      || injected.hasEmitted(DRW::DwgAcadGroupDictionaryHandle)
      || injected.receiptValid() || injected.nextGeneration() != injectedGeneration)
    return false;
  DictionaryFrameWriter conflict(&stream, &header, DRW::AC1024);
  if (!conflict.emit(0x44u, 0x34u, 1u, 4u)) return false;
  const auto prior = conflict.buffer();
  const auto generation = conflict.nextGeneration();
  conflict.reserveClassHandle(0x45u);
  return !conflict.emit(0x45u, 0x34u, 1u, 4u)
      && conflict.buffer() == prior && conflict.objectCount() == 1u
      && conflict.hasEmitted(0x44u) && !conflict.hasEmitted(0x45u)
      && conflict.hasReservedClassHandle(0x45u) && !conflict.receiptValid()
      && conflict.nextGeneration() == generation;
}

bool ltypeControlPhysicalProof() {
  // Locally generated two adjacent frames; no external drawing fixture.
  const std::vector<std::uint8_t> expected{
    0x0e,0x00,0x46,0x0e,0x00,0x41,0x68,0x80,0x90,0x0c,0x08,0x44,0x4c,0x44,0x0c,0x43,0xc0,0x0d,0x9c,
    0x1d,0x00,0x18,0x0e,0x40,0x43,0xeb,0x48,0x20,0x08,0x42,0x10,0x02,0xc8,0x02,0x10,0x02,0x60,0x02,0x78,0x02,0x18,0x02,0x58,0x00,0x00,0x05,0x18,0x01,0x41,0x05,0x50,0xd5,0xc3};
  auto bytes = expected;
  dwgBuffer source(bytes.data(), bytes.size());
  using namespace dwg_ac1024_ltype_control_wire;
  Proof proof;
  const auto inspect = [&] { return dwg_ac1024_ltype_control_wire::inspect(source, DRW::AC1024, 0u, proof); };
  if (!source.setPosition(1u) || !inspect() || source.getPosition() != 1u
      || proof.nextOffset != 19u || proof.control.body().size() != 14u) return false;
  for (const auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021, DRW::AC1027, DRW::AC1032}) {
    if (dwg_ac1024_ltype_control_wire::inspect(source, version, 0u, proof)
        || proof.nextOffset != 0u || source.getPosition() != 1u) return false;
  }
  const auto seal = [&](std::size_t begin, std::size_t end) {
    std::uint16_t crc = 0xc0c1u;
    for (std::size_t i = begin; i < end; ++i) {
      crc ^= bytes[i];
      for (unsigned bit = 0; bit < 8u; ++bit)
        crc = static_cast<std::uint16_t>((crc >> 1u) ^ ((crc & 1u) ? 0xa001u : 0u));
    }
    bytes[end] = static_cast<std::uint8_t>(crc);
    bytes[end + 1u] = static_cast<std::uint8_t>(crc >> 8u);
  };
  // Reseal each body change so rejection exercises the individual fields.
  for (const unsigned bit : {0u, 10u, 22u, 26u, 28u, 30u, 31u, 40u, 41u,
                             42u, 46u, 50u, 54u, 58u, 62u, 66u, 74u,
                             78u, 82u, 90u, 94u, 98u, 106u, 111u}) {
    std::copy(expected.begin(), expected.end(), bytes.begin());
    bytes[3u + bit / 8u] ^= static_cast<std::uint8_t>(0x80u >> (bit & 7u));
    seal(0u, 17u);
    if (inspect() || proof.nextOffset != 0u || source.getPosition() != 1u) return false;
  }
  for (const unsigned bit : {0u, 9u, 10u, 22u}) {
    std::copy(expected.begin(), expected.end(), bytes.begin());
    bytes[22u + bit / 8u] ^= static_cast<std::uint8_t>(0x80u >> (bit & 7u));
    seal(19u, 51u);
    if (inspect()) return false;
  }
  std::copy(expected.begin(), expected.end(), bytes.begin()); bytes[17u] ^= 1u;
  if (inspect()) return false;
  std::copy(expected.begin(), expected.end(), bytes.begin()); bytes[51u] ^= 1u;
  if (inspect()) return false;
  std::copy(expected.begin(), expected.end(), bytes.begin());
  if (!inspect()) return false;
  for (std::size_t size = 0u; size < expected.size(); ++size) {
    dwgBuffer truncated(expected.data(), size);
    if (dwg_ac1024_ltype_control_wire::inspect(truncated, DRW::AC1024, 0u, proof)
        || proof.nextOffset != 0u) return false;
  }
  // Legacy gap form is independently CRC-sealed but must not gain a ticket.
  std::vector<std::uint8_t> legacy{0x11,0x00,0x40,0x0e,0x00,0x41,0x68,0x80,0x80,0x00,0x00,0x00,0x40,0x30,0x21,0x11,0x31,0x10,0x31,0x0f,0,0};
  std::uint16_t crc = 0xc0c1u;
  for (std::size_t i = 0; i < 20u; ++i) {
    crc ^= legacy[i];
    for (unsigned bit = 0; bit < 8u; ++bit)
      crc = static_cast<std::uint16_t>((crc >> 1u) ^ ((crc & 1u) ? 0xa001u : 0u));
  }
  legacy[20] = static_cast<std::uint8_t>(crc); legacy[21] = static_cast<std::uint8_t>(crc >> 8u);
  legacy.insert(legacy.end(), expected.begin() + 19u, expected.end());
  dwgBuffer old(legacy.data(), legacy.size());
  return !dwg_ac1024_ltype_control_wire::inspect(old, DRW::AC1024, 0u, proof)
      && inspect() && source.getPosition() == 1u;
}

bool dictionaryFrameAssembly() {
  std::ofstream stream;
  DRW_Header header;
  DictionaryFrameWriter writer(&stream, &header, DRW::AC1024);
  if (!writer.emit(0x44u, 0x34u, 1u, 4u)) return false;
  const auto followingOffset = writer.buffer().size();
  if (!writer.emit(0x45u, 0x34u, 1u, 4u)) return false;
  dwgBuffer file(writer.buffer().data(), writer.buffer().size());
  DwgObjectFrame first, following;
  if (!first.readAt(file, DRW::AC1024, 0u)
      || !following.readAt(file, DRW::AC1024, followingOffset)
      || first.handleStreamBitSize() != 20u
      || following.handleStreamBitSize() != 20u
      || first.body().size() != 9u || following.body().size() != 9u)
    return false;
  // Two adjacent frames must retain distinct handles and the same owner.
  const auto check = [](const DwgObjectFrame& frame, std::uint32_t self) {
    dwgBuffer data(frame.body().data(), frame.body().size());
    const auto type = data.getObjType(DRW::AC1024);
    const auto own = data.getHandle();
    if (type != 42u || own.ref != self || data.getBitShort() != 0u
        || data.getBitLong() != 0 || data.getBit() != 1u
        || data.getBitLong() != 0 || data.getBitShort() != 1u
        || data.getRawChar8() != 0u || data.getBit() != 0u
        || data.getPosition() * 8u + data.getBitPos() != 52u)
      return false;
    const auto owner = data.getHandle();
    if (!data.isGood() || owner.code != 4u || owner.ref != 0x34u
        || data.getPosition() * 8u + data.getBitPos() != 68u)
      return false;
    for (unsigned n = 0; n < 4u; ++n)
      if (data.getBit() != 0u) return false;
    return data.isGood();
  };
  if (!check(first, 0x44u) || !check(following, 0x45u)) return false;

  // A different cloning policy, a non-soft owner, a nonempty dictionary and
  // AC1027 do not qualify for the new AC1024 selected-body framing.
  for (const auto& trial : std::array<std::pair<std::uint16_t, std::uint8_t>, 2>{{{2u, 4u}, {1u, 5u}}}) {
    DictionaryFrameWriter other(&stream, &header, DRW::AC1024);
    if (!other.emit(0x44u, 0x34u, trial.first, trial.second)) return false;
    dwgBuffer bytes(other.buffer().data(), other.buffer().size());
    DwgObjectFrame frame;
    if (!frame.readAt(bytes, DRW::AC1024, 0u)
        || frame.handleStreamBitSize() != 16u || frame.body().size() != 12u)
      return false;
  }
  DictionaryFrameWriter nonempty(&stream, &header, DRW::AC1024);
  if (!nonempty.emit(0x44u, 0x34u, 1u, 4u, true)) return false;
  dwgBuffer nonemptyBytes(nonempty.buffer().data(), nonempty.buffer().size());
  DwgObjectFrame nonemptyFrame;
  if (!nonemptyFrame.readAt(nonemptyBytes, DRW::AC1024, 0u)
      || nonemptyFrame.handleStreamBitSize() != 32u) return false;
  DictionaryFrameWriter newer(&stream, &header, DRW::AC1027);
  if (!newer.emit(0x44u, 0x34u, 1u, 4u)) return false;
  dwgBuffer newerBytes(newer.buffer().data(), newer.buffer().size());
  DwgObjectFrame newerFrame;
  return newerFrame.readAt(newerBytes, DRW::AC1027, 0u)
      && newerFrame.handleStreamBitSize() == 16u && newerFrame.body().size() == 12u;
}
} // namespace
static bool nativeContinuousLineWire() {
  // Frame body from the documented locally authored ODA AC1024 source.
  std::array<std::uint8_t,44> body{{
      0x04,0xc0,0x4b,0xe5,0x76,0x00,0x01,0x0e,0xc0,0x00,0x00,0x00,0x00,0x00,0x3d,0x0f,
      0xf0,0x00,0x00,0x00,0x00,0x00,0x01,0xc4,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x4c,
      0x0c,0x00,0x00,0x00,0x00,0x00,0x00,0x99,0x03,0x28,0x93,0x80}};
  const auto check=[&]() {
    using dx_raster_wire::detail::Bits;
    dwg_ac1024_planar_line_wire::Geometry g;
    return dwg_ac1024_planar_line_wire::matches(Bits{body.data(),0u,328u},
        Bits{body.data(),329u,345u},47u,true,&g,false,true,true,39u)
        && g.startX==1.25 && g.startY==-2.5 && g.endX==7.0 && g.endY==11.0;
  };
  if (!check()) return false;
  for (const std::size_t bit : {2u,18u,26u,29u,31u,33u,34u,38u,40u,42u,
                                52u,55u,57u,65u,66u,130u,329u,337u}) {
    body[bit/8u]^=static_cast<std::uint8_t>(0x80u>>(bit%8u));
    if (check()) return false;
    body[bit/8u]^=static_cast<std::uint8_t>(0x80u>>(bit%8u));
    if (!check()) return false;
  }
  DRW_Line line;line.handle=47u;line.parentHandle=DRW::NoHandle;line.layer="0";line.lineType="CONTINUOUS";
  line.basePoint={1.25,-2.5,0.0};line.secPoint={7.0,11.0,0.0};DrwEntityEncodeTestAccess::configureNativeLine(line);
  DRW_DwgFramePublication publication;publication.m_version=DRW::AC1024;publication.m_handle=47u;
  publication.m_sourceOffset=2857u;publication.m_sourceMapOrdinal=45u;
  publication.m_sourceOffsetSpace=DRW_DwgFrameOffsetSpace::DecodedBuffer;publication.m_hasSourceLocation=true;
  publication.m_encodedType=19;publication.m_resolvedType=19;publication.m_isEntity=true;
  publication.m_carrier=DRW_DwgFramePublication::Carrier::Typed;
  publication.setCommonLinkEvidence(DRW_DwgCommonLinkEvidence::ValidatedAbsent);
  publication.m_parentHandle=DRW::NoHandle;publication.m_xDictFlag=1u;publication.m_xDictHandle=DRW::NoHandle;
  std::vector<std::uint8_t> physical(body.begin(),body.end());
  DRW_DwgAc1024PlanarSource source{DRW_DwgAc1024PlanarSource::Kind::Line,47u,2857u,45u,
      DRW_DwgFrameOffsetSpace::DecodedBuffer,23u,&physical,&line,nullptr};
  if(!dwg_ac1024_oda_line_source::matches(source,publication,39u)
      ||dwg_ac1024_oda_line_source::matches(source,publication,40u))return false;
  for(std::size_t bit=0u;bit<physical.size()*8u;++bit){
    physical[bit/8u]^=static_cast<std::uint8_t>(0x80u>>(bit%8u));
    if(dwg_ac1024_oda_line_source::matches(source,publication,39u))return false;
    physical[bit/8u]^=static_cast<std::uint8_t>(0x80u>>(bit%8u));
    if(!dwg_ac1024_oda_line_source::matches(source,publication,39u))return false;
  }
  using dx_raster_wire::detail::Bits;
  return !dwg_ac1024_planar_line_wire::matches(Bits{body.data(),0u,328u},
      Bits{body.data(),329u,345u},47u,true,nullptr,false,true,true,40u)
      && !dwg_ac1024_planar_line_wire::matches(Bits{body.data(),0u,328u},
          Bits{body.data(),329u,345u},47u,true,nullptr,true,false,true,39u);
}

int main() {
  if (!nativeContinuousLineWire()) return 1;
  if (!ltypeControlPhysicalProof() || !dictionaryFrameAssembly() || !dictionaryFrameRollback()
      || !entityLinetypeResolution() || !planarLineFrameAssembly() || !ltypeControlFrameAssembly()
      || !blockRecordFrameAssembly()) return 1;
  for (const auto version : {DRW::AC1024, DRW::AC1027}) {
    DRW_Material typedMaterial;
    const auto m = material(version, typedMaterial);
    const auto matchMaterial = [&](const DRW_UnsupportedObject &raw) {
      return version == DRW::AC1024
                 ? dx_ac1024_material_wire::matches(raw, typedMaterial)
                 : dx_ac1027_material_wire::matches(raw, typedMaterial);
    };
    if (!matchMaterial(m.raw))
      return 1;
    for (unsigned i = 0; i < 2; ++i) {
      auto bad = m.raw;
      flip(bad.m_rawBytes, m.handles[i]);
      if (matchMaterial(bad))
        return 1;
    }
    auto truncated = m.raw;
    truncated.m_rawBytes.pop_back();
    if (matchMaterial(truncated))
      return 1;
    auto wrong = m.raw;
    wrong.m_version = version == DRW::AC1024 ? DRW::AC1027 : DRW::AC1024;
    if (matchMaterial(wrong))
      return 1;
    if (!matchMaterial(m.raw))
      return 1;
    DRW_Dictionary typedDictionary;
    typedDictionary.reset();
    const auto d = dictionary(version, typedDictionary);
    const auto matchDictionary = [&](const DRW_UnsupportedObject &raw) {
      return version == DRW::AC1024
                 ? dx_ac1024_material_wire::dictionary(raw, typedDictionary,
                                                       10u)
                 : dx_ac1027_material_wire::dictionary(raw, typedDictionary,
                                                       10u);
    };
    if (!matchDictionary(d.raw))
      return 1;
    for (std::size_t i = 0; i < (version == DRW::AC1024 ? 4u : 5u); ++i) {
      auto bad = d.raw;
      flip(bad.m_rawBytes, d.handles[i]);
      if (matchDictionary(bad))
        return 1;
    }
    auto badName = d.raw;
    flip(badName.m_rawBytes, d.stringStart + 12u);
    if (matchDictionary(badName))
      return 1;
    auto badCount = d.raw;
    badCount.m_numReactors = version == DRW::AC1024 ? 1 : 0;
    if (matchDictionary(badCount))
      return 1;
    auto shortFrame = d.raw;
    shortFrame.m_rawBytes.pop_back();
    if (matchDictionary(shortFrame))
      return 1;
    if (!matchDictionary(d.raw))
      return 1;
  }
}
