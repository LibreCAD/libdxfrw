/******************************************************************************
**  libDXFrw - Library to read/write DXF files (ascii & binary)              **
**                                                                           **
**  Copyright (C) 2016-2022 A. Stebich (librecad@mail.lordofbikes.de)        **
**  Copyright (C) 2011-2015 José F. Soriano, rallazz@gmail.com               **
**  Copyright (C) 2026 LibreCAD (librecad.org)                                **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/
// Public declaration fragment for drw_objects.h; include that umbrella.
// Direct inclusion routes through the complete public header.
#if !defined(LIBDXFRW_DRW_OBJECTS_ASSEMBLING)
#include "drw_objects.h"
#else
#ifndef LIBDXFRW_DRW_OBJECTS_PART_2B_H
#define LIBDXFRW_DRW_OBJECTS_PART_2B_H

//! Class to handle Dictionary (ODA spec sec 20.4.44 fixed type 42)
/*!
 *  Carrier for named-object dictionaries, including entry names and handles.
 */
class DRW_Dictionary : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr int kDwgFixedType = 42;
  static constexpr std::size_t kMaxEntries = 100000;

  DRW_Dictionary() { reset(); }
  DRW_Dictionary(const DRW_Dictionary& o): DRW_TableEntry(o),
      cloning(o.cloning), hardOwner(o.hardOwner), m_entries(o.m_entries),
      countCap(o.countCap), m_dwgEntriesComplete(o.m_dwgEntriesComplete),
      m_legacyDwgCloningAbsent(o.m_legacyDwgCloningAbsent),
      m_dxfRetainedEntryNameBytes(o.m_dxfRetainedEntryNameBytes) {
    tType = o.tType;
    m_pendingEntryName.clear();
  }
  DRW_Dictionary& operator=(const DRW_Dictionary& o) {
    if (this != &o) {
      DRW_TableEntry::operator=(o);
      cloning = o.cloning;
      hardOwner = o.hardOwner;
      m_entries = o.m_entries;
      countCap = o.countCap;
      m_dwgEntriesComplete = o.m_dwgEntriesComplete;
      m_legacyDwgCloningAbsent = o.m_legacyDwgCloningAbsent;
      m_dxfRetainedEntryNameBytes = o.m_dxfRetainedEntryNameBytes;
      m_dxfRetainedPendingEntryNameBytes = 0u;
      m_pendingEntryName.clear();
      tType = o.tType;
    }
    return *this;
  }
  void reset() {
    tType = DRW::DICTIONARY;
    cloning = 0;
    hardOwner = 0;
    countCap.reset();
    // A constructed or DXF-populated dictionary owns its complete entry
    // vector. DWG decoding changes this to false until the complete,
    // counted name/handle stream has passed validation.
    m_dwgEntriesComplete = true;
    m_legacyDwgCloningAbsent = false;
    name.clear();
    m_entries.clear();
    m_pendingEntryName.clear();
    m_dxfRetainedEntryNameBytes = 0u;
    m_dxfRetainedPendingEntryNameBytes = 0u;
    DRW_TableEntry::reset();
  }

protected:
  void markDwgEntriesIncomplete() noexcept { m_dwgEntriesComplete = false; }
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool parseDwgImpl(DRW::Version version, dwgBuffer *buf,
                                  std::uint32_t bs, bool withDefaultHandle);
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;
  LIBDXFRW_NODISCARD bool encodeDwgImpl(DRW::Version version, dwgBufferW *buf,
                                   dwgBufferW *strBuf, dwgBufferW *handleBuf,
                                   bool withDefaultHandle,
                                   bool typedLegacyNulls = false) const;
  LIBDXFRW_NODISCARD bool
  isDwgPayloadValidImpl(DRW::Version version,
                        bool withDefaultHandle) const noexcept;

public:
  struct Entry {
    enum class DxfHandleCode : std::uint16_t {
      Unspecified = 0,
      SoftOwner = 350,
      HardOwner = 360
    };
    UTF8STRING m_name;
    // Some valid DWGs encode a dictionary entry with a null child reference.
    std::uint32_t m_handle = 0;
    // Preserve the source edge code per key; zero keeps the legacy writer
    // policy for newly constructed or DWG-origin entries.
    DxfHandleCode m_dxfHandleCode = DxfHandleCode::Unspecified;
  };
  int cloning;                  /*!< duplicate-record handling (BS) */
  int hardOwner;                /*!< hard-owner flag (RC, R2007+) */
  std::vector<Entry> m_entries; /*!< dictionary entry names and item handles */
  std::optional<DRW_DictionaryCountCap> countCap;
  //! True only when a DWG parser validated every declared name/handle pair.
  LIBDXFRW_NODISCARD bool hasCompleteDwgEntries() const noexcept {
    return m_dwgEntriesComplete;
  }
  //! Observed source presence only; no duplicate-merge semantics are implied.
  LIBDXFRW_NODISCARD bool legacyDwgCloningAbsent() const noexcept {
    return m_legacyDwgCloningAbsent;
  }
  //! Preserve the observed absence for an R14 projection while the current
  //! value remains zero. Equality is not proof that the value was not edited.
  LIBDXFRW_NODISCARD bool omitLegacyDxfCloning(DRW::Version target) const noexcept {
    return target == DRW::AC1014 && m_legacyDwgCloningAbsent && cloning == 0;
  }
  //! True when the DXF name/handle stream is structurally complete.
  LIBDXFRW_NODISCARD bool hasCompleteDxfEntries() const noexcept;
  //! Selected proof helper for a parsed, complete DXF dictionary body.
  //! Compares parser-private pending-name and retained-name state without
  //! exposing or changing the dictionary layout.
  LIBDXFRW_NODISCARD bool sameSelectedDxfEntryState(const DRW_Dictionary& other) const noexcept {
    return m_dwgEntriesComplete && other.m_dwgEntriesComplete
        && m_pendingEntryName.empty() && other.m_pendingEntryName.empty()
        && m_dxfRetainedPendingEntryNameBytes == 0u
        && other.m_dxfRetainedPendingEntryNameBytes == 0u
        && m_dxfRetainedEntryNameBytes == other.m_dxfRetainedEntryNameBytes;
  }
  LIBDXFRW_NODISCARD bool isDwgPayloadValid(DRW::Version version) const noexcept;
  //! DWG DICTIONARY itemhandles are always encoded as soft-owner references;
  //! hardOwner controls the DXF entry ownership policy, not the DWG wire code.
  LIBDXFRW_NODISCARD std::uint8_t dwgItemHandleCode() const noexcept;

private:
  // Keep a DXF entry name private until its following handle is decoded.
  UTF8STRING m_pendingEntryName;
  bool m_dwgEntriesComplete = false;
  bool m_legacyDwgCloningAbsent = false;
  std::size_t m_dxfRetainedEntryNameBytes{0u};
  std::size_t m_dxfRetainedPendingEntryNameBytes{0u};
};

//! Class to handle DICTIONARYWDFLT (AcDbDictionaryWithDefault).
class DRW_DictionaryWithDefault : public DRW_Dictionary {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 513;

  DRW_DictionaryWithDefault() { reset(); }
  DRW_DictionaryWithDefault(const DRW_DictionaryWithDefault& o):
      DRW_Dictionary(o), m_defaultEntryHandle(o.m_defaultEntryHandle),
      m_dxfDefaultEntrySeen(false),
      m_hasDxfDefaultEntry(o.m_hasDxfDefaultEntry) {
    tType = DRW::DICTIONARYWDFLT;
  }
  DRW_DictionaryWithDefault& operator=(const DRW_DictionaryWithDefault& o) {
    if (this != &o) {
      DRW_Dictionary::operator=(o);
      m_defaultEntryHandle = o.m_defaultEntryHandle;
      m_dxfDefaultEntrySeen = false;
      m_hasDxfDefaultEntry = o.m_hasDxfDefaultEntry;
      tType = DRW::DICTIONARYWDFLT;
    }
    return *this;
  }
  void reset() {
    DRW_Dictionary::reset();
    tType = DRW::DICTIONARYWDFLT;
    m_defaultEntryHandle = 0;
    m_dxfDefaultEntrySeen = false;
    m_hasDxfDefaultEntry = false;
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

public:
  std::uint32_t m_defaultEntryHandle = 0;
  //! True when the inherited DXF entries and required default pointer exist.
  LIBDXFRW_NODISCARD bool hasCompleteDxfPayload() const noexcept;
  LIBDXFRW_NODISCARD bool isDwgPayloadValid(DRW::Version version) const noexcept;

private:
  LIBDXFRW_NODISCARD bool encodeDwgForWriter(DRW::Version version, dwgBufferW *buf,
                                        dwgBufferW *strBuf, dwgBufferW *handleBuf,
                                        bool typedLegacyNulls) const;
  // Per-parse duplicate guard: never copy it into a new parser walk.
  bool m_dxfDefaultEntrySeen = false;
  // Persistent completeness evidence for the model, retained by value copies.
  bool m_hasDxfDefaultEntry = false;
};

//! Class to handle DICTIONARYVAR (AcDbDictionaryVar).
class DRW_DictionaryVar : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 512;

  DRW_DictionaryVar() { reset(); }
  void reset() {
    tType = DRW::DICTIONARYVAR;
    m_schema = 0;
    m_value.clear();
    m_dxfRetainedValueBytes = 0u;
    DRW_TableEntry::reset();
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

public:
  int m_schema = 0;   /*!< code 280 */
  UTF8STRING m_value; /*!< code 1 */

private:
  std::size_t m_dxfRetainedValueBytes{0u};
};

//! Class to handle XRECORD (fixed type 0x4f).
class DRW_XRecord : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  DRW_XRecord() { reset(); }
  DRW_XRecord(const DRW_XRecord& o): DRW_TableEntry(o),
      m_cloning(o.m_cloning), m_values(o.m_values),
      m_handleValues(o.m_handleValues), m_dataEntries(o.m_dataEntries),
      m_rawData(o.m_rawData), m_rawDataValid(o.m_rawDataValid),
      m_dxfBodySeen(false), m_dxfHeaderPending(false), m_dxfXdataSeen(false),
      m_dxfRetainedVariantStringBytes(
          o.m_dxfRetainedVariantStringBytes),
      m_dxfCoordinatesExact(o.hasExactDxfCoordinateTuples()),
      m_rawDataVersion(o.m_rawDataVersion),
      m_rawDataSourceRecord(o.m_rawDataSourceRecord) {
    tType = o.tType;
  }
  DRW_XRecord& operator=(const DRW_XRecord& o) {
    if (this != &o) {
      DRW_TableEntry::operator=(o);
      m_cloning = o.m_cloning;
      m_values = o.m_values;
      m_handleValues = o.m_handleValues;
      m_dataEntries = o.m_dataEntries;
      m_dxfRetainedVariantStringBytes =
          o.m_dxfRetainedVariantStringBytes;
      m_rawData = o.m_rawData;
      m_rawDataValid = o.m_rawDataValid;
      m_dxfBodySeen = false;
      m_dxfHeaderPending = false;
      m_dxfXdataSeen = false;
      m_dxfCoordinateMask = 0;
      m_dxfCoordinatesExact = o.hasExactDxfCoordinateTuples();
      m_rawDataVersion = o.m_rawDataVersion;
      m_rawDataSourceRecord = o.m_rawDataSourceRecord;
      tType = o.tType;
    }
    return *this;
  }
  void reset() {
    tType = DRW::XRECORD;
    m_cloning = 0;
    m_values.clear();
    m_handleValues.clear();
    m_dataEntries.clear();
    m_dxfRetainedVariantStringBytes = 0u;
    m_rawData.clear();
    m_rawDataValid = false;
    m_dxfBodySeen = false;
    m_dxfHeaderPending = false;
    m_dxfXdataSeen = false;
    m_dxfCoordinateMask = 0;
    m_dxfCoordinatesExact = true;
    m_rawDataVersion = DRW::UNKNOWNV;
    m_rawDataSourceRecord.reset();
    DRW_TableEntry::reset();
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

public:
  int m_cloning = 0; /*!< duplicate-record handling, code 280 */
  std::vector<DRW_Variant> m_values;
  std::vector<std::pair<int, std::uint32_t>>
      m_handleValues; /*!< DXF code + object id */
  // Ordered DWG data-block pairs. m_values and m_handleValues remain the
  // compatibility views used by existing callers; this carrier preserves
  // interleaving and the full 64-bit payload of handle-valued pairs.
  std::vector<DRW_Variant> m_dataEntries;
  // Exact declared DWG data-block bytes for a bounded but unsupported pair.
  // They are replayed relative to the current bit cursor, not byte-aligned.
  std::vector<std::uint8_t> m_rawData;
  bool m_rawDataValid = false;

  LIBDXFRW_NODISCARD DRW::Version dwgRawDataVersion() const noexcept {
    return m_rawDataVersion;
  }
  // An opaque block can contain undiscovered references and versioned text.
  // Replay requires the parser's exact source state; reset() before replacing
  // it with a complete typed payload. Clearing the validity flag alone must
  // not silently discard the unsupported part of a parsed record.
  LIBDXFRW_NODISCARD bool canReplayDwgRawData(DRW::Version version) const noexcept;
  LIBDXFRW_NODISCARD bool hasDwgRawDataSourceRecord() const noexcept {
    return m_rawDataSourceRecord != nullptr;
  }

  // Canonical complete XYZ tuples fit COORD exactly. Partial, repeated or
  // reordered physical components remain tolerant-readable, with their exact
  // spelling in the raw companion, but cannot be emitted through this typed
  // carrier without an explicit reconstruction. reset() before replacing an
  // inexact parsed payload; editing the vectors does not clear its provenance.
  LIBDXFRW_NODISCARD bool hasExactDxfCoordinateTuples() const noexcept {
    return m_dxfCoordinatesExact && m_dxfCoordinateMask == 0;
  }

private:
  bool m_dxfBodySeen = false;
  bool m_dxfHeaderPending = false;
  bool m_dxfXdataSeen = false;
  std::size_t m_dxfRetainedVariantStringBytes{0u};
  std::uint8_t m_dxfCoordinateMask = 0;
  bool m_dxfCoordinatesExact = true;
  DRW::Version m_rawDataVersion = DRW::UNKNOWNV;
  // Copies share this immutable snapshot, while all editable public payloads
  // remain deep copies. The snapshot itself has no snapshot pointer/cycle.
  std::shared_ptr<const DRW_XRecord> m_rawDataSourceRecord;
};

//! Value payload used by FIELD and TABLE/TABLECONTENT objects.
struct DRW_CadValue {
  int m_formatFlags = 0;
  int m_dataType = 0;
  std::uint32_t m_dataSize = 0;
  int m_unitType = 0;
  DRW_Variant m_value;
  UTF8STRING m_formatString;
  UTF8STRING m_valueString;
  std::uint32_t m_handle = 0;
  std::vector<std::uint8_t> m_rawData;
  // ODA §20.4.99 uses one-based bit names: bit 1 (mask 0x01) marks kGeneral
  // and suppresses its type-specific payload. FIELD keeps its own observed
  // profile in hasDwgFieldPayload().
  LIBDXFRW_NODISCARD bool hasDwgPayload(DRW::Version version) const noexcept {
    return version <= DRW::AC1018 || (m_formatFlags & 0x01) == 0;
  }
  // ODA §20.4.99: format flag bit 1 (mask 0x01) suppresses the type-specific
  // FIELD payload while retaining the data-type BL. Flag bit 2 alone does not
  // suppress it; the AC1021 checksum-child source profile uses flags=2/type=2.
  LIBDXFRW_NODISCARD bool hasDwgFieldPayload(DRW::Version version) const noexcept {
    return version <= DRW::AC1018 || (m_formatFlags & 0x01) == 0;
  }
};

//! Class to handle FIELD (AcDbField).
class DRW_Field : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 516;
  static constexpr std::size_t kMaxItems = 100000;

  enum class DwgReferenceKind {
    ChildField,
    Object,
    CadValueObjectId,
    FieldListMember
  };
  struct DwgReferencePolicy {
    DRW::DwgHandleReferenceCode wireHandleCode = DRW::DwgNullReference;
    bool hasHandleStreamSlot = false;
    bool allowsNull = false;
  };

  struct ChildValue {
    UTF8STRING m_key;
    DRW_CadValue m_value;
  };

  DRW_Field() { reset(); }
  void reset() {
    tType = DRW::FIELD;
    m_evaluatorId.clear();
    m_fieldCode.clear();
    m_formatString.clear();
    m_evaluationOptionFlags = 0;
    m_filingOptionFlags = 0;
    m_fieldStateFlags = 0;
    m_evaluationStatusFlags = 0;
    m_evaluationErrorCode = 0;
    m_evaluationErrorMessage.clear();
    m_value = DRW_CadValue();
    m_valueString.clear();
    m_valueStringLength = 0;
    m_childHandles.clear();
    m_objectHandles.clear();
    m_childValues.clear();
    m_dwgPayloadComplete = true;
    DRW_TableEntry::reset();
  }

protected:
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

public:
  //! False only when a DWG FIELD body was retained as raw data after an
  //! unsupported but bounded decode. Constructed and DXF FIELDs are complete.
  LIBDXFRW_NODISCARD bool hasCompleteDwgPayload() const noexcept {
    return m_dwgPayloadComplete;
  }
  //! True when a type-64 CadValue occupies a FIELD handle-stream slot.
  LIBDXFRW_NODISCARD static bool
  cadValueHasDwgObjectHandle(DRW::Version version,
                             const DRW_CadValue &value) noexcept;
  //! DWG FIELD/FIELDLIST handle-stream policy shared by parsers and writers.
  LIBDXFRW_NODISCARD static DwgReferencePolicy
  dwgReferencePolicy(DRW::Version version, DwgReferenceKind kind,
                     const DRW_CadValue *value = nullptr) noexcept;
  LIBDXFRW_NODISCARD bool isDwgPayloadValid(DRW::Version version) const noexcept;

  UTF8STRING m_evaluatorId;
  UTF8STRING m_fieldCode;
  UTF8STRING m_formatString;
  int m_evaluationOptionFlags = 0;
  int m_filingOptionFlags = 0;
  int m_fieldStateFlags = 0;
  int m_evaluationStatusFlags = 0;
  int m_evaluationErrorCode = 0;
  UTF8STRING m_evaluationErrorMessage;
  DRW_CadValue m_value;
  UTF8STRING m_valueString;
  int m_valueStringLength = 0;
  std::vector<std::uint32_t> m_childHandles;
  std::vector<std::uint32_t> m_objectHandles;
  std::vector<ChildValue> m_childValues;

private:
  bool m_dwgPayloadComplete = true;
};

//! Immutable parser receipt for one complete AcDbField custom object.
//!
//! The payload is retained in its typed representation so a writer can prove
//! that a DWG source object has not been changed before replacing its raw
//! frame. Constructed and DXF-backed FIELD objects intentionally have no such
//! receipt.
struct DRW_DwgFieldPayloadReceipt {
  DRW::Version m_version = DRW::UNKNOWNV;
  std::uint32_t m_fieldHandle = DRW::NoHandle;
  std::uint32_t m_sourceOffset = 0;
  std::uint64_t m_sourceMapOrdinal = 0;
  DRW_DwgFrameOffsetSpace m_sourceOffsetSpace =
      DRW_DwgFrameOffsetSpace::Unknown;
  bool m_hasSourceLocation = false;
  bool m_complete = false;
  int m_encodedType = 0;
  int m_resolvedType = 0;
  UTF8STRING m_recordName;
  UTF8STRING m_className;
  std::optional<std::uint64_t> m_classStreamOrdinal;
  DRW_Field m_field;
};

//! Class to handle FIELDLIST (AcDbFieldList).
class DRW_FieldList : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 515;

  DRW_FieldList() { reset(); }
  void reset() {
    tType = DRW::FIELDLIST;
    m_unknown = 0;
    m_fieldHandles.clear();
    m_dwgEntriesComplete = false;
    DRW_TableEntry::reset();
  }

protected:
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

public:
  //! True only after DWG parsing retained every declared handle slot.
  bool hasCompleteDwgEntries() const noexcept { return m_dwgEntriesComplete; }
  LIBDXFRW_NODISCARD bool isDwgPayloadValid(DRW::Version version) const noexcept;

  int m_unknown = 0;
  std::vector<std::uint32_t> m_fieldHandles;

private:
  bool m_dwgEntriesComplete = false;
};

//! Class to handle DATATABLE (AcDbDataTable) — a hidden key/value table that
//! carries no geometry.  ODA / libreDWG dwg2.spec DATATABLE.  The body layout
//! (a columns×rows array of bit-packed cell values) is only partially
//! documented — libreDWG marks it "(varies) TODO" / DEBUG_CLASS. The reliable
//! prefix is decoded first, and the body walk is bounded by the object and
//! detached-string streams. An incomplete primitive fails closed; the raw
//! shelf still preserves the exact byte image for same-version replay.
class DRW_DataTable : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  // 520 is MESH (AcDbSubDMesh) in the writer's fixed entity class map.
  // DATATABLE is an object class — keep it off the MESH ordinal.
  static constexpr std::uint16_t kDwgClassNum = 531;

  //! One cell of a DATATABLE column.  A cell always carries all three
  //! variants on the wire (long/double/string); the column's type selects
  //! which one is meaningful.
  struct Row {
    std::int32_t dataLong = 0; /*!< DXF 93 */
    double dataDouble = 0.0;   /*!< DXF 40 */
    UTF8STRING dataString;     /*!< DXF 3 */
  };
  //! One DATATABLE column: a cell type, a column name and the rows.
  struct Column {
    std::int32_t type = 0; /*!< DXF 92 */
    UTF8STRING text;       /*!< DXF 2 (column name) */
    std::vector<Row> rows;
  };

  DRW_DataTable() { reset(); }
  void reset() {
    tType = DRW::DATATABLE;
    flags = 0;
    columnCount = 0;
    rowCount = 0;
    tableName.clear();
    columns.clear();
    dxfColumnNameSeen.clear();
    rowHandles.clear();
    dxfRowHandleSet.clear();
    dxfColumn = -1;
    dxfProjectionComplete = true;
    dxfSeenFields = 0u;
    dxfRetainedStringBytes = 0u;
    dxfStoredCellCount = 0u;
    dxfRetainedStringLease.reset();
    DRW_TableEntry::reset();
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;

public:
  int flags = 0;        /*!< DXF 70 */
  int columnCount = 0;  /*!< DXF 90 (num_cols) */
  int rowCount = 0;     /*!< DXF 91 (num_rows) */
  UTF8STRING tableName; /*!< DXF 1 */
  std::vector<Column> columns;
  //! DXF group-360 child references in file order. Their row-XRECORD role is
  //! observed in the supported source profile; consumers must still resolve
  //! and validate targets before writing a graph.
  std::vector<std::uint32_t> rowHandles;

  bool isDxfPayloadWritable() const noexcept;

  bool hasCompleteDxfProjection() const noexcept {
    if (!dxfProjectionComplete || (dxfSeenFields & 0x0fu) != 0x0fu
        || dxfColumnNameSeen.size() != columns.size()
        || dxfRowHandleSet.size() != rowHandles.size())
      return false;
    for (const bool seen : dxfColumnNameSeen)
      if (!seen)
        return false;
    for (const std::uint32_t target : rowHandles)
      if (target == 0u || target == DRW::NoHandle
          || target == handle
          || target == static_cast<std::uint32_t>(parentHandle))
        return false;
    return isDxfPayloadWritable();
  }

private:
  int dxfColumn = -1;
  bool dxfProjectionComplete = true;
  std::uint8_t dxfSeenFields = 0u;
  std::vector<bool> dxfColumnNameSeen;
  std::unordered_set<std::uint32_t> dxfRowHandleSet;
  std::size_t dxfRetainedStringBytes = 0u;
  std::size_t dxfStoredCellCount = 0u;
  std::shared_ptr<DxfReadRetainedLease> dxfRetainedStringLease;
};

//! Class to handle RASTERVARIABLES (AcDbRasterVariables).
class DRW_RasterVariables : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 505;

  DRW_RasterVariables() { reset(); }
  void reset() {
    tType = DRW::RASTERVARIABLES;
    m_classVersion = 0;
    m_imageFrame = 0;
    m_imageQuality = 0;
    m_units = 0;
    DRW_TableEntry::reset();
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

public:
  int m_classVersion = 0;
  int m_imageFrame = 0;
  int m_imageQuality = 0;
  int m_units = 0;
};

//! Class to handle WIPEOUTVARIABLES (AcDbWipeoutVariables) — the drawing-wide
//! wipeout/image display-frame flag. ODA / libreDWG dwg2.spec WIPEOUTVARIABLES.
class DRW_WipeoutVariables : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 529;

  DRW_WipeoutVariables() { reset(); }
  void reset() {
    tType = DRW::UNKNOWNT;
    m_classVersion = 0;
    m_displayFrame = 0;
    DRW_TableEntry::reset();
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

public:
  std::int32_t m_classVersion = 0; /*!< DXF group 90; documented value 0 */
  std::uint16_t m_displayFrame = 0; /*!< global display-frame flag, DXF 70 */
};

//! Class to handle SORTENTSTABLE (AcDbSortentsTable).
class DRW_SortEntsTable : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 514;
  static constexpr std::size_t kMaxEntries = 100000;

  DRW_SortEntsTable() { reset(); }
  DRW_SortEntsTable(const DRW_SortEntsTable& o): DRW_TableEntry(o),
      m_sortHandles(o.m_sortHandles),
      m_blockOwnerHandle(o.m_blockOwnerHandle),
      m_entityHandles(o.m_entityHandles), m_dxfInBody(false),
      m_dxfHasBlockOwner(false), m_dxfPendingEntity(std::nullopt),
      m_dwgEntriesComplete(o.m_dwgEntriesComplete) {
    tType = o.tType;
  }
  DRW_SortEntsTable& operator=(const DRW_SortEntsTable& o) {
    if (this != &o) {
      DRW_TableEntry::operator=(o);
      m_sortHandles = o.m_sortHandles;
      m_blockOwnerHandle = o.m_blockOwnerHandle;
      m_entityHandles = o.m_entityHandles;
      m_dxfInBody = false;
      m_dxfHasBlockOwner = false;
      m_dxfPendingEntity.reset();
      m_dwgEntriesComplete = o.m_dwgEntriesComplete;
      tType = o.tType;
    }
    return *this;
  }
  void reset() {
    tType = DRW::SORTENTSTABLE;
    m_sortHandles.clear();
    m_blockOwnerHandle = DRW::NoHandle;
    m_entityHandles.clear();
    m_dwgEntriesComplete = false;
    m_dxfInBody = false;
    m_dxfHasBlockOwner = false;
    m_dxfPendingEntity.reset();
    DRW_TableEntry::reset();
  }
  bool hasCompleteDwgEntries() const noexcept {
    return m_dwgEntriesComplete && m_blockOwnerHandle != DRW::NoHandle &&
           m_sortHandles.size() == m_entityHandles.size();
  }
  bool finalizeDxf();
protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

public:
  std::vector<std::uint32_t> m_sortHandles;
  std::uint32_t m_blockOwnerHandle = 0;
  std::vector<std::uint32_t> m_entityHandles;

private:
  /* DXF: true once past the "100 AcDbSortentsTable" marker, so body codes
     330/331/5 (block owner / entity handles / sort handles) are not confused
     with the object's own header handle (5) and owner (330). */
  bool m_dxfInBody = false;
  bool m_dxfHasBlockOwner = false;
  std::optional<std::uint32_t> m_dxfPendingEntity;
  bool m_dwgEntriesComplete = false;
};

//! Class to handle MATERIAL (AcDbMaterial) fields.
class DRW_Material : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  // MATERIAL is a file-local custom class. The writer remaps this ordinal
  // when another class already occupies it in the same output file.
  static constexpr std::uint16_t kDwgClassNum = 504;

  DRW_Material() { reset(); }
  void reset() {
    tType = DRW::MATERIAL;
    m_name.clear();
    m_description.clear();
    m_ambientColorMethod = 0u;
    m_ambientColorFactor = 1.0;
    m_ambientColorValue = 0u;
    m_hasAmbientColorMethod = false;
    m_hasAmbientColorFactor = false;
    m_hasAmbientColorValue = false;
    m_diffuseColorMethod = 0u;
    m_diffuseColorFactor = 1.0;
    m_diffuseColorValue = 0u;
    m_hasDiffuseColorMethod = false;
    m_hasDiffuseColorFactor = false;
    m_hasDiffuseColorValue = false;
    m_diffuseMapBlendFactor = 1.0;
    m_diffuseMapSource = 1u;
    m_diffuseMapFileName.clear();
    m_diffuseMapProjection = 1u;
    m_diffuseMapTiling = 1u;
    m_diffuseMapAutoTransform = 1u;
    m_hasDiffuseMapBlendFactor = false;
    m_hasDiffuseMapSource = false;
    m_hasDiffuseMapFileName = false;
    m_hasDiffuseMapProjection = false;
    m_hasDiffuseMapTiling = false;
    m_hasDiffuseMapAutoTransform = false;
    m_diffuseMapTransform = {{1.0, 0.0, 0.0, 0.0,
                              0.0, 1.0, 0.0, 0.0,
                              0.0, 0.0, 1.0, 0.0,
                              0.0, 0.0, 0.0, 1.0}};
    m_hasDiffuseMapTransform = false;
    m_dxfDiffuseMapTransformCount = 0u;
    m_specularGlossFactor = 0.5;
    m_specularColorMethod = 0u;
    m_specularColorFactor = 1.0;
    m_specularColorValue = 0u;
    m_hasSpecularGlossFactor = false;
    m_hasSpecularColorMethod = false;
    m_hasSpecularColorFactor = false;
    m_hasSpecularColorValue = false;
    m_specularMapBlendFactor = 1.0;
    m_specularMapSource = 1u;
    m_specularMapFileName.clear();
    m_specularMapProjection = 1u;
    m_specularMapTiling = 1u;
    m_specularMapAutoTransform = 1u;
    m_hasSpecularMapBlendFactor = false;
    m_hasSpecularMapSource = false;
    m_hasSpecularMapFileName = false;
    m_hasSpecularMapProjection = false;
    m_hasSpecularMapTiling = false;
    m_hasSpecularMapAutoTransform = false;
    m_specularMapTransform = {{1.0, 0.0, 0.0, 0.0,
                               0.0, 1.0, 0.0, 0.0,
                               0.0, 0.0, 1.0, 0.0,
                               0.0, 0.0, 0.0, 1.0}};
    m_hasSpecularMapTransform = false;
    m_dxfSpecularMapTransformCount = 0u;
    m_reflectionMapBlendFactor = 1.0;
    m_reflectionMapSource = 1u;
    m_reflectionMapFileName.clear();
    m_reflectionMapProjection = 1u;
    m_reflectionMapTiling = 1u;
    m_reflectionMapAutoTransform = 1u;
    m_hasReflectionMapBlendFactor = false;
    m_hasReflectionMapSource = false;
    m_hasReflectionMapFileName = false;
    m_hasReflectionMapProjection = false;
    m_hasReflectionMapTiling = false;
    m_hasReflectionMapAutoTransform = false;
    m_reflectionMapTransform = {{1.0, 0.0, 0.0, 0.0,
                                 0.0, 1.0, 0.0, 0.0,
                                 0.0, 0.0, 1.0, 0.0,
                                 0.0, 0.0, 0.0, 1.0}};
    m_hasReflectionMapTransform = false;
    m_dxfReflectionMapTransformCount = 0u;
    m_opacityPercent = 1.0;
    m_opacityMapBlendFactor = 1.0;
    m_opacityMapSource = 1u;
    m_opacityMapFileName.clear();
    m_opacityMapProjection = 1u;
    m_opacityMapTiling = 1u;
    m_opacityMapAutoTransform = 1u;
    m_hasOpacityPercent = false;
    m_hasOpacityMapBlendFactor = false;
    m_hasOpacityMapSource = false;
    m_hasOpacityMapFileName = false;
    m_hasOpacityMapProjection = false;
    m_hasOpacityMapTiling = false;
    m_hasOpacityMapAutoTransform = false;
    m_opacityMapTransform = {{1.0, 0.0, 0.0, 0.0,
                              0.0, 1.0, 0.0, 0.0,
                              0.0, 0.0, 1.0, 0.0,
                              0.0, 0.0, 0.0, 1.0}};
    m_hasOpacityMapTransform = false;
    m_dxfOpacityMapTransformCount = 0u;
    m_bumpMapBlendFactor = 1.0;
    m_bumpMapSource = 1u;
    m_bumpMapFileName.clear();
    m_bumpMapProjection = 1u;
    m_bumpMapTiling = 1u;
    m_bumpMapAutoTransform = 1u;
    m_hasBumpMapBlendFactor = false;
    m_hasBumpMapSource = false;
    m_hasBumpMapFileName = false;
    m_hasBumpMapProjection = false;
    m_hasBumpMapTiling = false;
    m_hasBumpMapAutoTransform = false;
    m_bumpMapTransform = {{1.0, 0.0, 0.0, 0.0,
                           0.0, 1.0, 0.0, 0.0,
                           0.0, 0.0, 1.0, 0.0,
                           0.0, 0.0, 0.0, 1.0}};
    m_hasBumpMapTransform = false;
    m_dxfBumpMapTransformCount = 0u;
    m_refractionIndex = 1.0;
    m_refractionMapBlendFactor = 1.0;
    m_refractionMapSource = 1u;
    m_refractionMapFileName.clear();
    m_refractionMapProjection = 1u;
    m_refractionMapTiling = 1u;
    m_refractionMapAutoTransform = 1u;
    m_hasRefractionIndex = false;
    m_hasRefractionMapBlendFactor = false;
    m_hasRefractionMapSource = false;
    m_hasRefractionMapFileName = false;
    m_hasRefractionMapProjection = false;
    m_hasRefractionMapTiling = false;
    m_hasRefractionMapAutoTransform = false;
    m_refractionMapTransform = {{1.0, 0.0, 0.0, 0.0,
                                 0.0, 1.0, 0.0, 0.0,
                                 0.0, 0.0, 1.0, 0.0,
                                 0.0, 0.0, 0.0, 1.0}};
    m_hasRefractionMapTransform = false;
    m_dxfRefractionMapTransformCount = 0u;
    m_colorBleedScale = 0.0;
    m_indirectDumpScale = 0.0;
    m_reflectanceScale = 0.0;
    m_transmittanceScale = 0.0;
    m_hasColorBleedScale = false;
    m_hasIndirectDumpScale = false;
    m_hasReflectanceScale = false;
    m_hasTransmittanceScale = false;
    m_twoSidedMaterial = false;
    m_hasTwoSidedMaterial = false;
    m_materialsAnonymous = false;
    m_hasMaterialsAnonymous = false;
    m_luminance = 0.0;
    m_luminanceMode = 0;
    m_normalMapMethod = 0;
    m_normalMapStrength = 0.0;
    m_hasLuminance = false;
    m_hasLuminanceMode = false;
    m_hasNormalMapMethod = false;
    m_hasNormalMapStrength = false;
    m_normalMapBlendFactor = 1.0;
    m_normalMapSource = 1u;
    m_normalMapFileName.clear();
    m_normalMapProjection = 1u;
    m_normalMapTiling = 1u;
    m_normalMapAutoTransform = 1u;
    m_hasNormalMapBlendFactor = false;
    m_hasNormalMapSource = false;
    m_hasNormalMapFileName = false;
    m_hasNormalMapProjection = false;
    m_hasNormalMapTiling = false;
    m_hasNormalMapAutoTransform = false;
    m_normalMapTransform = {{1.0, 0.0, 0.0, 0.0,
                             0.0, 1.0, 0.0, 0.0,
                             0.0, 0.0, 1.0, 0.0,
                             0.0, 0.0, 0.0, 1.0}};
    m_hasNormalMapTransform = false;
    m_dxfNormalMapTransformCount = 0u;
    m_dxfMaterialGenProcTableStarted = false;
    m_dxfMaterialGenProcTableEnded = false;
    m_dxfMaterialImplicitTail = false;
    m_globalIlluminationMode = 0;
    m_finalGatherMode = 0;
    m_hasGlobalIlluminationMode = false;
    m_hasFinalGatherMode = false;
    m_genProcTableEnd = false;
    m_hasGenProcTableEnd = false;
    m_mapUTile = 0;
    m_hasMapUTile = false;
    m_translucence = 0.0;
    m_hasTranslucence = false;
    m_reflectivity = 0.0;
    m_hasReflectivity = false;
    m_illuminationModel = 0;
    m_hasIlluminationModel = false;
    m_channelFlags = 0;
    m_hasChannelFlags = false;
    m_dxfRetainedNameBytes = 0u;
    m_dxfRetainedDescriptionBytes = 0u;
    m_dxfRetainedDiffuseMapFileNameBytes = 0u;
    m_dxfRetainedSpecularMapFileNameBytes = 0u;
    m_dxfRetainedReflectionMapFileNameBytes = 0u;
    m_dxfRetainedOpacityMapFileNameBytes = 0u;
    m_dxfRetainedBumpMapFileNameBytes = 0u;
    m_dxfRetainedRefractionMapFileNameBytes = 0u;
    m_dxfRetainedNormalMapFileNameBytes = 0u;
    m_dxfPastPreNormalMapFields = false;
    m_dxfCompleteDiffuseBeforeRefraction = false;
    m_dxfInferredNormalMapBoundary = false;
    m_dxfRepeatedDiffuseMapField = false;
    m_dxfPreStrengthNormalMapMethod = false;
    m_rawData.clear();
    m_rawDataBitSize = 0;
    m_rawDataValid = false;
    m_rawDataVersion = DRW::UNKNOWNV;
    m_dwgSemanticFieldsParsed = false;
    DRW_TableEntry::reset();
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

public:
  LIBDXFRW_NODISCARD bool validateDwgPayload(DRW::Version version) const;
  UTF8STRING m_name;
  UTF8STRING m_description;
  //! Ambient color controls: DXF groups 70 (method) and 40 (factor).
  std::uint8_t m_ambientColorMethod {0u};
  double m_ambientColorFactor {1.0};
  std::uint32_t m_ambientColorValue {0u};
  bool m_hasAmbientColorMethod {false};
  bool m_hasAmbientColorFactor {false};
  bool m_hasAmbientColorValue {false};
  //! Diffuse color controls: DXF groups 71 (method) and 41 (factor).
  std::uint8_t m_diffuseColorMethod {0u};
  double m_diffuseColorFactor {1.0};
  std::uint32_t m_diffuseColorValue {0u};
  bool m_hasDiffuseColorMethod {false};
  bool m_hasDiffuseColorFactor {false};
  bool m_hasDiffuseColorValue {false};
  //! Diffuse-map controls: DXF groups 42, 72, 3, 73, 74, and 75.
  double m_diffuseMapBlendFactor {1.0};
  std::uint8_t m_diffuseMapSource {1u};
  UTF8STRING m_diffuseMapFileName;
  std::uint8_t m_diffuseMapProjection {1u};
  std::uint8_t m_diffuseMapTiling {1u};
  std::uint8_t m_diffuseMapAutoTransform {1u};
  bool m_hasDiffuseMapBlendFactor {false};
  bool m_hasDiffuseMapSource {false};
  bool m_hasDiffuseMapFileName {false};
  bool m_hasDiffuseMapProjection {false};
  bool m_hasDiffuseMapTiling {false};
  bool m_hasDiffuseMapAutoTransform {false};
  //! Diffuse-map mapper transform: DXF group 43, 16 row-major reals.
  std::array<double, 16> m_diffuseMapTransform {{
      1.0, 0.0, 0.0, 0.0,
      0.0, 1.0, 0.0, 0.0,
      0.0, 0.0, 1.0, 0.0,
      0.0, 0.0, 0.0, 1.0}};
  bool m_hasDiffuseMapTransform {false};
  //! Specular controls: DXF groups 44/76/45/92.
  double m_specularGlossFactor {0.5};
  std::uint8_t m_specularColorMethod {0u};
  double m_specularColorFactor {1.0};
  std::uint32_t m_specularColorValue {0u};
  bool m_hasSpecularGlossFactor {false};
  bool m_hasSpecularColorMethod {false};
  bool m_hasSpecularColorFactor {false};
  bool m_hasSpecularColorValue {false};
  //! Specular-map fields: groups 46/77/4/78/79/170 plus transform group 47.
  double m_specularMapBlendFactor {1.0};
  std::uint8_t m_specularMapSource {1u};
  UTF8STRING m_specularMapFileName;
  std::uint8_t m_specularMapProjection {1u};
  std::uint8_t m_specularMapTiling {1u};
  std::uint8_t m_specularMapAutoTransform {1u};
  bool m_hasSpecularMapBlendFactor {false};
  bool m_hasSpecularMapSource {false};
  bool m_hasSpecularMapFileName {false};
  bool m_hasSpecularMapProjection {false};
  bool m_hasSpecularMapTiling {false};
  bool m_hasSpecularMapAutoTransform {false};
  //! Specular-map mapper transform: DXF group 47, 16 row-major reals.
  std::array<double, 16> m_specularMapTransform {{
      1.0, 0.0, 0.0, 0.0,
      0.0, 1.0, 0.0, 0.0,
      0.0, 0.0, 1.0, 0.0,
      0.0, 0.0, 0.0, 1.0}};
  bool m_hasSpecularMapTransform {false};
  //! Reflection-map fields: groups 48/171/6/172/173/174 plus transform 49.
  double m_reflectionMapBlendFactor {1.0};
  std::uint8_t m_reflectionMapSource {1u};
  UTF8STRING m_reflectionMapFileName;
  std::uint8_t m_reflectionMapProjection {1u};
  std::uint8_t m_reflectionMapTiling {1u};
  std::uint8_t m_reflectionMapAutoTransform {1u};
  bool m_hasReflectionMapBlendFactor {false};
  bool m_hasReflectionMapSource {false};
  bool m_hasReflectionMapFileName {false};
  bool m_hasReflectionMapProjection {false};
  bool m_hasReflectionMapTiling {false};
  bool m_hasReflectionMapAutoTransform {false};
  //! Reflection-map mapper transform: DXF group 49, 16 row-major reals.
  std::array<double, 16> m_reflectionMapTransform {{
      1.0, 0.0, 0.0, 0.0,
      0.0, 1.0, 0.0, 0.0,
      0.0, 0.0, 1.0, 0.0,
      0.0, 0.0, 0.0, 1.0}};
  bool m_hasReflectionMapTransform {false};
  //! Opacity and opacity-map fields: groups 140/141/175/7/176/177/178/142.
  double m_opacityPercent {1.0};
  double m_opacityMapBlendFactor {1.0};
  std::uint8_t m_opacityMapSource {1u};
  UTF8STRING m_opacityMapFileName;
  std::uint8_t m_opacityMapProjection {1u};
  std::uint8_t m_opacityMapTiling {1u};
  std::uint8_t m_opacityMapAutoTransform {1u};
  bool m_hasOpacityPercent {false};
  bool m_hasOpacityMapBlendFactor {false};
  bool m_hasOpacityMapSource {false};
  bool m_hasOpacityMapFileName {false};
  bool m_hasOpacityMapProjection {false};
  bool m_hasOpacityMapTiling {false};
  bool m_hasOpacityMapAutoTransform {false};
  //! Opacity-map mapper transform: DXF group 142, 16 row-major reals.
  std::array<double, 16> m_opacityMapTransform {{
      1.0, 0.0, 0.0, 0.0,
      0.0, 1.0, 0.0, 0.0,
      0.0, 0.0, 1.0, 0.0,
      0.0, 0.0, 0.0, 1.0}};
  bool m_hasOpacityMapTransform {false};
  //! Bump-map controls and mapper transform: groups 143/179/8/270/271/272/144.
  double m_bumpMapBlendFactor {1.0};
  std::uint8_t m_bumpMapSource {1u};
  UTF8STRING m_bumpMapFileName;
  std::uint8_t m_bumpMapProjection {1u};
  std::uint8_t m_bumpMapTiling {1u};
  std::uint8_t m_bumpMapAutoTransform {1u};
  bool m_hasBumpMapBlendFactor {false};
  bool m_hasBumpMapSource {false};
  bool m_hasBumpMapFileName {false};
  bool m_hasBumpMapProjection {false};
  bool m_hasBumpMapTiling {false};
  bool m_hasBumpMapAutoTransform {false};
  //! Bump-map mapper transform: DXF group 144, 16 row-major reals.
  std::array<double, 16> m_bumpMapTransform {{
      1.0, 0.0, 0.0, 0.0,
      0.0, 1.0, 0.0, 0.0,
      0.0, 0.0, 1.0, 0.0,
      0.0, 0.0, 0.0, 1.0}};
  bool m_hasBumpMapTransform {false};
  //! Refraction fields and map: groups 145/146/273/9/274/275/276/147.
  double m_refractionIndex {1.0};
  double m_refractionMapBlendFactor {1.0};
  std::uint8_t m_refractionMapSource {1u};
  UTF8STRING m_refractionMapFileName;
  std::uint8_t m_refractionMapProjection {1u};
  std::uint8_t m_refractionMapTiling {1u};
  std::uint8_t m_refractionMapAutoTransform {1u};
  bool m_hasRefractionIndex {false};
  bool m_hasRefractionMapBlendFactor {false};
  bool m_hasRefractionMapSource {false};
  bool m_hasRefractionMapFileName {false};
  bool m_hasRefractionMapProjection {false};
  bool m_hasRefractionMapTiling {false};
  bool m_hasRefractionMapAutoTransform {false};
  //! Refraction-map mapper transform: DXF group 147, 16 row-major reals.
  std::array<double, 16> m_refractionMapTransform {{
      1.0, 0.0, 0.0, 0.0,
      0.0, 1.0, 0.0, 0.0,
      0.0, 0.0, 1.0, 0.0,
      0.0, 0.0, 0.0, 1.0}};
  bool m_hasRefractionMapTransform {false};
  //! Pre-luminance physical controls: groups 460-463 and 290.
  double m_colorBleedScale {0.0};
  double m_indirectDumpScale {0.0};
  double m_reflectanceScale {0.0};
  double m_transmittanceScale {0.0};
  bool m_hasColorBleedScale {false};
  bool m_hasIndirectDumpScale {false};
  bool m_hasReflectanceScale {false};
  bool m_hasTransmittanceScale {false};
  bool m_twoSidedMaterial {false};
  bool m_hasTwoSidedMaterial {false};
  //! Materials Anonymous: DXF group 293.
  bool m_materialsAnonymous {false};
  bool m_hasMaterialsAnonymous {false};
  //! Luminance and normal-map controls: groups 464/270/271/465.
  double m_luminance {0.0};
  std::int16_t m_luminanceMode {0};
  std::int16_t m_normalMapMethod {0};
  double m_normalMapStrength {0.0};
  bool m_hasLuminance {false};
  bool m_hasLuminanceMode {false};
  bool m_hasNormalMapMethod {false};
  bool m_hasNormalMapStrength {false};
  //! Normal-map controls and mapper transform: groups 42/72/3/73/74/75/43.
  double m_normalMapBlendFactor {1.0};
  std::uint8_t m_normalMapSource {1u};
  UTF8STRING m_normalMapFileName;
  std::uint8_t m_normalMapProjection {1u};
  std::uint8_t m_normalMapTiling {1u};
  std::uint8_t m_normalMapAutoTransform {1u};
  bool m_hasNormalMapBlendFactor {false};
  bool m_hasNormalMapSource {false};
  bool m_hasNormalMapFileName {false};
  bool m_hasNormalMapProjection {false};
  bool m_hasNormalMapTiling {false};
  bool m_hasNormalMapAutoTransform {false};
  std::array<double, 16> m_normalMapTransform {{
      1.0, 0.0, 0.0, 0.0,
      0.0, 1.0, 0.0, 0.0,
      0.0, 0.0, 1.0, 0.0,
      0.0, 0.0, 0.0, 1.0}};
  bool m_hasNormalMapTransform {false};
  //! MATERIAL tail fields with distinct parser contexts and DXF codes.
  std::int16_t m_globalIlluminationMode {0};
  std::int16_t m_finalGatherMode {0};
  bool m_hasGlobalIlluminationMode {false};
  bool m_hasFinalGatherMode {false};
  bool m_genProcTableEnd {false};
  bool m_hasGenProcTableEnd {false};
  std::int16_t m_mapUTile {0};
  bool m_hasMapUTile {false};
  double m_translucence {0.0};
  bool m_hasTranslucence {false};
  double m_reflectivity {0.0};
  bool m_hasReflectivity {false};
  std::int32_t m_illuminationModel {0};
  bool m_hasIlluminationModel {false};
  std::int32_t m_channelFlags {0};
  bool m_hasChannelFlags {false};
  LIBDXFRW_NODISCARD bool hasCompleteDxfMapTransforms() const noexcept {
    // Without an explicit normal-map marker, the reader only admits the
    // complete distinguishing tuple. A repeated pre-strength method must be
    // followed immediately by its strength boundary before publication.
    return !m_dxfPreStrengthNormalMapMethod
        && (!m_dxfInferredNormalMapBoundary
            || (m_hasNormalMapBlendFactor && m_hasNormalMapSource
                && m_hasNormalMapFileName && m_hasNormalMapProjection
                && m_hasNormalMapTiling && m_hasNormalMapAutoTransform))
        && (!m_hasDiffuseMapTransform
            || m_dxfDiffuseMapTransformCount
                == m_diffuseMapTransform.size())
        && (!m_hasSpecularMapTransform
            || m_dxfSpecularMapTransformCount
                == m_specularMapTransform.size())
        && (!m_hasReflectionMapTransform
            || m_dxfReflectionMapTransformCount
                == m_reflectionMapTransform.size())
        && (!m_hasOpacityMapTransform
            || m_dxfOpacityMapTransformCount
                == m_opacityMapTransform.size())
        && (!m_hasBumpMapTransform
            || m_dxfBumpMapTransformCount
                == m_bumpMapTransform.size())
        && (!m_hasRefractionMapTransform
            || m_dxfRefractionMapTransformCount
                == m_refractionMapTransform.size())
        && (!m_hasNormalMapTransform
            || m_dxfNormalMapTransformCount == m_normalMapTransform.size());
  }

  //! Retain an opaque modern MATERIAL body tail for inspection. Detached
  //! strings are not included, so this alone cannot reproduce the object.
  LIBDXFRW_NODISCARD bool setDwgRawData(std::vector<std::uint8_t> bytes,
                                   std::uint32_t bitSize,
                                   DRW::Version version) {
    if (version <= DRW::AC1018 || version == DRW::UNKNOWNV ||
        bytes.size() > (std::numeric_limits<std::uint32_t>::max)() / 8u ||
        bitSize > bytes.size() * 8u)
      return false;
    m_rawData = std::move(bytes);
    m_rawDataBitSize = bitSize;
    m_rawDataValid = true;
    m_rawDataVersion = version;
    m_dwgSemanticFieldsParsed = false;
    return true;
  }
  LIBDXFRW_NODISCARD const std::vector<std::uint8_t> &dwgRawData() const noexcept {
    return m_rawData;
  }
  LIBDXFRW_NODISCARD std::uint32_t dwgRawDataBitSize() const noexcept {
    return m_rawDataBitSize;
  }
  LIBDXFRW_NODISCARD bool hasDwgRawData() const noexcept { return m_rawDataValid; }
  //! True when the selected versioned nonprocedural MATERIAL profile was
  //! decoded completely into typed semantic fields. This does not imply that
  //! every retained raw body can be written back.
  LIBDXFRW_NODISCARD bool hasCompleteDwgSemanticFields() const noexcept {
    return m_dwgSemanticFieldsParsed;
  }
  //! True only for the source-bound AC1027 default-material body profile whose
  //! body and detached strings can be replayed without interpreting or losing
  //! unmodeled values.
  LIBDXFRW_NODISCARD bool canReplayAc1027DefaultDwgBody() const noexcept;
  //! True only for the AutoCAD 2016 AC1024 default-material body profile
  //! observed in the public NextGIS sample corpus.
  LIBDXFRW_NODISCARD bool canReplayAc1024AutoCad2016DefaultDwgBody() const noexcept;
  //! True when DXF tail fields were parsed after a complete nonprocedural map
  //! tuple, without the optional procedural-table group 292 marker.
  LIBDXFRW_NODISCARD bool hasDxfMaterialImplicitTail() const noexcept {
    return m_dxfMaterialImplicitTail && !m_dxfMaterialGenProcTableStarted;
  }
  //! The sparse source profile contains fields or omissions that are only
  //! qualified for raw DXF retention. Both typed encoders refuse this state.
  LIBDXFRW_NODISCARD bool requiresRawDxfMaterialReplay() const noexcept {
    return m_dxfMaterialImplicitTail && m_dxfMaterialGenProcTableStarted;
  }
  LIBDXFRW_NODISCARD DRW::Version dwgRawDataVersion() const noexcept {
    return m_rawDataVersion;
  }

private:
  // Both witnessed profiles require the same retained DXF tail state.
  bool hasDefaultDwgReplayTail() const noexcept;

  std::size_t m_dxfRetainedNameBytes{0u};
  std::size_t m_dxfRetainedDescriptionBytes{0u};
  std::size_t m_dxfRetainedDiffuseMapFileNameBytes{0u};
  std::size_t m_dxfRetainedSpecularMapFileNameBytes{0u};
  std::size_t m_dxfRetainedReflectionMapFileNameBytes{0u};
  std::size_t m_dxfRetainedOpacityMapFileNameBytes{0u};
  std::size_t m_dxfRetainedBumpMapFileNameBytes{0u};
  std::size_t m_dxfRetainedRefractionMapFileNameBytes{0u};
  std::size_t m_dxfRetainedNormalMapFileNameBytes{0u};
  // The Normal Map block follows luminance/strength and reuses groups
  // 3/42/43/72-75. Keep those post-boundary fields out of the base-map slots.
  bool m_dxfPastPreNormalMapFields{false};
  bool m_dxfCompleteDiffuseBeforeRefraction{false};
  bool m_dxfInferredNormalMapBoundary{false};
  bool m_dxfRepeatedDiffuseMapField{false};
  // A repeated 271 with a bump tiling already bound must be followed by 465.
  bool m_dxfPreStrengthNormalMapMethod{false};
  bool m_dxfMaterialGenProcTableStarted{false};
  bool m_dxfMaterialGenProcTableEnded{false};
  bool m_dxfMaterialImplicitTail{false};
  std::size_t m_dxfDiffuseMapTransformCount{0u};
  std::size_t m_dxfSpecularMapTransformCount{0u};
  std::size_t m_dxfReflectionMapTransformCount{0u};
  std::size_t m_dxfOpacityMapTransformCount{0u};
  std::size_t m_dxfBumpMapTransformCount{0u};
  std::size_t m_dxfRefractionMapTransformCount{0u};
  std::size_t m_dxfNormalMapTransformCount{0u};
  std::vector<std::uint8_t> m_rawData;
  std::uint32_t m_rawDataBitSize = 0;
  bool m_rawDataValid = false;
  DRW::Version m_rawDataVersion = DRW::UNKNOWNV;
  bool m_dwgSemanticFieldsParsed = false;
};

//! Render background object family (AcDb*Background: solid / gradient / ground-
//! plane / image / IBL / skylight).  A single class with a `m_kind`
//! discriminator (set from the entity name) because the variants share the
//! OBJECTS-section slot and overload group codes (notably 90).  DWG/DXF fields
//! are decoded into the typed carrier while the raw object remains available
//! for opaque-tail replay. Not rendered by LibreCAD (viewport backdrops) —
//! read/write parity with dwgTs.

#endif // LIBDXFRW_DRW_OBJECTS_PART_2B_H
#endif
