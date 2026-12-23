/******************************************************************************
**  libDXFrw - Library to read/write DXF files (ascii & binary)              **
**                                                                           **
**  Copyright (C) 2026 LibreCAD (librecad.org)                                **
**  Copyright (C) 2026 Dongxu Li (github.com/dxli)                            **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/

#ifndef DWGWRITER15_H
#define DWGWRITER15_H

#include <initializer_list>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "dwgwriter.h"
#include "../drw_objects.h"
#include "../drw_interface.h"
#include "drw_textcodec.h"

class DRW_Entity;
class DRW_ModelerGeometry;
struct DRW_DataStorageSection;
class dwgRW;
class DwgBlockRecordXrefWireTestAccess;

/// Section record indices used in m_sectionOffsets / m_sectionSizes.
namespace recno {
    constexpr std::uint8_t HEADER    = 0;
    constexpr std::uint8_t CLASSES   = 1;
    constexpr std::uint8_t HANDLES   = 2;
    constexpr std::uint8_t UNKNOWN   = 3;
    constexpr std::uint8_t TEMPLATE  = 4;
    constexpr std::uint8_t AUXHEADER = 5;
}

struct DwgBlockRecordWriteMetadata {
    int flags {0};
    bool xrefUnloaded {false};
    std::int32_t xrefIndex {-1};
    std::string xrefPath;
    std::string description;
    std::vector<std::uint8_t> previewData;
    bool canExplode {true};
    std::uint8_t blockScaling {0};
};

/// R2000 (AC1015) concrete DWG writer.  Structural mirror of
/// [dwgReader15](dwgreader15.h).
///
/// Section emission order matches LibreDWG (encode.c §3144 ff):
///   HEADER → CLASSES → OBJECTS body → HANDLES → 2NDHEADER.
/// AUXHEADER / TEMPLATE / PREVIEW are optional and emit only if
/// the input document carries them.  Fresh R2000 writes include the
/// AcDb:AuxHeader locator and stream so section layout matches
/// ACadSharp/ODA expectations.
class dwgWriter15 : public dwgWriter {
public:
    dwgWriter15(std::ofstream *stream, DRW_Header *header)
        : dwgWriter(stream, header) {
        configureTextCodec();
        // Pre-seed with canonical reserved handles so add*() deduplication
        // works before writeDwgObjects() fires.  Values mirror reservedHandle::*
        // in dwgwriter15.cpp (0x0F-0x16 are the R2000 fixed-table handles).
        m_writingCtx.ltypeMap    = {{"CONTINUOUS", 0x11u},
                                    {"BYLAYER",    0x10u},
                                    {"BYBLOCK",    0x0Fu}};
        m_writingCtx.layerMap    = {{"0",        0x12u}};
        m_writingCtx.styleMap    = {{"STANDARD", 0x13u}};
        m_writingCtx.ucsMap      = {};
        m_writingCtx.viewMap     = {};
        m_writingCtx.appidMap    = {{"ACAD",     0x14u}};
        m_writingCtx.dimstyleMap = {{"STANDARD", 0x15u}};
        m_writingCtx.vportMap    = {{"*ACTIVE",  DRW_Vport::kDwgActiveHandle}};
        m_writingCtx.mlineStyleMap = {};
    }

    bool writeFileHeaderStub() override;
    bool writeDwgHeader() override;
    bool planHeaderCurrentReferences(
        std::array<std::uint32_t, 19>& references) const override;
    bool validateHeaderMLineStyleTarget(const std::string& name,
                                        std::uint32_t handle) const;
    bool writeDwgClasses() override;
    bool writeDwgObjects() override;
    bool completeDeferredDwgObjects() override;
    // Called only for the explicit DRW_DwgDefaultPlotStyleProvider opt-in.
    bool stageDefaultDwgPlotStyleGraph();
    bool stageLegacyModelChain(const std::vector<DRW_DwgLegacyModelChainEntry>& plan);
    bool stageLegacyModelChain(const std::vector<DRW_DwgLegacyModelChainEntry>& plan,
                               const std::vector<DRW_DwgLegacyPolylineChain>& polylines);
    bool stageLegacyModelChain(const std::vector<DRW_DwgLegacyModelChainEntry>& plan,
                               const std::vector<DRW_DwgLegacyPolylineChain>& polylines,
                               const DRW_DwgLegacyEmptyBlock& block,
                               const std::vector<DRW_DwgLegacyInsertChain>& inserts);
    bool stageLegacyModelChain(const std::vector<DRW_DwgLegacyModelChainEntry>& plan,
                               const std::vector<DRW_DwgLegacyPolylineChain>& polylines,
                               const DRW_DwgLegacyEmptyBlock& block,
                               const std::vector<DRW_DwgLegacyInsertChain>& inserts,
                               const std::vector<DRW_DwgLegacyModelChainEntry>& blockContent,
                               const std::vector<DRW_DwgLegacyModelChainEntry>& paper = {});
    const DRW_DwgLegacyPolylineChain* legacyPolylinePlan(std::uint32_t parent) const noexcept;
    const DRW_DwgLegacyInsertChain* legacyInsertPlan(std::uint32_t parent) const noexcept;
    bool legacyModelChainActive() const noexcept { return m_legacyModelChainActive; }
    static bool isLegacyBasicEntityType(DRW::ETYPE type) noexcept;
    bool legacyBlockContentWriting() const noexcept {
        return m_legacyModelChainActive && m_activeUserBlockRecordHandle != 0;
    }
    bool conflictsLegacyModelChainDictionary(const DRW_Dictionary& dictionary) const noexcept;
    bool isLegacyModelChainHandle(std::uint32_t handle) const noexcept {
        return m_legacyModelChainActive && m_legacyModelChainHandles.count(handle) != 0;
    }
    bool stageDefaultDwgMaterialGraph();
    bool emitDefaultDwgMaterial(std::size_t index);
    const std::array<std::uint32_t, 4>& defaultDwgMaterialGraphHandles() const {
        return m_defaultMaterialHandles;
    }
    bool defaultDwgMaterialGraphActive() const { return m_defaultMaterialHandles[0] != 0; }
    bool freezeCanonicalLayerNameMode() noexcept;
    bool canonicalLayerNameValid(const std::string& name) const noexcept;
    bool canonicalLayerNameAvailable(const std::string& name) const;
    bool hasCanonicalLayers() const noexcept { return !m_canonicalLayerHandles.empty(); }
    bool bindCanonicalLayer(std::uint32_t layer, std::uint32_t plot);
    bool rejectDefaultDwgMaterialFrameConflicts();
    void latchDefaultDwgMaterialConflict() { m_defaultMaterialConflict = true; }
    bool conflictsDefaultDwgMaterialDictionary(const DRW_Dictionary& dictionary,
                                                std::uint32_t defaultEntry = 0) const noexcept;

    bool conflictsDefaultDwgPlotStyleDictionary(const DRW_Dictionary& dictionary,
        std::uint32_t defaultEntry = 0, bool withDefault = false) const noexcept;
    bool defaultDwgPlotStyleGraphHandles(std::uint32_t& dictionary,
                                        std::uint32_t& placeholder) const noexcept {
        dictionary = m_defaultPlotStyleDictionaryHandle;
        placeholder = m_defaultPlotStylePlaceholderHandle;
        return dictionary != 0 && placeholder != 0;
    }
    bool writeDwgHandles() override;
    bool writeSecondHeader() override;
    bool finalize() override;
    bool setFilePreview(std::vector<std::uint8_t> bytes);
    std::size_t compactDeferredPlotSettingsEntryCount() const override {
        return m_deferredPlotSettingsEntries.size();
    }
    void rollbackCompactDeferredPlotSettingsEntries(
        std::size_t entryCount) override {
        if (entryCount <= m_deferredPlotSettingsEntries.size())
            m_deferredPlotSettingsEntries.resize(entryCount);
    }

    /// Encode a single entity into the object stream.  See
    /// dwgWriter::encodeEntity for the contract.
    bool encodeEntity(DRW_Entity *ent) override;
    bool supportsLastEntityWriteRollback() const override { return true; }
    bool rollbackLastEntityWrite() override;
    bool hasEntityEedWriteFailure() const override {
        return m_entityEedWriteFailure;
    }
    bool hasObjectEedWriteFailure() const override {
        return m_objectEedWriteFailure;
    }
    bool canWriteDwgDataStorageOperation(
        DwgDataStorageWriterOperation operation) const override;
    bool collectPendingTableEedAppIds() override;

    bool validateEmittedHandleMap(std::uint32_t& maxHandle) const override;
    bool validateDwgClassInstanceFrames() const override;

    std::uint32_t defineBlock(const std::string& name,
                        const DRW_Coord& basePoint,
                        int insUnits = 0) override;
    std::uint32_t defineBlock(const DRW_Block_Record& record) override;
    bool beginBlockContent(std::uint32_t blockRecordHandle) override;
    bool endBlockContent() override;
    bool hasActiveBlockContent() const override {
        return m_activeUserBlockRecordHandle != 0;
    }
    /// Verify the closed anonymous geometry block referenced by one AC1018
    /// TABLE. This checks ownership/reference closure only; it does not prove
    /// that the supplied geometry renders the TABLE's cell semantics.
    bool hasClosedAc1018TableBlockGraph(const DRW_Table& table) const;
    bool emitDeferredBlockControl() override;

    CompoundWriteCheckpoint checkpointCompoundWrite() const override;
    CompoundWriteCheckpoint checkpointPublicTransaction() const override;
    void rollbackCompoundWrite(
        const CompoundWriteCheckpoint& checkpoint) override;
    void markObjectWriteFailure() override { m_frameWriteError = true; }

    /// Accept a user-defined table record for deferred emission in
    /// writeDwgObjects().  Normalises the name to upper-case, deduplicates
    /// against standard entries, allocates a handle, updates m_writingCtx.
    /// Return the existing or newly allocated output handle, or zero for an
    /// invalid table name.
    std::uint32_t addLType(const DRW_LType& lt);
    std::uint32_t addLayer(const DRW_Layer& lay);
    /// Return the existing or newly allocated output handle, or zero for an
    /// invalid table name.
    std::uint32_t addTextstyle(const DRW_Textstyle& ts);
    bool matchesRegisteredTextStyle(const DRW_Text& text) const;
    // Assigns the writer's output handle back to `ucs` for source-reference
    // remapping before the deferred UCS table is emitted. Returns false for
    // an invalid name.
    bool addUcs(DRW_UCS& ucs);
    // Assigns the writer's output handle back to `view` so callers can map
    // source DWG VIEW references before the deferred table is emitted.
    // Returns false for an invalid name.
    bool addView(DRW_View& view);
    // Assigns the writer's output handle back to `vp` for deferred-table
    // source-reference remapping. Returns false for an invalid name.
    bool addVport(DRW_Vport& vp);
    // Assigns the accepted output handle back to `header`.  The record is
    // deferred until writeDwgObjects(), so the caller must retain the handle
    // for source-reference binding rather than treating acceptance as proof
    // that the frame was emitted.
    bool addViewportEntityHeader(DRW_ViewportEntityHeader& header);
    std::uint32_t addDimstyle(const DRW_Dimstyle& ds);
    std::uint32_t addAppId(const DRW_AppId& ai);
    //! Resolve a pre-collected APPID name to its output-drawing handle.
    std::uint32_t findAppIdHandle(const std::string& name) const;

    bool getEmittedDwgTableRecordHandles(
        std::vector<std::uint32_t>& handles) const override;
    bool getEmittedDwgTableControlHandles(
        std::vector<std::uint32_t>& handles) const override;
    bool registerDwgNamedObjectDictionaryEntry(
        const std::string& name, std::uint32_t childHandle) override;
    bool registerPlotSettingsObjectClass(
        std::uint32_t handle = 0) override;
    bool registerDwgGroupDictionaryEntry(
        const std::string& name, std::uint32_t groupHandle) override;
    bool getEmittedDwgNamedObjectDictionaryEntries(
        std::vector<DRW::DwgNamedObjectDictionaryEntry>& entries) const override;
    bool validateDwgNamedObjectDictionaryEntries() const override;
    bool getEmittedDwgBlockWriteResult(
        DRW::DwgBlockWriteResult& result) const override;
    bool getLastDwgObjectHandleOccurrences(
        std::vector<DRW::DwgObjectHandleOccurrence>& occurrences) const override;
    bool getLastDwgObjectFrame(
        DRW::DwgObjectFrameReceipt& frame) const override;

    bool replayRawObject(const DRW_UnsupportedObject& object,
                         const DRW_ModelerGeometry* typedModeler = nullptr);
    bool writeAcDbPlaceholder(const DRW_AcDbPlaceholder& placeholder);
    bool writeVbaProject(const DRW_VbaProject& project);
    bool writeDbColor(const DRW_DbColor& color);
    bool writeDimensionAssociation(const DRW_DimensionAssociation& association);
    bool writeEvaluationGraph(const DRW_EvaluationGraph& graph);
    bool writeBlockRepresentationData(
        const DRW_BlockRepresentationData& data);
    bool writeSun(const DRW_Sun& sun);
    bool writeMLeaderStyle(const DRW_MLeaderStyle& style);
    bool writeTableStyle(const DRW_TableStyle& style);
    bool writeCellStyleMap(const DRW_CellStyleMap& styleMap);
    bool writeTableContent(const DRW_TableContentObject& content);
    bool writeMaterial(const DRW_Material& material);
    bool writeLightList(const DRW_LightList& lightList);
    bool writeBackground(const DRW_Background& background);
    bool writeSunStudy(const DRW_SunStudy& study);
    bool writeMotionPath(const DRW_MotionPath& path);
    bool writeCurvePath(const DRW_CurvePath& path);
    bool writePointPath(const DRW_PointPath& path);
    bool writeObjectPtr(const DRW_ObjectPtr& object);
    bool writePartialViewingIndex(const DRW_PartialViewingIndex& index);
    bool writeRenderSettings(const DRW_RenderSettings& settings);
    bool writeVisualStyle(const DRW_VisualStyle& style);
    bool writeDictionary(const DRW_Dictionary& dictionary);
    bool hasEmittedDwgDictionary(std::uint32_t handle) const;
    // Duplicate attempts remain visible to final TABLE graph validation even
    // if the individual object frame is rolled back. Explicit facade scopes
    // snapshot and restore this bounded ledger separately.
    void recordRejectedDwgHandle(std::uint32_t handle) noexcept;
    void recordUntrackedDwgObjectFailure() noexcept {
        m_rejectedDwgHandleOverflow = true;
    }
    std::size_t rejectedDwgHandleCount() const noexcept {
        return m_rejectedDwgObjectHandles.size();
    }
    bool rejectedDwgHandleOverflow() const noexcept {
        return m_rejectedDwgHandleOverflow;
    }
    void restoreRejectedDwgHandles(std::size_t count, bool overflow) noexcept;
    bool writeXRecord(const DRW_XRecord& xrecord);
    bool writePlotSettings(const DRW_PlotSettings& plotSettings);
    bool writeLayout(const DRW_Layout& layout);
    bool writeGroup(const DRW_Group& group);
    bool writeMLineStyle(const DRW_MLineStyle& style);
    bool writeRasterVariables(const DRW_RasterVariables& rasterVariables);
    bool writeWipeoutVariables(const DRW_WipeoutVariables& wipeoutVariables);
    bool writeTvDeviceProperties(const DRW_TvDeviceProperties& object);
    bool writeVxControl(const DRW_VxControl& object);
    bool writeVxTableRecord(const DRW_VxTableRecord& object);
    /// IMAGEDEF (fixed type 102). Mutates `imageDef.handle` when zero.
    bool writeImageDef(DRW_ImageDef& imageDef);
    /// IMAGEDEF_REACTOR (custom class 532). Mutates `reactor.handle` when zero.
    bool writeImageDefinitionReactor(DRW_ImageDefinitionReactor& reactor);
    bool writePointCloudDef(DRW_PointCloudDef& definition);
    bool writeNavisworksModelDef(DRW_NavisworksModelDef& definition);
    bool writePointCloudColorMap(DRW_PointCloudColorMap& colorMap);
    bool writeGeoData(const DRW_GeoData& geoData);
    bool writeSpatialFilter(const DRW_SpatialFilter& filter);
    // PR 8d.2a — five small no-storage OBJECTS families.
    bool writeScale(const DRW_Scale& scale);
    bool writeIDBuffer(const DRW_IDBuffer& idBuffer);
    bool writeTableGeometry(const DRW_TableGeometry& geometry);
    bool writeLayerIndex(const DRW_LayerIndex& layerIndex);
    bool writeSpatialIndex(const DRW_SpatialIndex& spatialIndex);
    bool writeDictionaryVar(const DRW_DictionaryVar& dictionaryVar);
    // PR 8d.2b — four larger no-storage OBJECTS families.
    bool writeDictionaryWithDefault(const DRW_DictionaryWithDefault& dictionary);
    bool writeSortEntsTable(const DRW_SortEntsTable& sortEntsTable);
    bool writeFieldList(const DRW_FieldList& fieldList);
    bool writeField(const DRW_Field& field);
    bool writeUnderlayDefinition(const DRW_UnderlayDefinition& definition);
    bool writeSection(const DRW_Section& section);

protected:
    std::vector<std::uint8_t> m_filePreview;
    static bool placeFilePreview(std::vector<std::uint8_t>& bytes, std::uint64_t address);
    struct ScopedEntityLinetype {
        explicit ScopedEntityLinetype(DRW_Entity &entity) noexcept;
        ~ScopedEntityLinetype();
        DRW_Entity &entity;
        dwgHandle handle;
        std::uint8_t flags;
    };
    struct ScopedTextStyleHandle {
        ScopedTextStyleHandle(DRW_Text* text, std::uint32_t handle) noexcept;
        ~ScopedTextStyleHandle();
        DRW_Text* text;
        dwgHandle original{};
    };
    // Resolve before starting the frame so allocation failure leaves it unchanged.
    bool resolveEntityTextStyle(DRW_Entity& entity, DRW_Text*& text,
                                std::uint32_t& handle) const;
    struct ScopedEntityDimensionStyle {
        ~ScopedEntityDimensionStyle();
        DRW_Dimension* dimension{nullptr};
        dwgHandle original;
    };
    bool resolveEntityDimensionStyle(DRW_Entity& entity,
                                     ScopedEntityDimensionStyle& restore);
    bool resolveEntityStyles(DRW_Entity& entity, ScopedEntityDimensionStyle& dimension,
                             DRW_Text*& text, std::uint32_t& textStyle);
    void resolveEntityMlineStyle(DRW_Entity& entity);
    bool resolveEntityLayer(DRW_Entity &entity);
    /// Resolve named entity linetypes while keeping built-ins as DWG flags.
    bool resolveEntityLinetype(DRW_Entity &entity);
    enum class StyleTargetKind : std::uint8_t { Unknown, Text, Shape };
    StyleTargetKind styleTargetKind(std::uint32_t handle) const noexcept;
    // Reject only known wrong-kind STYLE targets; preserve unknown/forward handles.
    bool targetsWrongStyleKind(const DRW_Entity &entity) const noexcept;
    friend class DwgBlockRecordXrefWireTestAccess;

    /// Minimal state touched by one entity frame.  CompoundWriteCheckpoint
    /// remains the complete transaction snapshot for blocks, objects, and
    /// public writes; using it for every entity would copy growing document
    /// ledgers once per entity.
    struct EntityFrameCheckpoint {
        std::size_t bufferSize {0};
        std::uint64_t lastDwgObjectFrameGeneration {0};
        std::size_t objectMapSize {0};
        std::size_t emittedLayoutAssociationCount {0};
        std::size_t emittedLayoutDictionaryCount {0};
        std::size_t emittedEmptyExtensionDictionaryCount {0};
        std::uint32_t currentHandle {0};
        bool frameWriteError {false};
        bool entityEedWriteFailure {false};
        bool objectEedWriteFailure {false};
        DRW::DwgObjectFrameProvenance pendingFrameProvenance;
        DRW::DwgObjectFrameProvenance currentFrameProvenance;
        std::uint32_t entityHandle {0};
        std::uint32_t blockOwnerHandle {DRW::NoHandle};
        std::uint32_t compoundChildOwnerHandle {DRW::NoHandle};
        std::uint32_t insertOwnerHandle {DRW::NoHandle};
        bool blockOwnedEntityRecorded {false};
        bool blockInsertReferenceRecorded {false};
    };

    EntityFrameCheckpoint checkpointEntityFrame() const;
    // Shared by the legacy and three-stream entity encoders. Rollback remains
    // explicit so callers retain their version-specific failure handling.
    struct EntityWriteTransaction {
        explicit EntityWriteTransaction(dwgWriter15& owner);
        bool prepare(DRW_Entity& entity, bool useEntityHandleAllocator);
        bool resolveLinetype(DRW_Entity& entity);
        bool fail();
        dwgWriter15& writer;
        EntityFrameCheckpoint checkpoint;
        CompoundWriteCheckpoint classCheckpoint;
        bool hasClassCheckpoint{false};
        bool frameStarted{false};
    };
    struct LegacyEntityLinks {
        std::uint32_t previous{0};
        std::uint32_t next{0};
        bool child{false};
    };
    // Validate the predeclared block and compound chains before opening a frame.
    bool prepareLegacyEntityLinks(DRW_Entity& entity, LegacyEntityLinks& links);
    void rollbackObjectMap(std::size_t retained);
    void rollbackEntityFrame(const EntityFrameCheckpoint& checkpoint,
                             bool frameStarted);
    /// Roll back a contiguous compound frame batch. Block-owned frames must
    /// share a BLOCK_RECORD; INSERT children must name the first frame as
    /// their owner. Validate the entire batch before changing state.
    bool rollbackEntityFrameBatch(
        const std::vector<EntityFrameCheckpoint>& checkpoints);
    void clearLastEntityWriteCheckpoint() noexcept;
    bool finishEntityWrite(const DRW_Entity& entity, EntityFrameCheckpoint& checkpoint,
                           bool blockOwned, bool insertChild,
                           CompoundWriteCheckpoint& classCheckpoint, bool hasClassCheckpoint);

    /// Begin a new object in the object stream (the unsentinel'd byte
    /// region between CLASSES and HANDLES).  Records the offset of
    /// `m_buf` at frame start, captures `handle` for the eventual
    /// `m_objectMap` entry, and returns a reference to the scratch
    /// body buffer the caller writes into.  `m_objectBody` is cleared
    /// at every call so callers can use it directly without prep.
    dwgBufferW& beginObject(std::uint32_t handle);

    /// Finish the current object: byte-align the body, emit the
    /// per-object frame (MS objectSize + body bytes + RS CRC16 LE) to
    /// `m_buf`, record the (handle, offset) pair in `m_objectMap`.
    /// CRC is over the MS prefix + body bytes per LibreDWG convention.
    virtual void finishObject();

    /// Derived R2007+ writers can reject a frame during final assembly.
    /// Callers must observe that failure before publishing ownership state.
    virtual bool objectWriteFailed() const { return m_frameWriteError; }

    // Roll back selected frame emissions without allocating a type-erased
    // callable; late publication and frame-generation failures share a guard.
    template <typename Emit>
    bool emitWithFrameCheckpoint(Emit&& emit);

    /// Phase 3d helper: emit one control object at `handle` into the
    /// object stream.  `numEntries` is emitted as the DWG-specified BS or BL
    /// field (and does NOT include the +2 phantom adjustment the reader
    /// applies to BLOCK_CONTROL / LTYPE_CONTROL).  `childHandles` are
    /// the offset-handle entries that get walked by the reader's
    /// `for (int i=0; i<numEntries; i++)` loop after the +2 phantom
    /// adjustment — so for LTYPE_CONTROL with a real CONTINUOUS entry
    /// you pass numEntries=1 and childHandles={CONTINUOUS, BYLAYER,
    /// BYBLOCK}. The counted entry is a soft owner; the two final entries
    /// are hard owners in the ODA §20.4.57 order.
    bool emitControlObject(std::uint16_t oType, std::uint32_t handle, std::uint32_t numEntries,
                           std::initializer_list<std::uint32_t> childHandles);
    bool emitControlObject(std::uint16_t oType, std::uint32_t handle, std::uint32_t numEntries,
                           const std::vector<std::uint32_t>& childHandles);
    template <typename Range>
    bool emitControlObjectRange(std::uint16_t oType, std::uint32_t handle,
                                std::uint32_t numEntries, const Range& childHandles);

    /// Phase 4d helper: emit a full Block_Record at `handle` with the
    /// `block`/`endBlock` handles pointing at DRW_Block entities the
    /// caller has already emitted.  The owned entity and INSERT lists are
    /// supplied separately; layoutHandle is the associated LAYOUT object's
    /// output handle, or zero when the caller did not provide that link.
    /// Needed so `readDwgBlocks` can resolve
    /// the BLOCK_CONTROL `+2` phantom handles (0x17, 0x18) without
    /// failing the block walk.
    bool emitBlockRecord(std::uint32_t handle, const std::string& name,
                         const DRW_Coord& basePoint,
                         std::uint32_t blockHandle, std::uint32_t endBlockHandle,
                         const std::vector<std::uint32_t>& entityHandles,
                         const std::vector<std::uint32_t>& insertHandles = {},
                         int insUnits = 0,
                         const DwgBlockRecordWriteMetadata* metadata = nullptr,
                         std::uint32_t layoutHandle = 0);

    /// Phase 4d helper: emit a Block entity at `handle`.  `isEnd=true`
    /// suppresses the name field and emits an ENDBLK (oType=5) rather
    /// than a BLOCK (oType=4).
    bool emitBlockEntity(std::uint32_t handle, const std::string& name,
                         bool isEnd);

    /// Full table-record emitters — preamble + encodeDwg + finishObject.
    /// Shared body of the table-record emitters: copy the record, prepare
    /// common object state and table-entry EED, then wrap the type's own
    /// encodeDwg() in the standard record preamble.  Only the DRW type and
    /// the DWG object-type code differ between the emitters below, so each
    /// of them is a single call into this.  Defined in dwgwriter15.cpp and
    /// instantiated only there, so a derived writer in another translation
    /// unit cannot call it without moving the definition here first.
    template <typename T>
    bool emitTableRecord(std::uint32_t handle, const T& source,
                         std::uint16_t objectType);

    /// Shared body of the typed OBJECT writers: version gate, copy, prepare
    /// common object state and table-entry EED, mint or reserve the handle,
    /// register the class and emit the object.  Only the payload type, the
    /// minimum version and the register/emit pair differ between them.
    /// Defined in dwgwriter15_detail.h, included by writer implementations.
    template <typename T>
    bool writeTypedObject(
        const T& source, DRW::Version minVersion,
        bool (dwgWriter::*registerClass)(std::uint32_t),
        bool (dwgWriter15::*emitObject)(
            std::uint32_t, const T&,
            const std::vector<DRW_Entity::PendingHandleRef>&,
            const std::vector<DRW_Entity::PendingHandleRef>&));

    template <typename T>
    bool emitLinkedObject(
        std::uint32_t handle, const T& object,
        const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
        const std::vector<DRW_Entity::PendingHandleRef>& layerRefs);

    bool emitLtypeRecord(std::uint32_t handle, const DRW_LType& lt);
    bool emitLayerRecord(std::uint32_t handle, const DRW_Layer& lay);
    bool emitStyleRecord(std::uint32_t handle, const DRW_Textstyle& ts);
    bool emitUcsRecord(std::uint32_t handle, const DRW_UCS& ucs);
    bool emitViewRecord(std::uint32_t handle, const DRW_View& view);
    bool emitVportRecord(std::uint32_t handle, const DRW_Vport& vp);
    bool emitViewportEntityHeaderRecord(
        std::uint32_t handle, const DRW_ViewportEntityHeader& header);
    bool emitAppIdRecord(std::uint32_t handle, const DRW_AppId& ai);
    bool emitDimstyleRecord(std::uint32_t handle, const DRW_Dimstyle& ds);
    bool finishTableRecord(std::uint32_t handle);
    bool emitAcDbPlaceholderObject(
        std::uint32_t handle, const DRW_AcDbPlaceholder& placeholder,
        const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
        const std::vector<DRW_Entity::PendingHandleRef>& layerRefs);
    bool emitVbaProjectObject(
        std::uint32_t handle, const DRW_VbaProject& project,
        const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
        const std::vector<DRW_Entity::PendingHandleRef>& layerRefs);
    bool emitSunObject(
        std::uint32_t handle, const DRW_Sun& sun,
        const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
        const std::vector<DRW_Entity::PendingHandleRef>& layerRefs);
    bool emitTvDevicePropertiesObject(
        std::uint32_t handle, const DRW_TvDeviceProperties& properties,
        const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
        const std::vector<DRW_Entity::PendingHandleRef>& layerRefs);
    bool emitBlockRepresentationDataObject(
        std::uint32_t handle, const DRW_BlockRepresentationData& data,
        const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
        const std::vector<DRW_Entity::PendingHandleRef>& layerRefs);
    bool emitMLeaderStyleObject(
        std::uint32_t handle, const DRW_MLeaderStyle& style,
        const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
        const std::vector<DRW_Entity::PendingHandleRef>& layerRefs);
    bool emitTableStyleObject(
        std::uint32_t handle, const DRW_TableStyle& style,
        const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
        const std::vector<DRW_Entity::PendingHandleRef>& layerRefs);
    bool emitCellStyleMapObject(
        std::uint32_t handle, const DRW_CellStyleMap& styleMap,
        const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
        const std::vector<DRW_Entity::PendingHandleRef>& layerRefs);
    bool emitTableContentObject(
        std::uint32_t handle, const DRW_TableContentObject& content,
        const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
        const std::vector<DRW_Entity::PendingHandleRef>& layerRefs);
    bool emitMaterialObject(
        std::uint32_t handle, const DRW_Material& material,
        const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
        const std::vector<DRW_Entity::PendingHandleRef>& layerRefs);
    bool emitLightListObject(
        std::uint32_t handle, const DRW_LightList& lightList,
        const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
        const std::vector<DRW_Entity::PendingHandleRef>& layerRefs);
    bool emitDictionaryObject(
        std::uint32_t handle, const DRW_Dictionary& dictionary,
        const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
        const std::vector<DRW_Entity::PendingHandleRef>& layerRefs,
        bool typedNulls = false);
    bool emitXRecordObject(
        std::uint32_t handle, const DRW_XRecord& xrecord,
        const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
        const std::vector<DRW_Entity::PendingHandleRef>& layerRefs);
    bool emitPlotSettingsObject(
        std::uint32_t handle, const DRW_PlotSettings& plotSettings,
        const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
        const std::vector<DRW_Entity::PendingHandleRef>& layerRefs);
    bool emitLayoutObject(
        std::uint32_t handle, const DRW_Layout& layout,
        const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
        const std::vector<DRW_Entity::PendingHandleRef>& layerRefs);
    bool emitGroupObject(
        std::uint32_t handle, const DRW_Group& group,
        const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
        const std::vector<DRW_Entity::PendingHandleRef>& layerRefs);
    bool emitMLineStyleObject(std::uint32_t handle,
                              const DRW_MLineStyle& style,
                              const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
                              const std::vector<DRW_Entity::PendingHandleRef>& layerRefs);
    bool emitRasterVariablesObject(std::uint32_t handle,
                                   const DRW_RasterVariables& rasterVariables,
                                   const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
                                   const std::vector<DRW_Entity::PendingHandleRef>& layerRefs);
    bool emitWipeoutVariablesObject(std::uint32_t handle,
                                    const DRW_WipeoutVariables& wipeoutVariables,
                                    const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
                                    const std::vector<DRW_Entity::PendingHandleRef>& layerRefs);
    bool emitGeoDataObject(
        std::uint32_t handle, const DRW_GeoData& geoData,
        const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
        const std::vector<DRW_Entity::PendingHandleRef>& layerRefs);
    bool emitSpatialFilterObject(std::uint32_t handle,
                                 const DRW_SpatialFilter& filter,
                                 const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
                                 const std::vector<DRW_Entity::PendingHandleRef>& layerRefs);
    // PR 8d.2a — five small no-storage OBJECTS families.
    bool emitScaleObject(
        std::uint32_t handle, const DRW_Scale& scale,
        const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
        const std::vector<DRW_Entity::PendingHandleRef>& layerRefs);
    bool emitIDBufferObject(
        std::uint32_t handle, const DRW_IDBuffer& idBuffer,
        const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
        const std::vector<DRW_Entity::PendingHandleRef>& layerRefs);
    bool emitTableGeometryObject(
        std::uint32_t handle, const DRW_TableGeometry& geometry,
        const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
        const std::vector<DRW_Entity::PendingHandleRef>& layerRefs);
    bool emitLayerIndexObject(
        std::uint32_t handle, const DRW_LayerIndex& layerIndex,
        const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
        const std::vector<DRW_Entity::PendingHandleRef>& layerRefs);
    bool emitSpatialIndexObject(
        std::uint32_t handle, const DRW_SpatialIndex& spatialIndex,
        const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
        const std::vector<DRW_Entity::PendingHandleRef>& layerRefs);
    bool emitDictionaryVarObject(
        std::uint32_t handle, const DRW_DictionaryVar& dictionaryVar,
        const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
        const std::vector<DRW_Entity::PendingHandleRef>& layerRefs);
    // PR 8d.2b — four larger no-storage OBJECTS families.
    bool emitDictionaryWithDefaultObject(
        std::uint32_t handle, const DRW_DictionaryWithDefault& dictionary,
        const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
        const std::vector<DRW_Entity::PendingHandleRef>& layerRefs);
    bool emitSortEntsTableObject(
        std::uint32_t handle, const DRW_SortEntsTable& sortEntsTable,
        const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
        const std::vector<DRW_Entity::PendingHandleRef>& layerRefs);
    bool emitFieldListObject(
        std::uint32_t handle, const DRW_FieldList& fieldList,
        const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
        const std::vector<DRW_Entity::PendingHandleRef>& layerRefs);
    bool emitFieldObject(
        std::uint32_t handle, const DRW_Field& field,
        const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
        const std::vector<DRW_Entity::PendingHandleRef>& layerRefs);
    bool emitUnderlayDefinitionObject(std::uint32_t handle,
                                      const DRW_UnderlayDefinition& definition,
                                      const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
                                      const std::vector<DRW_Entity::PendingHandleRef>& layerRefs);

    // R2000 follows handle + 1 for an implicit entity successor. Leave
    // that slot vacant before assigning an object or a new block record.
    std::uint32_t claimObjectHandle(std::uint32_t supplied = 0) {
        if (supplied != 0) {
            m_handles.reserve(supplied);
            return supplied;
        }
        const auto handle = m_handles.next();
        if (m_version == DRW::AC1015 && !m_legacyModelChainActive) {
            // Tables are minted before reserved source entities are emitted.
            const auto prior = handle - 1u;
            if ((!m_blockOwnedEntityHandles.empty()
                 && m_blockOwnedEntityHandles.rbegin()->second == prior)
                || (m_handles.isExplicitlyReserved(prior) && !hasEmittedDwgObjectHandle(prior)))
                return m_handles.next();
        }
        return handle;
    }

    std::uint32_t nextEntityHandle(const DRW_Entity& entity);

    /// Apply the active BLOCK content scope to one entity and resolve a named
    /// INSERT to its registered BLOCK_RECORD handle when needed.
    void prepareBlockOwnedEntity(DRW_Entity& entity);

    /// Record a successfully encoded entity in the active BLOCK content scope.
    bool canRecordBlockOwnedEntity(const DRW_Entity& entity) const;
    bool recordBlockOwnedEntity(const DRW_Entity& entity,
                                std::uint32_t *ownerHandle = nullptr);
    bool ensureDwgGroupMemberTargetIndex();

    /// Record a successfully encoded INSERT in the BLOCK_RECORD it targets.
    /// R2000+ stores this reverse reference in the target record's handle
    /// stream; unresolved targets remain unlisted for compatibility.
    bool recordBlockInsertReference(const DRW_Entity& entity);
    bool validateDwgLayoutBlockAssociations(
        std::uint32_t& modelLayoutHandle,
        std::uint32_t& paperLayoutHandle) const;

    /// Publish the final frame layout and handle tokens after the corresponding
    /// object-map entry has been committed. The merge offsets are measured in
    /// the final serialized data segment.
    bool captureLastDwgObjectHandleOccurrences(
        std::uint64_t mergedStringBaseBit = 0,
        std::uint64_t mergedHandleBaseBit = 0,
        bool stringsMergedIntoData = false,
        bool handlesMergedIntoData = false);

    /// Raw custom entities are accepted only when their validated owner names
    /// an emitted user BLOCK_RECORD. This keeps replay and entMap publication
    /// atomic at the object boundary.
    bool canRecordRawBlockOwnedEntity(
        const DRW_UnsupportedObject& object) const;
    bool recordRawBlockOwnedEntity(const DRW_UnsupportedObject& object);

    /// Configure the primary DWG text codec and the secondary byte codec used
    /// by ENC names after a derived writer selects its target version.
    void configureTextCodec();

    /// Return the file-header codepage id corresponding to $DWGCODEPAGE.
    /// Unknown or absent values use the DWG ANSI_1252 default.
    std::uint16_t fileCodePageId() const;

protected:
    struct PendingModelerDataStorageReplay {
        std::uint32_t modelerHandle {0};
        std::uint64_t recordHandle {0};
        std::string recordHandleKey;
        std::uint32_t ownerHandle {DRW::NoHandle};
        std::uint32_t segmentIndex {0};
        std::uint32_t schemaIndex {0};
        // Owned until finalization because write callbacks may supply a
        // short-lived typed modeler object.
        std::vector<std::uint8_t> payload;
        bool hasPayloadMarker {false};
        std::uint32_t payloadMarkerOffset {0};
        std::uint32_t payloadMarkerLength {0};
        std::string payloadMarkerSection;
    };

    /// Close pending AC1027+ modeler/DataStorage joins against the raw AcDs
    /// section before a derived writer emits the final file container.
    bool validatePendingModelerDataStorageReplay(
        const DRW_DataStorageSection* section,
        const std::uint8_t* sectionBytes,
        std::size_t sectionByteLength) const;

    bool hasEmittedDwgObjectHandle(std::uint32_t handle) const;
    bool publishDwgObjectMapEntry(std::uint32_t handle,
                                  std::uint32_t frameOffset);

    bool blockControlEmitted() const { return m_blockControlEmitted; }

    /// Populate m_header's ctrl-handle fields with canonical reserved values
    /// where they are still zero (caller may have pre-filled them on read).
    /// Called from writeDwgHeader (and overrides) so the HEADER section's
    /// control-handle block references the right objects.
    void initHeaderControlHandles();

    /// Per-section-frame helper: emit BEGIN sentinel + 4-byte RL size
    /// placeholder, mark the start offset.  Returns the byte offset of
    /// the placeholder RL so `endSentinelSection` can patch it.
    size_t beginSentinelSection(const std::uint8_t (&beginSentinel)[16]);

    /// Per-section-frame helper: emit END sentinel + CRC16 LE over the
    /// section bytes between begin sentinel and end sentinel.  Patches
    /// the RL size at `sizeOffset` with the actual payload size.
    void endSentinelSection(size_t sectionStart, size_t sizeOffset,
                            const std::uint8_t (&endSentinel)[16],
                            size_t unknownTailBytes = 0);

protected:
    DRW_TextCodec m_textCodec;

    /// Scratch buffer for the in-flight object body (DATA section).
    /// Cleared at every `beginObject` call.
    dwgBufferW m_objectBody;

    /// Scratch buffer for string fields (AC1024+ only — strings are
    /// written into the tail of the data section before the handle
    /// section).  Ignored by dwgWriter15/18 finishObject.
    dwgBufferW m_objectStrings;

    /// Scratch buffer for handle fields (AC1024+ only — handles are
    /// written into a separate handle section after the data section).
    /// Ignored by dwgWriter15/18 finishObject.
    dwgBufferW m_objectHandles;

    /// Handle of the in-flight object (set by `beginObject`, cleared
    /// at `finishObject`).  Used to record the (handle, offset) pair.
    std::uint32_t m_currentHandle {0};

    DRW::DwgObjectFrameReceipt m_lastDwgObjectFrame;
    bool m_lastDwgObjectFrameValid {false};
    std::uint64_t m_nextDwgObjectFrameGeneration {1};

    /// Sticky failure state for legacy frame assembly and finalization.
    bool m_frameWriteError {false};

    /// Object-map collector.  Each entry is `(handle, byte-offset of
    /// the object's MS prefix in m_buf)`.  Sorted by handle in
    /// `writeDwgHandles` before page emission for monotonic deltas.
    std::vector<std::pair<std::uint32_t, std::uint32_t>> m_objectMap;
    // Mirrors emitted handles for average-constant duplicate/membership
    // checks while m_objectMap remains in wire-offset append order.
    std::unordered_set<std::uint32_t> m_emittedDwgObjectHandles;

    /// Modeler entities admitted with an external AcDs/SAB record. These
    /// copied, bounded identities are closed against the exact raw section
    /// before AC1027+ finalize; they never authorize geometry re-encoding.
    std::vector<PendingModelerDataStorageReplay>
        m_pendingModelerDataStorageReplay;
    std::size_t m_pendingModelerDataStoragePayloadBytes {0};

    /// Writing context: maps normalised (upper-case) table record names
    /// to their allocated DWG handles.  Pre-seeded with standard entries;
    /// extended by add*() as user records are registered.  Used by
    /// encodeEntity() to resolve layer/ltype names to handles.
    DRW_WritingContext m_writingCtx;

    /// Pending user-defined table records.  Populated by add*() during
    /// the table-callback phase; consumed by writeDwgObjects().
    std::vector<std::pair<std::uint32_t, DRW_LType>>     m_pendingLTypes;
    std::vector<std::pair<std::uint32_t, DRW_Layer>>     m_pendingLayers;
    // Real data for the reserved "0" layer (fixed handle 0x12). Captured in
    // addLayer() and emitted via emitLayerRecord() so its plot flag / color /
    // linetype round-trip, instead of a default stub that loses them.
    DRW_Layer m_layer0;
    bool      m_haveLayer0{false};
    std::vector<std::pair<std::uint32_t, DRW_Textstyle>> m_pendingStyles;
    std::vector<std::pair<std::uint32_t, DRW_UCS>>        m_pendingUcs;
    std::vector<std::pair<std::uint32_t, DRW_View>>      m_pendingViews;
    std::vector<std::pair<std::uint32_t, DRW_Vport>>     m_pendingVports;
    std::vector<std::pair<std::uint32_t, DRW_ViewportEntityHeader>>
        m_pendingViewportEntityHeaders;
    // Derived membership view for duplicate viewport-header admission.
    // The vector remains authoritative for emission order and is restored by
    // public-write rollback; rollback invalidates this cache.
    mutable bool m_pendingViewportEntityHeaderIndexReady {false};
    mutable std::unordered_set<std::uint32_t>
        m_pendingViewportEntityHeaderHandles;
    std::vector<std::pair<std::uint32_t, DRW_Dimstyle>>  m_pendingDimstyles;
    std::vector<std::pair<std::uint32_t, DRW_AppId>>     m_pendingAppIds;

    // Populated only after every deferred table/control record has emitted
    // successfully.  A failed write never exposes a completion result.
    std::set<std::uint32_t> m_emittedDwgTableRecordHandles;
    std::set<std::uint32_t> m_emittedDwgTableControlHandles;
    bool m_dwgTableRecordsComplete {false};

    std::vector<DRW::DwgNamedObjectDictionaryEntry>
        m_pendingDwgNamedObjectDictionaryEntries;
    std::vector<DRW::DwgNamedObjectDictionaryEntry>
        m_emittedDwgNamedObjectDictionaryEntries;
    bool m_dwgNamedObjectDictionaryComplete {false};
    std::uint32_t m_plotSettingsDictionaryHandle {0};
    std::vector<std::uint32_t> m_canonicalLayerHandles;
    bool m_canonicalLayerNameModeFrozen {false};
    bool m_canonicalLayerExtendedNames {false};
    std::uint32_t m_canonicalPlotTarget {0};
    std::uint32_t m_canonicalPlotDictionary {0};
    std::uint32_t m_canonicalPlaceholderOwner {0};
    bool m_canonicalPlotDictionarySeen {false};
    bool m_canonicalPlaceholderSeen {false};
    std::uint32_t m_defaultPlotStyleDictionaryHandle {0};
    std::uint32_t m_defaultPlotStylePlaceholderHandle {0};
    bool m_defaultPlotStyleGraphEmitted {false};
    std::array<std::uint32_t, 4> m_defaultMaterialHandles {{0, 0, 0, 0}};
    bool m_defaultMaterialGraphEmitted {false};
    bool m_writingDefaultMaterialGraph {false};
    bool m_defaultMaterialConflict {false}; // sticky even across object rollback

    bool m_writingDefaultPlotStyleGraph {false}; // scoped internal emission only
    bool m_deferredPlotSettingsDictionary {false};
    bool m_deferredPlotSettingsDictionaryEmitted {false};
    std::vector<DRW_Dictionary::Entry> m_deferredPlotSettingsEntries;
    std::vector<DRW::DwgNamedObjectDictionaryEntry>
        m_pendingDwgGroupDictionaryEntries;
    std::vector<DRW::DwgNamedObjectDictionaryEntry>
        m_emittedDwgGroupDictionaryEntries;
    std::vector<DRW::DwgNamedObjectDictionaryEntry>
        m_emittedDwgGroupFrames;
    bool m_dwgGroupDictionaryComplete {false};
    // Derived admission and emission indexes avoid rescanning the dictionary
    // vectors for every registered/emitted GROUP. Rollback restores the
    // authoritative vectors and invalidates these disposable views.
    mutable bool m_pendingDwgDictionaryIndexesReady {false};
    mutable std::unordered_set<std::string>
        m_pendingDwgNamedObjectDictionaryNames;
    mutable std::unordered_set<std::uint32_t>
        m_pendingDwgNamedObjectDictionaryChildHandles;
    mutable std::unordered_set<std::string> m_pendingDwgGroupNames;
    mutable std::unordered_set<std::uint32_t> m_pendingDwgGroupHandles;
    mutable bool m_emittedDwgGroupEntryIndexReady {false};
    mutable std::unordered_map<std::uint32_t, std::size_t>
        m_emittedDwgGroupEntryIndexes;
    mutable bool m_emittedDwgGroupFrameIndexReady {false};
    mutable std::unordered_set<std::uint32_t>
        m_emittedDwgGroupFrameHandles;

    /// Published only after the deferred BLOCK_CONTROL transaction completes.
    std::vector<DRW::DwgBlockWriteRecord> m_emittedDwgBlockRecords;
    std::set<std::uint32_t> m_emittedDwgBlockEntityHandles;
    bool m_dwgBlockStructureComplete {false};

    /// Resolve named APPID/LAYER EED references into the writer's final
    /// table-handle namespace before an entity serializes its common header.
    bool prepareEntityEed(DRW_Entity& entity);
    bool prepareTableEntryEed(
        const DRW_TableEntry& entry,
        std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
        std::vector<DRW_Entity::PendingHandleRef>& layerRefs) const;

    bool m_entityEedWriteFailure {false};
    bool m_objectEedWriteFailure {false};

    // Only the current public single-entity write can be rolled back by the
    // facade. Normal entity checkpoints are bounded; class-associated frames
    // retain the full compound checkpoint as a rare compatibility fallback.
    EntityFrameCheckpoint m_lastEntityFrameCheckpoint;
    CompoundWriteCheckpoint m_lastEntityCompoundCheckpoint;
    bool m_lastEntityWriteCheckpointValid {false};
    bool m_lastEntityWriteUsesCompoundCheckpoint {false};

    DRW_LType m_ltypeByBlock;
    DRW_LType m_ltypeByLayer;
    DRW_LType m_ltypeContinuous;
    bool m_haveLtypeByBlock {false};
    bool m_haveLtypeByLayer {false};
    bool m_haveLtypeContinuous {false};
    DRW_Textstyle m_standardStyle;
    bool m_haveStandardStyle {false};
    DRW_Vport m_activeVport;
    bool m_haveActiveVport {false};
    DRW_Dimstyle m_standardDimstyle;
    bool m_haveStandardDimstyle {false};

    friend class dwgRW;
    bool encodeEntityWithSurface(DRW_Entity* ent, DRW_Polyline* surface);
    static constexpr std::uint8_t kAfterFirstDeferredTableRecord = 1;
    static constexpr std::uint8_t kAfterFirstBlockRecord = 2;
    static constexpr std::uint8_t kBeforeEndBlockFrame = 3;
    static constexpr std::uint8_t kAfterEndBlockFrame = 4;
    static constexpr std::uint8_t kAfterDefaultPlotStyleDictionary = 5;
    static constexpr std::uint8_t kAfterDefaultMaterialDictionary = 6;
    static constexpr std::uint8_t kAfterEmptyGroupFrame = 7;
    static constexpr std::uint8_t kAfterSelectedPlanarLineFrame = 8;
    static constexpr std::uint8_t kAfterSelectedLtypeControlFrame = 9;
    static constexpr std::uint8_t kAfterSelectedBlockRecordFrame = 10;
    static constexpr std::uint8_t kBeforeLegacyLinkAdmission = 11;
    bool consumeWriteFailurePointForTest(std::uint8_t point) noexcept {
        if (m_writeFailurePointForTest != point)
            return false;
        m_writeFailurePointForTest = 0;
        return true;
    }
    std::uint8_t m_writeFailurePointForTest {0};

    // One-shot permission for the exact child currently emitted by the
    // AC1021 POLYLINE facade. Its owner is the polyline, not the block.
    DRW_Entity* m_ac1021PolylineChildPermit {nullptr};
    // Exact child of the INSERT currently being written by the facade.
    DRW_Entity* m_insertChildPermit {nullptr};
    bool m_writingAc1021PolylineVertexGroup {false};
    bool m_writingExactIndex {false};

private:
    /// Test-only fault injection used by the DWG transaction regressions.
    /// Normal writers leave this at zero.
    void setWriteFailurePointForTest(std::uint8_t point) noexcept {
        m_writeFailurePointForTest = point;
    }

    /// File offset of the first section-locator record byte.  Used by
    /// `finalize()` to back-patch addresses + sizes.  Set during
    /// `writeFileHeaderStub`.
    std::uint32_t m_recordsOffset {0};

    /// Number of section-locator records emitted.  R2000 writes the
    /// canonical HEADER, CLASSES, HANDLES, ObjFreeSpace, Template, and
    /// AuxHeader records.
    std::uint8_t m_numSections {6};

    enum class BlockOwnerKind : std::uint8_t {
        OrdinaryBlock,
        PaperLayout
    };

    struct PendingUserBlock {
        std::uint32_t blockRecordHandle {0};
        std::uint32_t layoutHandle {0};
        BlockOwnerKind ownerKind {BlockOwnerKind::OrdinaryBlock};
        std::uint32_t blockHandle {0};
        std::uint32_t endBlockHandle {0};
        std::string name;
        DRW_Coord basePoint;
        int insUnits {0};
        bool hasWriteMetadata {false};
        DwgBlockRecordWriteMetadata writeMetadata;
        std::vector<std::uint32_t> entityHandles;
        std::vector<std::uint32_t> insertHandles;
        bool hasExpectedInsertHandles {false};
        std::vector<std::uint32_t> expectedInsertHandles;
    };

    struct EmittedLayoutAssociation {
        std::uint32_t layoutHandle {0};
        std::uint32_t paperSpaceBlockRecordHandle {0};
        std::uint32_t parentDictionaryHandle {0};
        std::string name;
    };

    struct EmittedLayoutDictionary {
        std::uint32_t handle {0};
        std::uint32_t parentHandle {0};
        std::vector<DRW::DwgNamedObjectDictionaryEntry> entries;
    };

    struct EmittedDwgDictionary {
        std::uint32_t handle {0};
        std::uint32_t parentHandle {0};
        int cloning {0};
        int hardOwner {0};
        std::vector<DRW::DwgNamedObjectDictionaryEntry> entries;
    };

    struct EmittedEmptyExtensionDictionary {
        std::uint32_t handle {0};
        std::uint32_t parentHandle {0};
    };

    struct EmittedDwgTableStyle {
        std::uint32_t handle {0};
        std::uint32_t parentHandle {0};
        UTF8STRING name;
    };

    bool ensureUserBlockIndex() const;
    PendingUserBlock* findUserBlock(std::uint32_t blockRecordHandle);
    const PendingUserBlock* findUserBlock(
        std::uint32_t blockRecordHandle) const;
    void invalidateUserBlockIndex() noexcept;
    bool ensurePendingDwgDictionaryIndexes() const;
    void invalidatePendingDwgDictionaryIndexes() noexcept;
    bool ensurePendingViewportEntityHeaderIndex() const;
    void invalidatePendingViewportEntityHeaderIndex() noexcept;
    bool ensureEmittedDwgGroupEntryIndex() const;
    void invalidateEmittedDwgGroupEntryIndex() noexcept;
    bool ensureEmittedDwgGroupFrameIndex() const;
    void invalidateEmittedDwgGroupFrameIndex() noexcept;

    std::uint32_t defineBlockImpl(const std::string& name,
                                  const DRW_Coord& basePoint, int insUnits,
                                  DwgBlockRecordWriteMetadata* metadata,
                                  std::uint32_t layoutHandle = 0,
                                  const std::vector<std::uint32_t>*
                                      expectedInsertHandles = nullptr);

    /// User-defined blocks from defineBlock(). The Block/ENDBLK entities are
    /// emitted immediately, while the Block_Record is deferred until after
    /// the balanced block-content scopes have recorded block-owned entities.
    std::vector<PendingUserBlock> m_userBlocks;
    std::vector<EmittedLayoutAssociation> m_emittedLayoutAssociations;
    std::vector<EmittedLayoutDictionary> m_emittedLayoutDictionaries;
    std::vector<EmittedDwgDictionary> m_emittedDwgDictionaries;
    std::vector<EmittedEmptyExtensionDictionary> m_emittedEmptyExtensionDictionaries;
    std::vector<std::uint32_t> m_rejectedDwgObjectHandles;
    bool m_rejectedDwgHandleOverflow {false};
    std::vector<EmittedDwgTableStyle> m_emittedDwgTableStyles;
    std::unordered_map<std::string, std::uint32_t> m_userBlockHandles;
    // Lazily sorted handle-to-vector-index view for repeated owner lookups.
    // It is derived state and invalidated whenever the block vector changes.
    mutable std::vector<std::pair<std::uint32_t, std::size_t>>
        m_userBlockIndex;
    mutable bool m_userBlockIndexReady {false};
    std::uint32_t m_activeUserBlockRecordHandle {0};
    // Once BLOCK_CONTROL and all BLOCK_RECORD lists are emitted, adding an
    // entity or block would leave it unreachable from the ownership graph.
    bool m_blockControlEmitted {false};
    // Modelspace and paperspace are real BLOCK_RECORD owners in R2004+ and
    // use entmode 2/1 (no owner handle) on their entities.  Their owned-handle
    // lists are emitted only after writeEntities() has supplied all members.
    std::vector<DRW_DwgLegacyModelChainEntry> m_legacyModelChain;
    std::vector<DRW_DwgLegacyModelChainEntry> m_legacyPaperSpaceChain;
    std::vector<DRW_DwgLegacyModelChainEntry> m_legacyBlockContent;
    DRW_DwgLegacyEmptyBlock m_legacyEmptyBlock;
    bool m_legacyEmptyBlockActive {false};
    std::map<std::uint32_t, DRW_DwgLegacyInsertChain> m_legacyInsertChains;
    std::map<std::uint32_t, std::pair<std::uint32_t, std::size_t>> m_legacyInsertChildOwners;
    std::map<std::uint32_t, DRW_DwgLegacyPolylineChain> m_legacyPolylineChains;
    std::map<std::uint32_t, std::pair<std::uint32_t, std::size_t>> m_legacyPolylineChildOwners;
    std::set<std::uint32_t> m_legacyModelChainHandles;
    bool m_legacyModelChainActive {false};
    bool m_legacyModelChainConflict {false};
    bool m_legacyPolylineWriting {false};
    bool m_legacyInsertWriting {false};
    bool m_legacyPlannedFrameWriting {false};
    std::vector<std::uint32_t> m_modelSpaceEntityHandles;
    std::vector<std::uint32_t> m_paperSpaceEntityHandles;
    std::vector<std::uint32_t> m_modelSpaceInsertHandles;
    std::vector<std::uint32_t> m_paperSpaceInsertHandles;
    // Order by entity first so the monotonic allocator can inspect its
    // predecessor in constant time even after out-of-order callbacks or rollback.
    using OwnedHandle = std::pair<std::uint32_t, std::uint32_t>; // owner, entity
    struct ByEntityHandle {
        bool operator()(const OwnedHandle& a, const OwnedHandle& b) const noexcept {
            return a.second == b.second ? a.first < b.first : a.second < b.second;
        }
    };
    std::set<OwnedHandle, ByEntityHandle> m_blockOwnedEntityHandles;
    // Reverse INSERT references are indexed by target BLOCK_RECORD and
    // INSERT handle so list admission and rollback remain bounded.
    std::unordered_set<std::uint64_t> m_blockInsertReferenceHandles;
    // Lazily derived from the owner+handle index once entity callbacks finish.
    // GROUP validation uses this sorted handle view to avoid rescanning every
    // owner vector for each group member.
    std::vector<std::uint32_t> m_dwgGroupMemberTargetHandles;
    bool m_dwgGroupMemberTargetIndexReady {false};
    // (vertex, GROUP) edges backed by an emitted AC1021 model-space
    // POLYLINE frame and an exactly emitted reciprocal reactor. The ledger
    // preserves insertion order for compound and outer-transaction rollback.
    std::vector<std::pair<std::uint32_t, std::uint32_t>> m_ac1021PolylineGroupVertexLedger;
    std::set<std::pair<std::uint32_t, std::uint32_t>> m_ac1021PolylineGroupVertexIndex;
};

#endif // DWGWRITER15_H
