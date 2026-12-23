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

#ifndef LIBDWGR_H
#define LIBDWGR_H

// X11's object-like None macro must not alter public enum definitions.
// Save it locally; callers retain their exact macro after this header.
// Use NoBinding/NoAddressSpace instead of the legacy None enumerators when
// that caller macro is active.
#if defined(None)
# if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#  pragma push_macro("None")
#  undef None
#  define LIBDXFRW_LIBDWGR_RESTORE_NONE
# else
#  error "libdxfrw requires push_macro/pop_macro support with a caller None macro"
# endif
#endif

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <string>
#include <memory>
#include <set>
#include <unordered_map>
#include <vector>
//#include <deque>
#include "drw_entities.h"
#include "drw_objects.h"
#include "drw_classes.h"
#include "drw_interface.h"
#include "intern/dwgutil.h"

#define LIBDXFRW_HAS_DWG_MATERIAL_SOURCE_INSPECTOR 1
#define LIBDXFRW_HAS_DWG_MATERIAL_SOURCE_STATE_INSPECTOR 1
#define LIBDXFRW_HAS_DWG_MATERIAL_ROOT_SOURCE_INSPECTOR 1
#define LIBDXFRW_HAS_DWG_AC1024_LAYER_MATERIAL_INSPECTOR 1
#define LIBDXFRW_HAS_DWG_AC1024_PLOTSTYLE_SOURCE_INSPECTOR 1

/** Check a bounded AC1024 Normal plot-style dictionary or placeholder
 * source frame, including its owner and reactor handle roles. The caller
 * must independently bind class, source publication and graph identities;
 * this inspection does not authorize output. */
bool drwInspectDwgAc1024PlotStyleSourceFrame(const DRW_UnsupportedObject& raw,
                                             bool dictionary, std::uint32_t owner,
                                             std::uint32_t placeholder) noexcept;

/** Inspect the bounded AC1024/AC1027 MATERIAL source frame's identity,
 * common-object framing and owner/reactor handles against the typed callback.
 * This does not validate all MATERIAL body semantics or authorize output. */
bool drwInspectDwgMaterialSourceFrame(const DRW_UnsupportedObject& raw,
                                      const DRW_Material& typed,
                                      DRW::Version version) noexcept;
/** Reparse a selected source frame and compare its modeled MATERIAL state.
 * This does not establish dictionary closure or authorize output. */
bool drwInspectDwgMaterialSourceState(const DRW_UnsupportedObject& raw,
                                      const DRW_Material& typed,
                                      DRW::Version version) noexcept;
/** Inspect the selected three-entry ACAD_MATERIAL dictionary source frame.
 * The caller must independently bind the root and target objects. */
bool drwInspectDwgMaterialDictionarySourceFrame(const DRW_UnsupportedObject& raw,
                                                const DRW_Dictionary& typed,
                                                std::uint32_t root,
                                                DRW::Version version) noexcept;
/** Inspect a bounded AC1024 root dictionary's complete string and handle
 * streams, including its ACAD_MATERIAL edge. Targets require separate proof. */
bool drwInspectDwgMaterialRootSourceFrame(const DRW_UnsupportedObject& raw,
                                         const DRW_Dictionary& typed,
                                         std::uint32_t materialDictionary,
                                         DRW::Version version) noexcept;
/** Reparse one bounded AC1024 LAYER frame and verify its material hard-pointer
 * field and source span against the typed record. Frame provenance, remaining
 * layer fields and the target object still require separate validation. */
bool drwInspectDwgAc1024LayerMaterialSource(const DRW_UnsupportedObject& raw,
                                            const DRW_Layer& typed,
                                            std::uint32_t material) noexcept;

class dwgReader;
class dwgBuffer;
class dwgWriter;
class dwgWriter15;
class DwgCompoundWriteTestAccess;
class DwgWriteFailureTestAccess;
class DwgReadObservationTestAccess;
class DwgTemplateTestAccess;

/// Closed identity for a typed OBJECTS writer that can carry the AC1027+
/// DataStorage presence bit.  The identity is deliberately separate from a
/// DWG class ordinal: class ordinals can be remapped when two producer
/// classes collide in one output file.
enum class DwgDataStorageWriterBinding : std::uint8_t {
    None,
    NoBinding = None,
    MLeaderStyle,
    TableStyle,
    Material,
    LightList,
    Group,
    Dictionary,
    XRecord,
    Layout,
    MLineStyle,
    AcDbPlaceholder,
    RasterVariables,
    WipeoutVariables,
    GeoData,
    SpatialFilter,
    Scale,
    IDBuffer,
    LayerIndex,
    SpatialIndex,
    DictionaryVar,
    DictionaryWithDefault,
    SortEntsTable,
    FieldList,
    Field,
    UnderlayPdf,
    UnderlayDgn,
    UnderlayDwf,
    PointCloudDefinition,
    PointCloudDefinitionEx,
    PointCloudDefinitionReactor,
    PointCloudDefinitionReactorEx,
    NavisworksModelDefinition,
    PointCloudColorMap,
    DbColor,
    DimensionAssociation,
    EvaluationGraph,
    TvDeviceProperties,
    VxControl,
    VxTableRecord
};

enum class DwgDataStorageWriterPhase : std::uint8_t {
    Objects,
    Section
};

/// Severity of a DWG integrity observation. Structural observations are
/// failures; checksum and explicitly tolerated reference observations remain
/// warnings for compatibility with existing third-party files. A warning
/// does not certify complete semantic/object-graph coverage.
enum class DwgIntegritySeverity : std::uint8_t {
    Error,
    Warning
};

/// Address space for an optional diagnostic offset. A decoded offset is not a
/// file offset; keeping the distinction explicit prevents callers from
/// seeking to a buffer-local position in the source DWG.
enum class DwgIntegrityAddressSpace : std::uint8_t {
    None,
    NoAddressSpace = None,
    PhysicalFile,
    DecodedBuffer
};

/// Parser phase in which an integrity observation was made.
enum class DwgIntegrityPhase : std::uint8_t {
    Metadata,
    FileHeader,
    PageMap,
    SectionMap,
    DataPage,
    ObjectMap,
    ObjectFrame,
    SectionParser
};

/// Stable categories used by the DWG integrity diagnostics API.
enum class DwgIntegrityCheckKind : std::uint8_t {
    FileHeaderCrc,
    ClassesCrc,
    SystemPageCrc,
    SystemPageUncompressedCrc,
    SystemPageChecksum,
    DataPageCrc,
    DataPageChecksum,
    PageMapReference,
    SectionPageReference,
    PageRange,
    PageGeometry,
    ReedSolomonDecode,
    Decompression,
    ObjectMapProgress,
    ObjectMapCrc,
    ObjectMapDuplicateOffset,
    ObjectFrameBounds,
    FrameLedgerTransition,
    // LibreCAD's bundled codec already assigns 18..20 to the three
    // recovery categories below. Keep those values and use the otherwise
    // unused 27..29 for these new template observations.
    TemplateMissing = 27,
    TemplateMalformed = 28,
    TemplateDescriptionUnsupported = 29,
    HeaderSectionBounds = 21,
    HeaderSectionSentinel,
    HeaderSectionCrc,
    HeaderSectionCompatibility,
    HeaderSectionUnclaimedData,
    NamedObjectDictionaryReference,
    /// BLOCK_CONTROL lists a BLOCK_RECORD handle that is absent from the
    /// object map. Ordinary erased entries are skipped and reported; model
    /// and paper space phantom entries remain structural failures.
    TableControlDanglingHandle = 18,
    /// An entity belongs to a BLOCK_RECORD that is absent from the drawing.
    /// The entity is rejected and reported as an orphan during recovery.
    EntityOwnerRecordMissing,
    /// An INSERT references an erased BLOCK_RECORD listed by BLOCK_CONTROL.
    /// The reference cannot be delivered without silently changing meaning.
    EntityBlockRecordErased,
    HeaderCurrentLayerReference = 30,
    HeaderCurrentTextStyleReference,
    HeaderCurrentLineTypeReference,
    HeaderCurrentDimensionStyleReference,
    /// A non-null entity layer handle does not resolve to a LAYER record.
    EntityLayerReference,
    /// A non-null explicit entity linetype handle does not resolve to LTYPE.
    EntityLineTypeReference,
    /// A non-null LAYER linetype handle does not resolve to LTYPE.
    LayerLineTypeReference,
    /// An entity LAYER handle does not use a hard-pointer source role.
    EntityLayerHandleRole,
    /// An explicit entity LTYPE handle does not use a hard-pointer source role.
    EntityLineTypeHandleRole,
    /// A LAYER LTYPE handle does not use a hard-pointer source role.
    LayerLineTypeHandleRole,
    /// A non-null table-control member does not use its required source role.
    TableControlHandleRole,
    /// A declared table-control slot has no referenced table-record target.
    TableControlNullMember,
    /// A legacy AC1021 BLOCK_HEADER-to-BLOCK handle uses a soft pointer where
    /// the ODA role is hard ownership. It is retained for tolerant reading but
    /// remains a strict-output integrity error.
    BlockRecordBodyHandleRole,
    /// A bounded historical table-control object contains data bits after its
    /// understood count/flags. The read is retained for compatibility, while
    /// strict output remains refused until those bits have a source profile.
    TableControlUnclaimedData,
    /// Non-null HEADER DIMTXSTY does not resolve to its source STYLE record.
    HeaderDimensionTextStyleReference,
    /// A HEADER dimension arrow handle has an invalid role or target.
    HeaderDimensionArrowBlockReference,
    /// A HEADER dimension linetype handle has an invalid role or target.
    HeaderDimensionLineTypeReference,
    /// A HEADER UCS handle has an invalid role or target.
    HeaderUcsReference,
    /// HEADER CMLSTYLE has an invalid or ambiguous MLINESTYLE reference.
    HeaderCurrentMLineStyleReference,
    /// A table record's parent does not match the control listing that record.
    TableControlOwnerReference,
    /// A selected MINSERT's block target does not resolve to a BLOCK_RECORD.
    MInsertBlockRecordReference,
    /// A selected MINSERT's block reference is not a hard pointer.
    MInsertBlockRecordHandleRole,
    /// A selected LINEAR DIMENSION's picture-block reference is not a hard pointer.
    DimensionBlockRecordHandleRole,
    /// A selected AC1024 TEXT STYLE hard pointer has no matching STYLE record.
    TextStyleReference,
    /// A selected AC1024 LINE EED APPID reference has no matching APPID.
    LineEedAppIdReference
};

/// Version of the field and enum contract carried by DwgIntegrityDiagnostic.
/// Increment this when a field changes meaning or an enum value is removed;
/// adding a new optional diagnostic category is otherwise backward-compatible.
constexpr std::uint16_t DwgIntegrityDiagnosticSchemaVersion = 1;

/// Location-bearing evidence from one DWG structural or checksum check.
/// Optional fields use explicit presence flags because zero is meaningful for
/// file offsets, expected values, and null handles in the file format.
struct DwgIntegrityDiagnostic {
    static constexpr std::uint16_t schemaVersion =
        DwgIntegrityDiagnosticSchemaVersion;
    DRW::Version version {DRW::UNKNOWNV};
    DwgIntegritySeverity severity {DwgIntegritySeverity::Error};
    DwgIntegrityAddressSpace offsetSpace {DwgIntegrityAddressSpace::None};
    DwgIntegrityPhase phase {DwgIntegrityPhase::FileHeader};
    DwgIntegrityCheckKind kind {DwgIntegrityCheckKind::PageRange};
    /// Logical section identity from secEnum::DWGSection, when known.
    std::int32_t logicalSectionId {-1};
    /// File-local descriptor ordinal from dwgSectionInfo::Id, when known.
    std::int32_t sectionDescriptorId {-1};
    std::string sectionName;
    std::uint64_t pageId {0};
    std::uint64_t fileOffset {0};
    std::uint32_t logicalHandle {0};
    std::uint64_t expected {0};
    std::uint64_t observed {0};
    bool hasPageId {false};
    bool hasFileOffset {false};
    bool hasLogicalHandle {false};
    bool hasExpected {false};
    bool hasObserved {false};
};

/// Reporting limits, not DWG format limits. Prefixes are arbitrary source
/// bytes, not necessarily complete UTF-8 strings or unique class identities.
constexpr std::size_t DwgReadObservationMaxRows = 16;
constexpr std::size_t DwgReadObservationMaxNameBytes = 64;

struct DwgReadBytePrefix {
    std::array<std::uint8_t, DwgReadObservationMaxNameBytes> bytes{};
    std::size_t length{0};
    std::size_t sourceBytes{0};
    bool truncated() const noexcept { return length != sourceBytes; }
};

struct DwgReadNamedObservation {
    DwgReadBytePrefix name;
    std::size_t instances{0};
};

/// The lexical first full source keys are selected before prefix copying.
/// Instance counts in different summaries may describe the same record.
struct DwgReadNamedObservations {
    std::array<DwgReadNamedObservation, DwgReadObservationMaxRows> rows{};
    std::size_t retained{0};
    std::size_t sourceNames{0};
    std::size_t instances{0};
    std::size_t omittedNames{0};
    std::size_t omittedInstances{0};
    std::size_t truncatedRetainedNames{0};
    /// Excluded names plus suffix bytes of retained prefixes, once per key.
    std::size_t omittedNameBytes{0};
    bool aggregateSaturated{false};
};

/// Allocation-free projection of an integrity row. Presence flags, version
/// and address space retain their original diagnostic meanings.
struct DwgReadIntegrityObservation {
    DRW::Version version{DRW::UNKNOWNV};
    DwgIntegritySeverity severity{DwgIntegritySeverity::Error};
    DwgIntegrityAddressSpace offsetSpace{DwgIntegrityAddressSpace::None};
    DwgIntegrityPhase phase{DwgIntegrityPhase::FileHeader};
    DwgIntegrityCheckKind kind{DwgIntegrityCheckKind::PageRange};
    std::int32_t logicalSectionId{-1};
    std::int32_t sectionDescriptorId{-1};
    DwgReadBytePrefix sectionName;
    std::uint64_t pageId{0};
    std::uint64_t fileOffset{0};
    std::uint32_t logicalHandle{0};
    std::uint64_t expected{0};
    std::uint64_t observed{0};
    bool hasPageId{false};
    bool hasFileOffset{false};
    bool hasLogicalHandle{false};
    bool hasExpected{false};
    bool hasObserved{false};
};

struct DwgReadIntegrityObservations {
    std::array<DwgReadIntegrityObservation, DwgReadObservationMaxRows> rows{};
    std::size_t retained{0};
    std::size_t sourceRecorded{0};
    std::size_t extractionOmitted{0};
    /// Upstream reports this count; diagnostic-construction failures may not
    /// be counted, so it is lower-bound evidence, not a complete loss total.
    std::size_t reportedUpstreamDropped{0};
    std::size_t truncatedRetainedNames{0};
    std::size_t omittedNameBytes{0};
    bool aggregateSaturated{false};
};

/// Unique HANDLE-map frame dispositions, not semantic decode counts. A
/// published opaque frame can still have unmodeled fields or be discarded by
/// a consumer. Status NotAvailable leaves the source denominator unknown.
struct DwgReadFrameObservations {
    DRW_DwgFrameCoverageStatus status{DRW_DwgFrameCoverageStatus::NotAvailable};
    std::size_t sourceFrames{0};
    std::array<std::size_t, 7> dispositions{};
    std::size_t unrecognizedDispositions{0};
};

/// Named observations are not disjoint record populations. Never sum skipped
/// categories, parse failures, opaque callbacks or frame dispositions into a
/// unique semantic-loss count. Zero observations do not prove completeness.
struct DwgReadObservations {
    std::size_t entityParseFailures{0};
    std::size_t objectParseFailures{0};
    std::size_t classesCrcMismatch{0};
    std::size_t reader21CrcMismatch{0};
    std::size_t reader18HeaderCrcMismatch{0};
    std::size_t dataStorageLinkFailures{0};
    std::size_t dataStorageOrphanRecords{0};
    std::size_t decodedProxyPrimitives{0};
    DwgReadNamedObservations skippedCustomClasses;
    DwgReadNamedObservations skippedUnsupportedObjects;
    DwgReadIntegrityObservations integrity;
    DwgReadFrameObservations frames;
};

/// Executable capability metadata for one low-level typed writer.  A zero
/// class number means that the writer allocates/remaps the file-local ordinal.
struct DwgDataStorageWriterCapability {
    DwgDataStorageWriterBinding binding {
        DwgDataStorageWriterBinding::None};
    DwgDataStorageWriterOperation operation {
        DwgDataStorageWriterOperation::None};
    const char* family {""};
    const char* className {""};
    const char* recordName {""};
    std::uint16_t classNumber {0};
    std::uint16_t fixedObjectType {0};
    DRW::Version minVersion {DRW::UNKNOWNV};
    DRW::Version maxVersion {DRW::UNKNOWNV};
    DwgDataStorageWriterPhase phase {DwgDataStorageWriterPhase::Objects};
    bool requiresClass {false};
    bool acceptsPresenceBit {false};
};

/// Return the low-level capability for a binding, or false for None.
bool getDwgDataStorageWriterCapability(
    DwgDataStorageWriterBinding binding,
    DwgDataStorageWriterCapability& capability);

/// Copy the complete executable capability inventory used by DWG admission.
/// The result is empty when no capabilities are compiled in.
bool getDwgDataStorageWriterCapabilities(
    std::vector<DwgDataStorageWriterCapability>& capabilities);

/// Resolve an exact family/class/record identity to a low-level binding.
/// Unknown or unsupported identities return None.
DwgDataStorageWriterBinding findDwgDataStorageWriterBinding(
    const char* family, const char* className, const char* recordName);

/// Public DWG read/write API.  Renamed from `class dwgR` (read-only)
/// to `class dwgRW` (read + write) on 2026-05-14 to mirror the
/// combined `class dxfRW` for DXF.
/// One file preview directory entry. Code 1 is the preview header; other
/// codes retain their original image or vendor payload without interpretation.
struct DRW_DwgPreviewChunk {
    std::uint8_t code = 0u;
    std::vector<std::uint8_t> data;
};

class dwgRW {
public:
    explicit dwgRW(const char* name);
    ~dwgRW();
    /// Whole-document read/readBuffer/write/getPreview/testReader operations
    /// are not reentrant on one instance. A nested call returns false without
    /// changing the active operation's error, diagnostic or destination. Use
    /// another facade for nested work. Getters, record writers, registration
    /// and DataStorage hooks retain their existing phase contracts. This is
    /// not a thread-safety guarantee. Binary consumers must rebuild against
    /// the updated headers; the private admission state changes object layout.
    //read: return true if all ok
    LIBDXFRW_NODISCARD bool read(DRW_Interface *interface_, bool ext);
    LIBDXFRW_NODISCARD bool readBuffer(const std::uint8_t *data, std::uint64_t size,
                    DRW_Interface *interface_, bool ext);

    /**
     * Set the aggregate object-map entry ceiling for each subsequent DWG
     * read. The default is a resource limit of one million entries, not a
     * DWG semantic maximum; set zero to reject the first entry or raise it
     * explicitly for intentionally larger inputs.
     */
    void setDwgReadObjectBudget(std::size_t maxObjects) noexcept {
        m_dwgReadObjectBudget = maxObjects;
    }
    /// Select the byte order for resolving DWG EED layer names on subsequent
    /// reads. Default preserves the historical LibreDWG-compatible behavior.
    /// Choose BigEndian only for inputs whose producer profile is known.
    /// Missing and over-32-bit targets stay unresolved; raw bytes are retained.
    bool setDwgEedLayerByteOrder(DRW::DwgEedLayerByteOrder order) noexcept {
        if (order != DRW::DwgEedLayerByteOrder::LegacyLittleEndian
            && order != DRW::DwgEedLayerByteOrder::BigEndian) return false;
        m_dwgEedLayerByteOrder = order;
        return true;
    }
    DRW::DwgEedLayerByteOrder dwgEedLayerByteOrder() const noexcept {
        return m_dwgEedLayerByteOrder;
    }

    /** Return the aggregate object-map ceiling used by subsequent DWG reads. */
    std::size_t dwgReadObjectBudget() const noexcept {
        return m_dwgReadObjectBudget;
    }

    /// Choose the DWG EED layer-byte encoding for subsequent writes. The
    /// big-endian output profile is currently admitted only for AC1015.
    /// Unchanged unresolved raw layer bytes retain their original encoding.
    bool setDwgWriteEedLayerByteOrder(DRW::DwgEedLayerByteOrder order) noexcept {
        if (order != DRW::DwgEedLayerByteOrder::LegacyLittleEndian
            && order != DRW::DwgEedLayerByteOrder::BigEndian) return false;
        m_dwgWriteEedLayerByteOrder = order;
        return true;
    }
    DRW::DwgEedLayerByteOrder dwgWriteEedLayerByteOrder() const noexcept {
        return m_dwgWriteEedLayerByteOrder;
    }

    /// Write the in-memory model (driven via DRW_Interface callbacks)
    /// out to the file named at construction.
    /// The `bin` parameter is ignored — DWG is always binary — but
    /// kept for API symmetry with `dxfRW::write`.  Returns true on
    /// success, false on error; error code accessible via `getError()`.
    LIBDXFRW_NODISCARD bool write(DRW_Interface *interface_, DRW::Version ver, bool bin);

    struct WriteSkipCounters {
        std::size_t entityWrites { 0 };
        std::size_t tableRecordWrites { 0 };
        std::size_t objectWrites { 0 };
        std::size_t classRegistrations { 0 };
        std::size_t rawObjectWrites { 0 };
        std::size_t rawSectionWrites { 0 };
        std::size_t blockDefinitions { 0 };

        std::size_t total() const {
            return entityWrites + tableRecordWrites + objectWrites
                + classRegistrations + rawObjectWrites + rawSectionWrites
                + blockDefinitions;
        }
    };
    WriteSkipCounters getWriteSkipCounters() const { return m_writeSkipCounters; }
    /// Compatibility with LibreCAD's bundled writer. DWG omissions are
    /// summarized by getWriteSkipCounters(); per-record names are not kept.
    const std::map<std::string, std::size_t>& leftOut() const {
        static const std::map<std::string, std::size_t> empty;
        return empty;
    }
    /// Mark the current callback-driven write as incomplete. Ordinary
    /// per-record false returns remain recoverable skips; callers use this
    /// latch when a required phase item could not be emitted.
    void markDwgWriteFailure() noexcept { m_requiredWriteFailure = true; }
    bool hasDwgWriteFailure() const noexcept { return m_requiredWriteFailure; }
    /// Number of entity frames successfully encoded since the last write.
    /// This is used by higher-level filters to distinguish a prepared entity
    /// from one that was actually committed to the object stream.
    std::size_t getSuccessfulEntityWriteCount() const {
        return m_successfulEntityWrites;
    }

    /// Copy the handles emitted by the completed deferred DWG table phase.
    /// Returns false until the writer has completed writeDwgObjects().
    bool getEmittedDwgTableRecordHandles(
        std::vector<std::uint32_t>& handles) const;

    /// Copy the handles emitted by the completed deferred DWG table-control
    /// phase. Returns false until the writer has completed writeDwgObjects().
    bool getEmittedDwgTableControlHandles(
        std::vector<std::uint32_t>& handles) const;

    /// Register one source-independent child of the physical Named Objects
    /// Dictionary. Registration closes when the deferred OBJECTS phase starts.
    /// A rejected registration latches this write as incomplete.
    bool registerDwgNamedObjectDictionaryEntry(
        const std::string& name, std::uint32_t childHandle);

    /// Register one GROUP dictionary key and its exact GROUP object handle.
    /// The key is emitted inside ACAD_GROUP, never directly in the NOD.
    bool registerDwgGroupDictionaryEntry(
        const std::string& name, std::uint32_t groupHandle);

    /// Copy the physical Named Objects Dictionary receipt after the deferred
    /// OBJECTS-table phase has committed.
    bool getEmittedDwgNamedObjectDictionaryEntries(
        std::vector<DRW::DwgNamedObjectDictionaryEntry>& entries) const;

    /// Copy the completed deferred BLOCK_CONTROL/BLOCK_RECORD result.
    /// Returns false until the structural block phase has succeeded.
    bool getEmittedDwgBlockWriteResult(
        DRW::DwgBlockWriteResult& result) const;

    /// Handle of the last successful top-level entity write. Compound writes
    /// publish their parent handle; failed attempts publish zero.
    std::uint32_t getLastSuccessfulEntityHandle() const {
        return m_lastSuccessfulEntityHandle;
    }

    /// Copy handle tokens from the most recently committed DWG object frame.
    /// The result is valid while the write callback is processing that frame.
    bool getLastDwgObjectHandleOccurrences(
        std::vector<DRW::DwgObjectHandleOccurrence>& occurrences) const;

    /// Copy the physical layout and handle tokens from the most recently
    /// committed DWG object frame.
    bool getLastDwgObjectFrame(DRW::DwgObjectFrameReceipt& frame) const;

    /// Copy ordered frame evidence for the most recently committed compound
    /// entity write. Other writes and any rollback clear it.
    bool getLastDwgCompoundEntityWriteReceipt(
        DRW::DwgCompoundEntityWriteReceipt& receipt) const;

    /// Bind the next low-level object frame to a filter admission. The
    /// writer consumes this binding when it begins the next object.
    bool setDwgObjectFrameProvenance(
        std::uint16_t classNumber, std::uint16_t writerOperation,
        std::uint64_t admissionToken);

    /// Resolve the writer-local class ordinal after class admission. A zero
    /// fallback is returned when the class is not registered.
    std::uint16_t getDwgTypedClassNumber(
        const char* className, const char* recordName,
        std::uint16_t fallback = 0) const;

    /// Resolve the writer-local class ordinal admitted for an output handle.
    /// Returns false when the handle has no class-backed OBJECTS instance.
    bool getDwgClassInstanceClass(std::uint32_t handle,
                                  std::uint16_t& classNumber) const;

    /// Return whether the frozen writer class table contains this ordinal.
    /// Fixed entity types are not class-backed and therefore return false.
    bool hasDwgClassDefinition(std::uint16_t classNumber) const;

    /// Clear a frame binding when the next operation is not an admitted
    /// DataStorage carrier or when the planned write is abandoned.
    void clearDwgObjectFrameProvenance();

    /// Roll back the most recent top-level entity or compound-entity write.
    /// The checkpoint is retained until the next write so a higher-level
    /// filter can reject a frame after validating its references without
    /// leaving serialized bytes or writer ledgers behind.
    /// If restoreCallerState is true, restore caller-owned fields captured by
    /// the write. Filter callbacks pass false because their temporary DRW
    /// records may already be out of scope when reference validation rejects
    /// the frame.
    bool rollbackLastDwgObjectWrite(bool restoreCallerState = true);

    /// Begin an opaque LIFO transaction for one or more DWG writes. The
    /// returned token is valid only on this writer and must be committed or
    /// rolled back before its parent scope. Allocator reservations remain
    /// monotonic; all serialized and completion ledgers are transactional.
    /// If suppressFailureCounters is true, failures recorded inside this
    /// speculative scope are discarded when the scope is rolled back.
    /// trackCallerMutations enables restoration of caller-owned DRW records
    /// when this explicit scope is rolled back. Tracked records must remain
    /// alive until commit/rollback; leave it false for callback-local records.
    /// includeAdmissionState includes deferred table vectors and name maps;
    /// filter-internal per-object scopes may pass false to retain the compact
    /// frame checkpoint because table admission is already complete.
    std::uint64_t beginDwgWriteTransaction(
        bool suppressFailureCounters = false,
        bool trackCallerMutations = false,
        bool includeAdmissionState = true);

    /// Commit the most recently opened explicit DWG transaction.
    bool commitDwgWriteTransaction(std::uint64_t token);

    /// Roll back the most recently opened explicit DWG transaction.
    bool rollbackDwgWriteTransaction(std::uint64_t token);

    /// Per-entity write API — invoked from the caller's `writeEntities`
    /// iface callback.  Each method allocates a handle, populates the
    /// entity's `handle` + `layerH.ref` fields, encodes the entity to
    /// the object stream, and records the `(handle, offset)` pair so
    /// the HANDLES section emit later finds it.  Returns true on
    /// success.  Layer-by-name resolution lands in Phase 4d; for now
    /// every entity is placed on layer "0" (handle 0x12).
    bool writePoint(DRW_Point *ent);
    bool writeLine(DRW_Line *ent);
    bool write3DLine(DRW_3DLine *ent);
    bool writeCircle(DRW_Circle *ent);
    bool writeArc(DRW_Arc *ent);
    bool writeEllipse(DRW_Ellipse *ent);
    bool writeText(DRW_Text *ent);
    bool writeRText(DRW_RText *ent);
    bool writeArcAlignedText(DRW_ArcAlignedText *ent);
    bool writeLWPolyline(DRW_LWPolyline *ent);
    bool writeRay(DRW_Ray *ent);
    bool writeXline(DRW_Xline *ent);
    bool writeTrace(DRW_Trace *ent);
    bool writeSolid(DRW_Solid *ent);
    bool write3dface(DRW_3Dface *ent);
    bool writeInsert(DRW_Insert *ent);
    bool writeTable(DRW_Table *ent);
    /// Register the AC1018 AcDbTable entity class before DWG class-manifest
    /// freeze. Call from DRW_Interface::writeDwgClasses() for each TABLE that
    /// will be emitted by writeTable(). The TABLE body remains fail-closed
    /// unless its *T block and TABLESTYLE graph close at finalization.
    bool registerTableEntityClass(DRW_Table *table);
    bool writeMText(DRW_MText *ent);
    bool writeSpline(DRW_Spline *ent);
    bool writeHelix(DRW_Helix *ent);
    bool writeAttrib(DRW_Attrib *ent);
    bool writeAttdef(DRW_Attdef *ent);
    bool writeHatch(DRW_Hatch *ent);
    bool writeMPolygon(DRW_MPolygon *ent);
    bool writeDimension(DRW_Dimension *ent);
    bool writeTolerance(DRW_Tolerance *ent);
    bool writeLight(DRW_Light *ent);
    bool writeCamera(DRW_Camera *ent);
    bool writeGeoPositionMarker(DRW_GeoPositionMarker *ent);
    bool writeSectionObject(DRW_SectionObject *ent);
    bool writeMLine(DRW_MLine *ent);
    bool writeUnderlay(DRW_Underlay *ent);
    bool writePolyline(DRW_Polyline *ent);
    bool writeLeader(DRW_Leader *ent);
    bool writeMLeader(DRW_MLeader *ent);
    bool writeViewport(DRW_Viewport *ent);
    bool writeShape(DRW_Shape *ent);
    bool writeOle2Frame(DRW_Ole2Frame *ent);
    bool writeOleFrame(DRW_OleFrame *ent);
    bool writeMesh(DRW_Mesh *ent);
    bool writeWipeout(DRW_Wipeout *ent);
    /// Write IMAGE entity. When `fileName` is non-null, also emits IMAGEDEF
    /// (+ IMAGEDEF_REACTOR) and fills `ent->ref` / reactor handles. An
    /// optional templates supply preserved IMAGEDEF and IMAGEDEF_REACTOR
    /// metadata. The reactor is rebound to the emitted IMAGE entity.
    bool writeImage(DRW_Image *ent, const std::string *fileName = nullptr,
                    const DRW_ImageDef *definition = nullptr,
                    const DRW_ImageDefinitionReactor *reactorDefinition = nullptr);
    bool writeImageDef(DRW_ImageDef *object);
    bool writeImageDefinitionReactor(DRW_ImageDefinitionReactor *object);
    bool registerPointCloudDefObjectClass(DRW_PointCloudDef *object);
    bool writePointCloudDef(DRW_PointCloudDef *object);
    bool registerNavisworksModelDefObjectClass(DRW_NavisworksModelDef *object);
    bool writeNavisworksModelDef(DRW_NavisworksModelDef *object);
    bool registerPointCloudColorMapObjectClass(DRW_PointCloudColorMap *object);
    bool writePointCloudColorMap(DRW_PointCloudColorMap *object);
    bool writePointCloud(DRW_PointCloud *ent);
    bool writePointCloudEx(DRW_PointCloudEx *ent);
    bool writeNavisworksModel(DRW_NavisworksModel *ent);
    bool writeSurface(DRW_Surface *ent);
    bool registerSurfaceEntityClass(DRW_Surface *ent);
    bool registerDwgEntityClassInstance(std::uint16_t classNumber,
                                        std::uint32_t handle);

    /// Define a user-block and return its BLOCK_RECORD handle. Use the
    /// balanced beginBlockContent()/endBlockContent() scope from
    /// `writeBlocks()` to write its owned entities. INSERT names are resolved
    /// against the set of registered user blocks during encoding.
    std::uint32_t defineBlock(const std::string& name, const DRW_Coord& basePoint,
                        int insUnits = 0);

    /// Define a user block while retaining representable BLOCK_RECORD
    /// metadata, including DWG XREF fields. This is additive to the legacy
    /// overload; unsupported metadata is rejected by the concrete writer.
    std::uint32_t defineBlock(const DRW_Block_Record& record);

    bool beginBlockContent(std::uint32_t blockRecordHandle);
    bool endBlockContent();

    /// Reserve a preserved source handle BEFORE write() so it can never be
    /// minted by defineBlock()/next() during the write.  The caller (filter)
    /// uses this for fixed-type OBJECTS (DICTIONARY/XRECORD/GROUP/LAYOUT/
    /// ACDBPLACEHOLDER/MLINESTYLE) and raw objects that carry a low source
    /// handle: without it, a block-record handle minted by defineBlock can
    /// collide with such an object's preserved handle → duplicate object-map
    /// entry → writeDwgHandles() fails → BAD_OPEN aborts the whole save.
    /// Reserved handles are seeded into the writer at the top of write()
    /// (before writeBlocks); calling this is a no-op once write() has run.
    /// Mirrors `dxfRW::reserveHandle`; returns false and latches the writer if
    /// the reservation cannot be recorded. (write-review P3 #1)
    bool reserveHandle(std::uint32_t h) {
        if (h == (std::numeric_limits<std::uint32_t>::max)()) {
            m_handleReservationFailed = true;
            return false;
        }
        try {
            m_reservedHandles.insert(h);
            return true;
        } catch (...) {
            m_handleReservationFailed = true;
            return false;
        }
    }

    /// Allocate a collision-free entity handle after caller reservations have
    /// been seeded into the DWG writer.  The filter uses this before entity
    /// emission so OBJECTS references can resolve source handles to the
    /// handles actually written to the file.
    std::uint32_t allocNextHandle();

    /// Table-record registration API — invoked from the iface's writeLTypes/
    /// writeLayers/etc. callbacks.  Each method normalises the name, deduplicates
    /// against standard entries, allocates a handle, and queues the record for
    /// emission in writeDwgObjects().  Returns false if invoked outside write().
    bool addLType(DRW_LType *ent);
    bool addLayer(DRW_Layer *ent);
    bool addTextstyle(DRW_Textstyle *ent);
    bool addUCS(DRW_UCS *ent);
    bool addView(DRW_View *ent);
    bool addVport(DRW_Vport *ent);
    bool addViewportEntityHeader(DRW_ViewportEntityHeader *ent);
    bool addDimstyle(DRW_Dimstyle *ent);
    bool addAppId(DRW_AppId *ent);
    bool writeAcDbPlaceholder(DRW_AcDbPlaceholder *object);
    bool writeVbaProject(DRW_VbaProject *object);
    bool writeDbColor(DRW_DbColor *object);
    bool registerDbColorObjectClass(DRW_DbColor *object);
    bool registerPlotSettingsObjectClass(std::uint32_t handle = 0);
    bool validateDwgClassInstanceCounts() const;
    bool registerDimensionAssociationObjectClass(DRW_DimensionAssociation *object);
    bool writeDimensionAssociation(DRW_DimensionAssociation *object);
    bool registerEvaluationGraphObjectClass(DRW_EvaluationGraph *object);
    bool writeEvaluationGraph(DRW_EvaluationGraph *object);
    bool writeBlockRepresentationData(DRW_BlockRepresentationData *object);
    bool registerSunObjectClass(DRW_Sun *object);
    bool writeSun(DRW_Sun *object);
    bool registerMLeaderStyleObjectClass(DRW_MLeaderStyle *object);
    bool writeMLeaderStyle(DRW_MLeaderStyle *object);
    bool registerTableStyleObjectClass(DRW_TableStyle *object);
    bool writeTableStyle(DRW_TableStyle *object);
    bool registerCellStyleMapObjectClass(DRW_CellStyleMap *object);
    bool writeCellStyleMap(DRW_CellStyleMap *object);
    /// Standalone AC1021 TABLECONTENT only. Register before CLASSES freezes;
    /// the caller supplies the owning dictionary and referenced object graph.
    bool registerTableContentObjectClass(DRW_TableContentObject *object);
    bool writeTableContent(DRW_TableContentObject *object);
    /// Atomically write the AC1021 TABLESTYLE extension-DICTIONARY graph
    /// containing one CELLSTYLEMAP at the canonical round-trip key. The
    /// caller supplies and links all three objects; malformed ownership,
    /// duplicate/dangling map targets, noncanonical keys, and other DWG
    /// versions are refused before any object frame is published.
    bool writeTableStyleCellStyleMapGraph(
        DRW_TableStyle *tableStyle, DRW_Dictionary *extensionDictionary,
        DRW_CellStyleMap *cellStyleMap);
    bool registerMaterialObjectClass(DRW_Material *object);
    bool writeMaterial(DRW_Material *object);
    bool registerLightListObjectClass(DRW_LightList *object);
    bool writeLightList(DRW_LightList *object);
    bool registerBackgroundObjectClass(DRW_Background *object);
    bool writeBackground(DRW_Background *object);
    bool registerSunStudyObjectClass(DRW_SunStudy *object);
    bool writeSunStudy(DRW_SunStudy *object);
    bool registerMotionPathObjectClass(DRW_MotionPath *object);
    bool writeMotionPath(DRW_MotionPath *object);
    bool registerCurvePathObjectClass(DRW_CurvePath *object);
    bool writeCurvePath(DRW_CurvePath *object);
    bool registerPointPathObjectClass(DRW_PointPath *object);
    bool writePointPath(DRW_PointPath *object);
    bool registerObjectPtrObjectClass(DRW_ObjectPtr *object);
    bool writeObjectPtr(DRW_ObjectPtr *object);
    bool registerPartialViewingIndexObjectClass(DRW_PartialViewingIndex *object);
    bool writePartialViewingIndex(DRW_PartialViewingIndex *object);
    bool registerRenderSettingsObjectClass(DRW_RenderSettings *object);
    bool writeRenderSettings(DRW_RenderSettings *object);
    bool registerVisualStyleObjectClass(DRW_VisualStyle *object);
    bool writeVisualStyle(DRW_VisualStyle *object);
    bool writeDictionary(DRW_Dictionary *object);
    bool writeXRecord(DRW_XRecord *object);
    bool writePlotSettings(DRW_PlotSettings *object);
    bool writeLayout(DRW_Layout *object);
    bool writeGroup(DRW_Group *object);
    bool writeMLineStyle(DRW_MLineStyle *object);
    bool registerRasterVariablesObjectClass(DRW_RasterVariables *object);
    bool writeRasterVariables(DRW_RasterVariables *object);
    bool registerWipeoutVariablesObjectClass(DRW_WipeoutVariables *object);
    bool writeWipeoutVariables(DRW_WipeoutVariables *object);
    /// Source-compatible no-op: WIPEOUT is fixed DWG entity type 1109.
    bool registerWipeoutEntityClass();
    bool registerImageDefReactorObjectClass(DRW_ImageDefinitionReactor *object);
    bool registerGeoDataObjectClass(DRW_GeoData *object);
    bool writeGeoData(DRW_GeoData *object);
    bool registerSpatialFilterObjectClass(DRW_SpatialFilter *object);
    bool writeSpatialFilter(DRW_SpatialFilter *object);
    // PR 8d.2a — five small no-storage OBJECTS families.
    bool registerScaleObjectClass(DRW_Scale *object);
    bool writeScale(DRW_Scale *object);
    bool registerIDBufferObjectClass(DRW_IDBuffer *object);
    bool writeIDBuffer(DRW_IDBuffer *object);
    bool registerTableGeometryObjectClass(DRW_TableGeometry *object);
    bool writeTableGeometry(DRW_TableGeometry *object);
    bool registerLayerIndexObjectClass(DRW_LayerIndex *object);
    bool writeLayerIndex(DRW_LayerIndex *object);
    bool registerSpatialIndexObjectClass(DRW_SpatialIndex *object);
    bool writeSpatialIndex(DRW_SpatialIndex *object);
    bool registerDictionaryVarObjectClass(DRW_DictionaryVar *object);
    bool writeDictionaryVar(DRW_DictionaryVar *object);
    // PR 8d.2b — four larger no-storage OBJECTS families.
    bool registerDictionaryWithDefaultObjectClass(DRW_DictionaryWithDefault *object);
    bool writeDictionaryWithDefault(DRW_DictionaryWithDefault *object);
    bool registerSortEntsTableObjectClass(DRW_SortEntsTable *object);
    bool writeSortEntsTable(DRW_SortEntsTable *object);
    bool registerFieldListObjectClass(DRW_FieldList *object);
    bool writeFieldList(DRW_FieldList *object);
    bool registerFieldObjectClass(DRW_Field *object);
    bool writeField(DRW_Field *object);
    bool registerUnderlayDefinitionObjectClass(DRW_UnderlayDefinition *object);
    bool registerUnderlayEntityClass(DRW_Underlay::Kind kind);
    bool registerNavisworksModelEntityClass();
    bool writeUnderlayDefinition(DRW_UnderlayDefinition *object);
    bool registerRawDwgObjectClass(const DRW_UnsupportedObject *object);
    /// Replay validated opaque non-modeler frames. Fixed modeler entities
    /// require the typed-peer overload below.
    bool writeRawDwgObject(DRW_UnsupportedObject *object);
    /// Replay a fixed ACIS modeler frame only when paired with its unchanged
    /// typed entity. AcDs-backed frames and unresolved history links are
    /// refused until their external reference closure can be validated.
    bool writeRawDwgObject(DRW_UnsupportedObject *object,
                           const DRW_ModelerGeometry *typedModeler);
    bool writeRawDwgSection(const DRW_RawDwgSection *section);
    /// Supply a file preview during the DWG write callbacks. Codes 1, 2 and 3
    /// are supported, as is code 6 for R2013 and later. Physical offsets are
    /// rebuilt. Returns false for invalid data or a second call.
    bool writeDwgFilePreview(const std::vector<DRW_DwgPreviewChunk>& chunks);
    bool registerSectionObjectClass(DRW_Section *object);
    bool writeSection(const DRW_Section *section);
    bool registerTvDevicePropertiesObjectClass(DRW_TvDeviceProperties *object);
    bool writeTvDeviceProperties(DRW_TvDeviceProperties *object);
    bool registerVxControlObjectClass(DRW_VxControl *object);
    bool writeVxControl(DRW_VxControl *object);
    bool registerVxTableRecordObjectClass(DRW_VxTableRecord *object);
    bool writeVxTableRecord(DRW_VxTableRecord *object);

    /// Check for a bounded file preview. BLOCK_HEADER previews are separate.
    bool getPreview();
    /// Return directory entries in source order, including the header entry.
    /// On failure the caller's vector is unchanged.
    bool getPreview(std::vector<DRW_DwgPreviewChunk>& chunks);
    /// Read the unencrypted, version-bound SummaryInfo section without reading
    /// the object graph. The destination remains unchanged on failure.
    bool getRawDwgSummaryInfo(DRW_RawDwgSection& section);
    DRW::Version getVersion() const {return version;}

    /// Return whether the active target writer can encode the modern
    /// DataStorage presence bit for the supplied typed binding.
    /// Unknown bindings, unsupported phases, and version-gated writers are
    /// rejected before the filter admits a typed OBJECTS record.
    bool canWriteDwgDataStorageBinding(
        DwgDataStorageWriterBinding binding) const;
    DRW::error getError() const {return error;}
    /// Snapshot the first failure and bounded cleanup evidence from the most
    /// recent read/write operation.  The legacy getError() value remains the
    /// compatibility channel.
    DRW_OperationDiagnostic getLastDiagnostic() const;
    /// The resolved source codepage name (e.g. "ANSI_1252"), captured from the
    /// reader's DWG metadata after a successful read. Empty before any read.
    std::string getCodePage() const { return codePage; }
    /// Raw DWG envelope codepage id, when a codepage field was present in the
    /// source file. A present but unrecognized id is preserved here even when
    /// getCodePage() is empty and the reader used its version-selected fallback.
    std::uint16_t getSourceCodePageId() const noexcept {
        return m_sourceCodePageId;
    }
    /// Distinguish a missing DWG codepage field from an unsupported id.
    bool hasSourceCodePageField() const noexcept {
        return m_hasSourceCodePageField;
    }
    /// True only when the source id maps to a codec the reader recognizes.
    bool hasRecognizedSourceCodePage() const noexcept {
        return m_hasRecognizedSourceCodePage;
    }
    /// Entities whose typed decoding failed or was incomplete during the
    /// load. An incomplete entity may still have a retained raw frame. These
    /// warnings leave the file readable with the surviving typed entities;
    /// surface the count so users know drawing geometry may be missing.
    size_t getEntityParseFailures() const;
    /// Records listed in BLOCK_CONTROL but absent from the DWG object map.
    size_t getDanglingBlockRecords() const;
    /// Entity frames rejected because their owner BLOCK_RECORD was erased.
    size_t getOrphanedEntities() const;
    /// Per-object parseDwg failures accumulated during the OBJECTS-section
    /// load. Like getEntityParseFailures, these are non-fatal warnings — the
    /// file still loads with the surviving objects. Zero on a clean load.
    size_t getObjectParseFailures() const;
    /// CLASSES-section CRC mismatches (warn-only compatibility policy). Zero
    /// CRC fields are treated as absent for legacy writers; non-zero
    /// mismatches are surfaced as a non-fatal diagnostic.
    size_t getClassesCrcMismatch() const;
    /// AC1021 reader21 header, system-page and data-page CRC/checksum mismatches.
    /// These diagnostics do not include structural parse failures.
    size_t getR2007CrcMismatch() const;
    /// Reader18-family encrypted file-header CRC mismatches (AC1018 and the
    /// AC1024/AC1027/AC1032 readers inheriting that path). These are non-fatal
    /// diagnostics; structural section/page failures still fail the read.
    size_t getR2004CrcMismatch() const;
    /// AC1027+ modeler/surface entities that advertised a DataStorage payload
    /// but had no matching handle-keyed record. Non-fatal compatibility data.
    size_t getDataStorageLinkFailures() const;
    /// AC1027+ DataStorage records whose handles have no validated
    /// source-frame entry and are not linked to a parsed modeler/surface
    /// entity. Unbound records with an existing source frame are reported in
    /// DRW_DataStorageSection diagnostics. Non-fatal compatibility data.
    size_t getDataStorageOrphanRecords() const;
    /// Copy the location-bearing integrity observations from the most recent
    /// read. Records are appended in parser encounter order, including
    /// distinct observations for the same page or frame. The vector is a
    /// snapshot after read() returns; while a read is in progress it may expose
    /// the live best-effort prefix. Warnings do not make the read fail;
    /// structural errors do.
    std::vector<DwgIntegrityDiagnostic> getIntegrityDiagnostics() const;
    /// Number of integrity observations omitted after the bounded first-prefix
    /// report was full. The count includes allocation failures while recording
    /// a diagnostic and saturates at size_t max. Legacy aggregate counters
    /// still include omitted observations. A retry starts a fresh snapshot.
    std::size_t getIntegrityDiagnosticsDropped() const;
    /// Vendor-extension custom-class entities (oType >= 500) silently
    /// dropped because libdxfrw has no parser for their proprietary
    /// binary layout — typically AutoCAD Mechanical (AmgStdPart aka
    /// STDPART2D, AcmBomRow, etc.) or other vertical-product classes.
    /// Their geometry, if any, never reaches the renderer.  Keyed by
    /// DXF recName, value is the instance count.  Empty on a stock
    /// AutoCAD file.  Caller can format a user-facing summary.
    std::unordered_map<std::string, size_t> getSkippedCustomClasses() const;
    /// Unsupported OBJECTS-section records encountered during read. Keyed by
    /// DXF recName for custom classes or by fixed type code for fixed objects.
    std::unordered_map<std::string, size_t> getSkippedUnsupportedObjects() const;
    /// Bounded, allocation-free observations from the most recent full read.
    /// During a read this exposes its live best-effort prefix. Existing read
    /// caches survive write()/getPreview(); callers must separately capture
    /// the actual read Boolean, error and source version at read completion.
    /// This adds no whole-map/vector/string copy and leaves legacy getters
    /// unchanged. It does not bound the existing reader's own allocations.
    DwgReadObservations getReadObservations() const noexcept;
    /// Number of render primitives recovered by decoding the cached proxy
    /// graphics of raw-net custom entities (STDPART2D, AEC_*, …). Non-zero
    /// means previously-invisible geometry now renders.
    size_t getDecodedProxyPrimitives() const { return m_decodedProxyPrimitives; }
    /// Layer / linetype names in file storage order — the index space the
    /// proxy-graphics ATTRIBUTE_LAYER/LINETYPE opcodes reference. Exposed for
    /// regression-testing the index→name mapping against the dwgread oracle.
    const std::vector<std::string>& getLayerNameOrder() const { return m_layerNameOrder; }
    const std::vector<std::string>& getLtypeNameOrder() const { return m_ltypeNameOrder; }
bool testReader();
    /** Set process-global debugging. Constructing any DXF/DWG codec resets it
     * to None for compatibility; this is not a per-instance setting. */
    void setDebug(DRW::DebugLevel lvl);

    friend class dwgReader;

private:
    bool getPreviewImpl(std::vector<DRW_DwgPreviewChunk>* chunks);
    friend class DwgBlockRecordXrefWireTestAccess;
    friend class DwgCompoundWriteTestAccess;
    friend class DwgWriteFailureTestAccess;
    friend class DwgReadObservationTestAccess;
    friend class DwgCodePageTestAccess;
    friend class DwgTemplateTestAccess;

    enum class DwgWriteFailurePoint : std::uint8_t {
        AfterFirstDeferredTableRecord = 1,
        AfterFirstBlockRecord = 2,
        BeforeEndBlockFrame = 3,
        AfterEndBlockFrame = 4,
        AfterFirstBlockOwnedEntity = 5,
        AfterEmptyGroupFrame = 7,
        AfterSelectedPlanarLineFrame = 8,
        AfterSelectedLtypeControlFrame = 9,
        AfterSelectedBlockRecordFrame = 10,
    };

    void setDwgWriteFailurePointForTest(DwgWriteFailurePoint point);
    bool writeDwgObjectsForTest();
    bool emitDeferredBlockControlForTest();

    class WholeOperationScope;
    struct DwgWriteTransaction;

    enum class WriteSkipKind {
        Entity,
        TableRecord,
        Object,
        ClassRegistration,
        RawObject,
        RawSection,
        BlockDefinition
    };

    LIBDXFRW_NODISCARD bool openFile(std::ifstream *filestr);
    LIBDXFRW_NODISCARD bool openBuffer(std::unique_ptr<dwgBuffer> buffer);
    LIBDXFRW_NODISCARD bool readInstalledReader();
    void captureReaderDiagnostics(bool readSucceeded);
    void resetReadDiagnostics();
    void resetWriteSkipCounters();
    void clearLastWriteReceipt();
    void beginOperationDiagnostic(DRW::OperationKind kind);
    void recordOperationDiagnostic(DRW::OperationPhase phase,
                                   DRW::OperationCause cause,
                                   const char* code,
                                   const char* message,
                                   std::uint64_t offset = 0,
                                   bool hasOffset = false,
                                   std::uint32_t handle = 0,
                                   bool hasHandle = false,
                                   bool secondary = false);
    void recordOperationDiagnosticForError(DRW::error value);
    LIBDXFRW_NODISCARD bool recordWriteResult(WriteSkipKind kind, bool ok,
                                         bool knownObjectFailure = false);
    LIBDXFRW_NODISCARD bool writeObjectTransaction(
        WriteSkipKind kind, const std::function<bool()>& write,
        bool allowIdempotentNoFrame = false);
    LIBDXFRW_NODISCARD bool writeObjectTransaction(
        WriteSkipKind kind, DRW_TableEntry *mutationTarget,
        const std::function<bool()>& write,
        bool allowIdempotentNoFrame = false);
    LIBDXFRW_NODISCARD bool writeFixedObjectFrameTransaction(
        WriteSkipKind kind, dwgWriter15 *objectWriter,
        const DRW_TableEntry *object, DRW_TableEntry *mutationTarget,
        const std::function<bool()>& write);
    LIBDXFRW_NODISCARD bool encodeEntityForWrite(
        DRW_Entity *ent, DRW_Entity *mutationTarget = nullptr);
    LIBDXFRW_NODISCARD bool registerTableEntityClassForWrite(DRW_Table *table);
    struct DwgEntityWriteState;
    struct DwgExceptionRollback;
    struct DwgTableWriteState;
    struct DwgGuardedCompoundCommit;
    LIBDXFRW_NODISCARD DwgEntityWriteState captureEntityWriteState(
        DRW_Entity *entity) const;
    LIBDXFRW_NODISCARD DwgTableWriteState captureTableWriteState(
        DRW_TableEntry *entry) const;
    void restoreEntityWriteState(const DwgEntityWriteState& state);
    void restoreCompoundEntityWriteStatesOnException(
        std::vector<DwgEntityWriteState>& states) noexcept;
    void restoreTableCallerWriteStatesNoAlloc() noexcept;
    void restoreTableWriteState(const DwgTableWriteState& state);
    void restoreEntityWriteStates(
        const std::vector<DwgEntityWriteState>& states);
    void restoreTableWriteStates(
        const std::vector<DwgTableWriteState>& states);
    void rememberCallerMutations(
        const std::vector<DwgEntityWriteState>& states);
    void rememberCallerMutation(const DwgTableWriteState& state);
    void forgetCallerMutations(
        const std::vector<DwgEntityWriteState>& states);
    LIBDXFRW_NODISCARD bool consumeCompoundSeqEndFailureForTest() noexcept {
        const bool fail = m_failNextCompoundSeqEndForTest;
        m_failNextCompoundSeqEndForTest = false;
        return fail;
    }
    LIBDXFRW_NODISCARD bool consumeFieldClassRegistrationFailureForTest() noexcept {
        const bool fail = m_failNextFieldClassRegistrationForTest;
        m_failNextFieldClassRegistrationForTest = false;
        return fail;
    }
    LIBDXFRW_NODISCARD bool processDwg();
    static DRW::Version sniffVersion(dwgBuffer *buffer);
    static std::unique_ptr< dwgReader > createReaderForVersion(DRW::Version version, std::unique_ptr<dwgBuffer> buffer, dwgRW *p);

    DRW::Version version { DRW::UNKNOWNV };
    DRW::error error { DRW::BAD_NONE };
    std::string fileName;
    bool applyExt { false }; /*apply extrusion in entities to conv in 2D?*/
    std::string codePage;
    std::uint16_t m_sourceCodePageId { 0 };
    bool m_hasSourceCodePageField { false };
    bool m_hasRecognizedSourceCodePage { false };
    DRW_Interface *iface { nullptr };
    std::unique_ptr< dwgReader > reader;
    std::unique_ptr< dwgWriter > writer;
    /// Handles reserved by the caller via reserveHandle() before write();
    /// seeded into the writer's HandleAllocator before writeBlocks so a
    /// preserved source handle can't be minted by defineBlock. (P3 #1)
    std::set<std::uint32_t> m_reservedHandles;
    bool m_handleReservationFailed {false};
    /// Caller-populated on write via `iface->writeHeader(header)` —
    /// mirrors `dxfRW`'s local `DRW_Header header;` at the top of
    /// `dxfRW::write`.  Owned for the lifetime of the writer instance.
    DRW_Header header;
    /// Captured from reader->m_entityParseFailures before reader.reset()
    /// so getEntityParseFailures() works post-read.
    size_t m_entityParseFailures { 0 };
    size_t m_danglingBlockRecords { 0 };
    size_t m_orphanedEntities { 0 };
    /// Captured from reader->m_objectParseFailures before reader.reset()
    /// so getObjectParseFailures() works post-read.
    size_t m_objectParseFailures { 0 };
    /// Captured from reader->m_classesCrcMismatch before reader.reset()
    /// so getClassesCrcMismatch() works post-read.
    size_t m_classesCrcMismatch { 0 };
    size_t m_r2007CrcMismatch { 0 };
    size_t m_r2004CrcMismatch { 0 };
    /// Captured location-bearing integrity diagnostics before reader.reset().
    std::vector<DwgIntegrityDiagnostic> m_integrityDiagnostics;
    std::size_t m_integrityDiagnosticsDropped {0};
    DwgReadFrameObservations m_readFrameObservations;
    /// Captured from reader->m_dataStorageLinkFailures before reader.reset().
    size_t m_dataStorageLinkFailures { 0 };
    /// Captured from reader->m_dataStorageOrphanRecords before reader.reset().
    size_t m_dataStorageOrphanRecords { 0 };
    /// Captured from reader->m_skippedCustomClasses before reader.reset()
    /// so getSkippedCustomClasses() works post-read.
    std::unordered_map<std::string, size_t> m_skippedCustomClasses;
    /// Captured from reader->m_skippedUnsupportedObjects before reader.reset()
    /// so getSkippedUnsupportedObjects() works post-read.
    std::unordered_map<std::string, size_t> m_skippedUnsupportedObjects;
    /// Captured from reader->m_decodedProxyPrimitives before reader.reset()
    /// so getDecodedProxyPrimitives() works post-read.
    size_t m_decodedProxyPrimitives { 0 };
    /// Captured layer / linetype storage order (proxy index space) before
    /// reader.reset() so the getters work post-read.
    std::vector<std::string> m_layerNameOrder;
    std::vector<std::string> m_ltypeNameOrder;
    WriteSkipCounters m_writeSkipCounters;
    std::size_t m_dwgReadObjectBudget { 1000000u };
    DRW::DwgEedLayerByteOrder m_dwgEedLayerByteOrder { DRW::DwgEedLayerByteOrder::LegacyLittleEndian };
    DRW::DwgEedLayerByteOrder m_dwgWriteEedLayerByteOrder { DRW::DwgEedLayerByteOrder::LegacyLittleEndian };
    std::size_t m_successfulEntityWrites { 0 };
    std::uint32_t m_lastSuccessfulEntityHandle { 0 };
    DRW::DwgObjectFrameReceipt m_lastDwgObjectFrame;
    bool m_lastDwgObjectFrameValid { false };
    DRW::DwgCompoundEntityWriteReceipt m_lastDwgCompoundEntityWriteReceipt;
    std::unique_ptr<DwgWriteTransaction> m_lastWriteTransaction;
    std::vector<std::unique_ptr<DwgWriteTransaction>>
        m_dwgWriteTransactions;
    /// TABLE entities are emitted before TABLESTYLE/DICTIONARY objects. Keep
    /// value snapshots until OBJECTS emission completes, then validate graph
    /// closure before the output transaction is published.
    std::vector<DRW_Table> m_pendingTableGraphValidation;
    /// Restore caller TABLE state if later graph closure/finalization rejects
    /// the whole-file output attempt.
    std::vector<DwgEntityWriteState> m_pendingTableCallerWriteStates;
    std::uint64_t m_nextDwgWriteTransaction { 1 };
    bool m_requiredWriteFailure { false };
    bool m_failNextCompoundSeqEndForTest { false };
    bool m_failNextFieldClassRegistrationForTest { false };
    bool m_failAfterFirstBlockOwnedEntityForTest { false };
    DRW_OperationDiagnostic m_lastDiagnostic;
    bool m_wholeOperationActive {false};

};

/// Deprecated read-only façade retained for source compatibility.  It owns
/// the new implementation rather than inheriting from a class with a
/// non-virtual destructor, and forwards the complete historical read surface.
/// Its owned implementation also rejects overlapping whole-document calls.
class dwgR {
public:
    explicit dwgR(const char* name);
    ~dwgR();
    bool read(DRW_Interface *interface_, bool ext) {
        return implementation.read(interface_, ext);
    }
    bool readBuffer(const std::uint8_t *data, std::uint64_t size,
                    DRW_Interface *interface_, bool ext) {
        return implementation.readBuffer(data, size, interface_, ext);
    }
    void setDwgReadObjectBudget(std::size_t maxObjects) noexcept {
        implementation.setDwgReadObjectBudget(maxObjects);
    }
    std::size_t dwgReadObjectBudget() const noexcept {
        return implementation.dwgReadObjectBudget();
    }
    bool setDwgEedLayerByteOrder(DRW::DwgEedLayerByteOrder order) noexcept {
        return implementation.setDwgEedLayerByteOrder(order);
    }
    DRW::DwgEedLayerByteOrder dwgEedLayerByteOrder() const noexcept {
        return implementation.dwgEedLayerByteOrder();
    }
    bool getPreview() { return implementation.getPreview(); }
    bool getPreview(std::vector<DRW_DwgPreviewChunk>& chunks) {
        return implementation.getPreview(chunks);
    }
    bool getRawDwgSummaryInfo(DRW_RawDwgSection& section) {
        return implementation.getRawDwgSummaryInfo(section);
    }
    DRW::Version getVersion() const { return implementation.getVersion(); }
    DRW::error getError() const { return implementation.getError(); }
    std::string getCodePage() const { return implementation.getCodePage(); }
    std::uint16_t getSourceCodePageId() const noexcept {
        return implementation.getSourceCodePageId();
    }
    bool hasSourceCodePageField() const noexcept {
        return implementation.hasSourceCodePageField();
    }
    bool hasRecognizedSourceCodePage() const noexcept {
        return implementation.hasRecognizedSourceCodePage();
    }
    DRW_OperationDiagnostic getLastDiagnostic() const {
        return implementation.getLastDiagnostic();
    }
    std::vector<DwgIntegrityDiagnostic> getIntegrityDiagnostics() const {
        return implementation.getIntegrityDiagnostics();
    }
    size_t getEntityParseFailures() const {
        return implementation.getEntityParseFailures();
    }
    size_t getDanglingBlockRecords() const {
        return implementation.getDanglingBlockRecords();
    }
    size_t getOrphanedEntities() const {
        return implementation.getOrphanedEntities();
    }
    /// Keep the deprecated façade's read/diagnostic API aligned with dwgRW.
    size_t getObjectParseFailures() const {
        return implementation.getObjectParseFailures();
    }
    size_t getClassesCrcMismatch() const {
        return implementation.getClassesCrcMismatch();
    }
    size_t getR2007CrcMismatch() const {
        return implementation.getR2007CrcMismatch();
    }
    size_t getR2004CrcMismatch() const {
        return implementation.getR2004CrcMismatch();
    }
    size_t getDataStorageLinkFailures() const {
        return implementation.getDataStorageLinkFailures();
    }
    size_t getDataStorageOrphanRecords() const {
        return implementation.getDataStorageOrphanRecords();
    }
    std::size_t getIntegrityDiagnosticsDropped() const {
        return implementation.getIntegrityDiagnosticsDropped();
    }
    DwgReadObservations getReadObservations() const noexcept {
        return implementation.getReadObservations();
    }
    size_t getDecodedProxyPrimitives() const {
        return implementation.getDecodedProxyPrimitives();
    }
    const std::vector<std::string>& getLayerNameOrder() const {
        return implementation.getLayerNameOrder();
    }
    const std::vector<std::string>& getLtypeNameOrder() const {
        return implementation.getLtypeNameOrder();
    }
    std::unordered_map<std::string, size_t> getSkippedCustomClasses() const {
        return implementation.getSkippedCustomClasses();
    }
    std::unordered_map<std::string, size_t> getSkippedUnsupportedObjects() const {
        return implementation.getSkippedUnsupportedObjects();
    }
    bool testReader() { return implementation.testReader(); }
    void setDebug(DRW::DebugLevel lvl) { implementation.setDebug(lvl); }

private:
    dwgRW implementation;
};

#ifdef LIBDXFRW_LIBDWGR_RESTORE_NONE
# pragma pop_macro("None")
# undef LIBDXFRW_LIBDWGR_RESTORE_NONE
#endif

#endif
