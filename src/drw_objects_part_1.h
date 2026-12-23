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
#ifndef LIBDXFRW_DRW_OBJECTS_PART_1_H
#define LIBDXFRW_DRW_OBJECTS_PART_1_H

namespace DRW {

//! Table entries type.
enum TTYPE {
  UNKNOWNT,
  LTYPE,
  LAYER,
  STYLE,
  DIMSTYLE,
  VPORT,
  BLOCK_RECORD,
  APPID,
  IMAGEDEF,
  PLOTSETTINGS,
  VIEW,
  UCS,
  MLINESTYLE,
  LAYOUT,
  DICTIONARY,
  DICTIONARYVAR,
  DICTIONARYWDFLT,
  XRECORD,
  FIELD,
  FIELDLIST,
  RASTERVARIABLES,
  SORTENTSTABLE,
  MATERIAL,
  TABLESTYLE,
  TABLECONTENT,
  CELLSTYLEMAP,
  MLEADERSTYLE,
  DBCOLOR,
  VISUALSTYLE,
  UNDERLAYDEFINITION,
  SCALE,
  DIMASSOC,
  EVALUATIONGRAPH,
  BLOCKREPRESENTATIONDATA,
  DETAILVIEWSTYLE,
  SECTIONVIEWSTYLE,
  BREAKDATA,
  BREAKPOINTREF,
  GROUP,
  IMAGEDEFREACTOR,
  SPATIALFILTER,
  GEODATA,
  TABLEGEOMETRY,
  ACDBPLACEHOLDER,
  VBAPROJECT,
  SUN,
  LIGHTLIST,
  DATALINK,
  GEOMAPIMAGE,
  ASSOCIATIVEOBJECT,
  ACSHHISTORYOBJECT,
  IDBUFFER,
  LAYERFILTER,
  LAYERINDEX,
  SPATIALINDEX,
  BACKGROUND,
  POINTCLOUDDEF,
  NAVISWORKSMODELDEF,
  POINTCLOUDCOLORMAP,
  SUNSTUDY,
  MOTIONPATH,
  CURVEPATH,
  POINTPATH,
  OBJECTPTR,
  PARTIALVIEWINGINDEX,
  RENDERSETTINGS,
  SECTIONOBJ,
  OBJECTCONTEXTDATA,
  DATATABLE,
  DYNAMICBLOCKOBJECT,
  VPORT_ENTITY_HEADER,
  VXCONTROL,
  VXTABLERECORD,
  CSACDOCUMENTOPTIONS,
  TVDEVICEPROPERTIES,
  CONTEXTDATAMANAGER,
  INDEX,
  PROXYOBJECT
};

// pending VP_ENT_HDR, ACAD_TABLE,
} // namespace DRW

struct DRW_DwgSubrecordRange {
  UTF8STRING m_name;
  std::uint64_t m_startBit = 0;
  std::uint64_t m_bitSize = 0;
  DRW::Version m_version = DRW::UNKNOWNV;
  std::uint32_t m_count = 0;
  bool m_parseComplete = true;
  // Appended to preserve the LibreCAD aggregate initialization prefix.
  std::uint8_t m_rawHandleCode = 0u;
};

//! Decode-only context for a DICTIONARY count that exceeds complete
//! name/handle pairs available in its bounded object streams.
struct DRW_DictionaryCountCap {
  std::uint32_t declaredCount = 0;
  std::uint32_t clampedCount = 0;
  std::uint64_t bitOffset = 0;
  std::uint64_t remainingBytes = 0;
  std::uint64_t remainingBits = 0;
};

class dwgBufferW;
class DwgBlockOwnershipTestAccess;
class DRW_DwgBlockRecordWireAccess;

// Read-only name-field evidence shared by the APPID/LAYER DWG parsers. It is
// not an entire table-record certificate, and cannot be installed by callers.
class DRW_DwgTableNameSource {
public:
  LIBDXFRW_NODISCARD bool matches(std::uint32_t sourceHandle, const UTF8STRING& value) const noexcept {
    return handle == sourceHandle && name == value;
  }
  LIBDXFRW_NODISCARD bool bound(DRW::Version sourceVersion, const std::string& page) const noexcept {
    return profileBound && version == sourceVersion && codePage == page;
  }
  LIBDXFRW_NODISCARD std::uint32_t decodeIssues() const noexcept { return issues; }
  LIBDXFRW_NODISCARD std::size_t retainedBytes() const noexcept {
    return sizeof(DRW_DwgTableNameSource) + 2u * sizeof(void*)
        + name.size() + codePage.size() + encodedField.size() + 2u;
  }
  LIBDXFRW_NODISCARD bool equal(const DRW_DwgTableNameSource& other) const noexcept {
    return handle == other.handle && version == other.version && name == other.name
        && codePage == other.codePage && issues == other.issues
        && profileBound == other.profileBound && startBit == other.startBit
        && bitCount == other.bitCount && encodedField == other.encodedField;
  }
private:
  friend class DRW_TableEntry;
  UTF8STRING name;
  std::string codePage;
  std::vector<std::uint8_t> encodedField;
  DRW::Version version{DRW::UNKNOWNV};
  std::uint32_t handle{0u};
  std::uint32_t issues{0u};
  std::uint64_t startBit{0u}, bitCount{0u};
  bool profileBound{false};
};

#define SETOBJFRIENDS                                                          \
  friend class dxfRW;                                                          \
  friend class dwgReader;                                                      \
  friend class dwgRW;                                                          \
  friend class dwgWriter15;                                                    \
  friend class DrwObjectEncodeTestAccess;                                      \
  friend class DwgBlockOwnershipTestAccess;

//! Base class for tables entries
/*!
 *  Base class for tables entries
 *  @author Rallaz
 */
class DRW_TableEntry {
  SETOBJFRIENDS
  friend class dxfField::Decoder;
  friend class DRW::internal::DxfBlockRecordDecoder;
  friend class dxfLayout::Decoder;
  friend class dxfViewUcs::Decoder;
  friend class dxfRendering::Observation;
public:
  static constexpr std::size_t kMaxExtendedDataItems = 1000000u;

  DRW_TableEntry() = default;

  virtual ~DRW_TableEntry() { clearExtData(); }

  DRW_TableEntry(const DRW_TableEntry &e)
      : tType{e.tType}, handle{e.handle}, parentHandle{e.parentHandle},
        name{e.name}, flags{e.flags}, appData{e.appData},
        reactorHandles{e.reactorHandles}, xDictHandle{e.xDictHandle},
        pendingAppIdResolutions{e.pendingAppIdResolutions},
        pendingLayerRefResolutions{e.pendingLayerRefResolutions},
        xDictFlag{e.xDictFlag}, numReactors{e.numReactors},
        commonLinkTailValidated{e.commonLinkTailValidated},
        hasDsData{e.hasDsData}, curr{nullptr} {
    // Match copy-assign (which copies these); set in the body to avoid
    // a member-init-order (-Wreorder) constraint.
    oType = e.oType;
    objSize = e.objSize;
    handleStreamBitSize = e.handleStreamBitSize;
    m_dxfRetainedStringLease = e.m_dxfRetainedStringLease;
    m_dxfRetainedNameBytes = e.m_dxfRetainedNameBytes;
    copyExtDataFrom(e);
  }

  DRW_TableEntry(DRW_TableEntry &&e) noexcept
      : tType(e.tType), handle(e.handle), parentHandle(e.parentHandle),
        name(std::move(e.name)), flags(e.flags), extData(std::move(e.extData)),
        appData(std::move(e.appData)),
        reactorHandles(std::move(e.reactorHandles)), xDictHandle(e.xDictHandle),
        pendingAppIdResolutions(std::move(e.pendingAppIdResolutions)),
        pendingLayerRefResolutions(std::move(e.pendingLayerRefResolutions)),
        xDictFlag(e.xDictFlag), numReactors(e.numReactors),
        commonLinkTailValidated(e.commonLinkTailValidated),
        hasDsData(e.hasDsData), curr(e.curr), currCoordMask(e.currCoordMask),
        m_dxfRetainedStringLease(std::move(e.m_dxfRetainedStringLease)),
        m_dxfRetainedNameBytes(e.m_dxfRetainedNameBytes) {
    oType = e.oType;
    objSize = e.objSize;
    handleStreamBitSize = e.handleStreamBitSize;
    e.extData.clear();
    e.curr = nullptr;
    e.currCoordMask = 0;
  }

  // Clone before replacing owned variants so allocation failure does not
  // leak a partially copied extData vector.
  DRW_TableEntry &operator=(const DRW_TableEntry &e) {
    if (this != &e) {
      std::vector<std::unique_ptr<DRW_Variant>> copies = cloneExtData(e);
      tType = e.tType;
      handle = e.handle;
      parentHandle = e.parentHandle;
      name = e.name;
      flags = e.flags;
      appData = e.appData;
      reactorHandles = e.reactorHandles;
      xDictHandle = e.xDictHandle;
      pendingAppIdResolutions = e.pendingAppIdResolutions;
      pendingLayerRefResolutions = e.pendingLayerRefResolutions;
      xDictFlag = e.xDictFlag;
      numReactors = e.numReactors;
      commonLinkTailValidated = e.commonLinkTailValidated;
      hasDsData = e.hasDsData;
      oType = e.oType;
      objSize = e.objSize;
      handleStreamBitSize = e.handleStreamBitSize;
      m_dxfRetainedStringLease = e.m_dxfRetainedStringLease;
      m_dxfRetainedNameBytes = e.m_dxfRetainedNameBytes;
      clearExtData();
      installExtData(std::move(copies), e);
    }
    return *this;
  }

  DRW_TableEntry &operator=(DRW_TableEntry &&e) noexcept {
    if (this == &e)
      return *this;
    clearExtData();
    tType = e.tType;
    handle = e.handle;
    parentHandle = e.parentHandle;
    name = std::move(e.name);
    flags = e.flags;
    extData = std::move(e.extData);
    appData = std::move(e.appData);
    reactorHandles = std::move(e.reactorHandles);
    xDictHandle = e.xDictHandle;
    pendingAppIdResolutions = std::move(e.pendingAppIdResolutions);
    pendingLayerRefResolutions = std::move(e.pendingLayerRefResolutions);
    xDictFlag = e.xDictFlag;
    numReactors = e.numReactors;
    commonLinkTailValidated = e.commonLinkTailValidated;
    hasDsData = e.hasDsData;
    oType = e.oType;
    objSize = e.objSize;
    handleStreamBitSize = e.handleStreamBitSize;
    curr = e.curr;
    currCoordMask = e.currCoordMask;
    m_dxfRetainedStringLease = std::move(e.m_dxfRetainedStringLease);
    m_dxfRetainedNameBytes = e.m_dxfRetainedNameBytes;
    e.extData.clear();
    e.curr = nullptr;
    e.currCoordMask = 0;
    return *this;
  }

protected:
  // Store an opaque DWG body only after validating its version and bit count.
  static bool storeDwgRawData(std::vector<std::uint8_t>&& bytes,
                              std::uint32_t bitSize, DRW::Version version,
                              std::vector<std::uint8_t>& destination,
                              std::uint32_t& storedBitSize, bool& valid,
                              DRW::Version& storedVersion) {
    if (version <= DRW::AC1018 || version == DRW::UNKNOWNV ||
        bytes.size() > (std::numeric_limits<std::uint32_t>::max)() / 8u ||
        bitSize > bytes.size() * 8u)
      return false;
    destination = std::move(bytes);
    storedBitSize = bitSize;
    valid = true;
    storedVersion = version;
    return true;
  }

  // Derived table records use the same shared lease as common name/XDATA
  // fields for parsed strings that outlive the current DXF record.
  bool replaceDxfRetainedStringField(
      const std::unique_ptr<dxfReader> &reader, std::size_t &ownerBytes,
      std::string &destination, std::string value);
  bool replaceDxfRetainedStringBytes(
      const std::unique_ptr<dxfReader> &reader, std::size_t &ownerBytes,
      std::size_t newOwnerBytes);
  bool appendDxfRetainedStringField(
      const std::unique_ptr<dxfReader> &reader, std::size_t &ownerBytes,
      std::vector<std::string> &destination, std::string value);
  // Charge a string retained inside a compound record whose container is not
  // a vector of strings (for example, a vector of named handle entries).
  bool retainDxfRetainedStringBytes(
      const std::unique_ptr<dxfReader> &reader, std::size_t &ownerBytes,
      std::size_t valueBytes);
  // Use when a derived record maps another DXF code to the inherited name
  // field, so it shares the same live-byte counter as group 2.
  bool replaceDxfRetainedNameField(
      const std::unique_ptr<dxfReader> &reader, std::string value);
  bool replaceDxfRetainedNameAndStringField(
      const std::unique_ptr<dxfReader> &reader,
      std::size_t &secondaryOwnerBytes, std::string &secondaryDestination,
      std::string nameValue, std::string secondaryValue);
  bool releaseDxfRetainedStringBytes(std::size_t bytes) noexcept;
  virtual bool parseCode(int code, const std::unique_ptr<dxfReader> &reader);
  // Parses and consumes one DXF 102 application group.  The staged common
  // references are published only after the matching close marker.
  bool parseDxfGroups(int code, const std::unique_ptr<dxfReader> &reader);
  LIBDXFRW_NODISCARD virtual bool parseDwg(DRW::Version version, dwgBuffer *buf,
                                      std::uint32_t bs = 0) = 0;
  LIBDXFRW_NODISCARD bool parseDwg(DRW::Version version, dwgBuffer *buf,
                              dwgBuffer *strBuf, std::uint32_t bs = 0);
  LIBDXFRW_NODISCARD bool parseDwgImpl(DRW::Version version, dwgBuffer *buf,
                                  dwgBuffer *strBuf, std::uint32_t bs);
  // Parse the standard OBJECTS handle tail from a detached cursor.  The
  // common object header must have been parsed first so objSize, handle,
  // reactor count, and xdictionary flag are available.
  LIBDXFRW_NODISCARD bool
  parseDwgCommonHandleData(DRW::Version version, dwgBuffer *buf,
                           bool includeLegacyObjectSize = false,
                           bool imageDefParentHardOwner = false);
  // Bound the shared OBJECTS handle tail to the frame declared by the
  // R2010+ handle-bit prefix. Older frames are already isolated buffers.
  LIBDXFRW_NODISCARD bool readDwgObjectCommonHandles(
      DRW::Version version, dwgBuffer *buf,
      std::uint32_t *parentHandle = nullptr,
      std::vector<std::uint32_t> *reactorHandles = nullptr,
      std::uint32_t *xDictHandle = nullptr,
      bool imageDefParentHardOwner = false,
      bool legacyDictionaryRoles = false) const;
  LIBDXFRW_NODISCARD bool getDwgHandleEndBit(DRW::Version version,
                                        const dwgBuffer &buf,
                                        std::uint64_t &endBit) const;
  LIBDXFRW_NODISCARD bool readDwgObjectHandleWithinFrame(DRW::Version version,
                                                    dwgBuffer &buf, bool offset,
                                                    dwgHandle &value) const;
  LIBDXFRW_NODISCARD bool
  readDwgObjectHandleListWithinFrame(DRW::Version version, dwgBuffer &buf,
                                     std::int32_t count, bool offset,
                                     std::vector<std::uint32_t> *values) const;
  void reset() {
    handle = 0;
    parentHandle = 0;
    name.clear();
    flags = 0;
    clearExtData();
    appData.clear();
    m_dxfRetainedStringLease.reset();
    m_dxfRetainedNameBytes = 0u;
    reactorHandles.clear();
    pendingAppIdResolutions.clear();
    pendingLayerRefResolutions.clear();
    xDictHandle = 0;
    xDictFlag = 0;
    numReactors = 0;
    commonLinkTailValidated = false;
    hasDsData = 0;
    oType = 0;
    objSize = 0;
    handleStreamBitSize = 0;
    curr = nullptr;
    currCoordMask = 0;
  }

public:
  enum DRW::TTYPE tType{DRW::UNKNOWNT}; /*!< enum: entity type, code 0 */
  std::uint32_t handle{0};              /*!< entity identifier, code 5 */
  std::uint32_t parentHandle{
      0};          /*!< Soft-pointer ID/handle to owner object, code 330 */
  UTF8STRING name; /*!< entry name, code 2 */
  int flags{0};    /*!< Flags relevant to entry, code 70 */
  // Ordered typed XDATA: strings1000/1001/1003 are semantic UTF-8;
  // controls1002, binary1004 and handle1005 retain their distinct roles.
  std::vector<DRW_Variant *>
      extData; /*!< FIFO list of extended data, codes 1000 to 1071*/
  std::list<std::list<DRW_Variant>> appData; /*!< application data, code 102 */

  //! Append an owned XDATA variant without exposing a transfer window.
  LIBDXFRW_NODISCARD bool addExtData(std::unique_ptr<DRW_Variant> value) {
    return appendExtData(std::move(value));
  }

  std::vector<std::uint32_t>
      reactorHandles; /*!< persisted reactor handles (ODA §19.4.2); DWG
                         round-trip (Phase 2a) */
  std::uint32_t xDictHandle{0}; /*!< extension-dictionary handle (ODA §19.4.2);
                                   DWG round-trip (Phase 2a) */

  struct PendingHandleRef {
    std::size_t indexInExtData{0};
    std::uint32_t handleRef{0};
    std::uint64_t rawHandleRef{0};
    bool useRawHandleRef{false};
  };
  std::vector<PendingHandleRef> pendingAppIdResolutions;
  std::vector<PendingHandleRef> pendingLayerRefResolutions;

  //! AC1027+ common-object flag advertising an AcDb:AcDsPrototype_1b
  //! DataStorage payload. The payload itself remains in the raw carrier.
  LIBDXFRW_NODISCARD bool hasDataStorageBinaryData() const noexcept {
    return hasDsData != 0;
  }

  LIBDXFRW_NODISCARD std::int32_t reactorCount() const noexcept {
    return numReactors;
  }

  LIBDXFRW_NODISCARD std::uint8_t extensionDictionaryFlag() const noexcept {
    return xDictFlag;
  }
  LIBDXFRW_NODISCARD bool hasDwgCommonLinkTail() const noexcept {
    return commonLinkTailValidated;
  }
  void setDwgCommonLinkTailValidated(bool value) noexcept {
    commonLinkTailValidated = value;
  }

  // Keep the common-object header state explicit for typed metadata
  // carriers.  The payload and handle vectors remain independently owned.
  void setDwgCommonObjectState(std::int32_t reactorCountValue,
                               std::uint8_t extensionDictionaryFlagValue,
                               bool dataStorageBinaryData) noexcept {
    numReactors = reactorCountValue;
    xDictFlag = extensionDictionaryFlagValue;
    hasDsData = dataStorageBinaryData ? 1 : 0;
  }

  //***** dwg parse ********/
protected:
  static bool readDwgNameWithSource(DRW::Version version, dwgBuffer* bodyBuf,
      dwgBuffer* stringBuf, std::uint32_t bodyEnd, std::uint32_t stringEnd,
      std::int16_t encodedType, std::int16_t expectedType, std::uint32_t handle,
      UTF8STRING& parsedName, std::shared_ptr<const DRW_DwgTableNameSource>& sourceResult);
  std::int16_t oType{0};
  std::uint8_t xDictFlag{0};
  std::int32_t numReactors{0};
  bool commonLinkTailValidated{false};
  std::uint8_t hasDsData{0};
  std::uint32_t objSize{0}; // RL 32bits object data size in bits
  std::uint32_t handleStreamBitSize{0};

private:
  bool appendExtData(std::unique_ptr<DRW_Variant> value) {
    if (!value || extData.size() >= kMaxExtendedDataItems)
      return false;
    try {
      extData.push_back(value.get());
    } catch (...) {
      return false;
    }
    value.release();
    return true;
  }

  void clearExtData() noexcept {
    for (DRW_Variant *value : extData)
      delete value;
    extData.clear();
    curr = nullptr;
    currCoordMask = 0;
  }

  void copyExtDataFrom(const DRW_TableEntry &source) {
    installExtData(cloneExtData(source), source);
  }

  static std::vector<std::unique_ptr<DRW_Variant>>
  cloneExtData(const DRW_TableEntry &source) {
    std::vector<std::unique_ptr<DRW_Variant>> copies;
    copies.reserve(source.extData.size());
    for (const DRW_Variant *value : source.extData)
      copies.emplace_back(
          value != nullptr ? std::make_unique<DRW_Variant>(*value) : nullptr);
    return copies;
  }

  void installExtData(std::vector<std::unique_ptr<DRW_Variant>> copies,
                      const DRW_TableEntry &source) {
    curr = nullptr;
    currCoordMask = 0;
    extData.reserve(copies.size());
    for (std::size_t i = 0; i < copies.size(); ++i) {
      DRW_Variant *value = copies[i].get();
      extData.push_back(value);
      if (source.extData[i] == source.curr)
        curr = value;
      copies[i].release();
    }
    if (curr != nullptr)
      currCoordMask = source.currCoordMask;
  }

  DRW_Variant *curr{nullptr};
  std::uint8_t currCoordMask{0}; // transient X/Y/Z presence for one XDATA tuple
  // Shared accounting for parsed names and 102 appData strings.
  std::shared_ptr<DxfReadRetainedLease> m_dxfRetainedStringLease;
  std::size_t m_dxfRetainedNameBytes{0u};
};

//! What the reader established about the common owner/reactor/xdictionary
//! links before publishing a DWG frame.
enum class DRW_DwgCommonLinkEvidence : std::uint8_t {
  //! No bounded common-link decoder ran for this carrier.
  Unknown,
  //! At least one common link was bounded and decoded.
  Validated,
  //! The bounded decoder established that all applicable common links are
  //! absent.
  ValidatedAbsent,
  //! The frame kind has no common-link contract.
  NotApplicable
};

inline constexpr bool
drwDwgCommonLinkEvidenceValidated(DRW_DwgCommonLinkEvidence evidence) noexcept {
  return evidence == DRW_DwgCommonLinkEvidence::Validated ||
         evidence == DRW_DwgCommonLinkEvidence::ValidatedAbsent;
}

inline DRW_DwgCommonLinkEvidence drwDwgCommonLinkEvidenceForLinks(
    bool tailValidated, std::uint32_t parentHandle,
    const std::vector<std::uint32_t> &reactorHandles, std::int32_t reactorCount,
    std::uint32_t xDictHandle) noexcept {
  if (!tailValidated)
    return DRW_DwgCommonLinkEvidence::Unknown;
  return parentHandle != DRW::NoHandle || !reactorHandles.empty() ||
                 reactorCount != 0 || xDictHandle != DRW::NoHandle
             ? DRW_DwgCommonLinkEvidence::Validated
             : DRW_DwgCommonLinkEvidence::ValidatedAbsent;
}

//! Raw carrier for a DWG object/entity class that libdxfrw does not model yet.
struct DRW_UnsupportedObject {
  //! Stable callback name for the R13-R2004 viewport-entity-header control
  //! record. It is a DWG control list, not an opaque drawing object.
  static const char *vportEntityHeaderControlRecordName() noexcept {
    return "VPORT_ENTITY_HEADER_CONTROL";
  }

  void setCommonLinkEvidence(DRW_DwgCommonLinkEvidence evidence) noexcept {
    m_commonLinkEvidence = evidence;
    m_commonHandleDataValidated = drwDwgCommonLinkEvidenceValidated(evidence);
  }

  // Fixed entity codes with standard framing but no typed body model.
  // Their bodies remain opaque until libdxfrw gains the corresponding
  // vertical-product or dynamic-block support.
  static constexpr int kFixedAecEntityShellType = 1127;
  static constexpr int kFixedEntityShellFirstType = 1176;
  static constexpr int kFixedEntityShellLastType = 1194;

  static constexpr bool isFixedEntityShellType(int type) noexcept {
    return type == kFixedAecEntityShellType ||
           (type >= kFixedEntityShellFirstType &&
            type <= kFixedEntityShellLastType);
  }

  static const char *fixedEntityShellName(int type) noexcept {
    switch (type) {
    case kFixedAecEntityShellType:
      return "AEC_WALL";
    case 1176:
      return "ALIGNMENTPARAMETERENTITY";
    case 1177:
      return "BASEPOINTPARAMETERENTITY";
    case 1178:
      return "ENDREP";
    case 1179:
      return "FLIPGRIPENTITY";
    case 1180:
      return "FLIPPARAMETERENTITY";
    case 1181:
      return "JUMP";
    case 1182:
      return "LAYOUTPRINTCONFIG";
    case 1183:
      return "LINEARGRIPENTITY";
    case 1184:
      return "LINEARPARAMETERENTITY";
    case 1185:
      return "LOAD";
    case 1186:
      return "POINTPARAMETERENTITY";
    case 1187:
      return "POLARGRIPENTITY";
    case 1188:
      return "REPEAT";
    case 1189:
      return "ROTATIONGRIPENTITY";
    case 1190:
      return "ROTATIONPARAMETERENTITY";
    case 1191:
      return "VISIBILITYGRIPENTITY";
    case 1192:
      return "VISIBILITYPARAMETERENTITY";
    case 1193:
      return "XYGRIPENTITY";
    case 1194:
      return "XYPARAMETERENTITY";
    default:
      return nullptr;
    }
  }

  // Fixed OBJECTS codes with no typed body model. The standard OBJECTS
  // header and handle tail are retained before their bodies are preserved
  // for same-version replay.
  static constexpr int kFixedAecObjectShellFirstType = 1128;
  static constexpr int kFixedAecObjectShellLastType = 1130;
  static constexpr int kFixedObjectShellFirstType = 1195;
  static constexpr int kFixedObjectShellLastType = 1197;

  static constexpr bool isFixedObjectShellType(int type) noexcept {
    return (type >= kFixedAecObjectShellFirstType &&
            type <= kFixedAecObjectShellLastType) ||
           (type >= kFixedObjectShellFirstType &&
            type <= kFixedObjectShellLastType);
  }

  static const char *fixedObjectShellName(int type) noexcept {
    switch (type) {
    case 1128:
      return "AEC_WALL_STYLE";
    case 1129:
      return "AEC_CLEANUP_GROUP";
    case 1130:
      return "AECDBBINRECORD";
    case 1195:
      return "ACMECOMMANDHISTORY";
    case 1196:
      return "ACMESCOPE";
    case 1197:
      return "ACMESTATEMGR";
    default:
      return nullptr;
    }
  }

  int m_objectType = 0;
  std::uint32_t m_handle = 0;
  // Validated common owner. For entities this is the BLOCK_RECORD owner
  // when the reader has one; retain it while raw replay remains gated on
  // writer-side ownership registration.
  std::uint32_t m_parentHandle = DRW::NoHandle;
  // Compatibility projection of m_commonLinkEvidence. New consumers must
  // use the evidence state so an unverified zero is never treated as a
  // proven ownerless/no-xdictionary state.
  bool m_commonHandleDataValidated = false;
  DRW_DwgCommonLinkEvidence m_commonLinkEvidence =
      DRW_DwgCommonLinkEvidence::Unknown;
  std::vector<std::uint32_t> m_reactorHandles;
  std::uint32_t m_xDictHandle = DRW::NoHandle;
  std::int32_t m_numReactors = 0;
  std::uint8_t m_xDictFlag = 0;
  // BLOCK_RECORD reachability owner. Model/paper-space entities have an
  // ownerless common header, so this is distinct from m_parentHandle.
  std::uint32_t m_blockOwnerHandle = DRW::NoHandle;
  // The raw carrier is the validated object body only.  The enclosing
  // modular-size prefix, optional AC1024+ handle-bit prefix, and CRC are
  // rebuilt by the writer and are never part of m_rawBytes.
  std::uint32_t m_bodyBitSize = 0;
  std::uint64_t m_objectOffset = 0;
  std::uint32_t m_objectSize = 0;
  bool m_isEntity = false;
  bool m_isCustomClass = false;
  UTF8STRING m_recordName;
  UTF8STRING m_className;
  std::vector<std::uint8_t> m_rawBytes;
  // Set only when the reader also completed the typed parser for this
  // known record. It prevents an injected raw body from masquerading as a
  // parsed custom-object payload during an output identity proof.
  bool m_typedPayloadValidated = false;
  // Raw object bytes are only valid for the DWG version that encoded them.
  // Keep the provenance with the bytes so direct writer users cannot
  // accidentally replay an otherwise unlabelled carrier into another format.
  // Append it to preserve the layout of the long-standing carrier fields.
  DRW::Version m_version = DRW::UNKNOWNV;
  // AC1027+ common entity/object header bit. The opaque DataStorage section
  // is carried separately, so replay must not advertise an unavailable
  // payload.
  bool m_hasDataStorage = false;
  // Source DWG CLASSES metadata for same-version raw replay. The instance
  // count is deliberately not carried: the writer recomputes it from the
  // handles it actually emits.
  bool m_hasClassDefinition = false;
  std::uint16_t m_classProxyFlag = 0x401;
  UTF8STRING m_classAppName;
  bool m_classWasProxy = false;
  std::uint16_t m_classEntityFlagRaw = 0x1F3;
  std::int32_t m_classDwgVersion = 0;
  std::int32_t m_classMaintenanceVersion = 0;
  std::int32_t m_classUnknown1 = 0;
  std::int32_t m_classUnknown2 = 0;
};

//! Address space of a DWG object-map location carried by a frame receipt.
//! Decoded-buffer offsets are not seekable offsets in the source file.
enum class DRW_DwgFrameOffsetSpace : std::uint8_t {
  Unknown,
  PhysicalFile,
  DecodedBuffer
};

//! CRC-validated AC1027 layer-0 source frame and its object-map identity.
struct DRW_DwgAc1027LayerSource {
  DRW_UnsupportedObject m_raw;
  std::uint32_t m_sourceOffset{0u};
  std::uint64_t m_sourceMapOrdinal{0u};
  DRW_DwgFrameOffsetSpace m_sourceOffsetSpace{DRW_DwgFrameOffsetSpace::Unknown};
};

//! Optional CRC-validated AC1024 LAYER source frame and object-map identity.
//! The receipt is evidence only; it does not by itself qualify DXF output.
struct DRW_DwgAc1024LayerSource {
  // Optional source evidence is bounded to 256 one-KiB bodies (256 KiB of
  // payload, excluding vector and metadata); this is not a DWG format limit.
  static constexpr std::size_t kMaxCapturedRecords = 256u;
  DRW_UnsupportedObject m_raw;
  std::uint32_t m_sourceOffset{0u};
  std::uint64_t m_sourceMapOrdinal{0u};
  DRW_DwgFrameOffsetSpace m_sourceOffsetSpace{DRW_DwgFrameOffsetSpace::Unknown};
};

struct DRW_DwgFramePublication;
struct DRW_DwgAc1024PlanarSource;

//! Provisional CRC-checked AC1024 LAYER_CONTROL body for an opt-in reader.
//! Every published non-null layer member must match the source body. The H
//! roles and source graph still require independent verification.
struct DRW_DwgAc1024LayerControlSource {
  DRW_UnsupportedObject m_raw;
  std::uint32_t m_sourceOffset{0u};
  std::uint64_t m_sourceMapOrdinal{0u};
  DRW_DwgFrameOffsetSpace m_sourceOffsetSpace{DRW_DwgFrameOffsetSpace::Unknown};
};

//! Optional source-frame snapshot for one AC1024 APPID table record.
//! This carries bytes and source-map identity only; callers must bind it to
//! the typed APPID row and its same-import publication before using it.
struct DRW_DwgAc1024AppIdSource {
  DRW_UnsupportedObject m_raw;
  std::uint32_t m_sourceOffset{0u};
  std::uint64_t m_sourceMapOrdinal{0u};
  DRW_DwgFrameOffsetSpace m_sourceOffsetSpace{DRW_DwgFrameOffsetSpace::Unknown};
};

//! Optional source-frame snapshot for the AC1024 APPID_CONTROL object.
//! Its table membership still comes from the separate control publication.
struct DRW_DwgAc1024AppIdControlSource {
  DRW_UnsupportedObject m_raw;
  std::uint32_t m_sourceOffset{0u};
  std::uint64_t m_sourceMapOrdinal{0u};
  DRW_DwgFrameOffsetSpace m_sourceOffsetSpace{DRW_DwgFrameOffsetSpace::Unknown};
};

//! Reader disposition of one HANDLE-map source frame.
//!
//! Pending, Deferred, and Staged are transient. Unresolved is assigned only by
//! the final report when the reader stops before a frame reached a final state.
enum class DRW_DwgFrameDisposition : std::uint8_t {
  Pending,
  Deferred,
  Staged,
  Published,
  Quarantined,
  Failed,
  Unresolved
};

//! Stable reason for the latest source-frame disposition.
enum class DRW_DwgFrameCoverageReason : std::uint8_t {
  None,
  NoReason = None,
  ReceiptPublished,
  CompoundDeferred,
  CompoundStaged,
  TableDeferred,
  ParseFailure,
  Quarantined,
  PhaseAborted,
  FinalizationUnresolved,
  MissingSource,
  InvalidTransition,
  CallbackException,
  ReceiptFailure
};

//! Lifecycle of a HANDLE-map coverage report.
enum class DRW_DwgFrameCoverageStatus : std::uint8_t {
  NotAvailable,
  InProgress,
  FinalizedComplete,
  FinalizedPartial
};

//! Stable source identity and disposition for one HANDLE-map frame.
struct DRW_DwgFrameCoverageEntry {
  std::uint32_t m_handle = 0;
  std::uint32_t m_sourceOffset = 0;
  std::uint64_t m_sourceMapOrdinal = 0;
  DRW_DwgFrameOffsetSpace m_sourceOffsetSpace =
      DRW_DwgFrameOffsetSpace::Unknown;
  DRW_DwgFrameDisposition m_disposition = DRW_DwgFrameDisposition::Pending;
  DRW_DwgFrameCoverageReason m_reason = DRW_DwgFrameCoverageReason::None;
  std::uint8_t m_publicationCount = 0;
};

//! Read-side summary of whether every HANDLE-map source frame reached one
//! compatible terminal publication. Non-published rows explain partial
//! coverage without relying on container iteration order.
struct DRW_DwgFrameCoverageReport {
  DRW_DwgFrameCoverageStatus m_status =
      DRW_DwgFrameCoverageStatus::NotAvailable;
  bool m_complete = false;
  std::vector<DRW_DwgFrameCoverageEntry> m_entries;
};

//! Lifecycle of a CLASSES-section coverage report. This is deliberately
//! independent of HANDLE-map frame coverage: class records have no handle-map
//! source and are parsed before the handle map exists.
enum class DRW_DwgClassCoverageStatus : std::uint8_t {
  NotAvailable,
  InProgress,
  FinalizedComplete,
  FinalizedPartial
};

//! Parse/publication state of one CLASSES stream record.
enum class DRW_DwgClassCoverageState : std::uint8_t {
  Parsed,
  Published,
  Failed
};

//! Reason a CLASSES stream record did not become usable for DWG dispatch.
enum class DRW_DwgClassCoverageReason : std::uint8_t {
  None,
  NoReason = None,
  Parse,
  Bounds,
  Duplicate,
  Publish,
  Callback
};

//! One bounded bit range within the source buffer used to parse a class.
//! Decoded-buffer positions need the enclosing section id to be meaningful;
//! physical-file positions are absolute and therefore not section-relative.
struct DRW_DwgClassBitRange {
  std::uint64_t m_startBit = 0;
  std::uint64_t m_endBit = 0;
  bool m_present = false;
  bool m_sectionRelative = true;
  DRW_DwgFrameOffsetSpace m_offsetSpace = DRW_DwgFrameOffsetSpace::Unknown;
};

//! Parser-derived provenance for one CLASSES stream record.
struct DRW_DwgClassCoverageEntry {
  std::uint64_t m_streamOrdinal = 0;
  std::uint16_t m_classNumber = 0;
  UTF8STRING m_recordName;
  UTF8STRING m_className;
  UTF8STRING m_appName;
  std::int32_t m_proxyFlag = 0;
  std::int32_t m_wasAProxyFlag = 0;
  std::uint16_t m_entityFlagRaw = 0x1F3;
  std::int32_t m_entityFlag = 0;
  std::int32_t m_instanceCount = 0;
  std::int32_t m_dwgVersion = 0;
  std::int32_t m_maintenanceVersion = 0;
  std::int32_t m_unknown1 = 0;
  std::int32_t m_unknown2 = 0;
  std::int32_t m_sectionDescriptorId = -1;
  DRW_DwgClassBitRange m_dataRange;
  DRW_DwgClassBitRange m_stringRange;
  DRW_DwgClassCoverageState m_state = DRW_DwgClassCoverageState::Parsed;
  DRW_DwgClassCoverageReason m_reason = DRW_DwgClassCoverageReason::None;
};

//! Ordered, parser-owned summary of the DWG CLASSES section.
struct DRW_DwgClassCoverageReport {
  DRW_DwgClassCoverageStatus m_status =
      DRW_DwgClassCoverageStatus::NotAvailable;
  bool m_complete = false;
  std::vector<DRW_DwgClassCoverageEntry> m_entries;
};

namespace DRW {
constexpr std::size_t kMaxDwgClassSourceBytes = 64u * 1024u * 1024u;
}

//! Optional byte-capture state, independent of parser/semantic completeness.
enum class DRW_DwgClassSourceStatus : std::uint8_t {
  NotRequested, NotCaptured, Captured, TooLarge, InvalidRange,
  CaptureFailed, RequestFailed, DeliveryFailed
};

//! Actual physical/decoded CLASSES bytes, never reconstructed from class rows.
//! Copied shared owners outlive the reader's temporary decoded storage. The
//! immutable bytes and metadata do not certify CRCs, framing, text or support.
struct DRW_DwgClassSourceReport {
  DRW_DwgClassSourceStatus m_status = DRW_DwgClassSourceStatus::NotRequested;
  DRW::Version m_version = DRW::UNKNOWNV;
  std::uint8_t m_appMaintenanceVersion = 0;
  std::uint16_t m_codePageId = 0;
  bool m_codePagePresent = false;
  bool m_codePageRecognized = false;
  std::int32_t m_sectionDescriptorId = -1;
  DRW_DwgFrameOffsetSpace m_offsetSpace = DRW_DwgFrameOffsetSpace::Unknown;
  std::uint64_t m_baseByteOffset = 0;
  std::uint64_t m_declaredSectionSize = 0;
  std::uint64_t m_byteCount = 0;
  bool m_classReadCompleted = false;
  bool m_parserCoverageComplete = false;
  std::shared_ptr<const std::vector<std::uint8_t>> m_bytes;
};

//! Read-side publication receipt for one fully validated DWG object/entity
//! frame. It records which representation reached the consumer without
//! inferring that fact from optional raw preservation callbacks.
struct DRW_DwgFramePublication {
  enum class Carrier : std::uint8_t { Typed, Raw, TypedAndRaw, Control };

  void setCommonLinkEvidence(DRW_DwgCommonLinkEvidence evidence) noexcept {
    m_commonLinkEvidence = evidence;
    m_commonHandleDataValidated = drwDwgCommonLinkEvidenceValidated(evidence);
  }

  DRW::Version m_version = DRW::UNKNOWNV;
  std::uint32_t m_handle = 0;
  std::uint32_t m_sourceOffset = 0;
  std::uint64_t m_sourceMapOrdinal = 0;
  DRW_DwgFrameOffsetSpace m_sourceOffsetSpace =
      DRW_DwgFrameOffsetSpace::Unknown;
  bool m_hasSourceLocation = false;
  int m_encodedType = 0;
  int m_resolvedType = 0;
  bool m_isEntity = false;
  bool m_isCustomClass = false;
  UTF8STRING m_recordName;
  UTF8STRING m_className;
  // Present only when a resolved custom class was published by the CLASSES
  // transaction in this reader run. Fixed types and unresolved raw classes
  // intentionally retain no guessed stream ordinal.
  std::optional<std::uint64_t> m_classStreamOrdinal;
  // Compatibility projection of m_commonLinkEvidence. See
  // DRW_UnsupportedObject for the meaning of the state values.
  bool m_commonHandleDataValidated = false;
  DRW_DwgCommonLinkEvidence m_commonLinkEvidence =
      DRW_DwgCommonLinkEvidence::Unknown;
  std::uint32_t m_parentHandle = DRW::NoHandle;
  std::vector<std::uint32_t> m_reactorHandles;
  std::uint32_t m_xDictHandle = DRW::NoHandle;
  std::int32_t m_numReactors = 0;
  std::uint8_t m_xDictFlag = 0;
  // Standard TABLES controls declare their record handles in wire order.
  // Body receipts leave this empty.
  std::vector<std::uint32_t> m_controlHandles;
  Carrier m_carrier = Carrier::Typed;
};

//! Parser-owned, complete membership of one fixed DICTIONARY object.
//!
//! This remains separate from DRW_Dictionary's typed callback: the parser may
//! retain a bounded prefix of a truncated dictionary, but graph construction
//! may only consume membership when every declared pair was decoded.
struct DRW_DwgDictionaryMembership {
  struct Entry {
    UTF8STRING m_name;
    std::uint32_t m_handle = DRW::NoHandle;
  };

  DRW::Version m_version = DRW::UNKNOWNV;
  std::uint32_t m_dictionaryHandle = DRW::NoHandle;
  std::uint32_t m_sourceOffset = 0;
  std::uint64_t m_sourceMapOrdinal = 0;
  DRW_DwgFrameOffsetSpace m_sourceOffsetSpace =
      DRW_DwgFrameOffsetSpace::Unknown;
  bool m_hasSourceLocation = false;
  bool m_complete = false;
  std::vector<Entry> m_entries;
};

//! Parser-owned, complete membership of one AcDbDictionaryWithDefault object.
//!
//! The custom object inherits DICTIONARY's ordered entries and adds one hard
//! default pointer. The resolved class tuple is retained so writers cannot
//! replace an opaque source frame merely because its record name resembles the
//! known class.
struct DRW_DwgDictionaryWithDefaultMembership {
  struct Entry {
    UTF8STRING m_name;
    std::uint32_t m_handle = DRW::NoHandle;
  };

  DRW::Version m_version = DRW::UNKNOWNV;
  std::uint32_t m_dictionaryHandle = DRW::NoHandle;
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
  int m_cloning = 0;
  int m_hardOwner = 0;
  std::uint32_t m_defaultEntryHandle = DRW::NoHandle;
  std::vector<Entry> m_entries;
};

//! Parser-owned, ordered membership of one fixed GROUP object.
//!
//! GROUP stores a counted sequence of hard entity pointers. The ordinal is
//! retained because the DWG list permits repeated entity handles.
struct DRW_DwgGroupMembership {
  struct Entry {
    std::uint32_t m_handle = DRW::NoHandle;
    std::uint32_t m_ordinal = 0;
  };

  DRW::Version m_version = DRW::UNKNOWNV;
  std::uint32_t m_groupHandle = DRW::NoHandle;
  std::uint32_t m_sourceOffset = 0;
  std::uint64_t m_sourceMapOrdinal = 0;
  DRW_DwgFrameOffsetSpace m_sourceOffsetSpace =
      DRW_DwgFrameOffsetSpace::Unknown;
  bool m_hasSourceLocation = false;
  bool m_complete = false;
  std::vector<Entry> m_entries;
};

//! Parser-owned, ordered draw-order mapping from one AcDbSortentsTable.
//!
//! Each declared row has an entity soft pointer and an inline sort handle. A
//! null sort handle is meaningful: it requests the entity's own handle as the
//! sort key, so it must not be removed from the counted sequence. A decoded
//! zero entity handle is retained as a null slot, but is not a resolved graph
//! edge and must be refused by strict output.
struct DRW_DwgSortEntsMembership {
  struct Entry {
    std::uint32_t m_entityHandle = DRW::NoHandle;
    std::uint32_t m_sortHandle = DRW::NoHandle;
    std::uint32_t m_ordinal = 0;
    bool m_sortFallsBackToEntity = false;
  };

  DRW::Version m_version = DRW::UNKNOWNV;
  std::uint32_t m_tableHandle = DRW::NoHandle;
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
  std::uint32_t m_blockOwnerHandle = DRW::NoHandle;
  std::vector<Entry> m_entries;
};

//! Parser-owned, ordered FIELDLIST soft-pointer membership.
//!
//! A null slot is a valid counted position and therefore remains in the
//! receipt even though it creates no source-graph edge.
struct DRW_DwgFieldListMembership {
  struct Entry {
    std::uint32_t m_fieldHandle = DRW::NoHandle;
    std::uint32_t m_ordinal = 0;
  };

  DRW::Version m_version = DRW::UNKNOWNV;
  std::uint32_t m_listHandle = DRW::NoHandle;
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
  std::vector<Entry> m_entries;
};

//! A named parser contract for a typed object-handle field.
enum class DRW_DwgTypedReferenceField : std::uint8_t {
  Unknown,
  DictionaryDefault
};

//! Parser-owned reference from one fully decoded typed DWG object field.
struct DRW_DwgTypedReference {
  DRW::Version m_version = DRW::UNKNOWNV;
  std::uint32_t m_sourceHandle = DRW::NoHandle;
  std::uint32_t m_sourceOffset = 0;
  std::uint64_t m_sourceMapOrdinal = 0;
  DRW_DwgFrameOffsetSpace m_sourceOffsetSpace =
      DRW_DwgFrameOffsetSpace::Unknown;
  bool m_hasSourceLocation = false;
  bool m_complete = false;
  int m_encodedType = 0;
  int m_resolvedType = 0;
  std::optional<std::uint64_t> m_classStreamOrdinal;
  DRW_DwgTypedReferenceField m_field = DRW_DwgTypedReferenceField::Unknown;
  DRW::DwgHandleReferenceCode m_referenceCode = DRW::DwgNullReference;
  std::uint32_t m_targetHandle = DRW::NoHandle;
};

//! Stable HANDLE-map identity for a DWG object/entity frame.
//!
//! Semantic receipts use this compact value rather than exposing the reader's
//! private source-frame bookkeeping type.  A receipt is complete only when
//! every referenced source has a HANDLE-map location.
struct DRW_DwgSourceFrame {
  std::uint32_t m_handle = DRW::NoHandle;
  std::uint32_t m_sourceOffset = 0;
  std::uint64_t m_sourceMapOrdinal = 0;
  DRW_DwgFrameOffsetSpace m_sourceOffsetSpace =
      DRW_DwgFrameOffsetSpace::Unknown;
  bool m_hasSourceLocation = false;
};

//! Parser-owned, ordered reachability contract for one modern BLOCK_RECORD.
//!
//! R2004+ BLOCK_RECORD.entMap supplies the authoritative source order.  This
//! receipt is published only after the matching BLOCK scope is fully staged.
struct DRW_DwgBlockReachability {
  DRW::Version m_version = DRW::UNKNOWNV;
  bool m_complete = false;
  DRW_DwgSourceFrame m_blockRecord;
  DRW_DwgSourceFrame m_block;
  DRW_DwgSourceFrame m_endBlock;
  std::vector<DRW_DwgSourceFrame> m_entities;
};

//! Lossless carrier for non-object DWG data sections preserved byte-for-byte.
struct DRW_VbaProjectSection {
  // The optional-section layout is only partially specified.  Keep the
  // bounded views used by the cross-project readers without interpreting
  // the opaque project container itself.
  std::vector<std::uint8_t> m_header;
  std::vector<std::uint8_t> m_projectData;
  bool m_hasTrailingValue = false;
  std::int32_t m_trailingValue = 0;
};

struct DRW_RawDwgSection {
  UTF8STRING m_name;
  DRW::Version m_version = DRW::UNKNOWNV;
  std::vector<std::uint8_t> m_data;
  // R2007 section-map metadata. Encoding 4 is the current writer default;
  // captured sections retain 1 or 4 so replay can preserve RS layout.
  std::uint64_t m_encoding = 4;
  std::uint64_t m_encrypted = 0;
  std::uint64_t m_maxSize = 0;
  bool m_hasVbaProjectView = false;
  DRW_VbaProjectSection m_vbaProject;
};

//! Populate the bounded view for an AcDb:VBAProject section.
void populateVbaProjectSectionView(DRW_RawDwgSection &section);

//! Lossless DXF passthrough carrier (slice A1) for an OBJECTS-section object
//! that libdxfrw does not model as a typed DXF object. Each group is retained
//! with its typed value; rawValues, when populated by an ASCII reader, retain
//! the original value spelling for same-format replay. Binary writers use the
//! typed value.
//! String-valued groups retain source-encoding bytes (not semantic UTF-8),
//! including XDATA strings; version-bound raw replay must not transcode them.
struct DRW_RawDxfObject {
  UTF8STRING name;                 /*!< object type name (the code-0 string) */
  std::uint32_t handle = 0;        /*!< code 5 (for dedup vs typed writers) */
  std::uint32_t parentHandle = 0;  /*!< code 330 owner */
  std::vector<DRW_Variant> groups; /*!< every (code,value) pair */
  std::vector<UTF8STRING>
      rawValues; /*!< parallel source spellings, ASCII only */
  // Binary captures retain matching empty placeholders in rawValues. This
  // flag distinguishes those from actual empty ASCII fields.
  bool hasRawValues = false;
  DRW::Version m_version =
      DRW::UNKNOWNV; /*!< source DXF version, if captured */
  // Shared logical-byte owner for captured string copies. Copies made by a
  // consumer callback share this lease; they are not charged as library-owned
  // duplicate destinations. This read-time lease tracks library-owned parsed
  // copies only: the public fields remain mutable, so caller changes or copies
  // retained after callback publication are caller-owned and are not monitored
  // or charged to the source read's retained-byte budget. It counts logical
  // string bytes, not allocator capacity or RSS.
  std::shared_ptr<DxfReadRetainedLease> m_retainedTextLease;
};

//! Lossless carrier for a DXF section that libdxfrw does not model.
//! Comments are intentionally excluded by the reader's documented section
//! comment policy; groups retain typed values and ASCII source spellings.
struct DRW_RawDxfSection {
  UTF8STRING m_name;
  std::vector<DRW_Variant> m_groups;
  std::vector<UTF8STRING> m_rawValues;
  bool m_hasRawValues = false;
  DRW::Version m_version = DRW::UNKNOWNV;
  // The shared lease covers library-owned parsed text copies only. These
  // public vectors can be changed or copied by the consumer after callback
  // publication; such caller-owned growth is outside the read budget and is
  // not monitored for allocator capacity or RSS.
  std::shared_ptr<DxfReadRetainedLease> m_retainedTextLease;
};

//! GROUP object (fixed type 72), carrying a named set of entity handles.
class DRW_Group : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::int16_t kDwgFixedType = 72;
  static constexpr std::size_t kMaxEntityHandles = 100000;

  DRW_Group() { reset(); }
  void reset();

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool validatePayloadFields() const;
  LIBDXFRW_NODISCARD bool validateDxf() const;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

public:
  UTF8STRING m_description;
  bool m_isUnnamed = false;
  bool m_selectable = true;
  std::vector<std::uint32_t> m_entityHandles;

  //! True only after parseDwg decoded every member in the counted DWG list.
  LIBDXFRW_NODISCARD bool hasCompleteDwgEntityHandles() const noexcept {
    return m_dwgEntityHandlesComplete;
  }

private:
  bool m_dwgEntityHandlesComplete = false;
  // Logical bytes retained by DXF-parsed GROUP description text only.
  std::size_t m_dxfRetainedDescriptionBytes = 0u;
};

struct DRW_LightListEntry {
  std::uint32_t m_handle = 0;
  UTF8STRING m_name;
};

//! LIGHTLIST object (AcDbLightList), carrying named LIGHT references.
class DRW_LightList : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint32_t kMaxLightCount = 100000;

  DRW_LightList() { reset(); }
  DRW_LightList(const DRW_LightList& o): DRW_TableEntry(o),
      m_classVersion(o.m_classVersion), m_lightCount(o.m_lightCount),
      m_lights(o.m_lights), m_dxfInLightListSubclass(false),
      m_dxfPendingLightHandle(0), m_dxfSeen90(0),
      m_dxfRetainedLightNameBytes(o.m_dxfRetainedLightNameBytes) {
    tType = o.tType;
  }
  DRW_LightList& operator=(const DRW_LightList& o) {
    if (this != &o) {
      DRW_TableEntry::operator=(o);
      m_classVersion = o.m_classVersion;
      m_lightCount = o.m_lightCount;
      m_lights = o.m_lights;
      m_dxfInLightListSubclass = false;
      m_dxfPendingLightHandle = 0;
      m_dxfSeen90 = 0;
      m_dxfRetainedLightNameBytes = o.m_dxfRetainedLightNameBytes;
      tType = o.tType;
    }
    return *this;
  }
  void reset();
  // Autodesk stores the ACAD_LIGHT owner-dictionary pointer as the first
  // group-330 value inside the LIGHTLIST ACAD_REACTORS app-data group. The
  // original group remains in appData for lossless DXF replay.
  LIBDXFRW_NODISCARD bool getAcLightDictionaryHandle(
      std::uint32_t& handle) const noexcept;

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

public:
  std::uint32_t m_classVersion = 0;
  std::uint32_t m_lightCount = 0;
  std::vector<DRW_LightListEntry> m_lights;

private:
  bool m_dxfInLightListSubclass = false;
  std::uint32_t m_dxfPendingLightHandle = 0;
  std::uint32_t m_dxfSeen90 = 0;
  std::size_t m_dxfRetainedLightNameBytes{0u};
};

//! LAYERFILTER (AcDbLayerFilter), carrying the names in a layer filter.
class DRW_LayerFilter : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint32_t kMaxNameCount = 100000;

  DRW_LayerFilter() { reset(); }
  void reset() {
    DRW_TableEntry::reset();
    tType = DRW::LAYERFILTER;
    m_nameCount = 0;
    m_names.clear();
    m_dxfRetainedNameBytes = 0u;
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;

public:
  std::uint32_t m_nameCount = 0;
  std::vector<UTF8STRING> m_names;

private:
  std::size_t m_dxfRetainedNameBytes{0u};
};

struct DRW_DataLinkCustomData {
  std::uint32_t m_targetHandle = 0;
  UTF8STRING m_text;
  std::size_t m_dxfRetainedTextBytes{0u};
};

//! DATALINK (AcDbDataLink), preserving external-data connection metadata.
class DRW_DataLink : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::int32_t kMaxCustomDataCount = 100000;

  DRW_DataLink() { reset(); }
  DRW_DataLink(const DRW_DataLink& o): DRW_TableEntry(o),
      m_dataAdapter(o.m_dataAdapter), m_description(o.m_description),
      m_tooltip(o.m_tooltip), m_connectionString(o.m_connectionString),
      m_option(o.m_option), m_updateOption(o.m_updateOption),
      m_value92(o.m_value92), m_year(o.m_year), m_month(o.m_month),
      m_day(o.m_day), m_hour(o.m_hour), m_minute(o.m_minute),
      m_seconds(o.m_seconds), m_milliseconds(o.m_milliseconds),
      m_pathOption(o.m_pathOption), m_value93(o.m_value93),
      m_updateStatus(o.m_updateStatus),
      m_customDataCount(o.m_customDataCount), m_customData(o.m_customData),
      m_hardOwnerHandle(o.m_hardOwnerHandle), m_dxfInDataLinkBody(false),
      m_dxfInCustomData(false), m_dxfDataAdapterSeen(false),
      m_dxfPendingTargetHandle(0), m_dxfHasPendingTargetHandle(false),
      m_dxfRetainedTextBytes(o.m_dxfRetainedTextBytes) {
    tType = o.tType;
  }
  DRW_DataLink& operator=(const DRW_DataLink& o) {
    if (this != &o) {
      DRW_TableEntry::operator=(o);
      m_dataAdapter = o.m_dataAdapter;
      m_description = o.m_description;
      m_tooltip = o.m_tooltip;
      m_connectionString = o.m_connectionString;
      m_option = o.m_option;
      m_updateOption = o.m_updateOption;
      m_value92 = o.m_value92;
      m_year = o.m_year;
      m_month = o.m_month;
      m_day = o.m_day;
      m_hour = o.m_hour;
      m_minute = o.m_minute;
      m_seconds = o.m_seconds;
      m_milliseconds = o.m_milliseconds;
      m_pathOption = o.m_pathOption;
      m_value93 = o.m_value93;
      m_updateStatus = o.m_updateStatus;
      m_customDataCount = o.m_customDataCount;
      m_customData = o.m_customData;
      m_hardOwnerHandle = o.m_hardOwnerHandle;
      m_dxfInDataLinkBody = false;
      m_dxfInCustomData = false;
      m_dxfDataAdapterSeen = false;
      m_dxfPendingTargetHandle = 0;
      m_dxfHasPendingTargetHandle = false;
      m_dxfRetainedTextBytes = o.m_dxfRetainedTextBytes;
      tType = o.tType;
    }
    return *this;
  }
  void reset() {
    DRW_TableEntry::reset();
    tType = DRW::DATALINK;
    m_dataAdapter.clear();
    m_description.clear();
    m_tooltip.clear();
    m_connectionString.clear();
    m_option = 0;
    m_updateOption = 0;
    m_value92 = 0;
    m_year = 0;
    m_month = 0;
    m_day = 0;
    m_hour = 0;
    m_minute = 0;
    m_seconds = 0;
    m_milliseconds = 0;
    m_pathOption = 0;
    m_value93 = 0;
    m_updateStatus.clear();
    m_customDataCount = 0;
    m_customData.clear();
    m_hardOwnerHandle = 0;
    m_dxfInDataLinkBody = false;
    m_dxfInCustomData = false;
    m_dxfDataAdapterSeen = false;
    m_dxfPendingTargetHandle = 0;
    m_dxfHasPendingTargetHandle = false;
    m_dxfRetainedTextBytes.fill(0u);
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;

public:
  UTF8STRING m_dataAdapter;
  UTF8STRING m_description;
  UTF8STRING m_tooltip;
  UTF8STRING m_connectionString;
  std::int32_t m_option = 0;
  std::int32_t m_updateOption = 0;
  std::int32_t m_value92 = 0;
  std::int16_t m_year = 0;
  std::int16_t m_month = 0;
  std::int16_t m_day = 0;
  std::int16_t m_hour = 0;
  std::int16_t m_minute = 0;
  std::int16_t m_seconds = 0;
  std::int16_t m_milliseconds = 0;
  std::int16_t m_pathOption = 0;
  std::int32_t m_value93 = 0;
  UTF8STRING m_updateStatus;
  std::int32_t m_customDataCount = 0;
  std::vector<DRW_DataLinkCustomData> m_customData;
  std::uint32_t m_hardOwnerHandle = 0;

private:
  bool m_dxfInDataLinkBody = false;
  bool m_dxfInCustomData = false;
  bool m_dxfDataAdapterSeen = false;
  std::uint32_t m_dxfPendingTargetHandle = 0;
  bool m_dxfHasPendingTargetHandle = false;
  // Adapter, description, tooltip, connection string, update status.
  std::array<std::size_t, 5> m_dxfRetainedTextBytes{};
};

//! GEOMAPIMAGE (AcDbGeomapImage), the LiveMap raster image object.
class DRW_GeoMapImage : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  DRW_GeoMapImage() { reset(); }
  DRW_GeoMapImage(const DRW_GeoMapImage& o): DRW_TableEntry(o),
      m_classVersion(o.m_classVersion), m_insertionPoint(o.m_insertionPoint),
      m_imageSize(o.m_imageSize), m_displayProps(o.m_displayProps),
      m_clipping(o.m_clipping), m_brightness(o.m_brightness),
      m_contrast(o.m_contrast), m_fade(o.m_fade),
      m_dxfInGeoMapImageBody(false) {
    tType = o.tType;
  }
  DRW_GeoMapImage& operator=(const DRW_GeoMapImage& o) {
    if (this != &o) {
      DRW_TableEntry::operator=(o);
      m_classVersion = o.m_classVersion;
      m_insertionPoint = o.m_insertionPoint;
      m_imageSize = o.m_imageSize;
      m_displayProps = o.m_displayProps;
      m_clipping = o.m_clipping;
      m_brightness = o.m_brightness;
      m_contrast = o.m_contrast;
      m_fade = o.m_fade;
      m_dxfInGeoMapImageBody = false;
      tType = o.tType;
    }
    return *this;
  }
  void reset() {
    DRW_TableEntry::reset();
    tType = DRW::GEOMAPIMAGE;
    m_classVersion = 0;
    m_insertionPoint = DRW_Coord();
    m_imageSize = DRW_Coord();
    m_displayProps = 0;
    m_clipping = false;
    m_brightness = 0;
    m_contrast = 0;
    m_fade = 0;
    m_dxfInGeoMapImageBody = false;
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;

public:
  std::int32_t m_classVersion = 0;
  DRW_Coord m_insertionPoint;
  DRW_Coord m_imageSize;
  std::uint16_t m_displayProps = 0;
  bool m_clipping = false;
  std::uint8_t m_brightness = 0;
  std::uint8_t m_contrast = 0;
  std::uint8_t m_fade = 0;

private:
  bool m_dxfInGeoMapImageBody = false;
};

//! IMAGEDEF_REACTOR object.  The image relationship is carried by object
//! ownership.
class DRW_ImageDefinitionReactor : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::int32_t kMaxClassVersion = 10;

  // File-local custom class ordinal; matches dwgWriter bootstrap (532).
  static constexpr std::uint16_t kDwgClassNum = 532;

  DRW_ImageDefinitionReactor() { reset(); }
  void reset();

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

public:
  std::int32_t m_classVersion = 0;
};

//! SPATIAL_FILTER object used for clipped external references.
class DRW_SpatialFilter : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 507;
  // libreDWG dwg2.spec: SPATIAL_FILTER num_clip_verts <= 10000.
  static constexpr std::size_t kMaxBoundaryPoints = 10000;

  DRW_SpatialFilter() { reset(); }
  DRW_SpatialFilter(const DRW_SpatialFilter& o): DRW_TableEntry(o),
      m_dxfCode40Values(), m_boundaryPoints(o.m_boundaryPoints),
      m_normal(o.m_normal), m_origin(o.m_origin),
      m_displayBoundary(o.m_displayBoundary),
      m_clipFrontPlane(o.m_clipFrontPlane),
      m_clipBackPlane(o.m_clipBackPlane), m_frontDistance(o.m_frontDistance),
      m_backDistance(o.m_backDistance),
      m_inverseInsertTransform(o.m_inverseInsertTransform),
      m_insertTransform(o.m_insertTransform) {
    tType = o.tType;
  }
  DRW_SpatialFilter& operator=(const DRW_SpatialFilter& o) {
    if (this != &o) {
      DRW_TableEntry::operator=(o);
      m_dxfCode40Values.clear();
      m_boundaryPoints = o.m_boundaryPoints;
      m_normal = o.m_normal;
      m_origin = o.m_origin;
      m_displayBoundary = o.m_displayBoundary;
      m_clipFrontPlane = o.m_clipFrontPlane;
      m_clipBackPlane = o.m_clipBackPlane;
      m_frontDistance = o.m_frontDistance;
      m_backDistance = o.m_backDistance;
      m_inverseInsertTransform = o.m_inverseInsertTransform;
      m_insertTransform = o.m_insertTransform;
      m_dxfBoundaryPointYSeen.clear();
      m_dxfBoundaryPointCount = 0;
      m_dxfFlagsSeenMask = 0;
      m_dxfBoundaryPointCountSeen = false;
      m_dxfBackDistanceSeen = false;
      tType = o.tType;
    }
    return *this;
  }
  void reset();
  LIBDXFRW_NODISCARD bool hasValidDxfFields() const;
  LIBDXFRW_NODISCARD bool hasValidDxfSourceFields() const;

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;
  std::vector<double> m_dxfCode40Values;
  std::vector<std::uint8_t> m_dxfBoundaryPointYSeen;
  std::int32_t m_dxfBoundaryPointCount = 0;
  std::uint8_t m_dxfFlagsSeenMask = 0;
  bool m_dxfBoundaryPointCountSeen = false;
  bool m_dxfBackDistanceSeen = false;

public:
  std::vector<DRW_Coord> m_boundaryPoints;
  DRW_Coord m_normal{0.0, 0.0, 1.0};
  DRW_Coord m_origin{0.0, 0.0, 0.0};
  bool m_displayBoundary = false;
  bool m_clipFrontPlane = false;
  bool m_clipBackPlane = false;
  double m_frontDistance = 0.0;
  double m_backDistance = 0.0;
  std::vector<double> m_inverseInsertTransform;
  std::vector<double> m_insertTransform;
};

struct DRW_GeoMeshPoint {
  DRW_Coord m_source;
  DRW_Coord m_destination;
};

struct DRW_GeoMeshFace {
  std::int32_t m_index1 = 0;
  std::int32_t m_index2 = 0;
  std::int32_t m_index3 = 0;
};

//! CIVIC3D_DATA values used only by the archival GEODATA DXF v1 grammar.
//! Kept separate from similarly numbered modern GEODATA fields.
struct DRW_GeoDataLegacyCivil {
  bool m_present = false;
  bool m_transformLocalToGrid = false;
  std::array<double, 2> m_localReferencePoint{{0.0, 0.0}};
  std::array<double, 2> m_gridReferencePoint{{0.0, 0.0}};
  std::int32_t m_localReferencePointNumber = 0;
  std::int32_t m_gridReferencePointNumber = 0;
  bool m_useRotationPoints = false;
  std::array<double, 2> m_localRotationPoint{{0.0, 0.0}};
  std::array<double, 2> m_gridRotationPoint{{0.0, 0.0}};
  double m_rotationAngle = 0.0;
  double m_gridAzimuth = 0.0;
  std::int32_t m_scaleEstimationMethod = 0;
  // The 2009 table calls group 141 "Scale estimation method"; later Autodesk
  // tables call it "User specified scale factor". Preserve without inference.
  double m_ambiguous141Value = 0.0;
  bool m_enableSeaLevelCorrection = false;
  double m_seaLevelElevation = 0.0;
  double m_coordinateProjectionRadius = 0.0;
};

//! Values unique to the archival GEODATA DXF v1 field map.
//! Group 70 is retained as uninterpreted flags because Autodesk's 2009 DXF
//! reference conflicts with later tables and current peer implementations.
struct DRW_GeoDataLegacy {
  std::int32_t m_controlFlags = 0;
  std::array<double, 3> m_geolocation{{0.0, 0.0, 0.0}};
  DRW_Coord m_secondWcsPoint;
  double m_northDirectionAngle = 0.0;
  std::array<double, 3> m_drawingScales{{1.0, 1.0, 1.0}};
  double m_mapUnits = 0.0;
  std::int32_t m_dwgUnits = 0;
  UTF8STRING m_coordinateSystemDescription;
  UTF8STRING m_coordinateSystemDatum;
  DRW_GeoDataLegacyCivil m_civil;
};

//! DWG-only CIVIL tail carried by GEODATA in AC1021 and AC1024.
//! The fields are retained in wire order; several are undocumented reserved
//! values and are deliberately not interpreted or folded into the main body.
struct DRW_GeoCivilTail {
  bool m_present = false;
  bool m_hasCivilData = true;
  bool m_reservedFlag1 = false;
  // ODA §20.4.78 order: Reference Y, Reference X, Reference Y, Reference X.
  std::array<double, 4> m_referenceCoordinates{{0.0, 0.0, 0.0, 0.0}};
  std::array<std::int32_t, 2> m_reservedLongs{{0, 0}};
  // Two 2RD pairs, retained as X/Y scalar slots in their original order.
  std::array<double, 4> m_reservedCoordinates{{0.0, 0.0, 0.0, 0.0}};
  bool m_reservedFlag2 = false;
  double m_northDirectionDegrees = 0.0;
  double m_northDirectionRadians = 0.0;
  std::int32_t m_scaleEstimationMethod = 1;
  double m_userSpecifiedScaleFactor = 1.0;
  bool m_enableSeaLevelCorrection = false;
  double m_seaLevelElevation = 0.0;
  double m_coordinateProjectionRadius = 0.0;
};

//! GEODATA object carrying drawing geolocation metadata.
class DRW_GeoData : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 506;
  static constexpr std::int32_t kMaxMeshItems = 50000;

  DRW_GeoData() { reset(); }
  DRW_GeoData(const DRW_GeoData& o): DRW_TableEntry(o),
      m_dxfInGeoDataSubclass(false), m_dxfSourcePointIndex(0),
      m_dxfTargetPointIndex(0), m_dxfFaceIndex(0), m_version(o.m_version),
      m_hostBlockHandle(o.m_hostBlockHandle),
      m_coordinatesType(o.m_coordinatesType), m_designPoint(o.m_designPoint),
      m_referencePoint(o.m_referencePoint), m_upDirection(o.m_upDirection),
      m_northDirection(o.m_northDirection),
      m_horizontalUnitScale(o.m_horizontalUnitScale),
      m_verticalUnitScale(o.m_verticalUnitScale),
      m_horizontalUnits(o.m_horizontalUnits),
      m_verticalUnits(o.m_verticalUnits),
      m_scaleEstimationMethod(o.m_scaleEstimationMethod),
      m_userSpecifiedScaleFactor(o.m_userSpecifiedScaleFactor),
      m_enableSeaLevelCorrection(o.m_enableSeaLevelCorrection),
      m_seaLevelElevation(o.m_seaLevelElevation),
      m_coordinateProjectionRadius(o.m_coordinateProjectionRadius),
      m_coordinateSystemDefinition(o.m_coordinateSystemDefinition),
      m_geoRssTag(o.m_geoRssTag), m_observationFromTag(o.m_observationFromTag),
      m_observationToTag(o.m_observationToTag),
      m_observationCoverageTag(o.m_observationCoverageTag),
      m_points(o.m_points), m_faces(o.m_faces), m_civilTail(o.m_civilTail),
      m_legacy(o.m_legacy),
      m_dxfRetainedTextBytes(o.m_dxfRetainedTextBytes) {
    tType = o.tType;
  }
  DRW_GeoData& operator=(const DRW_GeoData& o) {
    if (this != &o) {
      DRW_TableEntry::operator=(o);
      m_dxfInGeoDataSubclass = false;
      m_dxfInLegacyCivilData = false;
      m_dxfSourcePointIndex = 0;
      m_dxfTargetPointIndex = 0;
      m_dxfFaceIndex = 0;
      m_version = o.m_version;
      m_hostBlockHandle = o.m_hostBlockHandle;
      m_coordinatesType = o.m_coordinatesType;
      m_designPoint = o.m_designPoint;
      m_referencePoint = o.m_referencePoint;
      m_upDirection = o.m_upDirection;
      m_northDirection = o.m_northDirection;
      m_horizontalUnitScale = o.m_horizontalUnitScale;
      m_verticalUnitScale = o.m_verticalUnitScale;
      m_horizontalUnits = o.m_horizontalUnits;
      m_verticalUnits = o.m_verticalUnits;
      m_scaleEstimationMethod = o.m_scaleEstimationMethod;
      m_userSpecifiedScaleFactor = o.m_userSpecifiedScaleFactor;
      m_enableSeaLevelCorrection = o.m_enableSeaLevelCorrection;
      m_seaLevelElevation = o.m_seaLevelElevation;
      m_coordinateProjectionRadius = o.m_coordinateProjectionRadius;
      m_coordinateSystemDefinition = o.m_coordinateSystemDefinition;
      m_geoRssTag = o.m_geoRssTag;
      m_observationFromTag = o.m_observationFromTag;
      m_observationToTag = o.m_observationToTag;
      m_observationCoverageTag = o.m_observationCoverageTag;
      m_points = o.m_points;
      m_faces = o.m_faces;
      m_civilTail = o.m_civilTail;
      m_legacy = o.m_legacy;
      m_dxfRetainedTextBytes = o.m_dxfRetainedTextBytes;
      tType = o.tType;
    }
    return *this;
  }
  void reset();

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;
  bool m_dxfInGeoDataSubclass = false;
  bool m_dxfInLegacyCivilData = false;
  std::size_t m_dxfSourcePointIndex = 0;
  std::size_t m_dxfTargetPointIndex = 0;
  std::size_t m_dxfFaceIndex = 0;

public:
  std::int32_t m_version = 0;
  std::uint32_t m_hostBlockHandle = 0;
  std::int16_t m_coordinatesType = 0;
  DRW_Coord m_designPoint;
  DRW_Coord m_referencePoint;
  DRW_Coord m_upDirection{0.0, 0.0, 1.0};
  DRW_Coord m_northDirection{0.0, 1.0, 0.0};
  double m_horizontalUnitScale = 1.0;
  double m_verticalUnitScale = 1.0;
  std::int32_t m_horizontalUnits = 0;
  std::int32_t m_verticalUnits = 0;
  std::int32_t m_scaleEstimationMethod = 1;
  double m_userSpecifiedScaleFactor = 1.0;
  bool m_enableSeaLevelCorrection = false;
  double m_seaLevelElevation = 0.0;
  double m_coordinateProjectionRadius = 0.0;
  UTF8STRING m_coordinateSystemDefinition;
  UTF8STRING m_geoRssTag;
  UTF8STRING m_observationFromTag;
  UTF8STRING m_observationToTag;
  UTF8STRING m_observationCoverageTag;
  std::vector<DRW_GeoMeshPoint> m_points;
  std::vector<DRW_GeoMeshFace> m_faces;
  DRW_GeoCivilTail m_civilTail;
  DRW_GeoDataLegacy m_legacy;

private:
  enum class DxfRetainedTextField : std::size_t {
    CoordinateSystemDefinition,
    GeoRssTag,
    ObservationFromTag,
    ObservationToTag,
    ObservationCoverageTag,
    LegacyCoordinateSystemDescription,
    LegacyCoordinateSystemDatum,
    Count
  };
  std::array<std::size_t,
             static_cast<std::size_t>(DxfRetainedTextField::Count)>
      m_dxfRetainedTextBytes{};
};

struct DRW_TableGeometryContent {
  DRW_Coord m_topLeft;
  DRW_Coord m_center;
  double m_contentWidth = 0.0;
  double m_contentHeight = 0.0;
  double m_width = 0.0;
  double m_height = 0.0;
  // Cell content geometry (§20.4.98) uses BL flags. The TABLEGEOMETRY
  // table lists BD for group 95; independent readers and producer data
  // identify this as the shared BL field. Retain the legacy value fields.
  std::int32_t m_unknown = 0;
  double m_dwgUnknownValue = 0.0;
  bool m_hasDwgUnknownValue = false;
};

struct DRW_TableGeometryCell {
  std::int32_t m_flags = 0;
  double m_widthWithGap = 0.0;
  double m_heightWithGap = 0.0;
  std::uint32_t m_unknownHandle = 0;
  std::vector<DRW_TableGeometryContent> m_contents;
};

//! TABLEGEOMETRY object introduced for table geometry cache data.
class DRW_TableGeometry : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::int32_t kMaxRows = 5000;
  static constexpr std::int32_t kMaxColumns = 5000;
  static constexpr std::int32_t kMaxCells = 10000;
  static constexpr std::int32_t kMaxContentGeometry = 10000;

  DRW_TableGeometry() { reset(); }
  void reset() {
    tType = DRW::TABLEGEOMETRY;
    m_rowCount = 0;
    m_columnCount = 0;
    m_cellCount = 0;
    m_cells.clear();
    DRW_TableEntry::reset();
  }

protected:
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

public:
  std::int32_t m_rowCount = 0;
  std::int32_t m_columnCount = 0;
  std::int32_t m_cellCount = 0;
  std::vector<DRW_TableGeometryCell> m_cells;
};

//! Raw DWG CMC provenance kept alongside a class-specific scalar projection.
struct DRW_DwgCmcColorMetadata {
  bool present = false;
  std::uint8_t method = 0;
  std::uint8_t flags = 0;
  std::uint16_t rawIndex = 0;
  std::int32_t rgb24 = -1;
  bool hasRgb = false;
  UTF8STRING colorName;
  UTF8STRING bookName;
};

//! Class to handle dimstyle entries
/*!
 *  Class to handle dim style symbol table entries
 *  @author Rallaz
 */
class DRW_Dimstyle : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  DRW_Dimstyle() { reset(); }
  ~DRW_Dimstyle() { clearVars(); }

  // Rule-of-Five: vars owns raw DRW_Variant* (deleted in the dtor), so a
  // default shallow copy would double-free. The base DRW_TableEntry copy
  // ctor already deep-copies extData; here we additionally deep-copy vars
  // and copy the POD fields. (Phase 3A.0)
  DRW_Dimstyle(const DRW_Dimstyle &o) : DRW_TableEntry(o) {
    copyPodFrom(o);
    deepCopyVarsFrom(o);
  }
  DRW_Dimstyle &operator=(const DRW_Dimstyle &o) {
    if (this != &o) {
      // Build the complete replacement before touching this object so
      // allocation failure preserves the existing style.
      DRW_Dimstyle copy(o);
      *this = std::move(copy);
    }
    return *this;
  }
  DRW_Dimstyle(DRW_Dimstyle &&o) noexcept : DRW_TableEntry(std::move(o)) {
    copyPodFrom(o, false);
    moveStringFieldsFrom(o);
    vars = std::move(o.vars);
    o.vars.clear();
  }
  DRW_Dimstyle &operator=(DRW_Dimstyle &&o) noexcept {
    if (this != &o) {
      clearVars();
      DRW_TableEntry::operator=(std::move(o));
      copyPodFrom(o, false);
      moveStringFieldsFrom(o);
      vars = std::move(o.vars);
      o.vars.clear();
    }
    return *this;
  }

  void add(const std::string &key, int code, int value) {
    replaceVar(key, std::make_unique<DRW_Variant>(code, value));
  }
  void add(const std::string &key, int code, double value) {
    replaceVar(key, std::make_unique<DRW_Variant>(code, value));
  }
  void add(const std::string &key, int code, std::string value) {
    replaceVar(
        key, std::make_unique<DRW_Variant>(code, UTF8STRING(std::move(value))));
  }
  DRW_Variant *get(const std::string &key) const {
    auto it = vars.find(key);
    return (it != vars.end()) ? it->second : nullptr;
  }

  // Populate the vars map from the parsed/struct fields so the LibreCAD
  // createDimStyle consumer (which reads $DIM* keys) receives imported
  // values. Idempotent: never clobbers a key already present. (Phase 3A.0)
  void syncStructToVars();
  /// Record the accepted DXF source revision and migrate legacy-only DIMUNIT /
  /// DIMFIT values into their modern split fields. Explicit modern fields,
  /// including zero, take precedence over obsolete tags.
  void finalizeDxfDimensionVariables(DRW::Version sourceVersion);
  /// API-created records normally treat legacy fields as authoritative when
  /// written to pre-R2000 DXF. Set this when populating modern split fields
  /// directly and expecting the writer to perform a checked legacy downgrade.
  void setDxfDimensionSourceVersion(DRW::Version sourceVersion) noexcept {
    m_dxfDimensionSourceVersion = sourceVersion;
  }
  /// Resolve a lossless legacy representation for a pre-R2000 DXF target.
  /// Returns false for modern combinations that the legacy enums cannot hold.
  bool resolveLegacyDxfDimensionVariables(int& unit, int& fit) const;
  bool hasDxfDimensionLinetypeReference(int code) const noexcept {
    switch (code) {
    case 345: return (m_dxfDimensionPresence & kDxfDxfDimltype) != 0;
    case 346: return (m_dxfDimensionPresence & kDxfDxfDimltex1) != 0;
    case 347: return (m_dxfDimensionPresence & kDxfDxfDimltex2) != 0;
    default: return false;
    }
  }
  bool hasDxfDimensionFillColor() const noexcept {
    return (m_dxfDimensionPresence & kDxfDxfFillColorSeen) != 0;
  }
  //! The DIMSTYLE DXF contract exposes these colors as ACI/index values only.
  //! Return false if retained DWG CMC detail has no verified DXF projection.
  bool canWriteDxfDimensionColors() const noexcept;

  void reset() {
    tType = DRW::DIMSTYLE;
    dimpost.clear();
    dimapost.clear();
    dimblk.clear();
    dimblk1.clear();
    dimblk2.clear();
    dimasz = dimtxt = dimexe = 0.18;
    dimexo = 0.0625;
    dimgap = dimcen = 0.09;
    dimtxsty = "Standard";
    dimldrblk.clear();
    dimscale = dimlfac = dimtfac = dimfxl = 1.0;
    dimdli = 0.38;
    dimrnd = dimdle = dimtp = dimtm = dimtsz = dimtvp = 0.0;
    dimaltf = 25.4;
    dimtol = dimlim = dimse1 = dimse2 = dimtad = dimzin = 0;
    dimtoh = dimtolj = 1;
    dimalt = dimtofl = dimsah = dimtix = dimsoxd = dimfxlon = 0;
    dimaltd = dimunit = dimaltu = dimalttd = dimlunit = 2;
    dimclrd = dimclre = dimclrt = dimjust = dimupt = 0;
    dimazin = dimaltz = dimaltttz = dimtzin = dimfrac = 0;
    dimtih = dimadec = dimaunit = dimsd1 = dimsd2 = dimtmove = 0;
    dimaltrnd = 0.0;
    dimdec = dimtdec = 4;
    dimfit = dimatfit = 3;
    m_dxfDimensionPresence = 0;
    m_dxfDimensionSourceVersion = DRW::UNKNOWNV;
    dimdsep = '.';
    dimlwd = dimlwe = -2;
    // Phase 3A.1: R2007+/R2010+ members + handle refs.
    dimjogang = 0.0;
    dimtfill = dimtfillclr = dimarcsym = 0;
    dimtfillclrRgb = -1;
    dimtfillclrMethod = dimtfillclrFlags = 0;
    dimtfillclrRawIndex = 0;
    dimtfillclrName.clear();
    dimtfillclrBookName.clear();
    dimColorCmc = {};
    dimtxtdirection = 0;
    dimaltmzf = dimmzf = 1.0;
    dimaltmzs.clear();
    dimmzs.clear();
    xrefBlockHandle = dwgHandle{};
    dimtxstyH = dimldrblkH = dimblkH = dimblk1H = dimblk2H = dwgHandle{};
    dimltypeH = dimltex1H = dimltex2H = dwgHandle{};
    m_dwgHandleFieldSpans.clear();
    m_dxfRetainedTextBytes.fill(0u);
    clearVars();
    DRW_TableEntry::reset();
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;

public:
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *hdlBuf = nullptr) const;

  // V12
  UTF8STRING dimpost;  /*!< code 3 */
  UTF8STRING dimapost; /*!< code 4 */
                       /* handle are code 105 */
  UTF8STRING dimblk;   /*!< code 5, code 342 V2000+ */
  UTF8STRING dimblk1;  /*!< code 6, code 343 V2000+ */
  UTF8STRING dimblk2;  /*!< code 7, code 344 V2000+ */
  double dimscale;     /*!< code 40 */
  double dimasz;       /*!< code 41 */
  double dimexo;       /*!< code 42 */
  double dimdli;       /*!< code 43 */
  double dimexe;       /*!< code 44 */
  double dimrnd;       /*!< code 45 */
  double dimdle;       /*!< code 46 */
  double dimtp;        /*!< code 47 */
  double dimtm;        /*!< code 48 */
  double dimfxl;       /*!< code 49 V2007+ */
  double dimtxt;       /*!< code 140 */
  double dimcen;       /*!< code 141 */
  double dimtsz;       /*!< code 142 */
  double dimaltf;      /*!< code 143 */
  double dimlfac;      /*!< code 144 */
  double dimtvp;       /*!< code 145 */
  double dimtfac;      /*!< code 146 */
  double dimgap;       /*!< code 147 */
  double dimaltrnd;    /*!< code 148 V2000+ */
  int dimtol;          /*!< code 71 */
  int dimlim;          /*!< code 72 */
  int dimtih;          /*!< code 73 */
  int dimtoh;          /*!< code 74 */
  int dimse1;          /*!< code 75 */
  int dimse2;          /*!< code 76 */
  int dimtad;          /*!< code 77 */
  int dimzin;          /*!< code 78 */
  int dimazin;         /*!< code 79 V2000+ */
  int dimalt;          /*!< code 170 */
  int dimaltd;         /*!< code 171 */
  int dimtofl;         /*!< code 172 */
  int dimsah;          /*!< code 173 */
  int dimtix;          /*!< code 174 */
  int dimsoxd;         /*!< code 175 */
  int dimclrd;         /*!< code 176 */
  int dimclre;         /*!< code 177 */
  int dimclrt;         /*!< code 178 */
  int dimadec;         /*!< code 179 V2000+ */
  int dimunit;   /*!< code 270 R13+ (obsolete 2000+, use dimlunit & dimfrac) */
  int dimdec;    /*!< code 271 R13+ */
  int dimtdec;   /*!< code 272 R13+ */
  int dimaltu;   /*!< code 273 R13+ */
  int dimalttd;  /*!< code 274 R13+ */
  int dimaunit;  /*!< code 275 R13+ */
  int dimfrac;   /*!< code 276 V2000+ */
  int dimlunit;  /*!< code 277 V2000+ */
  int dimdsep;   /*!< code 278 V2000+ */
  int dimtmove;  /*!< code 279 V2000+ */
  int dimjust;   /*!< code 280 R13+ */
  int dimsd1;    /*!< code 281 R13+ */
  int dimsd2;    /*!< code 282 R13+ */
  int dimtolj;   /*!< code 283 R13+ */
  int dimtzin;   /*!< code 284 R13+ */
  int dimaltz;   /*!< code 285 R13+ */
  int dimaltttz; /*!< code 286 R13+ */
  int dimfit;    /*!< code 287 R13+  (obsolete 2000+, use dimatfit & dimtmove)*/
  int dimupt;    /*!< code 288 R13+ */
  int dimatfit;  /*!< code 289 V2000+ */
  int dimfxlon;  /*!< code 290 V2007+ */
  UTF8STRING dimtxsty;  /*!< code 340 R13+ */
  UTF8STRING dimldrblk; /*!< code 341 V2000+ */
  int dimlwd;           /*!< code 371 V2000+ */
  int dimlwe;           /*!< code 372 V2000+ */
  // Phase 3A.1: R2007+ numeric/color members (dwg.spec:4766-4790).
  // dimfxl/dimfxlon already exist above — do not re-add.
  double dimjogang{0.0}; /*!< code 50  BD  V2007+ */
  int dimtfill{0};       /*!< code 69  BS  V2007+ */
  int dimtfillclr{0};    /*!< code 70  CMC V2007+ */
  int dimarcsym{0};      /*!< code 90  BS  V2007+ */
  // Phase 3A.1: R2010+ members (dwg.spec:4842-4849).
  int dimtxtdirection{0}; /*!< code 295 B   V2010+ */
  double dimaltmzf{1.0};  /*!< BD  V2010+ */
  UTF8STRING dimaltmzs;   /*!< T   V2010+ */
  double dimmzf{1.0};     /*!< BD  V2010+ */
  UTF8STRING dimmzs;      /*!< T   V2010+ */
  //! Exact DWG handle-stream spans for DIMSTYLE body references.
  //! Common owner/reactor/xdictionary handles are recorded separately.
  LIBDXFRW_NODISCARD const std::vector<DRW_DwgSubrecordRange>&
  dwgHandleFieldSpans() const noexcept { return m_dwgHandleFieldSpans; }
  // Phase 3A.1: resolved handle-stream refs (mirror DRW_Layer::lTypeH).
  dwgHandle xrefBlockHandle; /*!< external-reference block hard pointer */
  dwgHandle dimtxstyH;  /*!< code 340 */
  dwgHandle dimldrblkH; /*!< code 341 */
  dwgHandle dimblkH;    /*!< code 342 */
  dwgHandle dimblk1H;   /*!< code 343 */
  dwgHandle dimblk2H;   /*!< code 344 */
  dwgHandle dimltypeH;  /*!< code 345 */
  dwgHandle dimltex1H;  /*!< code 346 */
  dwgHandle dimltex2H;  /*!< code 347 */
  std::map<std::string, DRW_Variant *>
      vars; /*!< extra/override variables written after standard fields */
  // DWG CMC companions for DIMTFILLCLR. Autodesk's published DIMSTYLE DXF
  // schema does not define the full CMC; ezdxf documents an unofficial ACI
  // index in a second group-70 occurrence.
  std::int32_t dimtfillclrRgb{-1};
  std::uint8_t dimtfillclrMethod{0};
  std::uint8_t dimtfillclrFlags{0};
  UTF8STRING dimtfillclrName;
  UTF8STRING dimtfillclrBookName;
  std::uint16_t dimtfillclrRawIndex{0}; /*!< R2004+ reserved CMC BS; ODA requires zero */
  //! DWG CMC provenance aligned with DIMCLRD, DIMCLRE, and DIMCLRT.
  std::array<DRW_DwgCmcColorMetadata, 3> dimColorCmc{};

private:
  LIBDXFRW_NODISCARD bool encodeDwgForWriter(DRW::Version version, dwgBufferW *buf,
                                        dwgBufferW *strBuf, dwgBufferW *hdlBuf,
                                        bool typedNullReferences) const;
  static constexpr std::uint8_t kDxfLegacyDimunit = 0x01;
  static constexpr std::uint8_t kDxfLegacyDimfit = 0x02;
  static constexpr std::uint8_t kDxfModernDimfrac = 0x04;
  static constexpr std::uint8_t kDxfModernDimlunit = 0x08;
  static constexpr std::uint8_t kDxfModernDimtmove = 0x10;
  static constexpr std::uint8_t kDxfModernDimatfit = 0x20;
  static constexpr std::uint16_t kDxfDxfDimltype = 0x0040;
  static constexpr std::uint16_t kDxfDxfDimltex1 = 0x0080;
  static constexpr std::uint16_t kDxfDxfDimltex2 = 0x0100;
  // Occurrence tracking for the documented flags and peer-documented
  // R2007+ DIMTFILLCLR fields, both represented by group 70.
  static constexpr std::uint16_t kDxfDxfEntryFlagsSeen = 0x0200;
  static constexpr std::uint16_t kDxfDxfFillColorSeen = 0x0400;
  std::uint16_t m_dxfDimensionPresence {0};
  DRW::Version m_dxfDimensionSourceVersion {DRW::UNKNOWNV};
  // Live logical text bytes retained by the DIMSTYLE DXF parser fields.
  std::array<std::size_t, 7> m_dxfRetainedTextBytes{};
  // Appended DIMSTYLE source metadata; consumers must rebuild after this
  // public structure grows. Handle targets still require graph resolution.
  std::vector<DRW_DwgSubrecordRange> m_dwgHandleFieldSpans;

  bool syncStructToVarsImpl(dxfReader* reader);
  bool syncStructToVarsForDxfRead(dxfReader& reader);

  void clearVars() {
    for (auto &kv : vars)
      delete kv.second;
    vars.clear();
  }
  void replaceVar(const std::string &key,
                  std::unique_ptr<DRW_Variant> replacement) {
    auto it = vars.find(key);
    if (it == vars.end()) {
      auto result = vars.emplace(key, replacement.get());
      if (result.second)
        replacement.release();
      return;
    }
    DRW_Variant *previous = it->second;
    it->second = replacement.release();
    delete previous;
  }

  void deepCopyVarsFrom(const DRW_Dimstyle &o) {
    clearVars();
    try {
      for (const auto &kv : o.vars) {
        std::unique_ptr<DRW_Variant> copy =
            kv.second != nullptr ? std::make_unique<DRW_Variant>(*kv.second)
                                 : nullptr;
        auto result = vars.emplace(kv.first, copy.get());
        if (result.second)
          copy.release();
      }
    } catch (...) {
      clearVars();
      throw;
    }
  }
  // Copy every owned-by-value POD field and optionally the strings (NOT the
  // base members, NOT vars). Move operations skip string copies before their
  // noexcept move helper transfers those owners. New value-type members added
  // in later phases ride this list.
  void copyPodFrom(const DRW_Dimstyle &o, bool copyStrings = true) {
    m_dxfDimensionPresence = o.m_dxfDimensionPresence;
    m_dxfDimensionSourceVersion = o.m_dxfDimensionSourceVersion;
    m_dxfRetainedTextBytes = o.m_dxfRetainedTextBytes;
    if (copyStrings)
      m_dwgHandleFieldSpans = o.m_dwgHandleFieldSpans;
    if (copyStrings) {
      dimpost = o.dimpost;
      dimapost = o.dimapost;
      dimblk = o.dimblk;
      dimblk1 = o.dimblk1;
      dimblk2 = o.dimblk2;
    }
    dimscale = o.dimscale;
    dimasz = o.dimasz;
    dimexo = o.dimexo;
    dimdli = o.dimdli;
    dimexe = o.dimexe;
    dimrnd = o.dimrnd;
    dimdle = o.dimdle;
    dimtp = o.dimtp;
    dimtm = o.dimtm;
    dimfxl = o.dimfxl;
    dimtxt = o.dimtxt;
    dimcen = o.dimcen;
    dimtsz = o.dimtsz;
    dimaltf = o.dimaltf;
    dimlfac = o.dimlfac;
    dimtvp = o.dimtvp;
    dimtfac = o.dimtfac;
    dimgap = o.dimgap;
    dimaltrnd = o.dimaltrnd;
    dimtol = o.dimtol;
    dimlim = o.dimlim;
    dimtih = o.dimtih;
    dimtoh = o.dimtoh;
    dimse1 = o.dimse1;
    dimse2 = o.dimse2;
    dimtad = o.dimtad;
    dimzin = o.dimzin;
    dimazin = o.dimazin;
    dimalt = o.dimalt;
    dimaltd = o.dimaltd;
    dimtofl = o.dimtofl;
    dimsah = o.dimsah;
    dimtix = o.dimtix;
    dimsoxd = o.dimsoxd;
    dimclrd = o.dimclrd;
    dimclre = o.dimclre;
    dimclrt = o.dimclrt;
    dimadec = o.dimadec;
    dimunit = o.dimunit;
    dimdec = o.dimdec;
    dimtdec = o.dimtdec;
    dimaltu = o.dimaltu;
    dimalttd = o.dimalttd;
    dimaunit = o.dimaunit;
    dimfrac = o.dimfrac;
    dimlunit = o.dimlunit;
    dimdsep = o.dimdsep;
    dimtmove = o.dimtmove;
    dimjust = o.dimjust;
    dimsd1 = o.dimsd1;
    dimsd2 = o.dimsd2;
    dimtolj = o.dimtolj;
    dimtzin = o.dimtzin;
    dimaltz = o.dimaltz;
    dimaltttz = o.dimaltttz;
    dimfit = o.dimfit;
    dimupt = o.dimupt;
    dimatfit = o.dimatfit;
    dimfxlon = o.dimfxlon;
    if (copyStrings) {
      dimtxsty = o.dimtxsty;
      dimldrblk = o.dimldrblk;
    }
    dimlwd = o.dimlwd;
    dimlwe = o.dimlwe;
    // Phase 3A.1 members — all value types, plain member-wise copy.
    dimjogang = o.dimjogang;
    dimtfill = o.dimtfill;
    dimtfillclr = o.dimtfillclr;
    dimtfillclrRgb = o.dimtfillclrRgb;
    dimtfillclrMethod = o.dimtfillclrMethod;
    dimtfillclrFlags = o.dimtfillclrFlags;
    dimtfillclrRawIndex = o.dimtfillclrRawIndex;
    for (std::size_t i = 0; i < dimColorCmc.size(); ++i) {
      dimColorCmc[i].present = o.dimColorCmc[i].present;
      dimColorCmc[i].method = o.dimColorCmc[i].method;
      dimColorCmc[i].flags = o.dimColorCmc[i].flags;
      dimColorCmc[i].rawIndex = o.dimColorCmc[i].rawIndex;
      dimColorCmc[i].rgb24 = o.dimColorCmc[i].rgb24;
      dimColorCmc[i].hasRgb = o.dimColorCmc[i].hasRgb;
      if (copyStrings) {
        dimColorCmc[i].colorName = o.dimColorCmc[i].colorName;
        dimColorCmc[i].bookName = o.dimColorCmc[i].bookName;
      }
    }
    if (copyStrings) {
      dimtfillclrName = o.dimtfillclrName;
      dimtfillclrBookName = o.dimtfillclrBookName;
    }
    dimarcsym = o.dimarcsym;
    dimtxtdirection = o.dimtxtdirection;
    dimaltmzf = o.dimaltmzf;
    if (copyStrings)
      dimaltmzs = o.dimaltmzs;
    dimmzf = o.dimmzf;
    if (copyStrings)
      dimmzs = o.dimmzs;
    dimtxstyH = o.dimtxstyH;
    xrefBlockHandle = o.xrefBlockHandle;
    dimldrblkH = o.dimldrblkH;
    dimblkH = o.dimblkH;
    dimblk1H = o.dimblk1H;
    dimblk2H = o.dimblk2H;
    dimltypeH = o.dimltypeH;
    dimltex1H = o.dimltex1H;
    dimltex2H = o.dimltex2H;
  }
  void moveStringFieldsFrom(DRW_Dimstyle &o) noexcept {
    dimpost = std::move(o.dimpost);
    dimapost = std::move(o.dimapost);
    dimblk = std::move(o.dimblk);
    dimblk1 = std::move(o.dimblk1);
    dimblk2 = std::move(o.dimblk2);
    dimtxsty = std::move(o.dimtxsty);
    dimldrblk = std::move(o.dimldrblk);
    dimaltmzs = std::move(o.dimaltmzs);
    dimmzs = std::move(o.dimmzs);
    m_dwgHandleFieldSpans = std::move(o.m_dwgHandleFieldSpans);
    dimtfillclrName = std::move(o.dimtfillclrName);
    dimtfillclrBookName = std::move(o.dimtfillclrBookName);
    for (std::size_t i = 0; i < dimColorCmc.size(); ++i) {
      dimColorCmc[i].colorName = std::move(o.dimColorCmc[i].colorName);
      dimColorCmc[i].bookName = std::move(o.dimColorCmc[i].bookName);
    }
    m_dxfRetainedTextBytes = o.m_dxfRetainedTextBytes;
    o.m_dxfRetainedTextBytes.fill(0u);
  }
};

//! One dash, dot, embedded shape, or embedded text item in a line type.
struct DRW_LTypeSegment {
  double length{0.0};
  int complexShapeCode{0};
  dwgHandle styleHandle;
  double xOffset{0.0};
  double yOffset{0.0};
  double scale{1.0};
  double rotation{0.0}; // radians
  int shapeFlags{0};
  UTF8STRING text;
};

//! Class to handle line type entries
/*!
 *  Class to handle line type symbol table entries
 *  @author Rallaz
 */

#endif // LIBDXFRW_DRW_OBJECTS_PART_1_H
#endif
