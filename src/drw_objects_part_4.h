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
#ifndef LIBDXFRW_DRW_OBJECTS_PART_4_H
#define LIBDXFRW_DRW_OBJECTS_PART_4_H

class DRW_AcDbPlaceholder : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  DRW_AcDbPlaceholder() { reset(); }
  void reset() {
    tType = DRW::ACDBPLACEHOLDER;
    DRW_TableEntry::reset();
  }

protected:
  LIBDXFRW_NODISCARD bool encodeDwgForWriter(DRW::Version version, dwgBufferW *buf,
                                        dwgBufferW *handleBuf,
                                        bool typedLegacyNull) const;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;

public:
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *handleBuf = nullptr) const;
};

//! VBA project OBJECTS record (fixed DWG type 81).
class DRW_VbaProject : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgType = 81;

  DRW_VbaProject() { reset(); }

  void reset() {
    tType = DRW::VBAPROJECT;
    m_dataSize = 0;
    m_data.clear();
    DRW_TableEntry::reset();
  }

protected:
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;

public:
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;
  std::uint32_t m_dataSize = 0;
  std::vector<std::uint8_t> m_data;
};

//! A decoded ACAD_PROXY_OBJECT OBJECTS record (fixed DWG type 499).
struct DRW_ProxyObjectIdRef {
  static constexpr int dxfGroupCodeForDwgHandleCode(
      std::uint8_t handleCode) noexcept {
    switch (handleCode) {
    case 2: return 350; // soft owner
    case 3: return 360; // hard owner
    case 4: return 330; // soft pointer
    case 5: return 340; // hard pointer
    case 6:
    case 8:
    case 10:
    case 12: return 330; // soft pointer
    default: return -1;
    }
  }

  int m_dxfCode = 330;
  std::uint8_t m_handleCode = 0;
  std::uint64_t m_handle = 0;
  std::uint64_t m_rawHandle = 0;
};

class DRW_ProxyObject : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgType = 499;

  DRW_ProxyObject() { reset(); }

  void reset() {
    tType = DRW::PROXYOBJECT;
    m_hasProxyClassId = false;
    m_proxyClassId = 0;
    m_hasProxyCarrierId = false;
    m_proxyCarrierId = 0;
    m_proxySubclass.clear();
    m_hasProxyDrawingFormat = false;
    m_proxyDrawingFormat = 0;
    m_proxyDwgVersion = 0;
    m_proxyMaintenanceVersion = 0;
    m_hasFromDxf = false;
    m_fromDxf = false;
    m_hasProxyGraphicsByteSize = false;
    m_proxyGraphicsByteSize = 0;
    m_hasObjectDataBitSize = false;
    m_binaryData.clear();
    m_objectData.clear();
    m_objectDataBitSize = 0;
    m_hasUnknownDataByteSize = false;
    m_unknownDataByteSize = 0;
    m_unknownData.clear();
    m_objectIdRefs.clear();
    DRW_TableEntry::reset();
  }

protected:
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;

public:
  // DXF proxy metadata (codes 90/91/92/93/94/95/96/160/161/162/70).
  // The raw DXF object remains the authoritative replay representation.
  bool m_hasProxyClassId = false;
  std::int32_t m_proxyClassId = 0;
  bool m_hasProxyCarrierId = false;
  std::int32_t m_proxyCarrierId = 0;
  UTF8STRING m_proxySubclass;
  bool m_hasProxyDrawingFormat = false;
  std::uint32_t m_proxyDrawingFormat = 0;
  std::uint16_t m_proxyDwgVersion = 0;
  std::uint16_t m_proxyMaintenanceVersion = 0;
  bool m_hasFromDxf = false;
  bool m_fromDxf = false;
  bool m_hasProxyGraphicsByteSize = false;
  std::uint64_t m_proxyGraphicsByteSize = 0;
  bool m_hasObjectDataBitSize = false;
  std::vector<std::uint8_t> m_binaryData;
  std::vector<std::uint8_t> m_objectData;
  std::uint32_t m_objectDataBitSize = 0;
  bool m_hasUnknownDataByteSize = false;
  std::uint64_t m_unknownDataByteSize = 0;
  std::vector<std::uint8_t> m_unknownData;
  std::vector<DRW_ProxyObjectIdRef> m_objectIdRefs;
};

//! SUN object metadata used by R2007+ view/vport lighting.
class DRW_Sun : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 517;

  DRW_Sun() { reset(); }
  void reset() {
    tType = DRW::SUN;
    m_classVersion = 0;
    m_isOn = false;
    m_color = 0;
    m_color24 = -1;
    m_colorCmc = DRW_DwgCmcColorMetadata{};
    m_colorName.clear();
    m_intensity = 0.0;
    m_hasShadow = false;
    m_julianDay = 0;
    m_milliseconds = 0;
    m_isDaylightSavings = false;
    m_shadowType = 0;
    m_shadowMapSize = 0;
    m_shadowSoftness = 0;
    DRW_TableEntry::reset();
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;

public:
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *handleBuf = nullptr,
                               dwgBufferW *strBuf = nullptr) const;

  std::uint32_t m_classVersion = 0;
  bool m_isOn = false;
  std::uint32_t m_color = 0; /*!< ACI index, DXF code 63 */
  std::int32_t m_color24 = -1; /*!< Optional 24-bit DWG CMC RGB; -1 = absent */
  double m_intensity = 0.0;
  bool m_hasShadow = false;
  std::int32_t m_julianDay = 0;
  std::int32_t m_milliseconds = 0;
  bool m_isDaylightSavings = false;
  std::uint32_t m_shadowType = 0;
  std::uint16_t m_shadowMapSize = 0;
  std::uint8_t m_shadowSoftness = 0;
  DRW_DwgCmcColorMetadata m_colorCmc;
  UTF8STRING m_colorName; /*!< DWG CMC name/book projection; no SUN DXF group */
};

struct DRW_AssociativeHandleRef {
  bool m_isOwned = false;
  std::uint32_t m_handle = 0;
};

// Allows consumers shared with older bundled libdxfrw copies to gate mappings
// for the four extended associative prefix diagnostic kinds.
#define LIBDXFRW_HAS_EXTENDED_ASSOCIATIVE_PREFIX_KINDS 1

struct DRW_AssociativePrefixStatus {
  enum class Kind {
    AcDbAssocAction,
    AcDbAssocActionParam,
    AcDbAssocDependency,
    AcDbAssocGeomDependency,
    AcDbAssocNetwork,
    AcDbAssocActionBody,
    AcDbEvalExpr,
    AcDbShHistoryNode,
    AcShActionBody,
    // New kinds follow the established LibreCAD numeric values above.
    AcDbAssocValueDependency,
    AcDbAssocDependencyBody,
    AcDbAssoc2dConstraintGroup,
    AcDbAssocVariable
  };

  enum class ParseStatus {
    Complete,
    Partial,
    Missing,
    UnsupportedVersion,
    BoundedCountOverflow
  };

  static ParseStatus fromBoundedBody(bool decoded,
                                     std::uint64_t cursorBit,
                                     std::uint64_t bodyEndBit) noexcept {
    return decoded && cursorBit == bodyEndBit
        ? ParseStatus::Complete : ParseStatus::Partial;
  }

  Kind m_kind = Kind::AcDbAssocAction;
  std::uint64_t m_startBit = 0;
  std::uint64_t m_bitSize = 0;
  std::uint16_t m_classVersion = 0;
  ParseStatus m_status = ParseStatus::Missing;
  size_t m_decodedHandleCount = 0;
  size_t m_decodedValueCount = 0;
  // A partial prefix may use -1 when its count field is absent/undecoded.
  std::int32_t m_decodedCountValue = 0;
  UTF8STRING m_sourceAssumption;
};

//! Typed fields for one AC1024 inline associative constraint node. Legacy
//! version-0 nodes omit status and active flags; version-2 nodes carry them.
struct DRW_AssociativeConstraintNode {
  enum class DataKind {
    Unsupported,
    Geometrical,
    Horizontal,
    RadiusDiameter,
    Line,
    ImplicitPoint,
    BoundedLine,
    Circle,
    Arc,
    Distance,
    Vertical,
    RigidSet
  };

  UTF8STRING m_className;
  std::int32_t m_nodeId = 0;
  // AC1024 version-2 inline nodes carry an 8-bit status field. Legacy
  // version-0 inline nodes do not, so retain the presence explicitly.
  bool m_hasStatus = false;
  std::uint8_t m_status = 0u;
  std::vector<std::int32_t> m_connections;
  DataKind m_dataKind = DataKind::Unsupported;
  std::int32_t m_ownerId = 0;
  bool m_isImplied = false;
  bool m_hasActiveFlag = false;
  bool m_isActive = false;
  bool m_hasDatumLineIndex = false;
  std::int32_t m_datumLineIndex = 0;
  bool m_hasGeometryDependency = false;
  std::uint8_t m_geometryDependencyCode = DRW::DwgNullReference;
  std::uint64_t m_geometryDependencyHandle = 0;
  bool m_hasValueDependencyHandle = false;
  std::uint8_t m_valueDependencyCode = DRW::DwgNullReference;
  std::uint64_t m_valueDependencyHandle = 0;
  bool m_hasDimensionDependencyHandle = false;
  std::uint8_t m_dimensionDependencyCode = DRW::DwgNullReference;
  std::uint64_t m_dimensionDependencyHandle = 0;
  std::int32_t m_geometryNodeId = 0;
  bool m_hasPoint = false;
  DRW_Coord m_point;
  DRW_Coord m_center;
  DRW_Coord m_normal;
  DRW_Coord m_direction;
  bool m_isRay = false;
  double m_radius = 0.0;
  double m_startParameter = 0.0;
  double m_endParameter = 0.0;
  std::uint8_t m_directionType = 0;
  std::uint8_t m_radiusDiameterMode = 0;
  bool m_hasDistance = false;
  DRW_Coord m_distance;
  bool m_hasReserved = false;
  double m_reserved = 0.0;
  DRW_Coord m_startPoint;
  DRW_Coord m_endPoint;
  std::uint8_t m_pointType = 0;
  std::int32_t m_pointIndex = 0;
  std::int32_t m_curveNodeId = 0;
  bool m_classDataParsed = false;
  bool m_hasRigidSetReservedFlag = false;
  bool m_rigidSetReservedFlag = false;
  bool m_hasRigidSetTransform = false;
  // The 16 AC1024 values in source wire order; no row/column convention is
  // inferred here.
  std::array<double, 16> m_rigidSetTransform{};
  std::vector<std::int32_t> m_rigidSetGeometryIds;
};

//! Peer-derived, partial AC1032 registered constraint-node candidate.
//! The fields are peer-interpreted observations of a bounded DWG profile,
//! not a complete constraint graph or authorization for DXF/DWG output.
//! Arc start/end parameters are the curve domain; start/end points are the
//! separately stored trim points. m_fields.m_classDataParsed remains false.
//! Bit intervals are relative to the first byte of the raw object payload.
struct DRW_ConstraintNodeCandidate {
  DRW_AssociativeConstraintNode m_fields;
  bool m_registryFlag = false;
  std::int32_t m_classIndex = 0; // one-based position in m_classNames
  std::uint8_t m_statusRaw = 0;
  std::uint64_t m_bodyStartBit = 0;
  std::uint64_t m_bodyEndBit = 0;
  std::uint64_t m_handleStartBit = 0;
  std::uint64_t m_handleEndBit = 0;
};

//! Opt-in candidate, deliberately separate from the existing inline-node
//! representation. The registry excludes the distinct root node.
struct DRW_ConstraintGroupCandidate {
  std::uint32_t m_sourceHandle = 0;
  std::int32_t m_nextNodeIdCandidate = 0;
  std::int32_t m_rootId = 0;
  std::int32_t m_rootConnectionCount = 0;
  bool m_rootFlag = false;
  std::vector<UTF8STRING> m_classNames;
  std::vector<DRW_ConstraintNodeCandidate> m_registeredNodes;
};

//! Decode the witnessed AC1032 peer-derived candidate from a raw object.
//! Returns false for unsupported, malformed, or incomplete profiles and
//! preserves `result` on failure. This does not qualify graph/output support.
LIBDXFRW_NODISCARD bool drwDecodeConstraintGroupCandidate(
    const DRW_UnsupportedObject& raw, DRW_ConstraintGroupCandidate& result);

//! Shell parser for ACDBASSOC* action/dependency/action-param objects.
class DRW_AssociativeObject : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  enum class EvalVariantKind {
    Missing,
    Real,
    Int32,
    Unsupported
  };
  explicit DRW_AssociativeObject(const UTF8STRING &recordName = UTF8STRING())
      : m_recordName(recordName) {
    tType = DRW::ASSOCIATIVEOBJECT;
  }
  DRW_AssociativeObject(const DRW_AssociativeObject& o): DRW_TableEntry(o),
      m_dxfPersistentSubentityBody(false) {
    copyPersistentFields(o);
    tType = DRW::ASSOCIATIVEOBJECT;
  }
  DRW_AssociativeObject& operator=(const DRW_AssociativeObject& o) {
    if (this != &o) {
      DRW_TableEntry::operator=(o);
      copyPersistentFields(o);
      resetDxfParseState();
      tType = DRW::ASSOCIATIVEOBJECT;
    }
    return *this;
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  void reset();
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  bool parseDwgConstraintCandidate(DRW::Version version, dwgBuffer *buf,
                                   std::uint32_t bs,
                                   DRW_ConstraintGroupCandidate* candidate,
                                   bool* candidateParsed);
  friend bool drwDecodeConstraintGroupCandidate(
      const DRW_UnsupportedObject&, DRW_ConstraintGroupCandidate&);

public:
  UTF8STRING m_recordName;
  std::uint16_t m_classVersion = 0;
  std::uint16_t m_dependencyBodyVersion = 0;
  std::uint16_t m_dimBaseVersion = 0;
  bool m_dimensionDependencyBodyParsed = false;
  bool m_constraintGroupBodyParsed = false;
  std::int32_t m_constraintGroupVersion = 0;
  bool m_constraintGroupFlag = false;
  std::array<DRW_Coord, 3> m_constraintWorkplane{};
  std::uint32_t m_constraintGroupReference = 0;
  std::int32_t m_constraintActionCount = 0;
  bool m_constraintActionsParsed = false;
  std::vector<std::uint32_t> m_constraintActions;
  bool m_constraintNextNodeIdRead = false;
  std::int32_t m_constraintNextNodeId = 0;
  std::int32_t m_constraintNodeCount = 0;
  bool m_constraintNodesParsed = false;
  std::vector<DRW_AssociativeConstraintNode> m_constraintNodes;
  std::int32_t m_geometryStatus = 0;
  std::uint32_t m_owningNetworkHandle = 0;
  std::uint32_t m_actionBodyHandle = 0;
  std::int32_t m_actionIndex = 0;
  std::int32_t m_maxDependencyIndex = 0;
  std::vector<DRW_AssociativeHandleRef> m_dependencies;
  std::vector<DRW_AssociativeHandleRef> m_actions;
  std::vector<std::uint32_t> m_ownedParams;
  std::vector<std::uint32_t> m_ownedActions;
  // AC1024-qualified ACDBASSOCNETWORK version/index fields. AC1032 candidate
  // values may be retained here from a bounded parse, but m_networkFieldsParsed
  // remains false until that version's source profile is independently bound.
  std::int32_t m_networkVersion = 0;
  std::int32_t m_networkActionIndex = 0;
  bool m_actionPrefixParsed = false;
  bool m_networkFieldsParsed = false;
  // Historical PERSUBENTMGR candidate fields. The DXF subclass body remains
  // raw-only until source-bound schema and semantic evidence qualify it.
  std::uint32_t m_persistentSubentityCount = 0;
  std::vector<std::uint32_t> m_persistentSubentityHandles;
  std::uint32_t m_persistentUnknown0 = 0;
  std::uint32_t m_persistentUnknown2 = 0;
  std::uint32_t m_persistentAssocStepCount = 0;
  std::uint32_t m_persistentAssocSubentityCount = 0;
  std::vector<std::uint32_t> m_persistentSteps;
  std::vector<std::uint32_t> m_persistentSubentityIds;
  size_t m_valueParamCount = 0;
  size_t m_ownedParamPrefixCount = 0;
  bool m_valueParamsParsed = false;
  bool m_actionParamPrefixParsed = false;
  bool m_singleDependencyActionParamParsed = false;
  bool m_compoundActionParamParsed = false;
  std::uint32_t m_dependencyHandle = 0;
  std::uint32_t m_readDependencyHandle = 0;
  std::uint32_t m_writeDependencyHandle = 0;
  // Completed AcDbAssocDependency body prefix. Name presence is separate from
  // its string value so absent and explicitly empty names remain distinct.
  bool m_dependencyFieldsParsed = false;
  // True only when the AC1024 dependency body, detached text stream, and
  // object-specific handle stream are fully consumed (apart from bounded
  // object-body padding and byte-alignment padding in the handle stream).
  bool m_dependencyWireComplete = false;
  // AC1024 AcDbAssocValueDependency subclass. The cached value is an
  // EvalVariant encoded by its DXF group code; only the witnessed 40/90
  // numeric variants are typed here.
  bool m_valueDependencyFieldsParsed = false;
  std::int32_t m_valueDependencyClassVersion = 0;
  UTF8STRING m_valueDependencyName;
  std::int32_t m_valueDependencyValueCode = 0;
  EvalVariantKind m_valueDependencyValueKind = EvalVariantKind::Missing;
  double m_valueDependencyValueReal = 0.0;
  std::int32_t m_valueDependencyValueInt32 = 0;
  // AcDbAssocGeomDependency fields retained from the bounded DWG body or its
  // DXF subclass sequence. The Edge persistent-subentity tail is DXF typed;
  // its DWG field spans remain independently unqualified.
  bool m_geomDependencyFieldsParsed = false;
  std::int32_t m_geomClassVersion = 0;
  bool m_geomEnabled = false;
  UTF8STRING m_geomPersistentSubentityClassName;
  bool m_geomPersistentSubentityFieldsParsed = false;
  std::int32_t m_geomPersistentSubentityClassVersion = 0;
  std::int32_t m_geomPersistentSubentityIndex1 = 0;
  std::int32_t m_geomPersistentSubentityIndex2 = 0;
  bool m_geomDependentOnCompoundObject = false;
  // AC1024 AcDbAssocVariable body. The value kind is explicit because the
  // DWG EvalVariant payload depends on its signed group-code discriminator.
  bool m_associativeVariableFieldsParsed = false;
  bool m_associativeVariableWireComplete = false;
  bool m_variableOwnedDependenciesParsed = false;
  std::vector<DRW_AssociativeHandleRef> m_variableOwnedDependencies;
  // In the witnessed AC1024 suffix, a nonempty child list is followed by a
  // zero BS marker. Preserve it without assigning an undocumented meaning.
  bool m_variableSuffixMarkerPresent = false;
  std::int32_t m_variableSuffixMarker = 0;
  std::int32_t m_variableClassVersion = 0;
  UTF8STRING m_variableName;
  UTF8STRING m_variableExpression;
  UTF8STRING m_variableEvaluator;
  UTF8STRING m_variableDescription;
  bool m_variableValueParsed = false;
  std::int32_t m_variableValueCode = 0;
  EvalVariantKind m_variableValueKind = EvalVariantKind::Missing;
  double m_variableValueReal = 0.0;
  std::int32_t m_variableValueInt32 = 0;
  bool m_variableHasT78 = false;
  UTF8STRING m_variableT78;
  bool m_variableB290 = false;
  bool m_dependencyIsRead = false;
  bool m_dependencyIsWrite = false;
  bool m_dependencyIsAttachedToObject = false;
  bool m_dependencyIsDelegatingToOwningAction = false;
  std::int32_t m_dependencyOrder = 0;
  bool m_dependencyNamePresent = false;
  UTF8STRING m_dependencyName;
  std::uint32_t m_dependencyNodeHandle = 0;
  // ACDBASSOCDEPENDENCY's explicit dep_body handle, kept distinct from its
  // owner and read/write dependency references for graph closure.
  std::uint32_t m_dependencyBodyHandle = 0;
  std::int32_t m_dependencyBodyId = 0;
  std::uint32_t m_rNodeHandle = 0;
  std::uint32_t m_dNodeHandle = 0;
  std::int32_t m_status = 0;
  std::uint8_t m_osnapMode = 0;
  double m_parameter = 0.0;
  DRW_Coord m_point;
  std::vector<DRW_AssociativePrefixStatus> m_prefixStatuses;

private:
  void startDxfConstraintGroup(bool unexpected);
  bool parseDxfConstraintGroup(int code, const std::unique_ptr<dxfReader>& reader);

  void resetDxfParseState() {
      m_dxfPersistentSubentityBody = false;
      m_dxfAssociativeGeomSubclass = 0;
      m_dxfAssociativeActionSubclass = false;
      m_dxfAssociativeNetworkSubclass = false;
      m_dxfAssociativeVariableSubclass = false;
      m_dxfAssociativeActionIntIndex = 0;
      m_dxfAssociativeActionOwnerSeen = false;
      m_dxfAssociativeActionBodySeen = false;
      m_dxfAssociativeActionUnexpectedField = false;
      m_dxfAssociativeActionDependencyCount = -1;
      m_dxfAssociativeNetworkIntIndex = 0;
      m_dxfAssociativeNetworkActionCount = -1;
      m_dxfAssociativeNetworkOwnedActionCount = -1;
      m_dxfAssociativeNetworkUnexpectedField = false;
      m_dxfAssociativeVariableStringIndex = 0;
      m_dxfAssociativeVariableClassVersionSeen = false;
      m_dxfAssociativeVariableDiscriminatorSeen = false;
      m_dxfAssociativeVariableBoolIndex = 0;
      m_dxfAssociativeVariableUnexpectedField = false;
      m_dxfAssociativeConstraintGroupSubclass = false;
      m_dxfConstraintGroupStage = 0u;
      m_dxfConstraintGroupActionsRemaining = 0u;
      m_dxfConstraintGroupNodesRemaining = 0u;
      m_dxfConstraintGroupConnectionsRemaining = 0u;
      m_dxfConstraintGroupPointIndex = 0u;
      m_dxfConstraintGroupPointTarget = 0u;
      m_dxfConstraintGroupPointBaseCode = 10;
      m_dxfConstraintGroupPointAfterStage = 0u;
      m_dxfConstraintNode = {};
      m_dxfConstraintGroupUnexpectedField = false;
      m_dxfAssociativeDimDependencyBodyStage = 0u;
      m_dxfAssociativeDimDependencyBodyUnexpectedField = false;
      m_dxfAssociativeValueDependencySubclass = false;
      m_dxfAssociativeValueDependencyIntIndex = 0u;
      m_dxfAssociativeValueDependencyNameSeen = false;
      m_dxfAssociativeValueDependencyValueSeen = false;
      m_dxfAssociativeValueDependencyUnexpectedField = false;
      m_dxfGeomClassVersionPresent = false;
      m_dxfGeomEnabledPresent = false;
      m_dxfGeomSubentityClassNamePresent = false;
      m_dxfGeomSubentityTailCount = 0u;
      m_dxfGeomSubentityUnexpectedField = false;
      m_dxfGeomDependentOnCompoundObjectPresent = false;
      m_dxfAssociativeDependencySubclass = false;
      m_dxfAssociativeDependencyIntIndex = 0;
      m_dxfAssociativeDependencyBoolIndex = 0;
      m_dxfAssociativeDependencyHandleIndex = 0;
      m_dxfAssociativeDependencyNameSeen = false;
      m_dxfAssociativeDependencyBodyHandleSeen = false;
      m_dxfAssociativeDependencyUnexpectedField = false;
  }

  void copyPersistentFields(const DRW_AssociativeObject& o,
                            bool copyRecordName = true) {
    if (copyRecordName)
      m_recordName = o.m_recordName;
    m_classVersion = o.m_classVersion;
    m_dependencyBodyVersion = o.m_dependencyBodyVersion;
    m_dimBaseVersion = o.m_dimBaseVersion;
    m_dimensionDependencyBodyParsed = o.m_dimensionDependencyBodyParsed;
    m_constraintGroupBodyParsed = o.m_constraintGroupBodyParsed;
    m_constraintGroupVersion = o.m_constraintGroupVersion;
    m_constraintGroupFlag = o.m_constraintGroupFlag;
    m_constraintWorkplane = o.m_constraintWorkplane;
    m_constraintGroupReference = o.m_constraintGroupReference;
    m_constraintActionCount = o.m_constraintActionCount;
    m_constraintActionsParsed = o.m_constraintActionsParsed;
    m_constraintActions = o.m_constraintActions;
    m_constraintNextNodeIdRead = o.m_constraintNextNodeIdRead;
    m_constraintNextNodeId = o.m_constraintNextNodeId;
    m_constraintNodeCount = o.m_constraintNodeCount;
    m_constraintNodesParsed = o.m_constraintNodesParsed;
    m_constraintNodes = o.m_constraintNodes;
    m_geometryStatus = o.m_geometryStatus;
    m_owningNetworkHandle = o.m_owningNetworkHandle;
    m_actionBodyHandle = o.m_actionBodyHandle;
    m_actionIndex = o.m_actionIndex;
    m_maxDependencyIndex = o.m_maxDependencyIndex;
    m_dependencies = o.m_dependencies;
    m_actions = o.m_actions;
    m_ownedParams = o.m_ownedParams;
    m_ownedActions = o.m_ownedActions;
    m_networkVersion = o.m_networkVersion;
    m_networkActionIndex = o.m_networkActionIndex;
    m_actionPrefixParsed = o.m_actionPrefixParsed;
    m_networkFieldsParsed = o.m_networkFieldsParsed;
    m_persistentSubentityCount = o.m_persistentSubentityCount;
    m_persistentSubentityHandles = o.m_persistentSubentityHandles;
    m_persistentUnknown0 = o.m_persistentUnknown0;
    m_persistentUnknown2 = o.m_persistentUnknown2;
    m_persistentAssocStepCount = o.m_persistentAssocStepCount;
    m_persistentAssocSubentityCount = o.m_persistentAssocSubentityCount;
    m_persistentSteps = o.m_persistentSteps;
    m_persistentSubentityIds = o.m_persistentSubentityIds;
    m_valueParamCount = o.m_valueParamCount;
    m_ownedParamPrefixCount = o.m_ownedParamPrefixCount;
    m_valueParamsParsed = o.m_valueParamsParsed;
    m_actionParamPrefixParsed = o.m_actionParamPrefixParsed;
    m_singleDependencyActionParamParsed = o.m_singleDependencyActionParamParsed;
    m_compoundActionParamParsed = o.m_compoundActionParamParsed;
    m_dependencyHandle = o.m_dependencyHandle;
    m_readDependencyHandle = o.m_readDependencyHandle;
    m_writeDependencyHandle = o.m_writeDependencyHandle;
    m_dependencyFieldsParsed = o.m_dependencyFieldsParsed;
    m_dependencyWireComplete = o.m_dependencyWireComplete;
    m_valueDependencyFieldsParsed = o.m_valueDependencyFieldsParsed;
    m_valueDependencyClassVersion = o.m_valueDependencyClassVersion;
    m_valueDependencyName = o.m_valueDependencyName;
    m_valueDependencyValueCode = o.m_valueDependencyValueCode;
    m_valueDependencyValueKind = o.m_valueDependencyValueKind;
    m_valueDependencyValueReal = o.m_valueDependencyValueReal;
    m_valueDependencyValueInt32 = o.m_valueDependencyValueInt32;
    m_geomDependencyFieldsParsed = o.m_geomDependencyFieldsParsed;
    m_geomClassVersion = o.m_geomClassVersion;
    m_geomEnabled = o.m_geomEnabled;
    m_geomPersistentSubentityClassName =
        o.m_geomPersistentSubentityClassName;
    m_geomPersistentSubentityFieldsParsed =
        o.m_geomPersistentSubentityFieldsParsed;
    m_geomPersistentSubentityClassVersion =
        o.m_geomPersistentSubentityClassVersion;
    m_geomPersistentSubentityIndex1 = o.m_geomPersistentSubentityIndex1;
    m_geomPersistentSubentityIndex2 = o.m_geomPersistentSubentityIndex2;
    m_geomDependentOnCompoundObject = o.m_geomDependentOnCompoundObject;
    m_associativeVariableFieldsParsed = o.m_associativeVariableFieldsParsed;
    m_associativeVariableWireComplete =
        o.m_associativeVariableWireComplete;
    m_variableOwnedDependenciesParsed =
        o.m_variableOwnedDependenciesParsed;
    m_variableOwnedDependencies = o.m_variableOwnedDependencies;
    m_variableSuffixMarkerPresent = o.m_variableSuffixMarkerPresent;
    m_variableSuffixMarker = o.m_variableSuffixMarker;
    m_variableClassVersion = o.m_variableClassVersion;
    m_variableName = o.m_variableName;
    m_variableExpression = o.m_variableExpression;
    m_variableEvaluator = o.m_variableEvaluator;
    m_variableDescription = o.m_variableDescription;
    m_variableValueParsed = o.m_variableValueParsed;
    m_variableValueCode = o.m_variableValueCode;
    m_variableValueKind = o.m_variableValueKind;
    m_variableValueReal = o.m_variableValueReal;
    m_variableValueInt32 = o.m_variableValueInt32;
    m_variableHasT78 = o.m_variableHasT78;
    m_variableT78 = o.m_variableT78;
    m_variableB290 = o.m_variableB290;
    m_dxfVariableNameBytes = o.m_dxfVariableNameBytes;
    m_dxfVariableExpressionBytes = o.m_dxfVariableExpressionBytes;
    m_dxfVariableEvaluatorBytes = o.m_dxfVariableEvaluatorBytes;
    m_dxfVariableDescriptionBytes = o.m_dxfVariableDescriptionBytes;
    m_dxfVariableT78Bytes = o.m_dxfVariableT78Bytes;
    m_dxfDependencyNameBytes = o.m_dxfDependencyNameBytes;
    m_dxfValueDependencyNameBytes = o.m_dxfValueDependencyNameBytes;
    m_dependencyIsRead = o.m_dependencyIsRead;
    m_dependencyIsWrite = o.m_dependencyIsWrite;
    m_dependencyIsAttachedToObject = o.m_dependencyIsAttachedToObject;
    m_dependencyIsDelegatingToOwningAction =
        o.m_dependencyIsDelegatingToOwningAction;
    m_dependencyOrder = o.m_dependencyOrder;
    m_dependencyNamePresent = o.m_dependencyNamePresent;
    m_dependencyName = o.m_dependencyName;
    m_dependencyNodeHandle = o.m_dependencyNodeHandle;
    m_dependencyBodyHandle = o.m_dependencyBodyHandle;
    m_dependencyBodyId = o.m_dependencyBodyId;
    m_rNodeHandle = o.m_rNodeHandle;
    m_dNodeHandle = o.m_dNodeHandle;
    m_status = o.m_status;
    m_osnapMode = o.m_osnapMode;
    m_parameter = o.m_parameter;
    m_point = o.m_point;
    m_prefixStatuses = o.m_prefixStatuses;
  }
  bool m_dxfPersistentSubentityBody = false;
  std::uint8_t m_dxfAssociativeGeomSubclass = 0;
  bool m_dxfAssociativeActionSubclass = false;
  bool m_dxfAssociativeNetworkSubclass = false;
  bool m_dxfAssociativeVariableSubclass = false;
  bool m_dxfAssociativeDependencySubclass = false;
  bool m_dxfAssociativeValueDependencySubclass = false;
  bool m_dxfAssociativeConstraintGroupSubclass = false;
  std::uint8_t m_dxfConstraintGroupStage = 0;
  std::size_t m_dxfConstraintGroupActionsRemaining = 0u;
  std::size_t m_dxfConstraintGroupNodesRemaining = 0u;
  std::size_t m_dxfConstraintGroupConnectionsRemaining = 0u;
  std::size_t m_dxfConstraintGroupPointIndex = 0u;
  std::uint8_t m_dxfConstraintGroupPointTarget = 0u;
  int m_dxfConstraintGroupPointBaseCode = 10;
  std::uint8_t m_dxfConstraintGroupPointAfterStage = 0u;
  DRW_AssociativeConstraintNode m_dxfConstraintNode;
  bool m_dxfConstraintGroupUnexpectedField = false;
  std::uint8_t m_dxfAssociativeActionIntIndex = 0;
  bool m_dxfAssociativeActionOwnerSeen = false;
  bool m_dxfAssociativeActionBodySeen = false;
  bool m_dxfAssociativeActionUnexpectedField = false;
  std::int32_t m_dxfAssociativeActionDependencyCount = -1;
  std::uint8_t m_dxfAssociativeNetworkIntIndex = 0;
  std::int32_t m_dxfAssociativeNetworkActionCount = -1;
  std::int32_t m_dxfAssociativeNetworkOwnedActionCount = -1;
  bool m_dxfAssociativeNetworkUnexpectedField = false;
  std::uint8_t m_dxfAssociativeVariableStringIndex = 0;
  bool m_dxfAssociativeVariableClassVersionSeen = false;
  bool m_dxfAssociativeVariableDiscriminatorSeen = false;
  std::uint8_t m_dxfAssociativeVariableBoolIndex = 0;
  bool m_dxfAssociativeVariableUnexpectedField = false;
  std::uint8_t m_dxfAssociativeDependencyIntIndex = 0;
  std::uint8_t m_dxfAssociativeDependencyBoolIndex = 0;
  std::uint8_t m_dxfAssociativeDependencyHandleIndex = 0;
  bool m_dxfAssociativeDependencyNameSeen = false;
  bool m_dxfAssociativeDependencyBodyHandleSeen = false;
  bool m_dxfAssociativeDependencyUnexpectedField = false;
  std::uint8_t m_dxfAssociativeDimDependencyBodyStage = 0u;
  bool m_dxfAssociativeDimDependencyBodyUnexpectedField = false;
  std::uint8_t m_dxfAssociativeValueDependencyIntIndex = 0;
  bool m_dxfAssociativeValueDependencyNameSeen = false;
  bool m_dxfAssociativeValueDependencyValueSeen = false;
  bool m_dxfAssociativeValueDependencyUnexpectedField = false;
  std::size_t m_dxfVariableNameBytes = 0u;
  std::size_t m_dxfVariableExpressionBytes = 0u;
  std::size_t m_dxfVariableEvaluatorBytes = 0u;
  std::size_t m_dxfVariableDescriptionBytes = 0u;
  std::size_t m_dxfVariableT78Bytes = 0u;
  std::size_t m_dxfDependencyNameBytes = 0u;
  std::size_t m_dxfValueDependencyNameBytes = 0u;
  bool m_dxfGeomClassVersionPresent = false;
  bool m_dxfGeomEnabledPresent = false;
  bool m_dxfGeomSubentityClassNamePresent = false;
  std::uint8_t m_dxfGeomSubentityTailCount = 0u;
  bool m_dxfGeomSubentityUnexpectedField = false;
  bool m_dxfGeomDependentOnCompoundObjectPresent = false;
};

//! Shell parser for ACSH_* history/action objects.
class DRW_AcShHistoryObject : public DRW_TableEntry {
  SETOBJFRIENDS
  friend class DRW_AcShHistoryTestAccess;
public:
  explicit DRW_AcShHistoryObject(const UTF8STRING &recordName = UTF8STRING())
      : m_recordName(recordName) {
    tType = DRW::ACSHHISTORYOBJECT;
  }

protected:
  void reset();
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;

public:
  //! Bounded, typed representation of the AcDbEvalExpr prefix used by the
  //! observed ACSH history classes. A prefix is writable only when complete.
  struct EvalExprPrefix {
    std::int32_t m_unknown = 0;
    std::int32_t m_value98 = 0;
    std::int32_t m_value99 = 0;
    std::int16_t m_valueCode = 0;
    bool m_hasEvaluatedValue = false;
    double m_doubleValue = 0.0;
    DRW_Coord m_pointValue;
    UTF8STRING m_textValue;
    std::int32_t m_longValue = 0;
    std::uint32_t m_handleValue = 0;
    std::int16_t m_shortValue = 0;
    std::int32_t m_id = 0;
    bool m_complete = false;
  };

  //! Bounded, typed representation of the common AcDbShHistoryNode prefix.
  struct HistoryNodePrefix {
    std::int32_t m_major = 0;
    std::int32_t m_minor = 0;
    std::array<double, 16> m_transform{};
    std::uint32_t m_colorIndex = 0;
    std::int32_t m_rgbColor = -1;
    bool m_hasRgbColor = false;
    UTF8STRING m_colorName;
    UTF8STRING m_colorBookName;
    std::int32_t m_nodeValue = 0;
    std::uint32_t m_handle = 0;
    bool m_complete = false;
    //! Raw CMC provenance retained for consumers that only project the
    //! indexed DXF color. A false presence flag means caller-created data.
    std::uint8_t m_colorMethod = 0;
    std::uint8_t m_colorFlags = 0;
    std::uint16_t m_colorIndexRaw = 0;
    bool m_colorIndexIsReserved = false;
    bool m_hasColorCmcMetadata = false;
  };

  //! Typed fields from a type-77 embedded LWPOLYLINE body. The original bit
  //! span remains available on SweepActionBodyCapture for exact preservation.
  struct SweepPolylineVertex {
    double m_x = 0.0;
    double m_y = 0.0;
    double m_bulge = 0.0;
    double m_startWidth = 0.0;
    double m_endWidth = 0.0;
    std::int32_t m_vertexId = 0;
  };

  struct SweepPolylineCapture {
    std::uint16_t m_flags = 0;
    double m_constantWidth = 0.0;
    double m_elevation = 0.0;
    double m_thickness = 0.0;
    DRW_Coord m_normal{0.0, 0.0, 1.0};
    std::vector<SweepPolylineVertex> m_vertices;
    std::uint64_t m_opaqueSuffixStartBit = 0;
    std::uint32_t m_opaqueSuffixBitSize = 0;
    std::vector<std::uint8_t> m_opaqueSuffixBits;
    bool m_fieldsParsed = false;
    bool m_spanCaptured = false;
  };

  //! Bounded structural capture of the AcDbShSweepBase DWG body. Embedded
  //! type-77 construction entities retain raw bits alongside bounded field
  //! captures; opaque suffix bits never imply a complete parse.
  struct SweepActionBodyCapture {
    std::int32_t m_operationMajor = 0;
    std::int32_t m_operationMinor = 0;
    DRW_Coord m_direction;
    std::array<double, 6> m_scalars{}; // draft/start/end/twist/scale/align
    bool m_solid = false;
    std::int32_t m_alignOption = 0;
    std::int32_t m_miterOption = 0;
    std::array<bool, 4> m_optionFlags{}; // align-start, bank, 294, 295
    DRW_Coord m_dwgVector;
    bool m_flag296 = false;
    std::array<double, 16> m_sweepTransform{};
    std::array<double, 16> m_pathTransform{};
    std::int32_t m_profileType = 0;
    std::uint32_t m_profileBitSize = 0;
    std::vector<std::uint8_t> m_profileBits;
    SweepPolylineCapture m_profilePolyline;
    std::int32_t m_pathType = 0;
    std::uint32_t m_pathBitSize = 0;
    std::vector<std::uint8_t> m_pathBits;
    SweepPolylineCapture m_pathPolyline;
    std::uint64_t m_opaqueTailStartBit = 0;
    std::uint32_t m_opaqueTailBitSize = 0;
    std::vector<std::uint8_t> m_opaqueTailBits;
    std::uint64_t m_bodyStartBit = 0;
    std::uint32_t m_bodyBitSize = 0;
    std::vector<std::uint8_t> m_bodyBits;
    bool m_structuralFieldsComplete = false;
    bool m_exactBodyEnd = false;
  };

  UTF8STRING m_recordName;
  EvalExprPrefix m_evalExprPrefix;
  HistoryNodePrefix m_historyNodePrefix;
  std::uint32_t m_major = 0;
  std::uint32_t m_minor = 0;
  std::uint32_t m_ownerHandle = 0;
  std::uint32_t m_historyNodeId = 0;
  bool m_showHistory = false;
  bool m_recordHistory = false;
  DRW_Coord m_direction;
  double m_draftAngle = 0.0;
  double m_startDraftDistance = 0.0;
  double m_endDraftDistance = 0.0;
  double m_scaleFactor = 1.0;
  double m_twistAngle = 0.0;
  double m_alignAngle = 0.0;
  std::vector<std::uint8_t> m_binaryBlob1;
  std::vector<std::uint8_t> m_binaryBlob2;
  //! Decoded primitive dimensions for ACSH_*_CLASS shape objects.
  //! BOX/WEDGE = {length, width, height}; SPHERE = {radius};
  //! CYLINDER/CONE = {height, majorRadius, minorRadius, xRadius};
  //! TORUS = {majorRadius, minorRadius}.
  //! Empty for shape classes that are only prefix-decoded + raw-shelved.
  std::vector<double> m_shapeParams;

  SweepActionBodyCapture m_sweepActionBody;

  // --- ACSH_BOOLEAN_CLASS body (AcDbShBoolean) ---
  std::int32_t m_operation =
      0; //!< RCd operation (0 union, 1 intersect, 2 subtract)
  std::uint32_t m_operand1 = 0; //!< BL operand1 step id
  std::uint32_t m_operand2 = 0; //!< BL operand2 step id
  // --- ACSH_CHAMFER_CLASS / ACSH_FILLET_CLASS shared body ---
  std::uint32_t m_bl92 = 0;            //!< BL bl92 (chamfer + fillet)
  std::uint32_t m_bl95 = 0;            //!< BL bl95 (chamfer only)
  double m_baseDist = 0.0;             //!< BD base_dist (chamfer)
  double m_otherDist = 0.0;            //!< BD other_dist (chamfer)
  std::vector<std::uint32_t> m_edges;  //!< BL edge indices (chamfer + fillet)
  std::vector<double> m_radiuses;      //!< BD radii (fillet)
  std::vector<double> m_startSetbacks; //!< BD start setbacks (fillet)
  std::vector<double> m_endSetbacks;   //!< BD end setbacks (fillet)
  // --- ACSH_REVOLVE_CLASS body (AcDbShRevolve) ---
  DRW_Coord m_axisPoint;        //!< 3BD axis_pt
  DRW_Coord m_revolveDirection; //!< 2RD direction (x,y; z unused)
  double m_revolveAngle = 0.0;  //!< BD revolve_angle
  double m_startAngle = 0.0;    //!< BD start_angle
  double m_bd44 = 0.0;          //!< BD bd44
  double m_bd45 = 0.0;          //!< BD bd45
  bool m_b290 = false;          //!< B b290
  bool m_isCloseToAxis = false; //!< B is_close_to_axis
  // --- ACSH_LOFT_CLASS body (AcDbShLoft) ---
  std::uint32_t m_numCrossSections = 0; //!< BL num_crosssects
  std::uint32_t m_numGuides = 0;        //!< BL num_guides

  //! Exact DXF projection fields observed in AcDbShSweepBase for
  //! ACSH_EXTRUSION_CLASS. This is a capture-only subset: it does not qualify
  //! the DWG body layout or make the history object writable.
  struct ExtrusionDxfProjection {
    std::array<double, 16> m_sweepEntityTransform{};
    std::array<double, 16> m_pathEntityTransform{};
    std::int32_t m_alignOption = 0;
    std::int32_t m_miterOption = 0;
    bool m_isSolid = false;
    bool m_hasAlignStart = false;
    bool m_bank = false;
    bool m_basePointSet = false;
    bool m_sweepEntityTransformComputed = false;
    bool m_pathEntityTransformComputed = false;
    DRW_Coord m_point;
    bool m_transformAndOptionFieldsComplete = false;
  };
  ExtrusionDxfProjection m_extrusionDxfProjection;

  std::vector<DRW_AssociativePrefixStatus> m_prefixStatuses;

private:
  static bool parseSweepActionBody(
      DRW::Version version, dwgBuffer* buffer, std::uint32_t bodyEndBit,
      SweepActionBodyCapture& output, std::uint64_t& parsedEndBit);
};

//! Shell parser for the dynamic-block object family (BLOCK*PARAMETER /
//! BLOCK*ACTION / BLOCK*GRIP / BLOCKGRIPLOCATIONCOMPONENT / DYNAMICBLOCK*
//! and the singletons).  This is the largest custom-class family; almost none
//! of it has a native LibreCAD consumer, so the goal is dwgTs-style typed
//! CAPTURE: every dynamic-block recName is delivered as a
//! DRW_DynamicBlockObject (instead of raw-only) with the SHARED,
//! oracle-verified prefix decoded — AcDbEvalExpr for every evalexpr-bearing
//! class, plus AcDbBlockElement / AcDbBlockParameter element data for the
//! parameter/grip/action classes.  The validation classes BLOCKPOINTPARAMETER,
//! BLOCKBASEPOINTPARAMETER, BLOCKLOOKUPPARAMETER, BLOCKFLIPPARAMETER,
//! BLOCKROTATIONPARAMETER, BLOCKLINEARPARAMETER, BLOCKPOLARPARAMETER,
//! BLOCKALIGNMENTPARAMETER, BLOCKXYPARAMETER, BLOCKALIGNEDCONSTRAINTPARAMETER,
//! BLOCKHORIZONTALCONSTRAINTPARAMETER, BLOCKVERTICALCONSTRAINTPARAMETER,
//! BLOCKVISIBILITYPARAMETER, and BLOCKMOVEACTION additionally decode their
//! full body.  Deeper per-class params are left raw-shelved.  Known typed
//! layouts are parsed transactionally and reject a truncated or structurally
//! invalid body; intentional prefix-only shells may still publish their
//! validated prefix and retain the remaining bytes in the raw shelf.
class DRW_DynamicBlockObject : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  //! How much of the body layout is known for a given recName.  Selects the
  //! decode depth in parseDwg; classify() maps a recName to a Kind.
  enum class Kind {
    Bare,           /*!< HANDLE_UNKNOWN_BITS / no evalexpr — shell only */
    PurgePreventer, /*!< flag + block handle, no evalexpr */
    EvalExprOnly, /*!< AcDbEvalExpr prefix only (e.g. DYNAMICBLOCKPROXYNODE) */
    GripLocationComponent, /*!< evalexpr + AcDbBlockGripExpr (grip_type +
                              grip_expr) */
    Grip,                  /*!< evalexpr + AcDbBlockElement prefix */
    Parameter,          /*!< evalexpr + element + AcDbBlockParameter 2 bits */
    PointParameter,     /*!< full BLOCKPOINTPARAMETER body */
    BasePointParameter, /*!< full BLOCKBASEPOINTPARAMETER body */
    LookupParameter,    /*!< full BLOCKLOOKUPPARAMETER body */
    FlipParameter,      /*!< full BLOCKFLIPPARAMETER body */
    RotationParameter,  /*!< full BLOCKROTATIONPARAMETER body */
    LinearParameter,    /*!< full BLOCKLINEARPARAMETER body */
    PolarParameter,     /*!< full BLOCKPOLARPARAMETER body */
    AlignmentParameter, /*!< full BLOCKALIGNMENTPARAMETER body */
    XYParameter,        /*!< full BLOCKXYPARAMETER body */
    AlignedConstraintParameter, /*!< full BLOCKALIGNEDCONSTRAINTPARAMETER body
                                 */
    HorizontalConstraintParameter, /*!< full BLOCKHORIZONTALCONSTRAINTPARAMETER
                                      body */
    VerticalConstraintParameter, /*!< full BLOCKVERTICALCONSTRAINTPARAMETER body
                                  */
    AngularConstraintParameter,  /*!< full BLOCKANGULARCONSTRAINTPARAMETER body
                                  */
    DiametricConstraintParameter, /*!< full BLOCKDIAMETRICCONSTRAINTPARAMETER
                                     body */
    RadialConstraintParameter, /*!< full BLOCKRADIALCONSTRAINTPARAMETER body */
    Action,                    /*!< evalexpr + element prefix */
    VisibilityParameter,       /*!< full BLOCKVISIBILITYPARAMETER body */
    MoveAction,                /*!< full BLOCKMOVEACTION body */
    ScaleAction,               /*!< full BLOCKSCALEACTION body */
    StretchAction,             /*!< full BLOCKSTRETCHACTION body */
    FlipAction,                /*!< full BLOCKFLIPACTION body */
    RotateAction,              /*!< full BLOCKROTATEACTION body */
    ArrayAction,               /*!< full BLOCKARRAYACTION body */
    LookupAction,              /*!< full BLOCKLOOKUPACTION body */
    PolarStretchAction,        /*!< full BLOCKPOLARSTRETCHACTION body */
    ParameterDependencyBody    /*!< fixed BLOCKPARAMDEPENDENCYBODY body */
  };

  explicit DRW_DynamicBlockObject(const UTF8STRING &recordName = UTF8STRING())
      : m_recordName(recordName) {
    tType = DRW::DYNAMICBLOCKOBJECT;
    m_kind = classify(recordName);
  }

  //! True for every dynamic-block custom-class recName (PARAMETER/ACTION/GRIP
  //! suffixes + the named singletons).  Explicitly rejects the structural
  //! BLOCK_HEADER / BLOCK_CONTROL / BLOCK_RECORD table objects.
  static bool isDynamicBlockRecName(const UTF8STRING &rn);
  //! Maps a dynamic-block recName to its decode Kind.
  static Kind classify(const UTF8STRING &rn);

protected:
  void reset();
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;

public:
  UTF8STRING m_recordName;
  Kind m_kind = Kind::Bare;

  // AcDbEvalExpr prefix (shared by every evalexpr-bearing class).
  bool m_evalExprParsed = false;
  std::uint32_t m_parentId = 0; /*!< BLd evalexpr.parentid (0xFFFFFFFF = -1) */
  std::uint32_t m_major = 0; /*!< BL EvalExpr major (AC1024 DWG 29; DXF 98 = 33) */
  std::uint32_t m_minor = 0; /*!< BL EvalExpr minor (AC1024 DWG 2; DXF 99 = 29) */
  std::int16_t m_valueCode =
      0; /*!< BSd evalexpr.value_code (DXF 70; -9999 = none) */
  double m_valueDouble = 0.0; /*!< selector-40 EvalExpr payload (DXF 140) */
  bool m_hasValueDouble = false;
  std::uint32_t m_valueHandle = 0; /*!< handle value when m_valueCode == 91 */
  std::uint32_t m_nodeId = 0;      /*!< BL evalexpr.nodeid (DXF 90) */

  // AcDbDynamicBlockPurgePreventer.  This class intentionally has no
  // AcDbEvalExpr prefix; its body is the flag followed by one block handle.
  std::uint16_t m_purgeFlag = 0;
  std::uint32_t m_purgeBlockHandle = 0;

  // AcDbBlockElement prefix (parameter/grip/action classes).
  bool m_elementParsed = false;
  UTF8STRING m_elementName;         /*!< T name (DXF 300) */
  std::uint32_t m_elementMajor = 0; /*!< BL be_major (DXF 98) */
  std::uint32_t m_elementMinor = 0; /*!< BL be_minor (DXF 99) */
  std::int32_t m_eed1071 = 0;       /*!< BL eed1071 (DXF 1071) */

  // AcDbBlockParameter (parameter classes).
  bool m_showProperties = false; /*!< B (DXF 280) */
  bool m_chainActions = false;   /*!< B (DXF 281) */

  // AcDbBlockGripExpr (BLOCKGRIPLOCATIONCOMPONENT).
  std::int32_t m_gripType = 0; /*!< BL grip_type (DXF 91) */
  UTF8STRING m_gripExpr;       /*!< T grip_expr (DXF 300) */

  // AcDbBlockGrip body shared by BLOCK*GRIP classes.
  std::int32_t m_gripValue91 = 0;
  std::int32_t m_gripValue92 = 0;
  DRW_Coord m_gripLocation;
  bool m_gripValue280 = false;
  std::int32_t m_gripValue93 = 0;
  std::int32_t m_gripCombinedState = 0;
  bool m_gripHasOrientation = false;
  DRW_Coord m_gripOrientation;

  // AcDbBlock1PtParameter shared one-point parameter body.
  DRW_Coord m_defPoint; /*!< 3BD def_pt (DXF 1010) */
  std::int32_t m_propertyInfo1Count = 0;
  std::vector<std::int32_t> m_propertyInfo1Codes;
  std::vector<UTF8STRING> m_propertyInfo1Names;
  std::int32_t m_propertyInfo2Count = 0;
  std::vector<std::int32_t> m_propertyInfo2Codes;
  std::vector<UTF8STRING> m_propertyInfo2Names;
  std::int32_t m_propertyInfoCount = 0; /*!< BL num_propinfos */

  // Simple one-point parameter variant used by base-point and lookup
  // parameters (value170/value171/value93 follow the location).
  std::int16_t m_parameterValue170 = 0;
  std::int16_t m_parameterValue171 = 0;
  std::int32_t m_parameterValue93 = 0;

  // AcDbBlock2PtParameter shared body.  The four groups contain the
  // property connection code/name pairs; the four state values are separate
  // because they are present even when a group has no connections.
  DRW_Coord m_firstPoint;
  DRW_Coord m_secondPoint;
  std::array<std::vector<std::int32_t>, 4> m_twoPointPropertyCodes;
  std::array<std::vector<UTF8STRING>, 4> m_twoPointPropertyNames;
  std::array<std::int32_t, 4> m_propertyStates{};
  std::int16_t m_parameterBaseLocation = 0;

  // AcDbBlockFlipParameter body.
  UTF8STRING m_flipCaption;
  UTF8STRING m_flipDescription;
  UTF8STRING m_flipBaseStateName;
  UTF8STRING m_flipFlippedStateName;
  DRW_Coord m_flipCaptionLocation;
  UTF8STRING m_flipTooltip;
  std::int32_t m_flipValue96 = 0;

  // AcDbBlockRotationParameter body.
  DRW_Coord m_rotationBaseAnglePoint;
  UTF8STRING m_rotationAngleName;
  UTF8STRING m_rotationAngleDescription;
  double m_rotationAngle = 0.0;
  std::int32_t m_rotationValueSetFlags = 0;
  double m_rotationMinimum = 0.0;
  double m_rotationMaximum = 0.0;
  double m_rotationIncrement = 0.0;
  std::uint16_t m_rotationDeclaredValueCount = 0;
  std::vector<double> m_rotationValues;

  // AcDbBlockLinearParameter body.
  UTF8STRING m_linearDistanceName;
  UTF8STRING m_linearDistanceDescription;
  UTF8STRING m_parameterValueDescription; /*!< DXF group 307 description */
  double m_linearDistance = 0.0;
  std::int32_t m_linearValue96 = 0;
  double m_linearValue141 = 0.0;
  double m_linearValue142 = 0.0;
  double m_linearValue143 = 0.0;
  std::uint16_t m_linearDeclaredValueCount = 0;
  std::vector<double> m_linearValues;

  // AcDbBlockPolarParameter body.
  UTF8STRING m_polarAngleName;
  UTF8STRING m_polarAngleDescription;
  UTF8STRING m_polarDistanceName;
  UTF8STRING m_polarDistanceDescription;
  double m_polarOffset = 0.0;
  std::int32_t m_polarAngleValueSetFlags = 0;
  double m_polarAngleMinimum = 0.0;
  double m_polarAngleMaximum = 0.0;
  double m_polarAngleIncrement = 0.0;
  std::uint16_t m_polarAngleDeclaredValueCount = 0;
  std::vector<double> m_polarAngleValues;
  std::int32_t m_polarDistanceValueSetFlags = 0;
  double m_polarDistanceMinimum = 0.0;
  double m_polarDistanceMaximum = 0.0;
  double m_polarDistanceIncrement = 0.0;
  std::uint16_t m_polarDistanceDeclaredValueCount = 0;
  std::vector<double> m_polarDistanceValues;

  // AcDbBlockAlignmentParameter body.
  bool m_alignPerpendicular = false;

  // AcDbBlockXYParameter body.  DWG stores the X value set before the Y
  // value set; the fields stay separate so the code mapping is not lost.
  UTF8STRING m_xyXLabel;
  UTF8STRING m_xyXDescription;
  UTF8STRING m_xyYLabel;
  UTF8STRING m_xyYDescription;
  double m_xyXValue = 0.0;
  double m_xyYValue = 0.0;
  std::int32_t m_xyXValueSetFlags = 0;
  double m_xyXMinimum = 0.0;
  double m_xyXMaximum = 0.0;
  double m_xyXIncrement = 0.0;
  std::uint16_t m_xyXDeclaredValueCount = 0;
  std::vector<double> m_xyXValues;
  std::int32_t m_xyYValueSetFlags = 0;
  double m_xyYMinimum = 0.0;
  double m_xyYMaximum = 0.0;
  double m_xyYIncrement = 0.0;
  std::uint16_t m_xyYDeclaredValueCount = 0;
  std::vector<double> m_xyYValues;

  // AcDbBlockLinearConstraintParameter body.  The dependency is in the
  // object handle stream for R2007+ and inline for older versions.
  std::uint32_t m_constraintDependencyHandle = 0;
  UTF8STRING m_constraintExpressionName;
  UTF8STRING m_constraintExpressionDescription;
  double m_constraintValue = 0.0;
  std::int32_t m_constraintValueSetFlags = 0;
  double m_constraintMinimum = 0.0;
  double m_constraintMaximum = 0.0;
  double m_constraintIncrement = 0.0;
  std::uint16_t m_constraintDeclaredValueCount = 0;
  std::vector<double> m_constraintValues;
  DRW_Coord m_angularCenterPoint;
  DRW_Coord m_angularEndPoint;
  bool m_angularOrientationOnBothGrips = false;

  // AcDbBlockPointParameter body.
  UTF8STRING m_positionName;        /*!< T position_name (DXF 303) */
  UTF8STRING m_positionDescription; /*!< T position_desc (DXF 304) */
  DRW_Coord m_labelPoint;           /*!< 3BD def_label_pt (DXF 1011) */

  // AcDbBlockBasepointParameter body.
  DRW_Coord m_point;
  DRW_Coord m_basePoint;

  // AcDbBlockLookupParameter body.
  std::int32_t m_lookupIndex = 0;
  UTF8STRING m_lookupName;
  UTF8STRING m_lookupDescription;
  UTF8STRING m_lookupUnknownText;

  // AcDbBlockVisibilityParameter body.
  bool m_isInitialized = false;              /*!< B is_initialized (DXF 281) */
  UTF8STRING m_visibilityName;               /*!< T blockvisi_name (DXF 301) */
  UTF8STRING m_visibilityDescription;        /*!< T blockvisi_desc (DXF 302) */
  bool m_unknownBool = false;                /*!< B (DXF 91) */
  std::int32_t m_blockCount = 0;             /*!< BL num_blocks (DXF 93) */
  std::int32_t m_stateCount = 0;             /*!< BL num_states (DXF 92) */
  std::vector<UTF8STRING> m_stateNames;      /*!< per-state name (DXF 303) */
  std::vector<std::uint32_t> m_blockHandles; /*!< deferred entity handles */
  std::vector<std::vector<std::uint32_t>> m_stateBlockHandles;
  std::vector<std::vector<std::uint32_t>> m_stateParameterHandles;

  // AcDbBlockAction / AcDbBlockMoveAction body.
  DRW_Coord m_displayLocation;        /*!< 3BD display_location */
  std::int32_t m_dependencyCount = 0; /*!< BL num_deps (DXF 71) */
  std::int32_t m_actionCount = 0;     /*!< BL num_actions (DXF 70) */
  std::vector<std::uint32_t>
      m_dependencyHandles;                   /*!< deferred dependency handles */
  std::vector<std::int32_t> m_actionIndexes; /*!< BL[] actions (DXF 91) */
  std::vector<UTF8STRING>
      m_connectionNames; /*!< action connection-point names */
  std::vector<std::int32_t>
      m_connectionCodes;        /*!< action connection-point codes */
  double m_actionOffsetX = 0.0; /*!< BD action_offset_x (DXF 140) */
  double m_actionOffsetY = 0.0; /*!< BD action_offset_y (DXF 141) */
  double m_angleOffset = 0.0;   /*!< BD angle_offset */

  // AcDbBlockActionWithBasePt / AcDbBlockRotateAction body.
  DRW_Coord m_rotateActionOffset;
  std::vector<UTF8STRING> m_rotateBaseConnectionNames;
  std::vector<std::int32_t> m_rotateBaseConnectionCodes;
  bool m_rotateActionDependent = false;
  DRW_Coord m_rotateActionBasePoint;
  std::int32_t m_rotateConnectionCode = 0;
  UTF8STRING m_rotateConnectionName;

  // AcDbBlockArrayAction body.
  double m_arrayColumnOffset = 0.0;
  double m_arrayRowOffset = 0.0;

  // AcDbBlockLookupAction body.
  std::int32_t m_lookupRowCount = 0;
  std::int32_t m_lookupColumnCount = 0;
  std::vector<UTF8STRING> m_lookupExpressions; // row-major rows * columns
  // The AC1024 profile stores one metadata record per column. Other versions
  // retain the prior decoder's per-cell interpretation pending evidence.
  std::vector<std::vector<std::int32_t>> m_lookupConnectionCodes;
  std::vector<std::vector<UTF8STRING>> m_lookupConnectionNames;
  std::vector<bool> m_lookupEntryFlags282;
  std::vector<bool> m_lookupEntryFlags281;
  bool m_lookupFlag280 = false;

  // AcDbBlockPolarStretchAction body.
  std::int32_t m_polarStretchPointCount = 0;
  std::vector<DRW_Coord> m_polarStretchPoints;
  std::int32_t m_polarStretchHandleCount = 0;
  std::vector<std::uint32_t> m_polarStretchHandles;
  std::vector<std::int16_t> m_polarStretchHandleShorts;
  std::int32_t m_polarStretchCodeCount = 0;
  std::vector<std::int32_t> m_polarStretchCodes;

  // AcDbBlockScaleAction body.
  DRW_Coord m_scaleOffset; /*!< 3BD offset */
  std::vector<UTF8STRING> m_baseConnectionNames;
  std::vector<std::int32_t> m_baseConnectionCodes;
  bool m_scaleDependent = false; /*!< B dependent */
  DRW_Coord m_scaleBasePoint;    /*!< 3BD base point */
  std::vector<UTF8STRING> m_scaleConnectionNames;
  std::vector<std::int32_t> m_scaleConnectionCodes;

  // AcDbBlockStretchAction body.
  std::int32_t m_stretchPointCount = 0;
  std::vector<DRW_Coord> m_stretchPoints;
  std::int32_t m_handleReferenceCount = 0;
  std::vector<std::uint32_t> m_handleReferenceHandles;
  std::vector<std::int32_t> m_handleReferenceIndexCounts;
  std::vector<std::vector<std::int32_t>> m_handleReferenceIndexes;
  std::int32_t m_codeReferenceCount = 0;
  std::vector<std::int32_t> m_codeReferenceCodes;
  std::vector<std::int32_t> m_codeReferenceIndexCounts;
  std::vector<std::vector<std::int32_t>> m_codeReferenceIndexes;

  // AcDbBlockParameterDependencyBody body.
  std::int32_t m_adbVersion = 0;
  std::int32_t m_dimensionBaseVersion = 0;
  UTF8STRING m_dependencyName;
  std::int32_t m_classVersion = 0;

  //! True only when a full validation class (GripLocationComponent / Grip /
  //! PointParameter /
  //! BasePointParameter / LookupParameter / FlipParameter /
  //! RotationParameter / LinearParameter / PolarParameter /
  //! AlignmentParameter / XYParameter / constraint parameters /
  //! VisibilityParameter /
  //! MoveAction / ScaleAction / StretchAction / FlipAction / RotateAction /
  //! ArrayAction / LookupAction / PolarStretchAction /
  //! ParameterDependencyBody)
  //! decoded its whole
  //! body without hitting a short read.
  bool m_bodyFullyDecoded = false;
};

//! Common AcDbModelDocViewStyle header shared by detail/section view styles.
struct DRW_ModelDocViewStyle {
  DRW_ModelDocViewStyle() = default;
  // Preserve the field order used by LibreCAD's aggregate initializer.
  DRW_ModelDocViewStyle(std::uint16_t classVersion,
                        UTF8STRING description = UTF8STRING(),
                        bool modifiedForRecompute = false,
                        UTF8STRING displayName = UTF8STRING(),
                        std::uint32_t viewStyleFlags = 0)
      : m_modelDocClassVersion(classVersion), m_description(std::move(description)),
        m_modifiedForRecompute(modifiedForRecompute), m_displayName(std::move(displayName)),
        m_viewStyleFlags(viewStyleFlags) {}

  std::uint16_t m_modelDocClassVersion =
      0;                               /*!< DXF 70, AcDbModelDocViewStyle */
  UTF8STRING m_description;            /*!< DXF 3 */
  bool m_modifiedForRecompute = false; /*!< DXF 290 */
  UTF8STRING m_displayName;            /*!< DXF 300, R2018+ */
  std::uint32_t m_viewStyleFlags = 0;  /*!< DXF 90, R2018+ */

private:
  friend class DRW_DetailViewStyle;
  friend class DRW_SectionViewStyle;
  std::array<std::size_t, 2> m_dxfRetainedTextBytes{};
};

//! Class to handle DETAILVIEWSTYLE / AcDbDetailViewStyle objects.
class DRW_DetailViewStyle : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  DRW_DetailViewStyle() { reset(); }
  DRW_DetailViewStyle(const DRW_DetailViewStyle& o): DRW_TableEntry(o),
      m_dxfSubclass(), m_dxfGroup(-1), m_dxfHandleCount(0),
      m_dxfColorCount(0), m_dxfDoubleCount(0), m_dxfLongCount(0) {
    copyPersistentFields(o);
    tType = DRW::DETAILVIEWSTYLE;
  }
  DRW_DetailViewStyle& operator=(const DRW_DetailViewStyle& o) {
    if (this != &o) {
      DRW_TableEntry::operator=(o);
      copyPersistentFields(o);
      m_dxfSubclass = DxfSubclass::Unknown;
      m_dxfGroup = -1;
      m_dxfHandleCount = 0;
      m_dxfColorCount = 0;
      m_dxfDoubleCount = 0;
      m_dxfLongCount = 0;
      tType = DRW::DETAILVIEWSTYLE;
    }
    return *this;
  }
  void reset();

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;

public:
  DRW_ModelDocViewStyle m_modelDoc;
  std::uint16_t m_classVersion = 0;
  std::uint32_t m_flags = 0;
  std::uint32_t m_identifierStyleHandle = 0;
  int m_identifierColor = 256;
  double m_identifierHeight = 0.0;
  UTF8STRING m_identifierExcludeCharacters;
  double m_identifierOffset = 0.0;
  std::uint8_t m_identifierPlacement = 0;
  std::uint32_t m_arrowSymbolHandle = 0;
  int m_arrowSymbolColor = 256;
  double m_arrowSymbolSize = 0.0;
  std::uint32_t m_boundaryLineTypeHandle = 0;
  std::int32_t m_boundaryLineWeight = 0;
  int m_boundaryLineColor = 256;
  std::uint32_t m_viewLabelTextStyleHandle = 0;
  int m_viewLabelTextColor = 256;
  double m_viewLabelTextHeight = 0.0;
  std::uint32_t m_viewLabelAttachment = 0;
  double m_viewLabelOffset = 0.0;
  std::uint32_t m_viewLabelAlignment = 0;
  UTF8STRING m_viewLabelPattern;
  std::uint32_t m_connectionLineTypeHandle = 0;
  std::int32_t m_connectionLineWeight = 0;
  int m_connectionLineColor = 256;
  std::uint32_t m_borderLineTypeHandle = 0;
  std::int32_t m_borderLineWeight = 0;
  int m_borderLineColor = 256;
  std::uint8_t m_modelEdge = 0;

private:
  // The DXF subclass marker only selects one of these parser states; never
  // retain an arbitrary group-100 string for this transient discriminator.
  enum class DxfSubclass : std::uint8_t {
    Unknown,
    ModelDocViewStyle,
    DetailViewStyle
  };

  void copyPersistentFields(const DRW_DetailViewStyle& o) {
    m_modelDoc = o.m_modelDoc;
    m_classVersion = o.m_classVersion;
    m_flags = o.m_flags;
    m_identifierStyleHandle = o.m_identifierStyleHandle;
    m_identifierColor = o.m_identifierColor;
    m_identifierHeight = o.m_identifierHeight;
    m_identifierExcludeCharacters = o.m_identifierExcludeCharacters;
    m_identifierOffset = o.m_identifierOffset;
    m_identifierPlacement = o.m_identifierPlacement;
    m_arrowSymbolHandle = o.m_arrowSymbolHandle;
    m_arrowSymbolColor = o.m_arrowSymbolColor;
    m_arrowSymbolSize = o.m_arrowSymbolSize;
    m_boundaryLineTypeHandle = o.m_boundaryLineTypeHandle;
    m_boundaryLineWeight = o.m_boundaryLineWeight;
    m_boundaryLineColor = o.m_boundaryLineColor;
    m_viewLabelTextStyleHandle = o.m_viewLabelTextStyleHandle;
    m_viewLabelTextColor = o.m_viewLabelTextColor;
    m_viewLabelTextHeight = o.m_viewLabelTextHeight;
    m_viewLabelAttachment = o.m_viewLabelAttachment;
    m_viewLabelOffset = o.m_viewLabelOffset;
    m_viewLabelAlignment = o.m_viewLabelAlignment;
    m_viewLabelPattern = o.m_viewLabelPattern;
    m_connectionLineTypeHandle = o.m_connectionLineTypeHandle;
    m_connectionLineWeight = o.m_connectionLineWeight;
    m_connectionLineColor = o.m_connectionLineColor;
    m_borderLineTypeHandle = o.m_borderLineTypeHandle;
    m_borderLineWeight = o.m_borderLineWeight;
    m_borderLineColor = o.m_borderLineColor;
    m_modelEdge = o.m_modelEdge;
    m_colorCmc = o.m_colorCmc;
    m_dxfRetainedTextBytes = o.m_dxfRetainedTextBytes;
  }
  DxfSubclass m_dxfSubclass = DxfSubclass::Unknown;
  int m_dxfGroup = -1;
  int m_dxfHandleCount = 0;
  int m_dxfColorCount = 0;
  int m_dxfDoubleCount = 0;
  int m_dxfLongCount = 0;
  std::array<std::size_t, 2> m_dxfRetainedTextBytes{};

public:
  //! DWG CMC state aligned with the scalar colors above:
  //! identifier, arrow, boundary, label, connection, border.
  std::array<DRW_DwgCmcColorMetadata, 6> m_colorCmc{};
};

//! Class to handle SECTIONVIEWSTYLE / AcDbSectionViewStyle objects.
class DRW_SectionViewStyle : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::int32_t kMaxHatchAngles = 100000;
  DRW_SectionViewStyle() { reset(); }
  DRW_SectionViewStyle(const DRW_SectionViewStyle& o): DRW_TableEntry(o),
      m_dxfSubclass(), m_dxfGroup(-1), m_dxfHandleCount(0),
      m_dxfColorCount(0), m_dxfDoubleCount(0), m_dxfLongCount(0),
      m_dxfBoolCount(0), m_dxfExpectedHatchAngles(0) {
    copyPersistentFields(o);
    tType = DRW::SECTIONVIEWSTYLE;
  }
  DRW_SectionViewStyle& operator=(const DRW_SectionViewStyle& o) {
    if (this != &o) {
      DRW_TableEntry::operator=(o);
      copyPersistentFields(o);
      m_dxfSubclass = DxfSubclass::Unknown;
      m_dxfGroup = -1;
      m_dxfHandleCount = 0;
      m_dxfColorCount = 0;
      m_dxfDoubleCount = 0;
      m_dxfLongCount = 0;
      m_dxfBoolCount = 0;
      m_dxfExpectedHatchAngles = 0;
      m_dxfHasExpectedHatchAngles = false;
      tType = DRW::SECTIONVIEWSTYLE;
    }
    return *this;
  }
  void reset();

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;

public:
  DRW_ModelDocViewStyle m_modelDoc;
  std::uint16_t m_classVersion = 0;
  std::uint32_t m_flags = 0;
  std::uint32_t m_identifierStyleHandle = 0;
  int m_identifierColor = 256;
  double m_identifierHeight = 0.0;
  std::uint32_t m_arrowStartSymbolHandle = 0;
  std::uint32_t m_arrowEndSymbolHandle = 0;
  int m_arrowSymbolColor = 256;
  double m_arrowSymbolSize = 0.0;
  UTF8STRING m_identifierExcludeCharacters;
  std::int32_t m_identifierPosition = 0;
  double m_identifierOffset = 0.0;
  std::int32_t m_arrowPosition = 0;
  double m_arrowSymbolExtensionLength = 0.0;
  std::uint32_t m_planeLineTypeHandle = 0;
  std::int32_t m_planeLineWeight = 0;
  int m_planeLineColor = 256;
  std::uint32_t m_bendLineTypeHandle = 0;
  std::int32_t m_bendLineWeight = 0;
  int m_bendLineColor = 256;
  double m_bendLineLength = 0.0;
  double m_endLineOvershoot = 0.0;
  double m_endLineLength = 0.0;
  std::uint32_t m_viewLabelTextStyleHandle = 0;
  int m_viewLabelTextColor = 256;
  double m_viewLabelTextHeight = 0.0;
  std::uint32_t m_viewLabelAttachment = 0;
  double m_viewLabelOffset = 0.0;
  std::uint32_t m_viewLabelAlignment = 0;
  UTF8STRING m_viewLabelPattern;
  int m_hatchColor = 256;
  int m_hatchBackgroundColor = 257;
  UTF8STRING m_hatchPattern;
  double m_hatchScale = 1.0;
  std::int32_t m_hatchTransparency = 0;
  bool m_unknownB1 = false;
  bool m_unknownB2 = false;
  std::vector<double> m_hatchAngles;

  //! Require an explicit matching DXF count whenever angle values are present.
  //! The presence flag is parser state and is not copied with style values.
  bool dxfHatchAngleCountMatches() const noexcept {
    if (!m_dxfHasExpectedHatchAngles)
      return m_hatchAngles.empty();
    return static_cast<std::size_t>(m_dxfExpectedHatchAngles)
        == m_hatchAngles.size();
  }

private:
  // The DXF subclass marker only selects one of these parser states; never
  // retain an arbitrary group-100 string for this transient discriminator.
  enum class DxfSubclass : std::uint8_t {
    Unknown,
    ModelDocViewStyle,
    SectionViewStyle
  };

  void copyPersistentFields(const DRW_SectionViewStyle& o) {
    m_modelDoc = o.m_modelDoc;
    m_classVersion = o.m_classVersion;
    m_flags = o.m_flags;
    m_identifierStyleHandle = o.m_identifierStyleHandle;
    m_identifierColor = o.m_identifierColor;
    m_identifierHeight = o.m_identifierHeight;
    m_arrowStartSymbolHandle = o.m_arrowStartSymbolHandle;
    m_arrowEndSymbolHandle = o.m_arrowEndSymbolHandle;
    m_arrowSymbolColor = o.m_arrowSymbolColor;
    m_arrowSymbolSize = o.m_arrowSymbolSize;
    m_identifierExcludeCharacters = o.m_identifierExcludeCharacters;
    m_identifierPosition = o.m_identifierPosition;
    m_identifierOffset = o.m_identifierOffset;
    m_arrowPosition = o.m_arrowPosition;
    m_arrowSymbolExtensionLength = o.m_arrowSymbolExtensionLength;
    m_planeLineTypeHandle = o.m_planeLineTypeHandle;
    m_planeLineWeight = o.m_planeLineWeight;
    m_planeLineColor = o.m_planeLineColor;
    m_bendLineTypeHandle = o.m_bendLineTypeHandle;
    m_bendLineWeight = o.m_bendLineWeight;
    m_bendLineColor = o.m_bendLineColor;
    m_bendLineLength = o.m_bendLineLength;
    m_endLineOvershoot = o.m_endLineOvershoot;
    m_endLineLength = o.m_endLineLength;
    m_viewLabelTextStyleHandle = o.m_viewLabelTextStyleHandle;
    m_viewLabelTextColor = o.m_viewLabelTextColor;
    m_viewLabelTextHeight = o.m_viewLabelTextHeight;
    m_viewLabelAttachment = o.m_viewLabelAttachment;
    m_viewLabelOffset = o.m_viewLabelOffset;
    m_viewLabelAlignment = o.m_viewLabelAlignment;
    m_viewLabelPattern = o.m_viewLabelPattern;
    m_hatchColor = o.m_hatchColor;
    m_hatchBackgroundColor = o.m_hatchBackgroundColor;
    m_hatchPattern = o.m_hatchPattern;
    m_hatchScale = o.m_hatchScale;
    m_hatchTransparency = o.m_hatchTransparency;
    m_unknownB1 = o.m_unknownB1;
    m_unknownB2 = o.m_unknownB2;
    m_hatchAngles = o.m_hatchAngles;
    m_colorCmc = o.m_colorCmc;
    m_dxfRetainedTextBytes = o.m_dxfRetainedTextBytes;
  }
  DxfSubclass m_dxfSubclass = DxfSubclass::Unknown;
  int m_dxfGroup = -1;
  int m_dxfHandleCount = 0;
  int m_dxfColorCount = 0;
  int m_dxfDoubleCount = 0;
  int m_dxfLongCount = 0;
  int m_dxfBoolCount = 0;
  std::uint32_t m_dxfExpectedHatchAngles = 0;
  bool m_dxfHasExpectedHatchAngles = false;
  std::array<std::size_t, 3> m_dxfRetainedTextBytes{};

public:
  //! DWG CMC state aligned with the scalar colors above:
  //! identifier, arrow, plane, bend, label, hatch, hatch background.
  std::array<DRW_DwgCmcColorMetadata, 7> m_colorCmc{};
};

//! Class to handle BREAKDATA / AcDbBreakData objects.
class DRW_BreakData : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  DRW_BreakData() { reset(); }
  DRW_BreakData(const DRW_BreakData& o): DRW_TableEntry(o),
      m_pointRefHandles(o.m_pointRefHandles),
      m_dimensionHandle(o.m_dimensionHandle), m_dxfInBreakData(false) {
    tType = DRW::BREAKDATA;
  }
  DRW_BreakData& operator=(const DRW_BreakData& o) {
    if (this != &o) {
      DRW_TableEntry::operator=(o);
      m_pointRefHandles = o.m_pointRefHandles;
      m_dimensionHandle = o.m_dimensionHandle;
      m_dxfInBreakData = false;
      tType = DRW::BREAKDATA;
    }
    return *this;
  }
  void reset();

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;

public:
  std::vector<std::uint32_t> m_pointRefHandles;
  std::uint32_t m_dimensionHandle = 0;

private:
  bool m_dxfInBreakData = false;
};

//! Placeholder carrier for BREAKPOINTREF / AcDbBreakPointRef objects.
class DRW_BreakPointRef : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  DRW_BreakPointRef() { reset(); }
  void reset() {
    tType = DRW::BREAKPOINTREF;
    DRW_TableEntry::reset();
  }

protected:
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
};

//! Owned CMC source fields; the legacy scalar color is only a normalized view.
struct DRW_VisualStyleColor {
  bool present = false;
  bool modern = false; // R2004+ BS/BL/RC rather than an index-only BS.
  std::uint16_t rawIndex = 0;
  // The index stored inside the CMC value. It can differ from rawIndex,
  // which is a separate leading field in the legacy VisualStyle body.
  std::uint16_t cmcIndex = 0;
  std::uint32_t rawRgb = 0; // Includes the method byte, even if unrecognized.
  std::uint8_t flags = 0;
  int normalizedIndex = 0;
  UTF8STRING name, bookName; // Decoded strings; not raw text bytes.
};

//! Source property metadata, not a DXF tag stream or a conformance receipt.
struct DRW_VisualStyleEncoding {
  static constexpr std::size_t kPropertyCount = 58;
  static constexpr std::size_t kColorCount = 8;
  std::array<std::uint16_t, kPropertyCount> companions{};
  std::uint8_t companionCount = 0;
  // face mono, intersection, obscured, edge, silhouette, prop29/2c/33.
  std::array<DRW_VisualStyleColor, kColorCount> colors{};
  std::uint8_t colorCount = 0;
  bool hasSourceIsolines = false;
  std::int32_t sourceIsolines = 0;
};

//! AcDbVisualStyle body — face/edge/display property groups + r2013b expansion.
/*!
 *  Named primary values retain their legacy meanings. Interleaved BS values
 *  and CMC source fields are owned in m_encoding without interpreting them as
 *  ignorable sentinels or normalizing unknown color methods. Subsets per version:
 *  legacy (< AC1024) fills face/edge/display; r2010b (>= AC1024) fills those
 *  plus extLightingModel; r2013b (>= AC1027) additionally fills the b/bl/bd/c
 *  prop* expansion. Scalar colors retain the existing normalized convenience
 *  index; m_encoding preserves the distinct source representation. Consumers
 *  must rebuild; this adds no callback or binary-ABI guarantee.
 */
struct DRW_VisualStyleBody {
  static constexpr int kMaxEdgeIsolines = 5000;

  // face group
  int faceLightingModel = 0, faceLightingQuality = 0, faceColorMode = 0,
      faceModifier = 0;
  double faceOpacity = 0.0, faceSpecular = 0.0;
  int faceMonoColor = 0;
  // edge group
  int edgeModel = 0, edgeStyle = 0, edgeIntersectionColor = 0,
      edgeObscuredColor = 0;
  int edgeObscuredLtype = 0, edgeIntersectionLtype = 0, edgeModifier = 0,
      edgeColor = 0;
  int edgeWidth = 0, edgeOverhang = 0, edgeJitter = 0, edgeSilhouetteColor = 0,
      edgeSilhouetteWidth = 0;
  int edgeHaloGap = 0, edgeIsolines = 0, edgeStyleApply = 0;
  double edgeCreaseAngle = 0.0, edgeOpacity = 0.0;
  bool edgeDoHidePrecision = false;
  // display group
  int displaySettings = 0, displayShadowType = 0;
  double displayBrightness = 0.0;
  // r2010b header
  int extLightingModel = 0;
  bool internalOnly = false;
  // r2013b expansion (>= AC1027)
  bool hasR2013bExpansion = false;
  bool bProp1c = false, bProp1d = false, bProp1e = false, bProp1f = false;
  bool bProp20 = false, bProp21 = false, bProp22 = false, bProp23 = false,
       bProp24 = false;
  int blProp25 = 0;
  double bdProp26 = 0.0, bdProp27 = 0.0;
  int blProp28 = 0, cProp29 = 0, blProp2a = 0, blProp2b = 0, cProp2c = 0;
  bool bProp2d = false;
  int blProp2e = 0, blProp2f = 0, blProp30 = 0;
  bool bProp31 = false;
  int blProp32 = 0, cProp33 = 0;
  double bdProp34 = 0.0;
  int edgeWiggle = 0;
  UTF8STRING strokes;
  bool bProp37 = false;
  double bdProp38 = 0.0, bdProp39 = 0.0;
  // R2007's reserved wire value is appended to preserve the LibreCAD prefix.
  double legacyReserved = 0.0;
  bool hasLegacyReserved = false;
  // Assign {} explicitly when replacing source metadata with authored values.
  DRW_VisualStyleEncoding m_encoding;
};

/** Primary DXF VISUALSTYLE property values, independent of native CMC encoding.
 * Occurrence counts distinguish absence, explicit zero and repeated fields.
 * Color62/Color63/FaceMonoRgb are separate source roles. No native palette
 * index is inferred from RGB421. Description text stays on DRW_VisualStyle.
 * Extension fields after291 remain on the raw carrier; tailGroups counts
 * decoder-visible groups excluding consumed application groups, not a full
 * physical span inventory or certificate. */
struct DRW_DxfVisualStyleProperties {
  enum class Integer : std::size_t {
    Type,FaceLightingModel,FaceLightingQuality,FaceColorMode,FaceModifiers,
    Color62,Color63,FaceMonoRgb,EdgeModel,EdgeStyle,EdgeIntersectionColor,
    EdgeObscuredColor,EdgeObscuredLinetype,EdgeIntersectionLinetype,EdgeModifiers,
    EdgeColor,EdgeWidth,EdgeOverhang,EdgeJitter,EdgeSilhouetteColor,
    EdgeSilhouetteWidth,EdgeHaloGap,EdgeIsolines,EdgeHidePrecision,EdgeStyleApply,
    DisplaySettings,ShadowType,InternalOnly,Count
  };
  enum class Real : std::size_t {FaceOpacity,FaceSpecular,EdgeCreaseAngle,EdgeOpacity,Brightness,Count};
  static constexpr std::array<int,static_cast<std::size_t>(Integer::Count)> integerCodes{
    70,71,72,73,90,62,63,421,74,91,64,65,75,175,92,66,76,77,78,67,79,170,171,290,174,93,173,291};
  static constexpr std::array<int,static_cast<std::size_t>(Real::Count)> realCodes{40,41,42,43,44};
  std::array<std::int32_t,integerCodes.size()> integers{};
  std::array<double,realCodes.size()> reals{};
  std::array<std::size_t,integerCodes.size()> integerOccurrences{};
  std::array<std::size_t,realCodes.size()> realOccurrences{};
  std::size_t descriptionOccurrences{0},legacyDescriptionOccurrences{0},tailGroups{0};
  bool inVisualStyle{true},propertyTail{false},invalidBoolean{false};
  std::int32_t value(Integer field) const noexcept {const auto i=static_cast<std::size_t>(field);return i<integers.size()?integers[i]:0;}
  double value(Real field) const noexcept {const auto i=static_cast<std::size_t>(field);return i<reals.size()?reals[i]:0.0;}
  std::size_t occurrences(Integer field) const noexcept {const auto i=static_cast<std::size_t>(field);return i<integerOccurrences.size()?integerOccurrences[i]:0u;}
  std::size_t occurrences(Real field) const noexcept {const auto i=static_cast<std::size_t>(field);return i<realOccurrences.size()?realOccurrences[i]:0u;}
};

//! Class to handle VISUALSTYLE (AcDbVisualStyle) — custom-class object
//! Non-fixed class; ODA 5.4.1 lists it but does not specify its complete body.
/*!
 *  Decodes the full AcDbVisualStyle body (legacy < AC1024 / r2010b >= AC1024 /
 *  r2013b expansion >= AC1027) into m_body for structured-metadata parity with
 *  dwgTs. Object is parsed from a size-bounded buffer and the raw shelf carries
 *  the byte image, and the common handle stream is validated before the
 *  reader publishes the typed/raw pair.
 */
class DRW_VisualStyle : public DRW_TableEntry {
  SETOBJFRIENDS
  friend class dxfRendering::Observation;
public:
  static constexpr std::uint16_t kDwgClassNum = 560;

  DRW_VisualStyle() { reset(); }
  void reset() {
    DRW_TableEntry::reset();
    tType = DRW::VISUALSTYLE;
    desc.clear();
    m_dxfRetainedDescBytes = 0u;
    type = 0;
    m_body = DRW_VisualStyleBody{};
    m_bodyDecoded = false;
    m_dxfInVisualStyle = true;
    m_dxfInPropertyTail = false;
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

public:
  UTF8STRING desc; /*!< description (TV in DWG) */
  std::int32_t type =
      0; /*!< visual-style type code (BL style_type in DWG, 70) */
  DRW_VisualStyleBody
      m_body; /*!< native body or unambiguous primary DXF values; DXF color62/63/421 and presence use the separate property view */
  bool m_bodyDecoded =
      false; /*!< true only after body, strings, and handles validate */

private:
  // Markerless older DXF records begin in the basic field scope. A real
  // subclass marker scopes description/type;291 latches the opaque property
  // tail until reset, including across repeated subclass markers. These are
  // parser state, not a property-grammar or source-profile certificate.
  bool m_dxfInVisualStyle = true;
  bool m_dxfInPropertyTail = false;
  // Logical bytes retained by DXF-parsed description text only.
  std::size_t m_dxfRetainedDescBytes = 0u;
};

//! Class to handle UNDERLAYDEFINITION (AcDb*Definition) — custom-class object.
/*!
 *  Three flavors share one class: PDF, DGN, DWF (Pdf/Dgn/DwfDefinition).
 *  Lives in the OBJECTS section. Each carries a filename + sheet/layout name
 *  that the matching UNDERLAY entity references via its definitionHandle.
 */
class DRW_UnderlayDefinition : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  enum Kind { PDF, DGN, DWF };
  static constexpr std::uint16_t kDwgClassNumPdf = 526;
  static constexpr std::uint16_t kDwgClassNumDgn = 527;
  static constexpr std::uint16_t kDwgClassNumDwf = 528;
  DRW_UnderlayDefinition() { reset(); }
  void reset() {
    tType = DRW::UNDERLAYDEFINITION;
    kind = PDF;
    filename.clear();
    sheetName.clear();
    m_dxfRetainedFilenameBytes = 0u;
    m_dxfRetainedSheetNameBytes = 0u;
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
  Kind kind = PDF;
  UTF8STRING filename;
  UTF8STRING sheetName;

private:
  std::size_t m_dxfRetainedFilenameBytes{0u};
  std::size_t m_dxfRetainedSheetNameBytes{0u};
};

//! INDEX (AcDbIndex) — generic index object with a last-updated TIMEBLL.
class DRW_Index : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgType = 1307;

  DRW_Index() { reset(); }
  DRW_Index(const DRW_Index& o): DRW_TableEntry(o),
      timestamp1(o.timestamp1), timestamp2(o.timestamp2),
      m_dxfTimestampSeen(false) {
    tType = o.tType;
  }
  DRW_Index& operator=(const DRW_Index& o) {
    if (this != &o) {
      DRW_TableEntry::operator=(o);
      timestamp1 = o.timestamp1;
      timestamp2 = o.timestamp2;
      m_dxfTimestampSeen = false;
      tType = o.tType;
    }
    return *this;
  }
  void reset() {
    tType = DRW::INDEX;
    timestamp1 = 0;
    timestamp2 = 0;
    m_dxfTimestampSeen = false;
    DRW_TableEntry::reset();
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;

public:
  std::uint32_t timestamp1 = 0; /*!< TIMEBLL Julian day */
  std::uint32_t timestamp2 = 0; /*!< TIMEBLL milliseconds */

private:
  bool m_dxfTimestampSeen = false;
};

//! IDBUFFER (AcDbIdBuffer) — ODA §20.4.79.
/*!
 *  Holds a list of object handles. Used as an opaque selection-set carrier
 *  by xref-clip, filter chains, etc.
 */
class DRW_IDBuffer : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 509;
  static constexpr std::size_t kMaxObjectIds = 100000;

  DRW_IDBuffer() { reset(); }
  DRW_IDBuffer(const DRW_IDBuffer& o): DRW_TableEntry(o),
      classVersion(o.classVersion), objIds(o.objIds),
      m_dxfBodySeen(false) {
    tType = o.tType;
  }
  DRW_IDBuffer& operator=(const DRW_IDBuffer& o) {
    if (this != &o) {
      DRW_TableEntry::operator=(o);
      classVersion = o.classVersion;
      objIds = o.objIds;
      m_dxfBodySeen = false;
      tType = o.tType;
    }
    return *this;
  }
  void reset() {
    tType = DRW::IDBUFFER;
    classVersion = 0;
    objIds.clear();
    m_dxfBodySeen = false;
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
  int classVersion = 0;              /*!< class_version RC, always 0 */
  std::vector<std::uint32_t> objIds; /*!< object handles (soft pointer) */

private:
  // Internal reader disposition; does not change object layout or vtable.
  bool parseDwgWithDisposition(DRW::Version version, dwgBuffer *buf,
                               std::uint32_t bs, bool &typedComplete);
  bool m_dxfBodySeen = false;
};

//! LAYER_INDEX (AcDbLayerIndex) — ODA §20.4.83.
/*!
 *  Layer index — for each layer name records the entry handle to the
 *  matching IDBUFFER (containing the entities on that layer).
 */
struct DRW_LayerIndexEntry {
  int indexLong = 0;
  UTF8STRING name;
  std::uint32_t entryHandle =
      0; /*!< populated from the post-body handle stream */
};

class DRW_LayerIndex : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 510;
  static constexpr std::size_t kMaxEntries = 100000;

  DRW_LayerIndex() { reset(); }
  DRW_LayerIndex(const DRW_LayerIndex& o): DRW_TableEntry(o),
      timestamp1(o.timestamp1), timestamp2(o.timestamp2),
      entries(o.entries), m_dxfTimestampSeen(false),
      m_dxfPendingEntry(false), m_dxfPendingIndex(0),
      m_dxfPendingName(),
      m_dxfRetainedEntryNameBytes(o.m_dxfRetainedEntryNameBytes) {
    tType = o.tType;
  }
  DRW_LayerIndex& operator=(const DRW_LayerIndex& o) {
    if (this != &o) {
      DRW_TableEntry::operator=(o);
      timestamp1 = o.timestamp1;
      timestamp2 = o.timestamp2;
      entries = o.entries;
      m_dxfTimestampSeen = false;
      m_dxfPendingEntry = false;
      m_dxfPendingIndex = 0;
      m_dxfPendingName.clear();
      m_dxfRetainedEntryNameBytes = o.m_dxfRetainedEntryNameBytes;
      m_dxfRetainedPendingNameBytes = 0u;
      tType = o.tType;
    }
    return *this;
  }
  void reset() {
    tType = DRW::LAYERINDEX;
    timestamp1 = 0;
    timestamp2 = 0;
    entries.clear();
    m_dxfTimestampSeen = false;
    m_dxfPendingEntry = false;
    m_dxfPendingIndex = 0;
    m_dxfPendingName.clear();
    m_dxfRetainedEntryNameBytes = 0u;
    m_dxfRetainedPendingNameBytes = 0u;
    DRW_TableEntry::reset();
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
  std::uint32_t timestamp1 = 0; /*!< Julian day BL */
  std::uint32_t timestamp2 = 0; /*!< milliseconds BL */
  std::vector<DRW_LayerIndexEntry> entries;

private:
  // Reader-only disposition; direct callers still refuse unrepresentable entries.
  bool parseDwgWithDisposition(DRW::Version version, dwgBuffer *buf,
                               std::uint32_t bs, bool &typedComplete);
  bool m_dxfTimestampSeen = false;
  bool m_dxfPendingEntry = false;
  int m_dxfPendingIndex = 0;
  UTF8STRING m_dxfPendingName;
  std::size_t m_dxfRetainedEntryNameBytes{0u};
  std::size_t m_dxfRetainedPendingNameBytes{0u};
};

//! SPATIAL_INDEX (AcDbSpatialIndex) — ODA §20.4.95.
/*!
 *  Spatial index for accelerated entity lookup. Body beyond timestamps is
 *  unspecified ("rest of bits to handles") in the ODA spec; we capture
 *  only the timestamps + common handles. The opaque blob between
 *  timestamps and handles is preserved by bit-accurate replay on write.
 */
class DRW_SpatialIndex : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 511;

  DRW_SpatialIndex() { reset(); }
  DRW_SpatialIndex(const DRW_SpatialIndex& o): DRW_TableEntry(o),
      timestamp1(o.timestamp1), timestamp2(o.timestamp2),
      m_rawData(o.m_rawData), m_rawDataBitSize(o.m_rawDataBitSize),
      m_rawDataValid(o.m_rawDataValid), m_rawDataVersion(o.m_rawDataVersion),
      m_dxfTimestampSeen(false) {
    tType = o.tType;
  }
  DRW_SpatialIndex& operator=(const DRW_SpatialIndex& o) {
    if (this != &o) {
      DRW_TableEntry::operator=(o);
      timestamp1 = o.timestamp1;
      timestamp2 = o.timestamp2;
      m_rawData = o.m_rawData;
      m_rawDataBitSize = o.m_rawDataBitSize;
      m_rawDataValid = o.m_rawDataValid;
      m_rawDataVersion = o.m_rawDataVersion;
      m_dxfTimestampSeen = false;
      tType = o.tType;
    }
    return *this;
  }
  void reset() {
    tType = DRW::SPATIALINDEX;
    timestamp1 = 0;
    timestamp2 = 0;
    m_rawData.clear();
    m_rawDataBitSize = 0;
    m_rawDataValid = false;
    m_rawDataVersion = DRW::UNKNOWNV;
    m_dxfTimestampSeen = false;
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
  std::uint32_t timestamp1 = 0; /*!< Julian day BL */
  std::uint32_t timestamp2 = 0; /*!< milliseconds BL */

private:
  std::vector<std::uint8_t> m_rawData;
  std::uint32_t m_rawDataBitSize = 0;
  bool m_rawDataValid = false;
  DRW::Version m_rawDataVersion = DRW::UNKNOWNV;
  bool m_dxfTimestampSeen = false;
};

/** Holds per-write-session maps populated during DXF/DWG writing. */
class DRW_WritingContext {
public:
  DRW_WritingContext() = default;
  std::vector<std::pair<std::string, std::uint32_t>>
      lineTypesMap; /*!< DXF: uppercase name -> handle */
  std::map<std::string, std::uint32_t>
      ltypeMap; /*!< DWG: uppercase ltype name -> handle */
  std::map<std::string, std::uint32_t>
      layerMap; /*!< DWG: uppercase layer name -> handle */
  std::map<std::string, std::uint32_t>
      styleMap; /*!< DWG: uppercase style name -> handle */
  std::map<std::string, std::uint32_t>
      ucsMap; /*!< DWG: uppercase UCS name -> handle */
  std::map<std::string, std::uint32_t>
      viewMap; /*!< DWG: uppercase view name -> handle */
  std::map<std::string, std::uint32_t>
      vportMap; /*!< DWG: uppercase vport name -> handle */
  std::map<std::string, std::uint32_t>
      appidMap; /*!< DWG: uppercase appid name -> handle */
  std::map<std::string, std::uint32_t>
      dimstyleMap; /*!< DWG: uppercase dimstyle name -> handle */
  std::map<std::string, std::uint32_t>
      mlineStyleMap; /*!< DWG: uppercase mlinestyle name -> handle */
  /*!< DXF write: source entity handle -> minted code-5 handle, captured in
   * dxfRW::writeEntity. Lets GROUP-emit (F3) resolve a member's SOURCE handle
   * to the handle actually written. emplace-only: a parent re-entering
   * writeEntity (writePolyline/writeInsert reuse ent->handle) keeps the
   * first-seen real source; stale minted-range keys are never queried. */
  std::map<std::uint32_t, std::uint32_t> sourceHandleToMintedMap;
  /*!< DXF write: source table-record handle -> emitted code-5 handle.
   * Kept separate from graphical entities and objects so forward table
   * references (for example complex LTYPE -> STYLE) can be planned before the
   * corresponding table callbacks are serialized. */
  std::map<std::uint32_t, std::uint32_t>
      sourceHandleToWrittenTableMap;
  /*!< DXF write: source data-object handle -> emitted code-5 handle for
   * typed object records that register their identity after successful
   * serialization. Kept separate from graphical entities because object
   * handles are not minted through writeEntity. */
  std::map<std::uint32_t, std::uint32_t>
      sourceHandleToWrittenObjectMap;
  /*!< DXF write: source modeler-entity handle -> minted code-5 handle.
   * Used only to retarget the known ACDSDATA ASM_Data owner key when opaque
   * sections are replayed after entity handles have been allocated. */
  std::map<std::uint32_t, std::uint32_t>
      modelerSourceHandleToMintedMap;
  /*!< Source entity handles emitted during the current DXF write. Used to
   * reject an ACDSDATA modeler key that is duplicated by any written entity. */
  std::set<std::uint32_t> writtenSourceEntityHandles;
  /*!< DXF write: source handles seen on more than one entity. Such a handle
   * cannot identify a GROUP member or other deferred reference, so it is
   * deliberately absent from sourceHandleToMintedMap. */
  std::set<std::uint32_t> ambiguousSourceHandles;
};

namespace DRW {

// Extended color palette:
// The first entry is only for direct indexing starting with [1]
// Color 1 is red (1,0,0)
const unsigned char dxfColors[][3] = {
    {0, 0, 0},       // unused
    {255, 0, 0},     // 1 red
    {255, 255, 0},   // 2 yellow
    {0, 255, 0},     // 3 green
    {0, 255, 255},   // 4 cyan
    {0, 0, 255},     // 5 blue
    {255, 0, 255},   // 6 magenta
    {0, 0, 0},       // 7 black or white
    {128, 128, 128}, // 8 50% gray
    {192, 192, 192}, // 9 75% gray
    {255, 0, 0},     // 10
    {255, 127, 127}, {204, 0, 0},     {204, 102, 102},
    {153, 0, 0},     {153, 76, 76}, // 15
    {127, 0, 0},     {127, 63, 63},   {76, 0, 0},
    {76, 38, 38},    {255, 63, 0}, // 20
    {255, 159, 127}, {204, 51, 0},    {204, 127, 102},
    {153, 38, 0},    {153, 95, 76}, // 25
    {127, 31, 0},    {127, 79, 63},   {76, 19, 0},
    {76, 47, 38},    {255, 127, 0}, // 30
    {255, 191, 127}, {204, 102, 0},   {204, 153, 102},
    {153, 76, 0},    {153, 114, 76}, // 35
    {127, 63, 0},    {127, 95, 63},   {76, 38, 0},
    {76, 57, 38},    {255, 191, 0}, // 40
    {255, 223, 127}, {204, 153, 0},   {204, 178, 102},
    {153, 114, 0},   {153, 133, 76}, // 45
    {127, 95, 0},    {127, 111, 63},  {76, 57, 0},
    {76, 66, 38},    {255, 255, 0}, // 50
    {255, 255, 127}, {204, 204, 0},   {204, 204, 102},
    {153, 153, 0},   {153, 153, 76}, // 55
    {127, 127, 0},   {127, 127, 63},  {76, 76, 0},
    {76, 76, 38},    {191, 255, 0}, // 60
    {223, 255, 127}, {153, 204, 0},   {178, 204, 102},
    {114, 153, 0},   {133, 153, 76}, // 65
    {95, 127, 0},    {111, 127, 63},  {57, 76, 0},
    {66, 76, 38},    {127, 255, 0}, // 70
    {191, 255, 127}, {102, 204, 0},   {153, 204, 102},
    {76, 153, 0},    {114, 153, 76}, // 75
    {63, 127, 0},    {95, 127, 63},   {38, 76, 0},
    {57, 76, 38},    {63, 255, 0}, // 80
    {159, 255, 127}, {51, 204, 0},    {127, 204, 102},
    {38, 153, 0},    {95, 153, 76}, // 85
    {31, 127, 0},    {79, 127, 63},   {19, 76, 0},
    {47, 76, 38},    {0, 255, 0}, // 90
    {127, 255, 127}, {0, 204, 0},     {102, 204, 102},
    {0, 153, 0},     {76, 153, 76}, // 95
    {0, 127, 0},     {63, 127, 63},   {0, 76, 0},
    {38, 76, 38},    {0, 255, 63}, // 100
    {127, 255, 159}, {0, 204, 51},    {102, 204, 127},
    {0, 153, 38},    {76, 153, 95}, // 105
    {0, 127, 31},    {63, 127, 79},   {0, 76, 19},
    {38, 76, 47},    {0, 255, 127}, // 110
    {127, 255, 191}, {0, 204, 102},   {102, 204, 153},
    {0, 153, 76},    {76, 153, 114}, // 115
    {0, 127, 63},    {63, 127, 95},   {0, 76, 38},
    {38, 76, 57},    {0, 255, 191}, // 120
    {127, 255, 223}, {0, 204, 153},   {102, 204, 178},
    {0, 153, 114},   {76, 153, 133}, // 125
    {0, 127, 95},    {63, 127, 111},  {0, 76, 57},
    {38, 76, 66},    {0, 255, 255}, // 130
    {127, 255, 255}, {0, 204, 204},   {102, 204, 204},
    {0, 153, 153},   {76, 153, 153}, // 135
    {0, 127, 127},   {63, 127, 127},  {0, 76, 76},
    {38, 76, 76},    {0, 191, 255}, // 140
    {127, 223, 255}, {0, 153, 204},   {102, 178, 204},
    {0, 114, 153},   {76, 133, 153}, // 145
    {0, 95, 127},    {63, 111, 127},  {0, 57, 76},
    {38, 66, 76},    {0, 127, 255}, // 150
    {127, 191, 255}, {0, 102, 204},   {102, 153, 204},
    {0, 76, 153},    {76, 114, 153}, // 155
    {0, 63, 127},    {63, 95, 127},   {0, 38, 76},
    {38, 57, 76},    {0, 66, 255}, // 160
    {127, 159, 255}, {0, 51, 204},    {102, 127, 204},
    {0, 38, 153},    {76, 95, 153}, // 165
    {0, 31, 127},    {63, 79, 127},   {0, 19, 76},
    {38, 47, 76},    {0, 0, 255}, // 170
    {127, 127, 255}, {0, 0, 204},     {102, 102, 204},
    {0, 0, 153},     {76, 76, 153}, // 175
    {0, 0, 127},     {63, 63, 127},   {0, 0, 76},
    {38, 38, 76},    {63, 0, 255}, // 180
    {159, 127, 255}, {50, 0, 204},    {127, 102, 204},
    {38, 0, 153},    {95, 76, 153}, // 185
    {31, 0, 127},    {79, 63, 127},   {19, 0, 76},
    {47, 38, 76},    {127, 0, 255}, // 190
    {191, 127, 255}, {102, 0, 204},   {153, 102, 204},
    {76, 0, 153},    {114, 76, 153}, // 195
    {63, 0, 127},    {95, 63, 127},   {38, 0, 76},
    {57, 38, 76},    {191, 0, 255}, // 200
    {223, 127, 255}, {153, 0, 204},   {178, 102, 204},
    {114, 0, 153},   {133, 76, 153}, // 205
    {95, 0, 127},    {111, 63, 127},  {57, 0, 76},
    {66, 38, 76},    {255, 0, 255}, // 210
    {255, 127, 255}, {204, 0, 204},   {204, 102, 204},
    {153, 0, 153},   {153, 76, 153}, // 215
    {127, 0, 127},   {127, 63, 127},  {76, 0, 76},
    {76, 38, 76},    {255, 0, 191}, // 220
    {255, 127, 223}, {204, 0, 153},   {204, 102, 178},
    {153, 0, 114},   {153, 76, 133}, // 225
    {127, 0, 95},    {127, 63, 11},   {76, 0, 57},
    {76, 38, 66},    {255, 0, 127}, // 230
    {255, 127, 191}, {204, 0, 102},   {204, 102, 153},
    {153, 0, 76},    {153, 76, 114}, // 235
    {127, 0, 63},    {127, 63, 95},   {76, 0, 38},
    {76, 38, 57},    {255, 0, 63}, // 240
    {255, 127, 159}, {204, 0, 51},    {204, 102, 127},
    {153, 0, 38},    {153, 76, 95}, // 245
    {127, 0, 31},    {127, 63, 79},   {76, 0, 19},
    {76, 38, 47},    {51, 51, 51}, // 250
    {91, 91, 91},    {132, 132, 132}, {173, 173, 173},
    {214, 214, 214}, {255, 255, 255} // 255
};

} // namespace DRW


#endif // LIBDXFRW_DRW_OBJECTS_PART_4_H
#endif
