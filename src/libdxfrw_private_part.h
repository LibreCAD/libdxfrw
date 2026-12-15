// SPDX-License-Identifier: GPL-2.0-or-later
// Declaration fragment for libdxfrw.h. Direct inclusion loads the umbrella.
#if !defined(LIBDXFRW_DXF_RW_ASSEMBLING)
#include "libdxfrw.h"
#else
#ifndef LIBDXFRW_DXF_RW_PRIVATE_PART_H
#define LIBDXFRW_DXF_RW_PRIVATE_PART_H
private:
    bool writeImpl(DRW_Interface *interface_, DRW::Version ver, bool bin,
                   DRW_StagedFileVerifier verifier, void* context);
    bool writeTables(const char** outputStage);
    bool writeRawDxfGroupsInternal(
        const std::vector<DRW_Variant>& groups,
        const std::vector<UTF8STRING>& rawValues,
        bool hasRawValues, DRW::Version sourceVersion,
        bool remapSourceHandles, bool useLegacyClassifier,
        bool sortEntsTableRecord,
        const std::vector<std::pair<std::size_t, std::string>>*
            stringOverrides,
        bool allowMaterialUnsignedColorValues,
        bool allowVisualStyleUnsignedColorValues,
        const std::vector<std::pair<std::size_t, std::int32_t>>*
            int32Overrides);
    bool writeRawDxfEntityGroups(
        const std::vector<DRW_Variant>& groups,
        const std::vector<UTF8STRING>& rawValues, bool hasRawValues,
        DRW::Version sourceVersion, bool remapSourceHandles,
        bool useLegacyClassifier, bool sortEntsTableRecord,
        int ownerOverrideGroupIndex, std::uint32_t emittedOwnerOverride,
        bool remapEntityXdataHandleReferences,
        const std::vector<std::pair<std::size_t, std::string>>*
            stringOverrides,
        bool allowMaterialUnsignedColorValues,
        const std::vector<std::pair<std::size_t, std::int32_t>>*
            int32Overrides = nullptr,
        bool allowVisualStyleUnsignedColorValues = false);
    bool writeRawDxfObjectInternal(
        DRW_RawDxfObject *obj, std::uint32_t ownerOverride,
        const std::vector<std::pair<std::size_t, std::string>>*
            stringOverrides,
        const std::vector<std::pair<std::size_t, std::int32_t>>*
            int32Overrides = nullptr);
    bool writeXRecordInternal(DRW_XRecord *ent,
                              bool allowDwgCompatibilityCodes,
                              bool allowLayerStateGroup370,
                              bool allowAdskMaterialCompatibility,
                              bool allowAdskMaterialWideCompatibility);
    void beginDxfReadRetainedBudget();
    bool appendDxfReadHeaderComment(const std::string& comment);
    bool recordDxfTableRow() noexcept;
    DRW::Version version { DRW::UNKNOWNV };
    DRW::Version m_sourceVersion { DRW::UNKNOWNV };
    DRW::error error {DRW::BAD_NONE};
    bool m_writeError {false};
    std::size_t m_dxfTableRowCount {0};
    bool m_dxfTableRowCountActive {false};
    // LTYPE precedes STYLE in TABLES. Check these source identities after
    // STYLE emission before publishing the drawing.
    std::vector<std::pair<std::uint32_t, std::uint32_t>>
        m_pendingLTypeStyleReferences;
    // Internal compatibility-probe switch. The standalone-safe classifier
    // remains the default for all public read/write calls.
    bool m_useTargetLegacyClassifier {false};
    DRW::DxfTextEncoding m_dxfTextEncoding {DRW::DxfTextEncoding::Declared};
    DRW::DxfCodePagePolicy m_dxfCodePagePolicy {DRW::DxfCodePagePolicy::Compatible};
    bool m_mPolygonPolylinePathsOnly {false};
    bool m_mPolygonPolylinePathsOnlySelected {false};
    std::string fileName;
    std::string codePage;
    bool binFile {false};
    std::size_t m_dxfReadRecordBudget {
        4u * 1024u * 1024u};
    std::size_t m_dxfReadTokenByteBudget {1024u * 1024u};
    std::size_t m_dxfReadInputByteBudget {1024u * 1024u * 1024u};
    std::size_t m_dxfReadDecodeWorkBudget {
        1024u * 1024u * 1024u};
    std::size_t m_dxfReadTypedVariantNodeBudget {1024u * 1024u};
    std::size_t m_dxfReadRetainedByteBudget {1024u * 1024u * 1024u};
    std::shared_ptr<DxfReadRetainedBudget> m_activeDxfReadRetainedBudget;
    std::size_t m_dxfHeaderCommentRetainedBytes {0};
    // Armed only after this operation constructs its reader. Early argument
    // failure must not report a token flag left by a previous interrupted read.
    bool m_readTokenBudgetActive {false};
    bool m_readInputByteBudgetActive {false};
    bool m_readDecodeWorkBudgetActive {false};
    std::unique_ptr<dxfReader> reader;
    std::unique_ptr<dxfWriter> writer;
    DRW_Interface *iface {nullptr};
    DRW_Header header;
//    int section;
    std::string nextentity;
    // A code-0 token may legitimately have an empty value. Keep cursor
    // presence separate from the token text so an empty boundary is an error,
    // not an implicit "no pending record" state.
    bool m_hasPendingEntityBoundary {false};
    bool m_readingBlockEntities {false};
    /// Mints monotonic, collision-free code-5 handles for the DXF write path.
    /// Seeded with the codec's fixed structural literals (seedReservedDxf) plus
    /// every raw-net handle the filter reserves before write(); next() then
    /// skips that whole set, so a minted handle can never duplicate a fixed-low
    /// or preserved-raw handle. Replaces the old `int entCount` + handle floor.
    std::unique_ptr<HandleAllocator> m_handleAllocator;
    bool m_handleReservationFailed {false};
    // A reservation may be requested before write().  Generations distinguish
    // a new failure from the failure already consumed by an earlier attempt,
    // so a codec can be retried without silently hiding a fresh overflow.
    std::uint64_t m_reservationFailureGeneration {0};
    std::uint64_t m_consumedReservationFailureGeneration {0};
    DRW_OperationDiagnostic m_lastDiagnostic;
    struct DxfIdentityDeliveryLedger {
        DxfIdentityDeliveryState state;
        std::size_t maxSections{1024u},maxRecords{100000u},maxCandidates{400000u};
        std::size_t maxBytes{64u*1024u*1024u},maxWork{128u*1024u*1024u};
        std::uint64_t sequence{0};
        DRW_DxfIdentitySource source;
        DxfIdentityDeliveryTicketPtr ticket;
    };
    DxfIdentityDeliveryLedger m_dxfIdentityDelivery;
    void beginDxfIdentityDelivery() noexcept;
    void captureDxfIdentityDelivery(const DRW_DxfIdentitySource&) noexcept;
    struct DxfEntitiesDeliveryLedger {
        struct Scope {DRW_DxfEntitiesSource source;DRW_DxfEntitiesDeliverySource delivery;
            DxfEntitiesDeliveryTicketPtr ticket;bool delivered{false};};
        DxfEntitiesDeliveryState state;
        std::size_t maxScopes{1024u},maxRecords{100000u},maxGroups{4000000u},maxDispatches{100000u},maxEvents{4000000u};
        std::size_t maxBytes{64u*1024u*1024u},maxWork{128u*1024u*1024u};
        std::uint64_t sequence{0};std::vector<Scope> scopes;
        const DRW_DxfEntitiesSource* sourcePublication{nullptr};
        const DRW_DxfEntitiesDeliverySource* manifestPublication{nullptr};
        DxfEntitiesDeliveryTicketPtr activeTicket;
    };
    DxfEntitiesDeliveryLedger m_dxfEntitiesDelivery;
    void beginDxfEntitiesDelivery() noexcept;
    std::size_t captureDxfEntitiesSource(const DRW_DxfEntitiesSource&) noexcept;
    void captureDxfEntitiesManifest(std::size_t,const DRW_DxfEntitiesDeliverySource&) noexcept;
    DxfAcdsSourceLedger m_dxfAcdsSourceLedger;
    const DRW_RawDxfSection* m_dxfAcdsActiveSource{nullptr};
    bool captureDxfAcdsSection(const DRW_RawDxfSection&) noexcept;
    void resetDxfAcdsSourceLedger() noexcept;
    DRW_DxfTextReadObservations m_textReadObservations;
    DRW::DxfTextWritePolicy m_dxfTextWritePolicy{DRW::DxfTextWritePolicy::Compatible};
    bool m_readTextObservationsActive {false};
    bool m_wholeOperationActive {false};
    bool m_dxfWriteAttemptActive {false};
    // XDATA APPID names are gathered during BLOCK_RECORD precollection when
    // available and during emission for streamed callbacks. Missing registrations
    // are rejected as soon as the APPID table closes and again before commit.
    std::unordered_set<std::string> m_registeredDxfXdataAppIds;
    std::unordered_set<std::string> m_requiredDxfXdataAppIds;
    // Closed after emission, including the consumer veto and publication.
    // WholeOperationScope releases this phase on every admitted exit.
    bool m_dxfWriteFinalizing {false};
    bool m_dxfWriteInspecting {false};
    bool m_dxfNoRawSectionsPolicy {false};
    bool m_dxfNoRawSectionsSelected {false};
    bool m_dxfNoRawSectionsObserved {false};

    DxfObjectsWriteInspector m_dxfObjectsWriteInspector;
    DxfEntitySectionsWriteInspector m_dxfEntitySectionsWriteInspector;
    DxfHeaderWriteInspector m_dxfHeaderWriteInspector;
    DxfTablesWriteInspector m_dxfTablesWriteInspector;
    bool m_dxfStagedOutputAuthentication {false};
    using DxfStagedRangeVerifier =
        std::function<bool(std::streamoff, std::string_view)>;
    DxfStagedRangeVerifier m_dxfStagedRangeVerifier;
    bool reserveDxfObjectRecordHandle(std::uint32_t source, std::uint32_t& emitted);
    bool commitDxfObjectRecord(DxfWriterRecordScope& record, RecordStateScope& state,
                               std::uint32_t source, std::uint32_t emitted);
    bool verifyDxfStagedOutputRange(std::streamoff offset,
                                    std::string_view bytes);
    template <class Inspector>
    bool commitDxfWriteSection(DxfWriterRecordScope& record,
                               Inspector&& inspector);
    bool inspectDxfWriteSection(const DxfObjectsWriteInspector& inspector,
                                std::string_view bytes);
    bool m_dxfWriteRecordInventoryEnabled {false};
    std::size_t m_dxfWriteRecordInventoryLimit {4u * 1024u * 1024u};
    std::vector<DRW_Class> m_dxfClasses;
    bool m_dxfClassesFrozen {false};
    bool m_dxfClassesInputRejected{false};
    std::vector<DRW_RawDxfSection> m_rawDxfSections;
    // Rebuild consumers: private dxfRW layout change; see P8 ABI gate.
    bool m_dxfRawDxfSectionsInputRejected{false};
    std::vector<std::pair<std::string, std::string>> m_rootDictEntries;
    bool m_dxfRootDictEntriesInputRejected{false};
    /// Named-dictionary OBJECTS to emit verbatim in writeObjects (DXF path).
    /// Populated via setNamedDictObjects; empty by default so a fresh write is
    /// byte-identical.
    std::vector<DRW_Dictionary> m_namedDictObjects;
    bool m_dxfNamedDictObjectsInputRejected{false};
    /// TABLESTYLE source handles whose complete raw records are emitted by the
    /// owning adapter during this write.
    std::vector<std::uint32_t> m_resolvedTableStyleHandles;
    /// TABLESTYLE/base-style pairs proven unique in the rooted CELLSTYLEMAP.
    std::vector<std::pair<std::uint32_t, std::int32_t>>
        m_resolvedTableStyleBaseIds;
    /// Background targets validated in the adapter's rooted dictionary graph.
    std::vector<std::uint32_t> m_resolvedBackgroundHandles;
    /// SUN targets whose VPORT/VIEWPORT hard-owner graph was validated by the adapter.
    std::vector<std::uint32_t> m_resolvedSunHandles;
    /// SECTIONOBJECT targets uniquely resolved by the adapter's VIEW graph.
    std::vector<std::uint32_t> m_resolvedLiveSectionHandles;
    std::uint8_t m_dxfResolvedWriteInputRejectedMask{0u};
    /// Source linetypes used to attach metadata to canonical mandatory rows.
    std::vector<DRW_LType> m_canonicalLineTypeMetadata;
    bool m_dxfCanonicalLineTypeMetadataInputRejected{false};
    /// GROUP objects to typed-emit in writeObjects (DXF path). Populated via
    /// setGroups; empty by default so a fresh write is byte-identical.
    std::vector<DRW_Group> m_groups;
    // Per-attempt destinations, separate from committed object identities.
    // The vector also represents authored GROUPs with no source handle.
    std::vector<std::uint32_t> m_plannedDxfGroupHandles;
    std::map<std::uint32_t, std::uint32_t> m_plannedDxfGroupSourceHandles;
    bool m_dxfGroupPlanFrozen{false};
    bool m_dxfGroupsInputRejected{false};
    std::uint32_t m_generatedNodSourceHandle{0};
    std::uint32_t m_generatedGroupDictionarySourceHandle{0};
    std::unique_ptr<const DRW_Dictionary> m_generatedNodSource;
    std::unique_ptr<const DRW_Dictionary> m_generatedGroupDictionarySource;
    std::unique_ptr<const DRW_Dictionary> m_generatedImageDictionarySource;
    std::uint64_t m_generatedImageDictionaryGeneration{0};
    std::uint32_t m_plannedImageDictionaryHandle{0};
    // Rebuild consumers: these attempt-local fields change dxfRW layout.
    // Zero means the caller supplied the graph or the target does not use one.
    std::uint32_t m_dxfDefaultPlotDictionary{0};
    std::uint32_t m_dxfDefaultPlotPlaceholder{0};
    std::string m_dxfDefaultPlotDictionaryRecord;
    // Caller declaration persists across attempts; targets and proofs do not.
    std::uint32_t m_dxfCallerPlotDictionarySource{0};
    std::uint32_t m_dxfCallerPlotPlaceholderSource{0};
    std::uint32_t m_dxfCallerPlotDictionaryTarget{0};
    std::uint32_t m_dxfCallerPlotPlaceholderTarget{0};
    bool m_dxfCallerPlotDictionaryWritten{false};
    bool m_dxfCallerPlotPlaceholderWritten{false};
    // Output handles named by ACAD_REACTORS in an admitted raw caller graph.
    // Verified against the finalized record inventory before publication.
    std::vector<std::uint32_t> m_dxfCallerPlotReactorTargets;
    std::map<std::uint32_t, std::uint32_t> m_plannedImageSourceHandles;
    /// Numeric handle -> replacement handle, applied by writeRawDxfObject to the
    /// few raw objects whose original handle collides with a fixed structural
    /// literal. Empty by default (raw handles emitted verbatim).
    std::map<std::uint32_t, std::uint32_t> m_handleRemap;
    bool m_dxfHandleRemapInputRejected{false};
    // Consumer-derived BLOCK_RECORD mappings live for one write attempt and
    // never overwrite the caller-owned setHandleRemap map above.
    std::map<std::uint32_t, std::uint32_t> m_dxfWriteHandleRemap;
    // Successful row encoders, separate from forward-reference preallocation.
    // The reverse index prevents two source identities borrowing one built-in.
    std::map<std::uint32_t, std::uint32_t> m_writtenDxfSourceTableHandles;
    std::map<std::uint32_t, std::uint32_t> m_writtenDxfTableSourceHandles;
    // Source VIEW rows completed by writeView(), used to admit CAMERA code-340
    // references only after the exact target record has been serialized.
    std::unordered_set<std::uint32_t> m_writtenDxfViewTableSources;
    std::function<std::uint32_t(std::uint32_t)> m_referenceResolver;
    // Attempted target-version omissions from the most recent admitted write.
    std::map<std::string, std::size_t> m_leftOut;
    bool wlayer0 {false};
    bool dimstyleStd {false};
    bool applyExt {false};
    bool writingBlock {false};
    bool m_collectingBlockRecords {false};
    bool m_dxfWriteBlockRemapPhase {false};
    int elParts {128};  /*!< parts number when convert ellipse to polyline */
    std::unordered_map<std::string,std::uint32_t> blockMap;
    std::vector<PendingDxfBlockRecord> m_pendingBlockRecords;
    std::unordered_set<std::string> m_emittedDxfBlockBodyNames;
    std::unordered_set<std::string> m_emittedDxfDimStyleNames;
    std::unordered_map<std::string, std::uint32_t>
        m_pendingDxfDimensionPictureBlocks;
    std::unordered_map<std::string, std::uint32_t>
        m_pendingDxfInsertBodyTargets;
    std::string m_currentDxfBlockName;
    bool m_dxfBlockSectionActive {false};
    bool m_dxfBlockSectionComplete {false};
    bool m_dxfFixedPaperContentActive {false};
    std::vector<DRW_Block_Record> m_sourceBlockRecords;
    bool m_dxfSourceBlockRecordsInputRejected{false};
    std::unordered_set<std::uint32_t> m_writtenDxfFieldSourceHandles;
    std::unique_ptr<DRW_Block> m_fixedModelSpaceBlockBegin;
    std::unique_ptr<DRW_Block> m_fixedPaperSpaceBlockBegin;
    std::unique_ptr<DRW_Block> m_fixedModelSpaceBlockEnd;
    std::unique_ptr<DRW_Block> m_fixedPaperSpaceBlockEnd;
    std::map<std::uint32_t, std::uint32_t> m_sourceBlockRecordHandles;
    bool m_requireResolvedBlockOwners {false};
    std::unordered_map<std::string,std::uint32_t> textStyleMap;
    std::unordered_map<std::uint32_t, std::string>
        m_sourceTextStyleNamesByHandle;
    std::unordered_map<std::uint32_t, std::string>
        m_sourceBlockRecordNamesByHandle;
    std::unordered_map<std::uint32_t, SourceLinetypeTarget>
        m_sourceLinetypeTargetsByHandle;
    std::unordered_map<std::string, std::uint32_t>
        m_pendingDxfDimstyleBlockResources;
    std::vector<DRW_ImageDef*> imageDef;  /*!< imageDef list */
    // Caller-owned configuration survives write-session resets; the runtime
    // pointer map and imageDef vector are rebuilt for every admitted write.
    std::map<ImageDefinitionKey, ImageDefinitionPlanEntry> m_sourceImageDefinitionPlan;
    std::map<const DRW_ImageDef*, const ImageDefinitionPlanEntry*> m_imagePlanSources;
    std::map<const DRW_ImageDef*, std::map<std::uint32_t, const DRW_ImageDefinitionReactor*>> m_imagePlanReactorSources;
    std::map<DRW_ImageDef*, std::map<std::uint32_t, std::uint32_t>> m_regeneratedImageSourceReactors;
    std::map<ImageDefinitionKey, DRW_ImageDef*> m_plannedImageDefinitions;

    // Mutations made while a RecordStateScope is active. Entries are appended
    // before a map/set mutation and removed in reverse order on rollback.
    std::vector<DxfWriteMutation> m_dxfWriteMutations;
    std::size_t m_recordStateScopeDepth {0};

    std::uint32_t currHandle {DRW::NoHandle};

    DRW_ParsingContext m_readingContext;
    /// Whether the first-record position is no longer available to identify
    /// the DXF Named Object Dictionary. A later ownerless DICTIONARY must not
    /// be promoted to root merely because it is the first dictionary parsed.
    bool m_objectsRootPositionPassed {false};
    bool m_dxfViewStyleRootObserved {false};
    DxfViewStyleNameRoute m_detailViewStyleNameRoute;
    DxfViewStyleNameRoute m_sectionViewStyleNameRoute;
    std::list<PendingDxfViewStyleName> m_pendingDxfViewStyleNames;
    DRW_WritingContext m_writingContext;
    // Raw carriers retain source code-5 lexemes up to DWG's 64-bit handle
    // width; keep exact values for duplicate detection during one read.
    std::set<std::uint64_t> m_readRawHandles;
#endif
#endif
