public:
    // Explicitly opt in to early per-MLINE style checks. An unavailable
    // preview is observable; ordinary typed/raw callbacks still run.
    void requireDwgMLineStylePreview(bool value) noexcept { m_requireMLinePreview = value; }
    bool wantsDwgMLineStylePreview() const noexcept override { return m_requireMLinePreview; }
    bool dwgMLineStylePreviewFailed() const noexcept { return m_mlinePreviewFailed; }
    std::uint32_t dwgMLineStylePreviewFailedEntity() const noexcept { return m_previewFailedEntity; }
    std::uint32_t dwgMLineStylePreviewFailedStyle() const noexcept { return m_previewFailedStyle; }
    void previewDwgMLineStyle(std::uint32_t entity, std::uint32_t style,
                              const DRW_MLineStyle* value) override {
        m_pendingMLinePreview = {};
        m_pendingMLinePreview.entity = entity;
        m_pendingMLinePreview.style = style;
        m_pendingMLinePreview.seen = true;
        if (!value || value->handle != style || value->name.empty()) {
            noteMLinePreviewFailure(entity, style);
            return;
        }
        try { m_pendingMLinePreview.name = value->name; }
        catch (...) { noteMLinePreviewFailure(entity, style); }
    }
    bool wantsLegacyBlockRecordSource(DRW::Version version) const noexcept override;
    void legacyBlockRecordSource(const DwgLegacyBlockRecordSourceTicket&) noexcept override;
    void legacyBlockRecordSourceFailed() noexcept override;
    // Source observation only. This does not permit DWG or DXF replay.
    bool enableVerifiedXRecordSource(std::uint32_t handle) noexcept;
    // Empty disables observation; nonempty sets are all-or-none per import.
    bool enableVerifiedXRecordSources(const std::vector<std::uint32_t>& handles) noexcept;
    // Selected AC1018 STYLE_CONTROL-to-STYLE source observation. It does not
    // authorize resource replay or output.
    bool enableVerifiedStyleResourceSource(std::uint32_t styleControl,
                                           std::uint32_t styleRecord) noexcept;
    static bool hasUnchangedVerifiedStyleResourceSource(
        const dx_data&, std::uint32_t styleControl,
        std::uint32_t styleRecord) noexcept;
    // Bounded AC1018 LTYPE_CONTROL plus Continuous/ByBlock/ByLayer source
    // observation. This never authorizes output or a producer-wide order.
    bool enableVerifiedLTypeResourceSource(std::uint32_t controlHandle,
        std::uint32_t ordinaryHandle, std::uint32_t byBlockHandle,
        std::uint32_t byLayerHandle) noexcept;
    static bool hasUnchangedVerifiedLTypeResourceSource(const dx_data&,
        std::uint32_t controlHandle, std::uint32_t ordinaryHandle,
        std::uint32_t byBlockHandle, std::uint32_t byLayerHandle) noexcept;
    static bool hasUnchangedVerifiedXRecordSource(
        const dx_data&, std::uint32_t handle) noexcept;
    static bool hasUnchangedVerifiedXRecordSources(
        const dx_data&, const std::vector<std::uint32_t>& handles) noexcept;
    // Opt-in same-import source observations only; never authorizes output.
    // Ordinary selections do not verify root XRECORD outgoing 360/361 pairs.
    // The stricter opt-in checks those three pairs; other graph dependencies
    // remain unverified. Reader classification binds class kind/names/number only;
    // other class metadata is callback data, not authenticated evidence.
    // Geometry selection binds its owner to the other candidates, not its
    // outgoing graph. Read with the overload matching the selected set; a
    // three-candidate selection cannot be read as a two-candidate bundle.
    bool enableVerifiedTableCandidates(const std::vector<std::uint32_t>& xrecords,
        std::uint32_t tableContent,std::uint32_t dataTable) noexcept;
    bool enableVerifiedTableCandidates(const std::vector<std::uint32_t>& xrecords,
        std::uint32_t tableContent,std::uint32_t dataTable,std::uint32_t tableGeometry) noexcept;
    // Binds the root XRECORD ordered references to all three selected frames.
    // This remains a source observation; it is not a graph or output certificate.
    bool enableVerifiedTableRoundtripCandidates(const std::vector<std::uint32_t>& xrecords,
        std::uint32_t tableContent,std::uint32_t dataTable,std::uint32_t tableGeometry) noexcept;
    // Stricter nine-child wire observation; still not output authorization.
    bool enableVerifiedTableRoundtripChildren(const std::vector<std::uint32_t>& xrecords,
        std::uint32_t tableContent,std::uint32_t dataTable,std::uint32_t tableGeometry) noexcept;
    // One-sided dictionary source evidence. Does not prove the selected TABLE
    // exists, is a TABLE, or points back to this dictionary; no output authority.
    bool enableVerifiedTableExtensionDictionary(const std::vector<std::uint32_t>& xrecords,
        std::uint32_t tableContent,std::uint32_t dataTable,std::uint32_t tableGeometry,
        std::uint32_t tableEntity,std::uint32_t dictionary) noexcept;
    // Reader-source H3 reciprocity only. The live TABLE model is not frozen or
    // compared; this observation is never authorization to write/output.
    bool enableVerifiedTableReciprocalSource(const std::vector<std::uint32_t>& xrecords,
        std::uint32_t tableContent,std::uint32_t dataTable,std::uint32_t tableGeometry,
        std::uint32_t tableEntity,std::uint32_t dictionary) noexcept;
    // Stricter opt-in: unique live TABLE must match a bounded private reader
    // snapshot. Still source evidence, never output or graph authorization.
    bool enableVerifiedTableModelSource(const std::vector<std::uint32_t>& xrecords,
        std::uint32_t tableContent,std::uint32_t dataTable,std::uint32_t tableGeometry,
        std::uint32_t tableEntity,std::uint32_t dictionary) noexcept;
    static bool hasUnchangedVerifiedTableProjectionSource(const dx_data&,
        const std::vector<std::uint32_t>& xrecords,
        std::uint32_t tableContent,std::uint32_t dataTable,std::uint32_t tableGeometry,
        std::uint32_t tableEntity,std::uint32_t dictionary) noexcept;
    std::uint32_t verifiedTableCacheBlockRecordSelection()
        const noexcept override;
    std::uint32_t verifiedTableCacheBlockSelection()
        const noexcept override;
    void verifiedTableCacheSource(
        const DwgVerifiedTableCacheSourceTicket&) noexcept override;
    // Reader-authenticated TABLESTYLE selected wire projection only; this
    // does not certify the complete typed model or grant output authority.
    bool enableVerifiedTableStyleSource(const std::vector<std::uint32_t>& xrecords,
        std::uint32_t tableContent,std::uint32_t dataTable,std::uint32_t tableGeometry,
        std::uint32_t tableEntity,std::uint32_t dictionary,std::uint32_t tableStyle) noexcept;
    // Style extension dictionary entries are numeric targets only; this does
    // not authenticate the target frames/types or authorize output.
    bool enableVerifiedTableStyleDictionarySource(const std::vector<std::uint32_t>& xrecords,
        std::uint32_t tableContent,std::uint32_t dataTable,std::uint32_t tableGeometry,
        std::uint32_t tableEntity,std::uint32_t dictionary,std::uint32_t style,
        std::uint32_t styleDictionary,std::uint32_t styleXRecord,std::uint32_t cellStyleMap) noexcept;
    static bool readVerifiedTableStyleDictionarySource(const dx_data&,
        const std::vector<std::uint32_t>& xrecords,
        std::uint32_t tableContent,std::uint32_t dataTable,std::uint32_t tableGeometry,
        std::uint32_t tableEntity,std::uint32_t dictionary,std::uint32_t style,
        std::uint32_t styleDictionary,std::uint32_t styleXRecord,std::uint32_t cellStyleMap,
        DwgTableStyleExtensionDictionaryAc1018Candidate::Result& result) noexcept;
    // Additionally binds the dictionary's first target to a reader-verified
    // XRECORD source and its owner/reactor to the selected dictionary. The map
    // target, text semantics, other dependencies and output remain unqualified.
    bool enableVerifiedTableStyleXRecordSource(const std::vector<std::uint32_t>& xrecords,
        std::uint32_t tableContent,std::uint32_t dataTable,std::uint32_t tableGeometry,
        std::uint32_t tableEntity,std::uint32_t dictionary,std::uint32_t style,
        std::uint32_t styleDictionary,std::uint32_t styleXRecord,std::uint32_t cellStyleMap) noexcept;
    // Opt-in selected CELLSTYLEMAP wire fields only, preserving source order;
    // does not certify the whole model, resources, graph or output.
    bool enableVerifiedTableCellStyleMapSource(const std::vector<std::uint32_t>& xrecords,
        std::uint32_t tableContent,std::uint32_t dataTable,std::uint32_t tableGeometry,
        std::uint32_t tableEntity,std::uint32_t dictionary,std::uint32_t tableStyle,
        std::uint32_t styleDictionary,std::uint32_t styleXRecord,std::uint32_t cellStyleMap) noexcept;
    static bool readVerifiedTableCellStyleMapSource(const dx_data&,
        const std::vector<std::uint32_t>& xrecords,
        std::uint32_t tableContent,std::uint32_t dataTable,std::uint32_t tableGeometry,
        std::uint32_t tableEntity,std::uint32_t dictionary,std::uint32_t tableStyle,
        std::uint32_t styleDictionary,std::uint32_t styleXRecord,std::uint32_t cellStyleMap,
        DwgCellStyleMapAc1018Candidate::Result& result) noexcept;
    // Composes the selected CELLSTYLEMAP bundle with same-import STYLE and
    // LTYPE control/record tickets. It verifies the selected profile's text
    // style and six border linetype handle targets; it grants no output or
    // font/rendering authority.
    bool enableVerifiedTableCellStyleResourceSource(
        const std::vector<std::uint32_t>& xrecords,
        std::uint32_t tableContent,std::uint32_t dataTable,std::uint32_t tableGeometry,
        std::uint32_t tableEntity,std::uint32_t dictionary,std::uint32_t tableStyle,
        std::uint32_t styleDictionary,std::uint32_t styleXRecord,std::uint32_t cellStyleMap,
        std::uint32_t styleControl,std::uint32_t styleRecord,
        std::uint32_t ltypeControl,std::uint32_t ordinaryLtype,
        std::uint32_t byBlockLtype,std::uint32_t byLayerLtype) noexcept;
    static bool readVerifiedTableStyleXRecordSource(const dx_data&,
        const std::vector<std::uint32_t>& xrecords,
        std::uint32_t tableContent,std::uint32_t dataTable,std::uint32_t tableGeometry,
        std::uint32_t tableEntity,std::uint32_t dictionary,std::uint32_t style,
        std::uint32_t styleDictionary,std::uint32_t styleXRecord,std::uint32_t cellStyleMap,
        DwgTableStyleRoundtripXRecordAc1018Candidate::Result& result) noexcept;
    static bool readVerifiedTableStyleSource(const dx_data&,
        const std::vector<std::uint32_t>& xrecords,
        std::uint32_t tableContent,std::uint32_t dataTable,std::uint32_t tableGeometry,
        std::uint32_t tableEntity,std::uint32_t dictionary,std::uint32_t tableStyle,
        DwgTableStyleAc1018Candidate::Result& result) noexcept;
    static bool hasUnchangedVerifiedTableModelSource(const dx_data&,
        const std::vector<std::uint32_t>& xrecords,
        std::uint32_t tableContent,std::uint32_t dataTable,std::uint32_t tableGeometry,
        std::uint32_t tableEntity,std::uint32_t dictionary) noexcept;
    static bool readVerifiedTableReciprocalSource(const dx_data&,
        const std::vector<std::uint32_t>& xrecords,
        std::uint32_t tableContent,std::uint32_t dataTable,std::uint32_t tableGeometry,
        std::uint32_t tableEntity,std::uint32_t dictionary,
        DwgTableEntityXDictionaryAc1018Candidate::Result& result) noexcept;
    static bool readVerifiedTableExtensionDictionary(const dx_data&,
        const std::vector<std::uint32_t>& xrecords,
        std::uint32_t tableContent,std::uint32_t dataTable,std::uint32_t tableGeometry,
        std::uint32_t tableEntity,std::uint32_t dictionary,
        DwgTableExtensionDictionaryAc1018Candidate::Result& result) noexcept;
    static bool readVerifiedTableRoundtripChildren(const dx_data&,
        const std::vector<std::uint32_t>& xrecords,
        std::uint32_t tableContent,std::uint32_t dataTable,std::uint32_t tableGeometry,
        DwgTableContentAc1018Candidate::Result& content,
        DwgDataTableAc1018Candidate::Result& table,
        DwgTableGeometryAc1018Candidate::Result& geometry,
        DwgTableRoundtripXRecordAc1018Candidate::Result& root,
        std::array<DwgTableChildXRecordAc1018Candidate::Result,9>& children) noexcept;
    static bool readVerifiedTableRoundtripCandidates(const dx_data&,
        const std::vector<std::uint32_t>& xrecords,
        std::uint32_t tableContent,std::uint32_t dataTable,std::uint32_t tableGeometry,
        DwgTableContentAc1018Candidate::Result& content,
        DwgDataTableAc1018Candidate::Result& table,
        DwgTableGeometryAc1018Candidate::Result& geometry,
        DwgTableRoundtripXRecordAc1018Candidate::Result& root) noexcept;
    // Revalidate the complete selected import capability and project only the
    // root's ordered payload. Mapped target roles/identities, recursive output
    // closure, and permission to write remain the caller's responsibility.
    static bool projectVerifiedTableRoundtripReferences(const dx_data&,
        const std::vector<std::uint32_t>& xrecords,
        std::uint32_t tableContent,std::uint32_t dataTable,std::uint32_t tableGeometry,
        const std::array<std::uint32_t,3>& mappedTargets,
        std::vector<DRW_Variant>& projectedEntries,
        DwgTableRoundtripXRecordAc1018Candidate::Result& root) noexcept;
    static bool readVerifiedTableCandidates(const dx_data&,
        const std::vector<std::uint32_t>& xrecords,
        std::uint32_t tableContent,std::uint32_t dataTable,
        DwgTableContentAc1018Candidate::Result& content,
        DwgDataTableAc1018Candidate::Result& table) noexcept;
    static bool readVerifiedTableCandidates(const dx_data&,
        const std::vector<std::uint32_t>& xrecords,
        std::uint32_t tableContent,std::uint32_t dataTable,std::uint32_t tableGeometry,
        DwgTableContentAc1018Candidate::Result& content,
        DwgDataTableAc1018Candidate::Result& table,
        DwgTableGeometryAc1018Candidate::Result& geometry) noexcept;
    bool wantsDxfSparseMaterialRawCapture() const noexcept override {
        // Old subclasses may override callbacks without retaining raw records.
        // They must explicitly opt in instead of inheriting this policy.
        return typeid(*this) == typeid(dx_iface);
    }
    // Internal-only groundwork; opting in captures decoded physical scalars,
    // not source bytes, graph completeness or write/semantic eligibility.
    bool enableWholeDxfSourceObservation(bool enabled=true) noexcept {
        if (m_tableSourceReadData) {
            return false;
        }
        m_wholeEnabled = enabled;
        return true;
    }
    // Opt in to the bounded wide-DXF graph projection. Callbacks and ordinary
    // source metadata then describe the alias-normalized snapshot; the exact
    // original remains privately bound for guarded export. Existing adapters
    // keep their historical callback and handle behavior unless they opt in.
    // Whole-source and legacy identity observation retain original-stream
    // semantics and therefore disable this projection for that import.
    bool enableDxfWideGraphProjection(bool enabled=true) noexcept {
        if (m_tableSourceReadData) return false;
        m_dxfWideGraphProjectionEnabled=enabled;
        return true;
    }
    bool wantsWholeSource() const noexcept override;
    WholeSourceV2::Limits wholeSourceLimits() const noexcept override;
    void wholeSourceBegin(const void*) noexcept override;
    bool wholeSourceSelected(const void*) const noexcept override;
    void wholeSourcePending(const void*,const WholeSourceV2::Source&,const WholeSourceV2::Ticket&) noexcept override;
    void wholeSourceFinished(const void*,const WholeSourceV2::FinishToken&) noexcept override;
    // Explicit opt-in for an AC1018 whole-source identity observation.
    // Private groundwork only; there is no public observation accessor and it
    // establishes no namespace, ownership or output authority. Applies to
    // later imports; never alter it during a read.
    bool enableLegacyDxfIdentityObservation(bool enabled=true) noexcept {
        if (m_tableSourceReadData) return false;
        m_legacyIdentityObservationEnabled=enabled; return true;
    }

    using RenderingInputState=dx_data::TableDxfSourceCapture::RenderingInputAudit::State;
    struct RenderingInputReport {
        RenderingInputState state{RenderingInputState::NotCaptured};
        std::size_t records{0},physical{0},pairs{0},rawStable{0},stateStable{0},origins{0},bytes{0},work{0};
        bool publicationInputsCaptured{false};
        bool fullModelsMatched{false},originalSourcesMatched{false},ownerTargetsResolved{false},outputEligible{false};
    };
    static RenderingInputReport renderingInputReport(const dx_data&) noexcept;
    enum class RenderingModelState {NotCaptured,Reading,ImportFailed,ContextMismatch,CaptureFailed,Limited,SourceNotReady,NoInputs,ModeledStateMatched,Unqualified};
    struct RenderingModelReport {
        RenderingModelState state{RenderingModelState::NotCaptured};
        std::size_t records{0},decoded{0},matched{0},bytes{0},work{0};
        // Exact retained model/parser-state replay is separate from full
        // physical property coverage and dependency/output qualification.
        bool modeledStateMatched{false};
        bool propertyCoverageMatched{false},originalSourcesMatched{false},ownerTargetsResolved{false},outputEligible{false};
    };
    static RenderingModelReport renderingModelReport(const dx_data&) noexcept;
    using RenderingSourceState=dx_data::TableDxfSourceCapture::RenderingSourceAudit::State;
    struct RenderingSourceReport {
        RenderingSourceState state{RenderingSourceState::NotCaptured};
        std::size_t records{0},physical{0},profiles{0},origins{0},namedTargets{0},fields{0},references{0},bytes{0},work{0};
        // Complete selected canonical source shapes only. Other rendering
        // profiles, recursive/live/emitted and semantic support stay open.
        bool originalSourcesMatched{false};
        bool ownerTargetsResolved{false},recursiveClosureMatched{false},outputEligible{false};
    };
    static RenderingSourceReport renderingSourceReport(const dx_data&) noexcept;
    bool wantsDxfViewUcsSource() const override {return tableSourceCaptureOpen();}
    void addDxfViewUcsSource(const DRW_TableEntry&,const DRW_RawDxfObject&) override;
    using ViewUcsState=dx_data::TableDxfSourceCapture::ViewUcsAudit::State;
    struct ViewUcsReport {
        ViewUcsState state{ViewUcsState::NotCaptured};
        std::size_t records{0},physical{0},paired{0},bodies{0},origins{0},bytes{0},work{0};
        bool originalSourcesMatched{false},ownerTargetsResolved{false},outputEligible{false};
    };
    static ViewUcsReport viewUcsSourceReport(const dx_data&) noexcept;
    bool wantsDxfResourceSource() const override;
    bool wantsDxfNamespaceSource() const override;
    void addDxfNamespaceSource(const DRW_TableEntry&,const DRW_RawDxfObject&) override;
    bool wantsDxfLayerTableControl() const override;
    bool addDxfLayerTableControl(std::uint32_t handle,
                                 std::uint32_t xDictHandle) override;
    bool getDxfLayerTableControl(std::uint32_t& handle,
                                 std::uint32_t& xDictHandle) const override;
    enum class ResourceOriginState {NotCaptured,Reading,ImportFailed,ContextMismatch,CaptureFailed,SourceNotReady,NoOrigins,OriginsBound,Unqualified};
    struct ResourceOriginReport {
        ResourceOriginState state{ResourceOriginState::NotCaptured};
        std::size_t records{0},paired{0},stateComplete{0},bodyMatched{0},originsBound{0},rawOnly{0},bytes{0},work{0};
        bool ownerTargetsResolved{false},outputEligible{false};
    };
    static ResourceOriginReport resourceOriginReport(const dx_data&) noexcept;
    using PlotSourceState=dx_data::TableDxfSourceCapture::PlotSourceAudit::State;
    struct PlotSourceReport {
        PlotSourceState state{PlotSourceState::NotCaptured};
        std::size_t records{0},physicalRecords{0},dictionaries{0},placeholders{0},bodyMatched{0},originsBound{0},plotTargets{0},namedTargets{0},bytes{0},work{0};
        std::uint32_t defaultTarget{0};
        bool originalSourcesMatched{false},legacyClassRowsMatched{false},legacyLiveClassesMatched{false};
        bool legacyBodiesMatched{false},legacyLiveBodiesMatched{false},legacyLayerMatched{false},legacyLiveLayerMatched{false};
        bool legacyLayerInventoryMatched{false},legacyLiveLayerInventoryMatched{false};
        bool legacyLayerReferencesMatched{false};
        bool ownerTargetsResolved{false},outputEligible{false};
    };
    static PlotSourceReport plotStyleSourceReport(const dx_data&) noexcept;
    using DependencyState=dx_data::TableDxfSourceCapture::DependencyAudit::State;
    using DependencyReason=dx_data::TableDxfSourceCapture::DependencyAudit::Reason;
    struct DependencyReport {
        DependencyState state{DependencyState::NotCaptured};
        std::size_t sources{0},names{0},references{0},matched{0},inherited{0},literals{0},nulls{0},tableOwners{0},unavailableSources{0},bytes{0},work{0},reservedRows{0};
        std::size_t missing{0},wrongKind{0},unavailable{0},ambiguous{0},invalidNames{0},unknownRoles{0},wrongOwner{0},ownershipCycles{0};
        std::size_t hardOwnerReferences{0},dictionaryFlagHardOwners{0},explicitSoftOwners{0},unknownOwnership{0};
        std::size_t geometryPairs{0},geometryMatched{0},geometryMismatches{0},geometryUnavailable{0};
        std::size_t entitySources{0},entityReferences{0},physicalEntityRows{0},backedEntityRows{0};
        std::size_t layoutSources{0},layoutReferences{0},physicalLayoutRows{0},backedLayoutRows{0},inactiveReferences{0};
        std::size_t physicalNamedRows{0},backedNamedRows{0};bool nameNamespacesComplete{false};
        std::uint32_t firstSource{0},firstTarget{0};
        // Original selected source reference targets only. Recursive
        // dependency semantics, live state, emitted output and native consumers
        // remain separate; this does not certify whole-document ownership.
        bool originalTargetsMatched{false},recursiveClosureMatched{false},ownerTargetsResolved{false},outputEligible{false};
    };
    static DependencyReport dependencyReport(const dx_data&) noexcept;
    enum class TableInputState {NotCaptured,Reading,ImportFailed,ContextMismatch,CaptureFailed,NoInputs,OriginalPairsReady,Unqualified};
    struct TableInputReport {
        TableInputState state{TableInputState::NotCaptured};
        std::size_t sources{0},typed{0},paired{0},unavailable{0},records{0},bytes{0},work{0};
        // cleanStates means only original parent/linked XDATA cursors, not
        // complete TABLE cells,scalar semantics,dependencies or output.
        bool originalPairsMatched{false},cleanStates{false},modeledMatched{false},profilesMatched{false},ownerTargetsResolved{false},outputEligible{false};
    };
    static TableInputReport tableInputReport(const dx_data&) noexcept;
    enum class TableBodyState {NotCaptured,Reading,ImportFailed,ContextMismatch,CaptureFailed,NoInputs,ModeledMatched,Unqualified};
    struct TableBodyReport {
        TableBodyState state{TableBodyState::NotCaptured};
        std::size_t selected{0},matched{0},records{0},bytes{0},work{0},semanticComplete{0};
        // Selected modeled bodies only; physical profiles and actual target,
        // whole-document, geometry and output qualification remain separate.
        bool modeledMatched{false},profilesMatched{false},ownerTargetsResolved{false},outputEligible{false};
    };
    static TableBodyReport tableBodyReport(const dx_data&) noexcept;
    using TableReferenceState=dx_data::TableDxfSourceCapture::TableReferenceAudit::State;
    using TableReferenceReason=dx_data::TableDxfSourceCapture::TableReferenceAudit::Reason;
    struct TableReferenceReport {
        TableReferenceState state{TableReferenceState::NotCaptured};
        std::size_t tables{0},references{0},matched{0},nullValues{0},values{0},matchedValues{0},targets{0},bytes{0},work{0};
        std::size_t missing{0},wrongKind{0},unavailable{0},ambiguous{0},wrongCellBlock{0},nullRequired{0};
        std::uint32_t firstTable{0},firstTarget{0};
        // Original origins of the six inventoried TABLE handle roles. Absent
        // roles, target dependencies, common/name roles, edits and output
        // require separate qualification; this is not full TABLE closure.
        bool sourceTargetsMatched{false},valueSourceTargetsMatched{false},ownerTargetsResolved{false},outputEligible{false};
    };
    static TableReferenceReport tableReferenceReport(const dx_data&) noexcept;
    using BlockRoleState=dx_data::TableDxfSourceCapture::BlockRoleAudit::State;
    struct BlockRoleReport {
        BlockRoleState state{BlockRoleState::NotCaptured};
        std::size_t scopes{0},records{0},published{0},qualifiedScopes{0},selected{0},matched{0},unsupported{0},endpoints{0},children{0},paper{0},definitions{0},spacePresent{0},layoutPresent{0},bytes{0},work{0};
        bool physicalCensusComplete{false},selectedRolesMatched{false},wholeDocumentMatched{false},ownerTargetsResolved{false},nativeNamesQualified{false},outputEligible{false};
    };
    static BlockRoleReport blockRoleReport(const dx_data&) noexcept;
    enum class BlockOriginState {NotCaptured,Reading,ImportFailed,ContextMismatch,CaptureFailed,PublicationsReady,OriginsBound,Unqualified};
    struct BlockOriginReport {
        BlockOriginState state{BlockOriginState::NotCaptured};std::size_t blocks{0},publications{0},bound{0},events{0},bytes{0},work{0};
        bool ownerTargetsResolved{false},outputEligible{false};
    };
    static BlockOriginReport blockOriginReport(const dx_data&) noexcept;
    using EntitiesRoleState=dx_data::TableDxfSourceCapture::EntitiesRoleAudit::State;
    struct EntitiesRoleReport {
        EntitiesRoleState state{EntitiesRoleState::NotCaptured};
        std::size_t selected{0},matched{0},unsupported{0},primaries{0},children{0},model{0},paper{0},spacePresent{0},layoutPresent{0},bytes{0},work{0};
        bool selectedRolesMatched{false},wholeDocumentMatched{false},nativeNamesQualified{false},ownerTargetsResolved{false},outputEligible{false};
    };
    static EntitiesRoleReport entitiesRoleReport(const dx_data&) noexcept;
    using LayoutRoleState=dx_data::TableDxfSourceCapture::LayoutRoleAudit::State;
    struct LayoutRoleReport {
        LayoutRoleState state{LayoutRoleState::NotCaptured};
        std::size_t layouts{0},blocks{0},dictionaryEntries{0},associations{0},bytes{0},work{0};
        std::uint32_t root{0},layoutDictionary{0},firstHandle{0};
        bool rolesMatched{false},nativeNamesQualified{false},ownerTargetsResolved{false},outputEligible{false};
    };
    static LayoutRoleReport layoutRoleReport(const dx_data&) noexcept;
    enum class StructuralSourceState {NotCaptured,Reading,ImportFailed,ContextMismatch,CaptureFailed,ProducerPairsReady,OriginsBound,Unqualified};
    struct StructuralSourceReport {
        StructuralSourceState state{StructuralSourceState::NotCaptured};
        std::size_t records{0},paired{0},bodyMatched{0},stateComplete{0},originsBound{0},bytes{0},work{0};
        bool namespaceReady{false},ownerTargetsResolved{false},outputEligible{false};
    };
    static StructuralSourceReport structuralSourceReport(const dx_data&) noexcept;
    bool wantsDxfDictionarySource() const override;
    void addDxfDictionarySource(const DRW_Dictionary&,const DRW_RawDxfObject&) override;
    bool wantsDxfPointCloudDefinitionSource() const override;
    void addDxfPointCloudDefinitionSource(
        const DRW_PointCloudDef&, const DRW_RawDxfObject&,
        DRW_DxfObjectPhysicalSource::Status,
        std::shared_ptr<const DRW_DxfObjectPhysicalSource>) override;
    enum class IdentitySourceState {NotCaptured,Reading,ImportFailed,ContextMismatch,CaptureFailed,NamespaceReady,Unqualified};
    struct IdentitySourceReport {
        IdentitySourceState state{IdentitySourceState::NotCaptured};
        std::size_t sections{0},records{0},candidates{0},identities{0},missing{0},duplicates{0},unknown{0};
        std::size_t admitted{0},unobserved{0},duplicateAdmissions{0},opaque{0},dimstyleNames{0},bytes{0},work{0};
        // Source namespace only; no body, actual typed target or output proof.
        bool ownerTargetsResolved{false},outputEligible{false};
    };
    static IdentitySourceReport identitySourceReport(const dx_data&) noexcept;
    bool wantsDxfIdentitySource() const override;
    void addDxfIdentitySource(const DRW_DxfIdentitySource&) override;
    enum class LayoutSourceState {NotCaptured,Reading,ImportFailed,ContextMismatch,CaptureFailed,ProofsReady,Unqualified};
    struct LayoutSourceReport {
        LayoutSourceState state{LayoutSourceState::NotCaptured};
        std::size_t records{0},groups{0},bytes{0},work{0},matched{0},paired{0},modeledMatched{0},profilesMatched{0};
        std::uint32_t firstHandle{0};
        bool outputEligible{false},ownerTargetsResolved{false};
    };
    static LayoutSourceReport layoutSourceReport(const dx_data&) noexcept;
    bool wantsDxfLayoutSource() const override;
    void addDxfLayoutSource(const DRW_Layout&,const DRW_RawDxfObject&) override;
    enum class EntitiesCompoundState {NotCaptured,Reading,ImportFailed,SourceNotReady,CaptureFailed,ContextMismatch,NoCompounds,ProofsReady,Unqualified};
    struct EntitiesCompoundReport {
        // ProofsReady covers only the selected compound subset. Other bodies
        // have separate reports; raw/no-callback and actual targets stay open.
        EntitiesCompoundState state{EntitiesCompoundState::NotCaptured};
        std::size_t sections{0},dispatches{0},compounds{0},matched{0},modeledMatched{0},profilesMatched{0};
        std::size_t otherPrimaries{0},raw{0},noCallback{0},unavailable{0},records{0},bytes{0},work{0};
        std::size_t firstSection{0},firstDispatch{0},firstRecord{0};
        bool outputEligible{false},ownerTargetsResolved{false};
    };
    static EntitiesCompoundReport entitiesCompoundReport(const dx_data&) noexcept;
    enum class EntitiesPrimaryState {NotCaptured,Reading,ImportFailed,SourceNotReady,CaptureFailed,ContextMismatch,NoPrimaries,ProofsReady,Unqualified};
    struct EntitiesPrimaryReport {
        // Selected POINT/LINE bodies only, not all primaries or resolved targets.
        EntitiesPrimaryState state{EntitiesPrimaryState::NotCaptured};
        std::size_t sections{0},dispatches{0},primaries{0},matched{0},modeledMatched{0},profilesMatched{0},unavailable{0};
        std::size_t records{0},bytes{0},work{0},firstSection{0},firstDispatch{0},firstRecord{0};
        bool outputEligible{false},ownerTargetsResolved{false};
    };
    static EntitiesPrimaryReport entitiesPrimaryReport(const dx_data&) noexcept;
    enum class EntitiesDeliveryState {NotCaptured,Reading,ImportFailed,CaptureFailed,ContextMismatch,ReportMissing,ObservedTransportComplete};
    struct EntitiesDeliveryReport {
        // Actual callback/original-interval transport, NOT field/space/output proof.
        EntitiesDeliveryState state{EntitiesDeliveryState::NotCaptured};
        std::size_t sections{0},dispatches{0},events{0},valuesObserved{0},models{0},rawBodies{0},bytes{0},work{0};
        bool outputEligible{false};
    };
    static EntitiesDeliveryReport entitiesDeliveryReport(const dx_data&) noexcept;
    bool wantsDxfEntitiesDeliverySource() const override;
    void beginDxfEntitiesDelivery(std::uint64_t,std::size_t,const DRW_DxfEntitiesDeliveryEvent&) override;
    void endDxfEntitiesDelivery(std::uint64_t,std::size_t,const DRW_DxfEntitiesDeliveryEvent&) override;
    void addDxfEntitiesDeliverySource(const DRW_DxfEntitiesDeliverySource&) override;
    enum class EntitiesSourceState {NotCaptured,Reading,ImportFailed,CaptureFailed,ContextMismatch,TransportComplete};
    struct EntitiesSourceReport {
        // Retained opted-in scopes only, not every section or its semantics.
        EntitiesSourceState state{EntitiesSourceState::NotCaptured};
        std::size_t sections{0},chargedRecords{0},groups{0},bytes{0},work{0};
        bool outputEligible{false};
    };
    static EntitiesSourceReport entitiesSourceReport(const dx_data&) noexcept;
    bool wantsDxfEntitiesSource() const override;
    void addDxfEntitiesSource(const DRW_DxfEntitiesSource&) override;
    enum class TableSourceState {
        NotCaptured, Reading, ImportFailed, CaptureFailed, ContextMismatch,
        InvalidGraph, UnsupportedProfile, WorkLimit, StructurallyComplete,
        RawTypedMismatch
    };
    struct TableSourceReport {
        // Frozen selected owner-chain/dimensions only. Does not compare
        // editable consumer state, resolve auxiliary resources or prove output.
        TableSourceState state{TableSourceState::NotCaptured};
        std::uint64_t generation{0};
        std::size_t tables{0}, contents{0}, geometries{0}, compounds{0};
        std::size_t dictionaryCandidates{0}, tableWrappers{0};
        std::size_t records{0}, groups{0}, retainedBytes{0}, examinedSlots{0};
        std::size_t contentRawMatches{0}, nonnullUnknownContentReferences{0};
        std::size_t contentProofSlots{0};
        std::array<std::size_t, static_cast<std::size_t>(dxfTableContent::ReferenceKind::Count)>
            contentReferenceSlots{};
        // Structural source correlation never authorizes replay/support.
        bool outputEligible{false};
    };
    static TableSourceReport tableSourceReport(const dx_data& data) noexcept;
    enum class TableBindingState {
        SourceNotReady, CaptureFailed, WorkLimit, MissingTarget, WrongFamily,
        AmbiguousIdentity, InvalidNamespace, UnknownRole, Bound, WrongOwner,
        ResourceProofMissing, ResourceRawTypedMismatch, WrongSymbolKind,
        BlockSourceMissing, AmbiguousBlockDefinition, BlockSourceIncomplete,
        BlockMemberUnsupported, BlockMemberMismatch, BlockSpaceMismatch,
        BlockNameCollationUnqualified, BlockReferenceCycle,
        EntitiesSourceMissing,EntitiesSourceIncomplete,EntitiesSourceMismatch,
        EntitiesDeliveryMissing,EntitiesDeliveryIncomplete,EntitiesDeliveryMismatch
    };
    struct TableContentBindingReport {
        TableBindingState state{TableBindingState::SourceNotReady};
        std::size_t resourceRecords{0}, resourceItems{0}, retainedBytes{0}, examinedSlots{0};
        std::size_t boundReferences{0}, nullReferences{0}, localStyleUses{0}, absentStyleUses{0};
        std::uint32_t firstHandle{0};
        std::size_t resourceProofRecords{0}, resourceProofGroups{0}, resourceProofBytes{0}, resourceProofWork{0};
        std::size_t sourceMapMatches{0}, sourceStyleMatches{0}, unknownResourceReferences{0};
        std::size_t boundResourceReferences{0}, inheritedResourceReferences{0};
        std::size_t symbolProofUses{0};
        std::size_t lineTypeDependencyRows{0}, complexTextStyleBindings{0}, complexShapeStyleBindings{0};
        std::size_t fieldProofUses{0}, dataLinkProofUses{0};
        std::size_t dictionaryProofUses{0}, xRecordProofUses{0};
        std::size_t blockRecordProofUses{0};
        std::size_t blockSourceDefinitions{0},blockSourceMembers{0},blockSourceWorkspaceBytes{0};
        std::size_t blockNameReferences{0},blockNameBindings{0};
        bool blockNameGraphAcyclic{false}; // admitted name graph only, not all dependencies
        std::uint32_t firstSourceBlock{0};
        std::size_t firstSourceMember{(std::numeric_limits<std::size_t>::max)()};
        bool directRolesBound{false}; // not full block/dependency/live/output proof
        std::size_t entitiesPhysicalTablesMatched{0},entitiesDeliveredTablesMatched{0}; // origins, not complete body/space semantics
        // Rich-child direct roles/namespace, with exact selected map source
        // proof. Other resources' raw fields, full transitive/live and output
        // qualification remain separate gates. Geometry-block/ATTDEF-owner
        // selections additionally require their complete admitted definition
        // and acyclic transitive admitted INSERT name graph;
        // a TABLE's space-owner record is metadata, not an ENTITIES certificate.
        bool outputEligible{false};
    };
    static TableContentBindingReport tableContentBindingReport(const dx_data& data) noexcept;
    bool wantsDxfTableSource() const override;
    void addDxfTableSource(const DRW_Table& table,
                           const DRW_RawDxfObject& source) override;
    bool wantsDxfSymbolSource() const override;
    void addDxfSymbolSource(const DRW_TableEntry& row,const DRW_RawDxfObject& source) override;
    bool wantsDxfRootDictionarySource() const override;
    void addDxfRootDictionarySource(const DRW_Dictionary& dictionary,const DRW_RawDxfObject& source) override;
    bool wantsDxfBlockRecordSource() const override;
    void addDxfBlockRecordSource(const DRW_Block_Record& row,const DRW_RawDxfObject& source) override;
    bool wantsDxfAttdefSource() const override;
    void addDxfAttdefSource(const DRW_Attdef& value,const DRW_RawDxfObject& source,
                           const DRW_DxfAttdefSourceContext& context) override;
    // Converter resource policy, not a DXF nesting/size restriction. Separate
    // limits also provide a small deterministic boundary-test seam.
    struct ExtensionGraphLimits {
        std::size_t maxNodes{1000000u};
        std::size_t maxEdges{4000000u};
        std::size_t maxStagedHandles{1000000u};
        // Bound inventory indexing independently of reachable traversal.
        std::size_t maxSourceRecords{4u * 1024u * 1024u};
        // XRECORD payload validation scans values even when they are not edges.
        std::size_t maxXRecordPayloadSlots{4u * 1024u * 1024u};
    };
    enum class ExtensionGraphFailure {
        None, InvalidGraph, NodeLimit, EdgeLimit, StagedHandleLimit,
        SourceRecordLimit, XRecordPayloadLimit
    };
    struct ExtensionGraphStats {
        // Accepted work before success/failure; these are not live output sizes.
        std::size_t visitedNodes{0};
        // Reference slots, including owners and validated XRECORD pointers.
        std::size_t examinedEdges{0};
        // Prepared dictionary/XRECORD/VisualStyle entries, not payload bytes.
        std::size_t stagedHandles{0};
        std::size_t sourceRecords{0};
        // XRECORD value representations actually inspected; not retained bytes.
        std::size_t inspectedXRecordPayloadSlots{0};
    };

    dx_iface() = default;
    ~dx_iface() = default;
    bool setDwgEedLayerByteOrder(DRW::DwgEedLayerByteOrder order) noexcept {
        if (order != DRW::DwgEedLayerByteOrder::LegacyLittleEndian
            && order != DRW::DwgEedLayerByteOrder::BigEndian) return false;
        m_dwgEedLayerByteOrder = order;
        return true;
    }
    // Explicit input-only selection; ordinary/CLI calls retain Compatible.
    // Owned outcome distinguishes this request from the read-entry snapshot.
    bool fileImport(const std::string& fileI, dx_data *fData, bool debug,
                    DRW::DxfCodePagePolicy codePagePolicy = DRW::DxfCodePagePolicy::Compatible);
    static constexpr std::size_t DwgReadReportMaxBytes = 32u * 1024u;
    static constexpr std::size_t StandardDwgObjectCaptureMaxRecords = 100000u;
    static constexpr std::size_t StandardDwgObjectCaptureMaxEntries = 1000000u;
    static constexpr std::size_t StandardDwgObjectCaptureMaxRetainedBytes =
        64u * 1024u * 1024u;
    static constexpr std::size_t OpaqueDwgSourceFrameCaptureMaxRecords =
        100000u;
    static constexpr std::size_t OpaqueDwgSourceFrameCaptureMaxRetainedBytes =
        64u * 1024u * 1024u;
    static constexpr std::size_t TypedEntityCaptureMaxRecords = 100000u;
    static constexpr std::size_t TypedEntityCaptureMaxRetainedBytes =
        64u * 1024u * 1024u;
    static constexpr std::size_t TypedEntityListNodeBytes =
        sizeof(DRW_Entity*) + 2u * sizeof(void*);
    static constexpr std::size_t ActionPathObjectCaptureMaxRecords = 100000u;
    static constexpr std::size_t ActionPathObjectCaptureMaxRetainedBytes =
        64u * 1024u * 1024u;
    static constexpr std::size_t ActionPathObjectListNodeBytes =
        2u * sizeof(void*);
    static constexpr std::size_t SunStudyCaptureMaxRecords = 100000u;
    static constexpr std::size_t SunStudyCaptureMaxRetainedBytes =
        64u * 1024u * 1024u;
    static constexpr std::size_t SunStudyListNodeBytes = 2u * sizeof(void*);
    static constexpr std::size_t LightListCaptureMaxRecords = 100000u;
    static constexpr std::size_t LightListCaptureMaxItems = 1000000u;
    static constexpr std::size_t LightListCaptureMaxRetainedBytes =
        64u * 1024u * 1024u;
    static constexpr std::size_t LightListNodeBytes = 2u * sizeof(void*);
    static constexpr std::size_t GeoMapImageCaptureMaxRecords = 100000u;
    static constexpr std::size_t GeoMapImageCaptureMaxRetainedBytes =
        64u * 1024u * 1024u;
    static constexpr std::size_t GeoMapImageListNodeBytes =
        2u * sizeof(void*);
    static constexpr std::size_t ImageDefinitionCaptureMaxRecords = 100000u;
    static constexpr std::size_t ImageDefinitionCaptureMaxRetainedBytes =
        64u * 1024u * 1024u;
    static constexpr std::size_t DwgDbColorCaptureMaxRecords = 100000u;
    static constexpr std::size_t DwgDbColorCaptureMaxRetainedBytes =
        64u * 1024u * 1024u;
    static constexpr std::size_t DwgDbColorReferenceMaxRecords =
        TypedEntityCaptureMaxRecords;
    static constexpr std::size_t DwgDbColorReferenceMaxRetainedBytes =
        TypedEntityCaptureMaxRetainedBytes;
    static constexpr std::size_t DwgDbColorPatchMaxRetainedBytes =
        8u * 1024u * 1024u;
    static constexpr std::size_t RawDxfSectionCaptureMaxRecords =
        DRW::kMaxDxfRawSections;
    static constexpr std::size_t RawDxfSectionCaptureMaxGroups =
        DRW::kMaxDxfRawSectionGroups;
    static constexpr std::size_t RawDxfSectionCaptureMaxRetainedBytes =
        DRW::kMaxDxfRawSectionsRetainedBytes;
    static constexpr std::size_t TypedBlockCaptureMaxRetainedBytes =
        64u * 1024u * 1024u;
    static constexpr std::size_t TypedBlockListNodeBytes =
        sizeof(dx_ifaceBlock*) + 2u * sizeof(void*);
    static constexpr std::size_t PlotSettingsCaptureMaxRecords = 100000u;
    static constexpr std::size_t PlotSettingsCaptureMaxRetainedBytes =
        64u * 1024u * 1024u;
    static constexpr std::size_t SectionCaptureMaxRecords = 100000u;
    static constexpr std::size_t SectionCaptureMaxRetainedBytes =
        64u * 1024u * 1024u;
    static constexpr std::size_t SectionRawCaptureMaxGroups = 4000000u;
    static constexpr std::size_t SectionRawCaptureMaxRetainedBytes =
        64u * 1024u * 1024u;
    static constexpr std::size_t GroupCaptureMaxRecords = 100000u;
    static constexpr std::size_t GroupCaptureMaxMembers = 1000000u;
    static constexpr std::size_t GroupCaptureMaxRetainedBytes =
        64u * 1024u * 1024u;
    static constexpr std::size_t DataStorageCaptureMaxSections = 100000u;
    static constexpr std::size_t DataStorageCaptureMaxRetainedBytes =
        64u * 1024u * 1024u;
    static void reportDwgReadOutcome(std::ostream& output,
                                     const dx_dwgReadOutcome& outcome);
    static dx_dxfSourceTextAdmission admitDxfSourceText(const dx_data& data) noexcept;
    dx_dxfSourceTextAdmission sourceTextAdmission() const noexcept {
        return m_sourceTextAdmission;
    }
    bool fileExport(const std::string& file, DRW::Version v, bool binary,
                    dx_data *fData, bool debug, bool requireResolvedOwners = false,
                    dx_dxfSourceTextPolicy sourceTextPolicy = dx_dxfSourceTextPolicy::Compatible,
                    DRW::DxfTextWritePolicy targetTextPolicy = DRW::DxfTextWritePolicy::Compatible,
                    dx_dxfProxyGraphicsPolicy proxyGraphicsPolicy =
                        dx_dxfProxyGraphicsPolicy::Compatible,
                    dx_dwgReadCompletenessPolicy readCompletenessPolicy =
                        dx_dwgReadCompletenessPolicy::Legacy);
    // Writes a selected AC1024 DWG associative root plus explicitly selected
    // nested network branches. The source graph remains untouched; excluded
    // root actions are omitted only from the emitted root-network projection.
    bool fileExportSelectedDwgAssociativeNetworks(
        const std::string& file, DRW::Version version, bool binary,
        dx_data* source, std::uint32_t rootNetworkHandle,
        const std::vector<std::uint32_t>& selectedChildNetworkHandles,
        bool debug = false);
    // A null raw carrier is accepted only for same-version, typed-only DWG
    // input; the helper constructs a bounded DXF shell and refuses common
    // object metadata that has no typed serialization path.
    bool writeDetailViewStyleRaw(DRW_RawDxfObject* raw,
                                 const DRW_DetailViewStyle* typed);
    bool writeSectionViewStyleRaw(DRW_RawDxfObject* raw,
                                  const DRW_SectionViewStyle* typed);
    bool writeVisualStyleRaw(DRW_RawDxfObject* raw,
                             const DRW_VisualStyle* typed);
    bool writeTableStyleRaw(DRW_RawDxfObject* raw,
                            const DRW_TableStyle* typed);
    bool writeCellStyleMapRaw(std::uint32_t handle,
                              const DRW_CellStyleMap* typed,
                              DRW::Version version);
    void writeEntity(DRW_Entity* e);
    std::uint32_t rawEntityOwnerToWrite(
        const DRW_RawDxfObject& entity,
        const dx_ifaceBlock* containingBlock) const;
    bool writeEntitySequence(dx_ifaceBlock* block);
    void setExtensionGraphLimits(const ExtensionGraphLimits& limits) noexcept {
        m_extensionGraphLimits = limits;
    }
    ExtensionGraphStats extensionGraphStats() const noexcept {
        return m_extensionGraphStats;
    }
    ExtensionGraphFailure extensionGraphFailure() const noexcept {
        return m_extensionGraphFailure;
    }
    const std::string& extensionGraphFailureDetail() const noexcept {
        return m_extensionGraphFailureDetail;
    }
    const char* extensionGraphFailureName() const noexcept {
        switch (m_extensionGraphFailure) {
        case ExtensionGraphFailure::None: return "none";
        case ExtensionGraphFailure::InvalidGraph: return "invalid-graph";
        case ExtensionGraphFailure::NodeLimit: return "node-limit";
        case ExtensionGraphFailure::EdgeLimit: return "edge-limit";
        case ExtensionGraphFailure::StagedHandleLimit: return "staged-handle-limit";
        case ExtensionGraphFailure::SourceRecordLimit: return "source-record-limit";
        case ExtensionGraphFailure::XRecordPayloadLimit: return "xrecord-payload-limit";
        }
        return "invalid-graph";
    }

    // Separate selected HATCH graph admission from the OBJECTS closure. These
    // budgets count preflight records/edges, not geometry evaluation. The
    // source-record limit also caps one per-call identity snapshot; reported
    // graph stats do not include those temporary slots or memory/RSS.
    void setHatchGraphLimits(const ExtensionGraphLimits& limits) noexcept {
        m_hatchGraphLimits = limits;
    }
    ExtensionGraphStats hatchGraphStats() const noexcept {
        return m_hatchGraphStats;
    }
    ExtensionGraphFailure hatchGraphFailure() const noexcept {
        return m_hatchGraphFailure;
    }

//reimplement virtual DRW_Interface functions

//reader part, stores all in class dx_data
    //header
    void addDwgAc1024LayerSource(const DRW_DwgAc1024LayerSource& source) noexcept override;
    void addDwgAc1024LayerControlSource(
        const DRW_DwgAc1024LayerControlSource& source) noexcept override;
    bool wantsDwgAc1024AppIdSource(std::uint32_t handle) const noexcept override;
    void addDwgAc1024AppIdSource(
        const DRW_DwgAc1024AppIdSource& source) noexcept override;
    bool wantsDwgAc1024AppIdControlSource(
        std::uint32_t handle) const noexcept override;
    void addDwgAc1024AppIdControlSource(
        const DRW_DwgAc1024AppIdControlSource& source) noexcept override;
    void addDwgAc1027DefaultLayerSource(const DRW_DwgAc1027LayerSource& source) noexcept override {
        if (!cData || typeid(*this) != typeid(dx_iface) || source.m_raw.m_version != DRW::AC1027
            || cData->sourceFormat != dx_source_format::DWG
            || m_classEvidenceReadData != cData || !m_classEvidenceReadAttempt
            || cData->m_classEvidenceOwner != this
            || cData->m_classEvidenceAttempt != m_classEvidenceReadAttempt
            || cData->importGeneration != cData->m_classEvidenceGeneration) return;
        if (cData->m_ac1027DefaultLayerDuplicate) return;
        if (cData->m_ac1027DefaultLayerSource || source.m_raw.m_rawBytes.size() > 1024u) {
            cData->m_ac1027DefaultLayerDuplicate = true; return;
        }
        try { cData->m_ac1027DefaultLayerSource = source;
              cData->m_ac1027DefaultLayerGeneration = cData->importGeneration; }
        catch (...) {
            cData->m_ac1027DefaultLayerSource.reset();
            cData->m_ac1027DefaultLayerDuplicate = true;
        }
    }
    void addDwgHeaderMaterialSource(DRW::Version version, const dwgHandle& source) noexcept override {
        if (!cData || typeid(*this) != typeid(dx_iface) || version != DRW::AC1027
            || cData->sourceFormat != dx_source_format::DWG
            || m_classEvidenceReadData != cData || !m_classEvidenceReadAttempt
            || cData->m_classEvidenceOwner != this
            || cData->m_classEvidenceAttempt != m_classEvidenceReadAttempt
            || cData->importGeneration != cData->m_classEvidenceGeneration) return;
        if (cData->m_ac1027HeaderMaterialSource) { cData->m_ac1027HeaderMaterialDuplicate = true; return; }
        cData->m_ac1027HeaderMaterialSource = source;
        cData->m_ac1027HeaderMaterialGeneration = cData->importGeneration;
    }
    void addDwgAc1024HeaderMaterialSource(const dwgHandle& source) noexcept override {
        if (!cData || typeid(*this) != typeid(dx_iface)
            || cData->sourceFormat != dx_source_format::DWG
            || m_classEvidenceReadData != cData || !m_classEvidenceReadAttempt
            || cData->m_classEvidenceOwner != this
            || cData->m_classEvidenceAttempt != m_classEvidenceReadAttempt
            || cData->importGeneration != cData->m_classEvidenceGeneration) return;
        if (cData->m_ac1024HeaderMaterialSource) { cData->m_ac1024HeaderMaterialDuplicate = true; return; }
        try {
            cData->m_ac1024HeaderMaterialBaseline = std::make_shared<const dwgHandle>(source);
            cData->m_ac1024HeaderMaterialSource = source;
            cData->m_ac1024HeaderMaterialGeneration = cData->importGeneration;
        } catch (...) {
            cData->m_ac1024HeaderMaterialBaseline.reset();
            cData->m_ac1024HeaderMaterialSource.reset();
            cData->m_ac1024HeaderMaterialDuplicate = true;
        }
    }
    void addDwgProxyGraphicsResourceOrder(
            const std::vector<std::string>& layerNames,
            const std::vector<std::string>& linetypeNames) noexcept override {
        if (!cData || cData->sourceFormat != dx_source_format::DWG
            || cData->importGeneration == 0u) return;
        static constexpr std::size_t maxResourceNames = 100000u;
        static constexpr std::size_t maxResourceNameBytes =
            16u * 1024u * 1024u;
        const auto bounded = [](const std::vector<std::string>& names) {
            std::size_t bytes = 0u;
            if (names.size() > maxResourceNames) return false;
            for (const std::string& name : names) {
                if (name.size() > maxResourceNameBytes - bytes)
                    return false;
                bytes += name.size();
            }
            return true;
        };
        if (!bounded(layerNames) || !bounded(linetypeNames)) {
            cData->dwgProxyResourceOrderCaptureFailed = true;
            cData->dwgProxyResourceOrderCaptured = false;
            cData->dwgProxyLayerNameOrder.clear();
            cData->dwgProxyLinetypeNameOrder.clear();
            return;
        }
        try {
            std::vector<std::string> layers(layerNames);
            std::vector<std::string> linetypes(linetypeNames);
            cData->dwgProxyLayerNameOrder.swap(layers);
            cData->dwgProxyLinetypeNameOrder.swap(linetypes);
            cData->dwgProxyResourceOrderCaptureFailed = false;
            cData->dwgProxyResourceOrderCaptured = true;
        } catch (...) {
            cData->dwgProxyResourceOrderCaptureFailed = true;
            cData->dwgProxyResourceOrderCaptured = false;
            cData->dwgProxyLayerNameOrder.clear();
            cData->dwgProxyLinetypeNameOrder.clear();
        }
    }
    void addHeader(const DRW_Header* data) override{
        cData->headerC = *data;
        if (cData->dxfReadOutcome.attempted)
            cData->dxfReadOutcome.headerDelivered = true;
    }
    void addDxfClass(const DRW_Class& data) override;
    bool wantsDxfClassSource() const noexcept override { return typeid(*this)==typeid(dx_iface) && tableSourceCaptureOpen(); }
    void addDxfClassSource(const DRW_Class&, bool) noexcept override;
    bool wantsDxfClassShape() const noexcept override { return typeid(*this)==typeid(dx_iface) && tableSourceCaptureOpen(); }
    void addDxfClassShape(const DRW_Class&, bool, InstanceCountShape) noexcept override;
    void addDwgClassCoverageReport(const DRW_DwgClassCoverageReport& data) override;
    bool wantsDwgClassSource() const override { return true; }
    void addDwgClassSourceReport(const DRW_DwgClassSourceReport& data) noexcept override;

    //tables
    virtual void addLType(const DRW_LType& data) override;
    virtual void addLayer(const DRW_Layer& data) override;
    virtual void addDimStyle(const DRW_Dimstyle& data) override;
    virtual void addVport(const DRW_Vport& data) override;
    void addView(const DRW_View& data) override;
    virtual void addUCS(const DRW_UCS& data) override;
    virtual void addTextStyle(const DRW_Textstyle& data) override;
    virtual void addAppId(const DRW_AppId& data) override;
    void addBlockRecord(const DRW_Block_Record& data) override;
    bool wantsDxfBlockSource() const override;
    void addDxfBlockBeginSource(const DRW_Block&,const DRW_RawDxfObject&) override;
    void addDxfBlockEndSource(const DRW_Block&,const DRW_RawDxfObject&) override;
    bool wantsDxfBlockChildrenSource() const override;
    void addDxfBlockChildrenSource(const DRW_DxfBlockChildrenSource&) override;
    bool wantsDxfBlockDeliverySource() const override;
    void addDxfBlockDeliverySource(const DRW_DxfBlockDeliverySource&) override;
    void beginDxfBlockDelivery(std::uint64_t,std::uint32_t,std::size_t,const DRW_DxfBlockDeliveryEvent&) override;
    void endDxfBlockDelivery(std::uint64_t,std::uint32_t,std::size_t,const DRW_DxfBlockDeliveryEvent&) override;
    void finishDxfBlockDelivery(std::uint64_t,std::uint32_t) override;
    void addLayout(const DRW_Layout& data) override;
    void addDictionary(const DRW_Dictionary& data) override;
    void addSortEntsTable(const DRW_SortEntsTable& data) override;
    void addDwgSortEntsMembership(
            const DRW_DwgSortEntsMembership& data) override;
    void addGroup(const DRW_Group& data) override;
    void addField(const DRW_Field& data) override;
    void addFieldList(const DRW_FieldList& data) override;
    void addDictionaryWithDefault(
            const DRW_DictionaryWithDefault& data) override;
    void addAcDbPlaceholder(const DRW_AcDbPlaceholder& data) override;
    void addMLineStyle(const DRW_MLineStyle& data) override;
    void addMLeaderStyle(const DRW_MLeaderStyle* data) override;
    void addTableStyle(const DRW_TableStyle& data) override;
    void addCellStyleMap(const DRW_CellStyleMap& data) override;
    void addDetailViewStyle(const DRW_DetailViewStyle& data) override;
    void addSectionViewStyle(const DRW_SectionViewStyle& data) override;
    void addScale(const DRW_Scale& data) override;
    void addDimensionAssociation(
        const DRW_DimensionAssociation& data) override;
    void addDictionaryVar(const DRW_DictionaryVar& data) override;
    void addNamedObjectDictionary(const DRW_Dictionary& data) override;
    void addXRecord(const DRW_XRecord& data) override;
    void addDataLink(const DRW_DataLink& data) override;
    void addPointCloudDef(const DRW_PointCloudDef& data) override;
    void addNavisworksModelDef(
        const DRW_NavisworksModelDef& data) override;
    void addPointCloudColorMap(
        const DRW_PointCloudColorMap& data) override;
    void addMaterial(const DRW_Material& data) override;
    void addDbColor(const DRW_DbColor& data) override;
    bool wantsDwgDbColorEedSource() const noexcept override { return true; }
    void addDwgDbColorEedSource(
        DRW::Version version, std::uint32_t objectHandle,
        const std::vector<DRW_TableEntry::PendingHandleRef>& appIds,
        const std::vector<DRW_TableEntry::PendingHandleRef>& layers) noexcept override;
    void addGeoData(const DRW_GeoData& data) override;
    void addRasterVariables(const DRW_RasterVariables& data) override;
    void addWipeoutVariables(const DRW_WipeoutVariables& data) override;
    void addVisualStyle(const DRW_VisualStyle& data) override;
    void addBackground(const DRW_Background& data) override;
    void addSun(const DRW_Sun& data) override;
    void addAssociativeObject(
            const DRW_AssociativeObject& data) override;
    void addProxyObject(const DRW_ProxyObject& data) override;
    virtual void addRawDxfObject(const DRW_RawDxfObject& data) override;
    void addUnmodeledDxfObject(const DRW_RawDxfObject& data) override;
    void addSpatialFilter(const DRW_SpatialFilter& data) override;
    void addRawDxfEntity(const DRW_RawDxfObject& data) override;
    void addEvaluationGraph(const DRW_EvaluationGraph& data) override;
    void addBlockRepresentationData(
            const DRW_BlockRepresentationData& data) override;
    void addDynamicBlockObject(
            const DRW_DynamicBlockObject& data) override;
    void addAcShHistoryObject(const DRW_AcShHistoryObject& data) override;
    void addDwgFramePublication(const DRW_DwgFramePublication& data) override;
    void addDwgDictionaryMembership(
            const DRW_DwgDictionaryMembership& data) override;
    void addDwgGroupMembership(const DRW_DwgGroupMembership& data) override;
    void addObjectContextData(
            const DRW_ObjectContextData& data) override;
    void addTableContent(const DRW_TableContentObject& data) override;
    void addTableGeometry(const DRW_TableGeometry& data) override;
    void addMotionPath(const DRW_MotionPath& data) override;
    void addCurvePath(const DRW_CurvePath& data) override;
    void addPointPath(const DRW_PointPath& data) override;
    void addObjectPtr(const DRW_ObjectPtr& data) override;
    void addSunStudy(const DRW_SunStudy& data) override;
    void addLightList(const DRW_LightList& data) override;
    void addGeoMapImage(const DRW_GeoMapImage& data) override;
    void addUnsupportedObject(const DRW_UnsupportedObject& data) override;
    void addImageDefinitionReactor(const DRW_ImageDefinitionReactor& data) override;
    void addProxyEntity(const DRW_ProxyEntity& data) override;

    //blocks
    virtual void addBlock(const DRW_Block& data) override{
        pairDxfBlockSource(data,false);
        if (cData == nullptr || cData->blocks.size()
                >= TypedEntityCaptureMaxRecords) {
            if (cData != nullptr)
                cData->typedEntityCaptureFailed = true;
            return;
        }
        std::size_t estimatedBytes = 0u;
        if (!estimateTypedBlockRetainedBytes(data, true, estimatedBytes)
            || cData->typedBlockRetainedBytes
                > TypedBlockCaptureMaxRetainedBytes
            || estimatedBytes > TypedBlockCaptureMaxRetainedBytes
                - cData->typedBlockRetainedBytes) {
            cData->typedEntityCaptureFailed = true;
            return;
        }
        dx_ifaceBlock* bk = nullptr;
        try {
            bk = new dx_ifaceBlock(data);
            cData->blocks.push_back(bk);
            cData->typedBlockRetainedBytes += estimatedBytes;
            currentBlock = bk;
        } catch (...) {
            delete bk;
            cData->typedEntityCaptureFailed = true;
        }
    }
    void addBlockEnd(const DRW_Block& data) override {
        pairDxfBlockSource(data,true);
        if (currentBlock == nullptr || cData == nullptr)
            return;
        std::size_t estimatedBytes = 0u;
        if (!estimateTypedBlockRetainedBytes(data, false, estimatedBytes)
            || cData->typedBlockRetainedBytes
                > TypedBlockCaptureMaxRetainedBytes
            || estimatedBytes > TypedBlockCaptureMaxRetainedBytes
                - cData->typedBlockRetainedBytes) {
            cData->typedEntityCaptureFailed = true;
            return;
        }
        try {
            currentBlock->endBlockData = data;
            currentBlock->hasEndBlockData = true;
            cData->typedBlockRetainedBytes += estimatedBytes;
        } catch (...) {
            cData->typedEntityCaptureFailed = true;
        }
    }
    virtual void endBlock() override{
        closeDxfBlockSource();
        currentBlock = cData->mBlock;
    }

    virtual void setBlock(const int /*handle*/) override{}//unused

    //entities
    virtual void addPoint(const DRW_Point& data) override{
        retainTypedEntity<DRW_Point>(data);
    }
    virtual void addLine(const DRW_Line& data) override{
        retainTypedEntity<DRW_Line>(data);
    }
    virtual void add3DLine(const DRW_3DLine& data) override{
        retainTypedEntity<DRW_3DLine>(data);
    }
    virtual void addRay(const DRW_Ray& data) override{
        retainTypedEntity<DRW_Ray>(data);
    }
    virtual void addXline(const DRW_Xline& data) override{
        retainTypedEntity<DRW_Xline>(data);
    }
    virtual void addArc(const DRW_Arc& data) override{
        retainTypedEntity<DRW_Arc>(data);
    }
    virtual void addCircle(const DRW_Circle& data) override{
        retainTypedEntity<DRW_Circle>(data);
    }
    virtual void addEllipse(const DRW_Ellipse& data) override{
        retainTypedEntity<DRW_Ellipse>(data);
    }
    virtual void addLWPolyline(const DRW_LWPolyline& data) override{
        retainTypedEntity<DRW_LWPolyline>(data);
    }
    virtual void addPolyline(const DRW_Polyline& data) override{
        retainTypedEntity<DRW_Polyline>(data);
    }
    virtual void addMesh(const DRW_Mesh& data) override{
        if (data.eType != DRW::MESH || typeid(data) != typeid(DRW_Mesh)) {
            if (cData != nullptr)
                cData->typedEntityCaptureFailed = true;
            return;
        }
        retainTypedEntity<DRW_Mesh>(data);
    }
    virtual void addSpline(const DRW_Spline* data) override{
        if (data == nullptr)
            return;
        if (data->eType != DRW::SPLINE || typeid(*data) != typeid(DRW_Spline)) {
            if (cData != nullptr)
                cData->typedEntityCaptureFailed = true;
            return;
        }
        retainTypedEntity<DRW_Spline>(*data);
    }
    virtual void addHelix(const DRW_Helix* data) override{
        if (data == nullptr)
            return;
        if (data->eType != DRW::HELIX || typeid(*data) != typeid(DRW_Helix)) {
            if (cData != nullptr)
                cData->typedEntityCaptureFailed = true;
            return;
        }
        retainTypedEntity<DRW_Helix>(*data);
    }
    // ¿para que se usa?
    virtual void addKnot(const DRW_Entity& data) override{(void)data;}

    virtual void addInsert(const DRW_Insert& data) override{
        const auto* table = dynamic_cast<const DRW_Table*>(&data);
        if (m_entitiesTableProjection && table != nullptr
            && table->m_semanticContentComplete
            && (data.numProxyGraph != 0 || !data.proxyGraphics.empty())) {
            // The typed TABLE record retains and serializes this exact cache.
            // Its INSERT-shaped compatibility projection must not advertise a
            // second independent proxy cache; DWG reading already delivered
            // the decoded display primitives through the event journal.
            DRW_Insert projection(data);
            projection.numProxyGraph = 0;
            projection.proxyGraphics.clear();
            projection.revokeProxyGraphicsReplayAuthorization();
            retainTypedEntity<DRW_Insert>(projection);
            return;
        }
        if (m_entitiesTableProjection && table != nullptr
            && !table->m_semanticContentComplete
            && (data.numProxyGraph != 0 || !data.proxyGraphics.empty())) {
            // An incomplete TABLE is delivered to legacy 2D consumers as an
            // INSERT-shaped projection. Its source-version metadata is
            // populated only after DWG callbacks finish, so use the parser's
            // provenance on this unchanged copy; the writer still enforces
            // same-revision output and exact framing.
            DRW_Insert projection(data);
            if (projection.proxyGraphicsProvenance().origin
                == DRW_ProxyGraphicsOrigin::ParsedDwg)
                (void)projection.authorizeParsedDwgProxyGraphicsReplay();
            retainTypedEntity<DRW_Insert>(projection);
            return;
        }
        retainTypedEntity<DRW_Insert>(data);
    }
    void addMLine(const DRW_MLine* data) override {
        if (data == nullptr) { m_pendingMLinePreview = {}; return; }
        if (m_requireMLinePreview && cData != nullptr && cData->sourceFormat == dx_source_format::DWG) {
            const auto &pending = m_pendingMLinePreview;
            if (!pending.seen || pending.entity != data->handle || pending.style != data->styleHandle
                || pending.name.empty() || (!data->styleName.empty() && data->styleName != pending.name)) {
                noteMLinePreviewFailure(data->handle, data->styleHandle);
            } else {
                try {
                    DRW_MLine resolved(*data);
                    resolved.styleName = pending.name;
                    m_pendingMLinePreview = {};
                    retainTypedEntity<DRW_MLine>(resolved);
                    return;
                } catch (...) { noteMLinePreviewFailure(data->handle, data->styleHandle); }
            }
        }
        m_pendingMLinePreview = {};
        retainTypedEntity<DRW_MLine>(*data);
    }
    void addMLeader(const DRW_MLeader* data) override {
        if (data != nullptr)
            retainTypedEntity<DRW_MLeader>(*data);
    }
    void addTable(const DRW_Table& data) override {
        captureTableInput(data,nullptr,true);
        observeDxfBlockDeliveryValue(static_cast<std::int32_t>(data.eType),data.handle,data.parentHandle,
                                    DRW_DxfBlockCallback::addTable,nullptr,&data);
        observeDxfEntitiesTyped<DRW_Table>(data,DRW_DxfEntitiesCallback::addTable);
        constexpr std::size_t tableListNodeLinkBytes = 2u * sizeof(void*);
        if (cData == nullptr)
            return;
        if (cData->typedTableRetainedRecords
            >= TypedEntityCaptureMaxRecords) {
            cData->typedEntityCaptureFailed = true;
            return;
        }
        std::size_t estimatedBytes = 0u;
        if (!estimateTypedEntityRetainedBytes(
                static_cast<const DRW_Entity&>(data), sizeof(DRW_Table),
                estimatedBytes)
            || estimatedBytes > TypedEntityCaptureMaxRetainedBytes
                - tableListNodeLinkBytes
            || cData->typedEntityRetainedBytes
                > TypedEntityCaptureMaxRetainedBytes
            || estimatedBytes + tableListNodeLinkBytes
                > TypedEntityCaptureMaxRetainedBytes
                - cData->typedEntityRetainedBytes) {
            cData->typedEntityCaptureFailed = true;
            return;
        }
        estimatedBytes += tableListNodeLinkBytes;
        try {
            cData->tables.push_back(data);
            DRW_Table& retainedTable = cData->tables.back();
            if (retainedTable.proxyGraphicsProvenance().origin
                    == DRW_ProxyGraphicsOrigin::ParsedDwg)
                (void)retainedTable.authorizeParsedDwgProxyGraphicsReplay();
            ++cData->typedTableRetainedRecords;
            cData->typedEntityRetainedBytes += estimatedBytes;
            cData->typedTableRetainedBytes += estimatedBytes;
        } catch (...) {
            cData->typedEntityCaptureFailed = true;
            return;
        }
        // Keep the pre-existing 2D consumer path unchanged while retaining
        // cells, merged-range metadata and style links in the typed snapshot.
        struct ProjectionRestore final {
            bool& active;bool previous;
            ~ProjectionRestore(){active=previous;}
        } restore{m_entitiesTableProjection,m_entitiesTableProjection};
        m_entitiesTableProjection=true;
        addInsert(data);
    }
    virtual void addTrace(const DRW_Trace& data) override{
        retainTypedEntity<DRW_Trace>(data);
    }
    virtual void add3dFace(const DRW_3Dface& data) override{
        retainTypedEntity<DRW_3Dface>(data);
    }
    virtual void addSolid(const DRW_Solid& data) override{
        retainTypedEntity<DRW_Solid>(data);
    }
    virtual void addMText(const DRW_MText& data) override{
        if (const auto* columns = dynamic_cast<const DRW_MTextLegacyColumns*>(&data))
            retainTypedEntity<DRW_MTextLegacyColumns>(*columns);
        else
            retainTypedEntity<DRW_MText>(data);
    }
    void addTolerance(const DRW_Tolerance& data) override{
        retainTypedEntity<DRW_Tolerance>(data);
    }
    void addCamera(const DRW_Camera& data) override{
        retainTypedEntity<DRW_Camera>(data);
    }
    void addLight(const DRW_Light& data) override {
        if (data.eType != DRW::LIGHT
            || typeid(data) != typeid(DRW_Light)) {
            if (cData != nullptr)
                cData->typedEntityCaptureFailed = true;
            return;
        }
        if (!m_collectDwgLightImport || cData == nullptr
            || cData->sourceFormat != dx_source_format::DWG) {
            retainTypedEntity<DRW_Light>(data);
            return;
        }
        try {
            if (!m_dwgLightImport) {
                constexpr std::size_t originBytes =
                    sizeof(dx_dwgLightImport) + 2u * sizeof(void*);
                if (cData->typedEntityRetainedBytes > TypedEntityCaptureMaxRetainedBytes
                    || originBytes > TypedEntityCaptureMaxRetainedBytes
                        - cData->typedEntityRetainedBytes) {
                    cData->typedEntityCaptureFailed = true;
                    return;
                }
                m_dwgLightImport = std::make_shared<dx_dwgLightImport>();
                m_dwgLightImport->generation = cData->importGeneration;
                cData->typedEntityRetainedBytes += originBytes;
            }
            auto* retained = retainTypedEntity<dx_ifaceDwgLight>(data);
            if (retained != nullptr) {
                retained->source = m_dwgLightImport;
                retained->capturedSource = m_dwgLightImport;
                retained->sourceGeneration = cData->importGeneration;
            }
        } catch (...) {
            cData->typedEntityCaptureFailed = true;
        }
    }
    void addShape(const DRW_Shape& data) override {
        if (data.eType != DRW::SHAPE) {
            if (cData != nullptr)
                cData->typedEntityCaptureFailed = true;
            return;
        }
        retainTypedEntity<DRW_Shape>(data);
    }
    void addOle2Frame(const DRW_Ole2Frame& data) override {
        if (data.eType != DRW::OLE2FRAME
            || typeid(data) != typeid(DRW_Ole2Frame)) {
            if (cData != nullptr)
                cData->typedEntityCaptureFailed = true;
            return;
        }
        if (cData != nullptr && cData->dwgReadOutcome.attempted
            && cData->sourceFormat == dx_source_format::DWG) {
            constexpr std::size_t maxSourceRecords = 100000u;
            constexpr std::size_t maxSourceBytes = 64u * 1024u * 1024u;
            constexpr std::size_t sourceIndexBytes =
                sizeof(dx_data::StandardDwgFrameKey) + 4u * sizeof(void*);
            if (cData->m_dwgOle2FrameSourceGeneration
                    != cData->importGeneration) {
                cData->m_dwgOle2FrameSources.clear();
                cData->m_dwgOle2FrameSourceRetainedBytes = 0u;
                cData->m_dwgOle2FrameSourceCaptureFailed = false;
                cData->m_dwgOle2FrameSourceGeneration =
                    cData->importGeneration;
            }
            std::size_t estimatedBytes = 0u;
            if (cData->m_dwgOle2FrameSourceCaptureFailed
                || cData->importGeneration == 0u
                || data.handle == 0u || data.handle == DRW::NoHandle
                || data.m_rawBytes.size() != data.m_objectSize
                || data.m_payloadTooLarge || data.m_payloadTruncated
                || !estimateTypedEntityRetainedBytes(
                    data, sizeof(DRW_Ole2Frame), estimatedBytes)
                || cData->m_dwgOle2FrameSources.size() >= maxSourceRecords
                || cData->m_dwgOle2FrameSourceRetainedBytes > maxSourceBytes
                || estimatedBytes > maxSourceBytes - sourceIndexBytes
                || estimatedBytes + sourceIndexBytes > maxSourceBytes
                    - cData->m_dwgOle2FrameSourceRetainedBytes) {
                cData->m_dwgOle2FrameSourceCaptureFailed = true;
                cData->typedEntityCaptureFailed = true;
                return;
            }
            const dx_data::StandardDwgFrameKey key{
                cData->importGeneration, data.handle};
            try {
                if (!cData->m_dwgOle2FrameSources.emplace(key, data).second) {
                    cData->m_dwgOle2FrameSourceCaptureFailed = true;
                    cData->typedEntityCaptureFailed = true;
                    return;
                }
                cData->m_dwgOle2FrameSourceRetainedBytes +=
                    estimatedBytes + sourceIndexBytes;
            } catch (...) {
                cData->m_dwgOle2FrameSourceCaptureFailed = true;
                cData->typedEntityCaptureFailed = true;
                return;
            }
        }
        if (retainTypedEntity<DRW_Ole2Frame>(data) == nullptr
            && cData != nullptr && cData->dwgReadOutcome.attempted
            && cData->sourceFormat == dx_source_format::DWG)
            cData->m_dwgOle2FrameSourceCaptureFailed = true;
    }
    void addOleFrame(const DRW_OleFrame& data) override {
        if (data.eType != DRW::OLEFRAME) {
            if (cData != nullptr)
                cData->typedEntityCaptureFailed = true;
            return;
        }
        retainTypedEntity<DRW_OleFrame>(data);
    }
    void addGeoPositionMarker(
            const DRW_GeoPositionMarker& data) override {
        retainTypedEntity<DRW_GeoPositionMarker>(data);
    }
    void addSectionObject(const DRW_SectionObject& data) override {
        retainTypedEntity<DRW_SectionObject>(data);
    }
    virtual void addText(const DRW_Text& data) override{
        if (const auto* rtext = dynamic_cast<const DRW_RText*>(&data))
            retainTypedEntity<DRW_RText>(*rtext);
        else if (const auto* arcText =
                     dynamic_cast<const DRW_ArcAlignedText*>(&data))
            retainTypedEntity<DRW_ArcAlignedText>(*arcText);
        else
            retainTypedEntity<DRW_Text>(data);
    }
    virtual void addAttDef(const DRW_Attdef& data) override{
        retainTypedEntity<DRW_Attdef>(data);
    }
    virtual void addDimAlign(const DRW_DimAligned *data) override{
        if (data != nullptr)
            retainDimension<DRW_DimAligned>(
                static_cast<const DRW_Dimension&>(*data));
    }
    virtual void addDimLinear(const DRW_DimLinear *data) override{
        if (data != nullptr)
            retainDimension<DRW_DimLinear>(
                static_cast<const DRW_Dimension&>(*data));
    }
    virtual void addDimRadial(const DRW_DimRadial *data) override{
        if (data == nullptr)
            return;
        if (const auto* large = dynamic_cast<const DRW_DimLargeRadial*>(data))
            retainTypedEntity<DRW_DimLargeRadial>(*large);
        else
            retainDimension<DRW_DimRadial>(
                static_cast<const DRW_Dimension&>(*data));
    }
    virtual void addDimDiametric(const DRW_DimDiametric *data) override{
        if (data != nullptr)
            retainDimension<DRW_DimDiametric>(
                static_cast<const DRW_Dimension&>(*data));
    }
    virtual void addDimAngular(const DRW_DimAngular *data) override{
        if (data != nullptr)
            retainDimension<DRW_DimAngular>(
                static_cast<const DRW_Dimension&>(*data));
    }
    virtual void addDimAngular3P(const DRW_DimAngular3p *data) override{
        if (data != nullptr)
            retainDimension<DRW_DimAngular3p>(
                static_cast<const DRW_Dimension&>(*data));
    }
    virtual void addDimOrdinate(const DRW_DimOrdinate *data) override{
        if (data != nullptr)
            retainDimension<DRW_DimOrdinate>(
                static_cast<const DRW_Dimension&>(*data));
    }
    void addDimArc(const DRW_DimArc *data) override{
        if (data != nullptr)
            retainTypedEntity<DRW_DimArc>(*data);
    }
    virtual void addLeader(const DRW_Leader *data) override{
        if (data != nullptr)
            retainTypedEntity<DRW_Leader>(*data);
    }
    virtual void addHatch(const DRW_Hatch *data) override{
        if (data != nullptr)
            retainTypedEntity<DRW_Hatch>(*data);
    }
    virtual void addMPolygon(const DRW_MPolygon *data) override{
        if (data != nullptr)
            retainTypedEntity<DRW_MPolygon>(*data);
    }
    virtual void addViewport(const DRW_Viewport& data) override{
        retainTypedEntity<DRW_Viewport>(data);
    }
    virtual void addImage(const DRW_Image *data) override{
        if (data == nullptr || cData == nullptr)
            return;
        constexpr std::size_t imageIndexNodeBytes =
            sizeof(dx_ifaceImg*) + 2u * sizeof(void*);
        std::size_t entityBytes = 0u;
        if (!estimateTypedEntityRetainedBytes(
                *data, sizeof(dx_ifaceImg), entityBytes)
            || entityBytes > TypedEntityCaptureMaxRetainedBytes
                - TypedEntityListNodeBytes) {
            cData->typedEntityCaptureFailed = true;
            return;
        }
        entityBytes += TypedEntityListNodeBytes;
        if (cData->typedEntityRetainedBytes
                > TypedEntityCaptureMaxRetainedBytes
            || entityBytes > TypedEntityCaptureMaxRetainedBytes
                - cData->typedEntityRetainedBytes
            || imageIndexNodeBytes
                > TypedEntityCaptureMaxRetainedBytes
                    - cData->typedEntityRetainedBytes - entityBytes) {
            cData->typedEntityCaptureFailed = true;
            return;
        }
        dx_ifaceImg *img = retainTypedEntity<dx_ifaceImg>(*data);
        if (img == nullptr)
            return;
        img->sourceImportGeneration = cData->importGeneration;
        try {
            cData->images.push_back(img);
            cData->typedEntityRetainedBytes += imageIndexNodeBytes;
        } catch (...) {
            cData->typedEntityCaptureFailed = true;
        }
    }

    void addUnderlay(const DRW_Underlay *data) override {
        if (data == nullptr || cData == nullptr)
            return;
        constexpr std::size_t underlayIndexNodeBytes =
            sizeof(dx_ifaceUnderlay*) + 2u * sizeof(void*);
        std::size_t entityBytes = 0u;
        if (!estimateTypedEntityRetainedBytes(
                *data, sizeof(dx_ifaceUnderlay), entityBytes)
            || entityBytes > TypedEntityCaptureMaxRetainedBytes
                - TypedEntityListNodeBytes) {
            cData->typedEntityCaptureFailed = true;
            return;
        }
        entityBytes += TypedEntityListNodeBytes;
        if (cData->typedEntityRetainedBytes
                > TypedEntityCaptureMaxRetainedBytes
            || entityBytes > TypedEntityCaptureMaxRetainedBytes
                - cData->typedEntityRetainedBytes
            || underlayIndexNodeBytes
                > TypedEntityCaptureMaxRetainedBytes
                    - cData->typedEntityRetainedBytes - entityBytes) {
            cData->typedEntityCaptureFailed = true;
            return;
        }
        dx_ifaceUnderlay* underlay =
            retainTypedEntity<dx_ifaceUnderlay>(*data);
        if (underlay == nullptr)
            return;
        underlay->sourceImportGeneration = cData->importGeneration;
        underlay->sourceDwgPdfRotationRadians =
            cData->sourceFormat == dx_source_format::DWG
            && data->kind == DRW_Underlay::PDF;
        try {
            cData->underlays.push_back(underlay);
            cData->typedEntityRetainedBytes += underlayIndexNodeBytes;
        } catch (...) {
            cData->typedEntityCaptureFailed = true;
        }
    }

    void addWipeout(const DRW_Wipeout *data) override {
        // WIPEOUT owns a masking boundary, not a raster file/IMAGEDEF link.
        if (data == nullptr)
            return;
        retainTypedEntity<DRW_Wipeout>(*data);
    }

    void addPointCloud(const DRW_PointCloud *data) override {
        if (data == nullptr)
            return;
        if (data->eType != DRW::POINTCLOUD
            || typeid(*data) != typeid(DRW_PointCloud)) {
            if (cData != nullptr)
                cData->typedEntityCaptureFailed = true;
            return;
        }
        retainTypedEntity<DRW_PointCloud>(*data);
    }

    void addPointCloudEx(const DRW_PointCloudEx *data) override {
        if (data == nullptr)
            return;
        if (data->eType != DRW::POINTCLOUDEX
            || typeid(*data) != typeid(DRW_PointCloudEx)) {
            if (cData != nullptr)
                cData->typedEntityCaptureFailed = true;
            return;
        }
        retainTypedEntity<DRW_PointCloudEx>(*data);
    }

    void addNavisworksModel(const DRW_NavisworksModel *data) override {
        if (data == nullptr)
            return;
        if (data->eType != DRW::NAVISWORKSMODEL
            || typeid(*data) != typeid(DRW_NavisworksModel)) {
            if (cData != nullptr)
                cData->typedEntityCaptureFailed = true;
            return;
        }
        retainTypedEntity<DRW_NavisworksModel>(*data);
    }

    virtual void addSurface(const DRW_Surface *data) override{
        if (data == nullptr) {
            if (cData != nullptr)
                cData->typedEntityCaptureFailed = true;
            return;
        }
        const auto rejectMismatchedSurface = [this]() {
            if (cData != nullptr)
                cData->typedEntityCaptureFailed = true;
        };
        switch (data->eType) {
        case DRW::PLANESURFACE: {
            const auto* typed = dynamic_cast<const DRW_PlaneSurface*>(data);
            if (typed != nullptr && typeid(*data) == typeid(DRW_PlaneSurface))
                retainTypedEntity<DRW_PlaneSurface>(*typed);
            else
                rejectMismatchedSurface();
            break;
        }
        case DRW::EXTRUDEDSURFACE: {
            const auto* typed = dynamic_cast<const DRW_ExtrudedSurface*>(data);
            if (typed != nullptr
                && typeid(*data) == typeid(DRW_ExtrudedSurface))
                retainTypedEntity<DRW_ExtrudedSurface>(*typed);
            else
                rejectMismatchedSurface();
            break;
        }
        case DRW::REVOLVEDSURFACE: {
            const auto* typed = dynamic_cast<const DRW_RevolvedSurface*>(data);
            if (typed != nullptr
                && typeid(*data) == typeid(DRW_RevolvedSurface))
                retainTypedEntity<DRW_RevolvedSurface>(*typed);
            else
                rejectMismatchedSurface();
            break;
        }
        case DRW::SWEPTSURFACE: {
            const auto* typed = dynamic_cast<const DRW_SweptSurface*>(data);
            if (typed != nullptr
                && typeid(*data) == typeid(DRW_SweptSurface))
                retainTypedEntity<DRW_SweptSurface>(*typed);
            else
                rejectMismatchedSurface();
            break;
        }
        case DRW::LOFTEDSURFACE: {
            const auto* typed = dynamic_cast<const DRW_LoftedSurface*>(data);
            if (typed != nullptr
                && typeid(*data) == typeid(DRW_LoftedSurface))
                retainTypedEntity<DRW_LoftedSurface>(*typed);
            else
                rejectMismatchedSurface();
            break;
        }
        case DRW::NURBSURFACE: {
            const auto* typed = dynamic_cast<const DRW_NurbsSurface*>(data);
            if (typed != nullptr
                && typeid(*data) == typeid(DRW_NurbsSurface))
                retainTypedEntity<DRW_NurbsSurface>(*typed);
            else
                rejectMismatchedSurface();
            break;
        }
        default:
            rejectMismatchedSurface();
            break;
        }
    }

    void linkImage(const DRW_ImageDef *data) override;
    void linkUnderlay(const DRW_UnderlayDefinition *data) override;

    virtual void addModelerGeometry(const DRW_ModelerGeometry& data) override{
        if (typeid(data) != typeid(DRW_ModelerGeometry)
            || (data.eType != DRW::E3DSOLID
                && data.eType != DRW::REGION
                && data.eType != DRW::BODY)) {
            if (cData != nullptr)
                cData->typedEntityCaptureFailed = true;
            return;
        }
        retainTypedEntity<DRW_ModelerGeometry>(data);
    }
    virtual void addModelerGeometry(DRW_ModelerGeometry&& data) override{
        if (typeid(data) != typeid(DRW_ModelerGeometry)
            || (data.eType != DRW::E3DSOLID
                && data.eType != DRW::REGION
                && data.eType != DRW::BODY)) {
            if (cData != nullptr)
                cData->typedEntityCaptureFailed = true;
            return;
        }
        retainTypedEntity<DRW_ModelerGeometry>(std::move(data));
    }

    void addRawDxfSection(const DRW_RawDxfSection& data) override;

    void addDataStorage(const DRW_DataStorageSection& data) override;
    void addDataStorage(DRW_DataStorageSection&& data) override;

//writer part, send all in class dx_data to writer
    virtual void addComment(const char* /*comment*/) override{}
    void addPlotSettings(const DRW_PlotSettings *data) override;
    void addSection(const DRW_Section& data) override;
    virtual void addRenderSettings(const DRW_RenderSettings& data) override;

    virtual void writeHeader(DRW_Header& data) override{
        // These target maps and preallocations belong only to DXF export.
        // The same adapter callback is also used by dwgRW::write(), where
        // dxfW is intentionally null and DWG owns its separate handle map.
        if (dxfW != nullptr) {
            // write() has reset its derived maps and planned BLOCK_RECORDs,
            // but no TABLES/reactor callback has run yet. Plan forward HATCH
            // links now.
            const auto planViewportClipTargets = [this](
                    const dx_ifaceBlock* block) {
                if (block == nullptr)
                    return true;
                for (const DRW_Entity* entity : block->ent) {
                    if (entity == nullptr
                        || entity->eType != DRW::VIEWPORT)
                        continue;
                    const auto* viewport =
                        dynamic_cast<const DRW_Viewport*>(entity);
                    if (viewport == nullptr
                        || (viewport->clipBoundaryHandle != 0
                            && dxfW->getVersion() > DRW::AC1014
                            && dxfW->preallocateEntityHandle(
                                   viewport->clipBoundaryHandle) == 0))
                        return false;
                    for (const DRW_Viewport::LayerOverrideReference& ref :
                            viewport->layerOverrideReferences) {
                        if ((ref.groupCode != 335 && ref.groupCode != 343
                             && ref.groupCode != 344)
                            || ref.handle == 0u
                            || ref.handle == DRW::NoHandle
                            || ref.handle
                                > std::numeric_limits<std::uint32_t>::max()
                            || dxfW->preallocateEntityHandle(
                                   static_cast<std::uint32_t>(ref.handle))
                                == 0u)
                            return false;
                    }
                }
                return true;
            };
            bool viewportTargetsPlanned =
                planViewportClipTargets(cData->mBlock);
            for (const dx_ifaceBlock* block : cData->blocks)
                viewportTargetsPlanned = viewportTargetsPlanned
                    && planViewportClipTargets(block);
            if (!viewportTargetsPlanned) {
                (void)dxfW->writeTable(nullptr);
                return;
            }
            for (std::uint32_t source : m_hatchSourceHandles) {
                const std::uint32_t emitted =
                    dxfW->preallocateEntityHandle(source);
                const auto target = m_hatchTargets.find(source);
                if (emitted == 0 || target == m_hatchTargets.end()) {
                    m_hatchPlanningFailed = true;
                    break;
                }
                target->second.emitted = emitted;
            }
            // VIEW code 334 is emitted before BLOCK bodies. Reserve the
            // uniquely validated SECTIONOBJECT target identities now so the
            // forward references and the later entity records share one ID.
            for (std::uint32_t source : m_liveSectionHandlesToWrite) {
                if (dxfW->preallocateEntityHandle(source) == 0u) {
                    (void)dxfW->writeTable(nullptr);
                    return;
                }
            }
            // LEADER code 340 is a hard reference and may point forward in
            // the physical entity sequence. Reserve typed annotation targets
            // before any table/owner records consume output handles.
            if (!planLeaderAnnotationHandles()) {
                (void)dxfW->writeLeader(nullptr);
                return;
            }
        }
        //complete copy of header vars:
        data = cData->headerC;
        if (dxfW != nullptr && cData->sourceFormat == dx_source_format::DWG
            && dxfW->getVersion() < DRW::AC1027
            && data.canWriteDxfRequiredVersions(DRW::AC1027)) {
            const auto required = data.vars.find("$REQUIREDVERSIONS");
            // Older DXF has no field for the DWG default of zero. Preserve
            // nonzero requirements for the normal target preflight to reject.
            if (required != data.vars.end() && required->second->i64_val() == 0)
                data.clearDxfRequiredVersions();
        }
        if (dxfW != nullptr && m_dxfHeaderMaterialState.active
            && m_dxfHeaderMaterialState.format == dx_source_format::DWG
            && m_dxfHeaderMaterialState.target != 0u) {
            if (!hasUnchangedDxfHeaderMaterial()) {
                data.addStr("$CMATERIAL", "-1", 347);
                return;
            }
            data.addStr("$CMATERIAL", DRW::toHexStr(m_dxfHeaderMaterialState.target), 347);
        }
        if (dxfW != nullptr) {
            static constexpr std::array<std::pair<const char*, int>, 3>
                visualStyleReferences{{
                    {"$INTERFEREOBJVS", 345},
                    {"$INTERFEREVPVS", 346},
                    {"$DRAGVS", 349}
                }};
            for (const auto& reference : visualStyleReferences) {
                std::uint32_t sourceHandle = 0;
                bool present = false;
                if (!data.getDxfVisualStyleReferenceHandle(
                        reference.first, sourceHandle, present)) {
                    (void)dxfW->writeTable(nullptr);
                    return;
                }
                if (!present || sourceHandle == 0)
                    continue;
                const std::uint32_t emittedHandle =
                    dxfW->remapHandle(sourceHandle);
                if (emittedHandle == 0) {
                    (void)dxfW->writeTable(nullptr);
                    return;
                }
                data.addStr(reference.first,
                            dxfW->toHexStrHandle(emittedHandle),
                            reference.second);
            }
            std::uint64_t plotStyleHandle = 0;
            bool hasPlotStyleHandle = false;
            if (!data.getDxfPlotStyleIdHandle(plotStyleHandle,
                                              hasPlotStyleHandle)) {
                (void)dxfW->writeTable(nullptr);
                return;
            }
            if (hasPlotStyleHandle && plotStyleHandle != 0) {
                if (plotStyleHandle
                        > (std::numeric_limits<std::uint32_t>::max)()
                    || std::find(m_extensionPlaceholderHandles.begin(),
                                 m_extensionPlaceholderHandles.end(),
                                 static_cast<std::uint32_t>(plotStyleHandle))
                        == m_extensionPlaceholderHandles.end()) {
                    (void)dxfW->writeTable(nullptr);
                    return;
                }
                const std::uint32_t emittedHandle = dxfW->remapHandle(
                    static_cast<std::uint32_t>(plotStyleHandle));
                if (emittedHandle == 0) {
                    (void)dxfW->writeTable(nullptr);
                    return;
                }
                data.addStr("$CEPSNID",
                            dxfW->toHexStrHandle(emittedHandle), 390);
            }
        }
        //or copy one by one:
//        for (auto it=cData->headerC.vars.begin(); it != cData->headerC.vars.end(); ++it)
//            data.vars[it->first] = new DRW_Variant( *(it->second) );
    }
    bool finalizeDxfWrite() override;

    virtual void writeBlocks() override{
        if(!hasUnchangedDxfFullStyles()||!hasUnchangedDxfCommonReferences(347,m_dxfMaterialReferenceState)){dxfW->writeRawDxfEntity(nullptr);return;}
        //write each block
        for (std::list<dx_ifaceBlock*>::iterator it=cData->blocks.begin(); it != cData->blocks.end(); ++it){
            dx_ifaceBlock* bk = *it;
            // dxfRW emits the canonical Model_Space and Paper_Space BLOCK
            // records itself.  The DWG reader also reports those fixed blocks
            // through addBlock(); replaying them here would collide with the
            // codec's reserved handles and abort the whole DXF transaction.
            if (isFixedSpaceBlock(bk))
                continue;
            if (!m_hatchTargets.empty())
                m_hatchOwnerContext = bk->name;
            recordHatchBlockPublication(bk->name, dxfW->writeBlock(bk));
            // Preserve typed/opaque callback order within the block body.
            if (!writeEntitySequence(bk))
                return;
            if (!dxfW->writeBlockEnd(
                    bk->hasEndBlockData ? &bk->endBlockData : nullptr))
                return;
        }
        m_hatchOwnerContext.clear();
    }
    // Preplan emitted block identities while retaining source table metadata.
    virtual void writeBlockRecords() override{
        if (!validateDxfBlockRecordInsertReferences(false)) {
            (void)dxfW->writeTable(nullptr);
            return;
        }
        std::unordered_map<std::uint32_t, const DRW_Block_Record*> records;
        for (const DRW_Block_Record& record : cData->blockRecords)
            records.emplace(record.handle, &record);
        for (std::list<dx_ifaceBlock*>::iterator it=cData->blocks.begin(); it != cData->blocks.end(); ++it) {
            if (isFixedSpaceBlock(*it))
                continue;
            const auto metadata = records.find((*it)->parentHandle);
            if (metadata != records.end())
                dxfW->writeBlockRecord((*it)->name, metadata->second->insUnits,
                                      metadata->second->previewData,
                                      metadata->second->insertHandles,
                                      metadata->second->extData);
            else
                dxfW->writeBlockRecord((*it)->name);
        }
        // ENDBLK handles are structural and reserved with their BLOCK_RECORD
        // handles. Bind retained source footer identities now, before earlier
        // XDATA/table records can serialize references to those handles.
        if (dxfW->getVersion() > DRW::AC1009) {
            for (const dx_ifaceBlock* block : cData->blocks) {
                if (block == nullptr || !block->hasEndBlockData
                    || block->endBlockData.handle == 0
                    || block->endBlockData.handle == DRW::NoHandle)
                    continue;
                const std::uint32_t emittedHandle =
                    dxfW->getBlockEndHandleToWrite(block->name);
                if (emittedHandle == DRW::NoHandle
                    || !dxfW->bindSourceEntityHandle(
                           block->endBlockData.handle, emittedHandle)) {
                    (void)dxfW->writeTable(nullptr);
                    return;
                }
            }
        }
        // BLOCK_RECORD XDATA is emitted before entity bodies, so plan typed
        // entity code-1005 targets while their source handles are intact.
        if (!preallocateBlockRecordXdataEntityHandles()) {
            (void)dxfW->writeTable(nullptr);
            return;
        }
        if (!preallocateDxfMLineLinetypeXdataEntityHandles()) {
            (void)dxfW->writeTable(nullptr);
            return;
        }
        if (dxfW->getVersion() > DRW::AC1009) {
            // TABLESTYLE objects are emitted later with OBJECTS, but their
            // source identities must be reserved before table records mint
            // output handles. A low source TABLESTYLE handle can otherwise
            // alias the next generated TEXTSTYLE handle.
            std::unordered_set<std::uint32_t> selectedTableStyleHandles;
            std::unordered_set<std::uint32_t> extensionCellStyleMapHandles(
                m_extensionCellStyleMapHandles.begin(),
                m_extensionCellStyleMapHandles.end());
            for (const std::uint32_t handle : m_tableStylesToEmit) {
                if (!selectedTableStyleHandles.insert(handle).second
                    || dxfW->preallocateEntityHandle(handle) == 0) {
                    (void)dxfW->writeTable(nullptr);
                    return;
                }
            }
            std::unordered_set<std::uint32_t> extensionTableStyleHandles;
            for (const std::uint32_t handle : m_extensionTableStyleHandles) {
                // A typed TABLESTYLE with an extension dictionary also
                // arrives through the generic extension-object inventory.
                // Reserve its identity once, through the selected typed row.
                if (selectedTableStyleHandles.count(handle) != 0u
                    || extensionCellStyleMapHandles.count(handle) != 0u)
                    continue;
                if (!extensionTableStyleHandles.insert(handle).second
                    || dxfW->preallocateEntityHandle(handle) == 0) {
                    (void)dxfW->writeTable(nullptr);
                    return;
                }
            }
            std::unordered_set<std::uint32_t> sourceStyleHandles;
            for (const DRW_Textstyle& style : cData->textStyles) {
                if (style.handle == 0)
                    continue;
                if ((cData->hasNamedObjectDictionary
                     && style.handle == cData->namedObjectDictionary.handle)
                    || !sourceStyleHandles.insert(style.handle).second
                    || dxfW->preallocateTableRecordHandle(style.handle) == 0) {
                    (void)dxfW->writeTable(nullptr);
                    return;
                }
            }
            for (const DRW_LType& lineType : cData->lineTypes) {
                for (const DRW_LTypeSegment& segment : lineType.segments) {
                    const std::uint32_t sourceStyle = segment.styleHandle.ref;
                    if (segment.shapeFlags == 0 || sourceStyle == 0)
                        continue;
                    if (sourceStyleHandles.count(sourceStyle) != 1u) {
                        (void)dxfW->writeTable(nullptr);
                        return;
                    }
                }
            }
        }
        std::unordered_set<std::uint32_t> preallocatedCellStyleMaps;
        for (const std::uint32_t handle : m_extensionCellStyleMapHandles) {
            if (!preallocatedCellStyleMaps.insert(handle).second
                || dxfW->preallocateEntityHandle(handle) == 0) {
                (void)dxfW->writeTable(nullptr);
                return;
            }
        }
        if (!planDwgProxyEntityObjectIds()) {
            std::cerr << "proxy entity object-ID graph has a missing, ambiguous, or unsupported target\n";
            (void)dxfW->writeTable(nullptr);
            return;
        }
    }
    //write entities of model space and first paper_space
    virtual void writeEntities() override{
        if(!hasUnchangedDxfFullStyles()||!hasUnchangedDxfCommonReferences(347,m_dxfMaterialReferenceState)){dxfW->writeRawDxfEntity(nullptr);return;}
        if (!hasUnchangedDwgIdBufferOutputSources()) {
            (void)dxfW->writeRawDxfEntity(nullptr);
            return;
        }
        m_hatchOwnerContext.clear();
        if (!writeEntitySequence(cData->mBlock))
            return;
        // Fixed space BLOCK/ENDBLK records are regenerated, but their owned
        // source entities are not previews and must not disappear with them.
        for (dx_ifaceBlock* block : cData->blocks) {
            if (!isFixedSpaceBlock(block))
                continue;
            if (!writeEntitySequence(block))
                return;
        }
    }
    virtual void writeLTypes() override{
        if (dxfW != nullptr && cData != nullptr
            && !hasUnchangedVerifiedSourceObservations(*cData)) {
            (void)dxfW->writeLineType(nullptr);
            return;
        }
        for (std::list<DRW_LType>::iterator it=cData->lineTypes.begin(); it != cData->lineTypes.end(); ++it)
            dxfW->writeLineType(&(*it));
    }
    bool validateAc1027HeaderMaterial(std::uint32_t&) const noexcept;
    bool validateAc1024HeaderMaterial(std::uint32_t&) const noexcept;
    bool hasCompleteAc1024LayerSourceEvidence(const dx_data&) const noexcept;
    bool hasCompleteAc1024MechanicalLayerMaterialSource(const dx_data&) const noexcept;
    bool hasCompleteAc1024DefaultMaterialSourceEvidence(const dx_data&) const noexcept;
    bool usesAc1024DefaultLayersProfile() const noexcept;
    bool validateAc1024DefaultLayer(const DRW_Layer&, std::uint32_t&) const noexcept;
    bool inspectAc1024DefaultLayersOutput(const dxfRW::DxfTablesWriteView&) noexcept;
    bool finalizeAc1024DefaultLayersOutput() const noexcept;
    bool usesAc1027DefaultLayerProfile() const noexcept;
    bool validateAc1027DefaultLayer(const DRW_Layer&, std::uint32_t&) const noexcept;
    bool inspectAc1027DefaultLayerOutput(const dxfRW::DxfTablesWriteView&) noexcept;
    bool finalizeAc1027DefaultLayerOutput() const noexcept;
    virtual void writeLayers() override {
        if (!hasUnchangedDxfLayerMaterials()) { dxfW->writeLayer(nullptr); return; }
        const auto isLayerName = [](std::string_view value,
                                    std::string_view expected) {
            return value.size() == expected.size()
                && std::equal(value.begin(), value.end(), expected.begin(),
                    [](unsigned char left, unsigned char right) {
                        const auto upper = [](unsigned char c) {
                            return c >= 'a' && c <= 'z'
                                ? static_cast<unsigned char>(c - 'a' + 'A')
                                : c;
                        };
                        return upper(left) == upper(right);
                    });
        };
        const bool hasCanonicalConstraintLayer = std::any_of(
            cData->layers.begin(), cData->layers.end(), [&](const DRW_Layer& layer) {
                return isLayerName(layer.name, "*ADSK_CONSTRAINTS");
            });
        const auto writeLayerAndConstraintAlias =
            [this, hasCanonicalConstraintLayer, &isLayerName](DRW_Layer& layer) {
                if (!dxfW->writeLayer(&layer))
                    return false;
                if (!isLayerName(layer.name,
                                 "*LayerNameForDynamicConstraint")
                    || hasCanonicalConstraintLayer)
                    return true;
                const auto prepareAlias = [this](DRW_Layer& alias) {
                    alias.name = "*ADSK_CONSTRAINTS";
                    alias.handle = 0u;
                    alias.parentHandle = 0u;
                    alias.reactorHandles.clear();
                    alias.xDictHandle = 0u;
                    alias.appData.clear();
                    for (DRW_Variant* value : alias.extData)
                        delete value;
                    alias.extData.clear();
                    if (m_dxfLayerMaterialState.format == dx_source_format::DWG) {
                        alias.handleMaterialS.clear();
                        alias.materialHandle = {};
                    }
                };
                if (auto* bound = dynamic_cast<DRW_Ac1027BoundLayer*>(&layer)) {
                    DRW_Ac1027BoundLayer alias(*bound, bound->sourcePlotStyle);
                    prepareAlias(alias);
                    if (!dxfW->writeLayer(&alias))
                        return false;
                    return true;
                }
                DRW_Layer alias(layer);
                prepareAlias(alias);
                if (!dxfW->writeLayer(&alias))
                    return false;
                return true;
            };
        for (auto& layer : cData->layers) {
            if (!hasUnchangedLegacyPlot()) { dxfW->writeLayer(nullptr); return; }
            if (!checkDxfLayerMaterial(layer)) { dxfW->writeLayer(nullptr); return; }
            if (m_dxfLayerMaterialState.plotActive) {
                if (!hasUnchangedDxfLayerPlot()) { dxfW->writeLayer(nullptr); return; }
                DRW_Ac1027BoundLayer projection(layer, m_dxfLayerMaterialState.plotTarget);
                if (!writeLayerAndConstraintAlias(projection)) return;
                continue;
            }
            if (usesAc1027DefaultLayerProfile()) {
                std::uint32_t plotStyle = 0u;
                if (!validateAc1027DefaultLayer(layer, plotStyle)) {
                    dxfW->writeLayer(nullptr); return;
                }
                DRW_Ac1027BoundLayer projection(layer, plotStyle);
                if (!writeLayerAndConstraintAlias(projection)) return;
                continue;
            }
            if (usesAc1024DefaultLayersProfile()) {
                std::uint32_t plotStyle = 0u;
                if (!validateAc1024DefaultLayer(layer, plotStyle)) {
                    dxfW->writeLayer(nullptr); return;
                }
                DRW_Ac1024BoundLayer projection(layer, plotStyle);
                if (!writeLayerAndConstraintAlias(projection)) return;
                continue;
            }
            if (m_dxfLayerMaterialState.format != dx_source_format::DWG
                && cData->sourceFormat != dx_source_format::DXF
                && (!layer.handleMaterialS.empty() || layer.materialHandle.ref
                    || layer.materialHandle.ref64)) {
                // The legacy DWG/Unknown facade projection omits this
                // unqualified dependency. Keep the source model intact.
                auto projection = layer;
                projection.handleMaterialS.clear();
                projection.materialHandle = dwgHandle{};
                if (!writeLayerAndConstraintAlias(projection)) return;
            } else if (!writeLayerAndConstraintAlias(layer)) return;
        }
    }
    virtual void writeTextstyles() override{
        if (dxfW != nullptr && cData != nullptr
            && !hasUnchangedVerifiedSourceObservations(*cData)) {
            (void)dxfW->writeTextstyle(nullptr);
            return;
        }
        const bool selectedSourcePair = cData != nullptr
            && cData->m_verifiedStyleResourceSource != nullptr;
        if (selectedSourcePair
            && (!dxfW || !hasUnchangedVerifiedStyleResourceSource(
                    *cData, m_verifiedStyleControlSelected,
                    m_verifiedStyleRecordSelected))) {
            if (m_debugDwgOutputQualification)
                std::cerr << "STYLE source changed before TABLES staging\n";
            if (dxfW != nullptr)
                (void)dxfW->writeTextstyle(nullptr);
            return;
        }
        for (std::list<DRW_Textstyle>::iterator it=cData->textStyles.begin(); it != cData->textStyles.end(); ++it) {
            if (it->name.empty()) {
                if (mayOmitUnreferencedEmptyTextStyle(*it)) {
                    std::cerr << "DXF projection omitted unreferenced empty-name STYLE handle=0x"
                              << std::hex << it->handle << std::dec << '\n';
                    continue;
                }
                // Even shape styles cannot be emitted with an empty DXF
                // symbol name. Refuse whenever the selected projection does
                // not prove the omission safe.
                (void)dxfW->writeTextstyle(nullptr);
                return;
            }
            dxfW->writeTextstyle(&(*it));
        }
    }
    virtual void writeVports() override{
        for (std::list<DRW_Vport>::iterator it=cData->VPorts.begin(); it != cData->VPorts.end(); ++it)
            dxfW->writeVport(&(*it));
    }
    void writeViews() override {
        for (DRW_View& view : cData->views)
            dxfW->writeView(&view);
    }
    virtual void writeUCSs() override{
        for (std::list<DRW_UCS>::iterator it=cData->ucsList.begin(); it != cData->ucsList.end(); ++it)
            dxfW->writeUCS(&(*it));
    }
    virtual void writeDimstyles() override{
        for (std::list<DRW_Dimstyle>::iterator it=cData->dimStyles.begin(); it != cData->dimStyles.end(); ++it)
            dxfW->writeDimstyle(&(*it));
    }
    virtual void writeObjects() override;
    virtual void writeAppId() override{
        for (std::list<DRW_AppId>::iterator it=cData->appIds.begin(); it != cData->appIds.end(); ++it)
            dxfW->writeAppId(&(*it));
    }

    dxfRW* dxfW {nullptr}; //pointer to writer, needed to send data
    dx_data* cData {nullptr}; // class to store or read data
    dx_ifaceBlock* currentBlock {nullptr};

private:
