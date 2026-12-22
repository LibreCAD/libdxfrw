    void captureDxfResourceRawObject(const DRW_RawDxfObject&,const std::string_view&);
    void captureDxfRenderingRawObject(const DRW_RawDxfObject&,const std::string_view&);
    void captureDxfStructuralRawObject(const DRW_RawDxfObject&,const std::string_view&);
    struct DxfExportPreflightState {
        std::vector<std::uint32_t> spatialFilterDictionaryHandles;
        std::vector<std::uint32_t> spatialFilterXRecordHandles;
        std::vector<std::uint32_t> spatialFilterHandles;
        bool hasAdmittedSpatialFilters{false};
        bool hasModelDocViewStyleRecords{false};
        bool hasFieldCarriers{false};
        bool validateVisualStyles{false};
        bool validateMLineStyles{false};
        bool validateMLeaderStyles{false};
        bool validateModelDocViewStyles{false};
        bool hasMLineEntity{false};
        bool hasDwgAssociativeObjects{false};
        bool hasDxfAssociativeObjects{false};
        bool hasCurrentDwgRasterVariables{false};
        bool hasCurrentDwgWipeoutVariables{false};
        bool hasPointCloudObjectRecords{false};
        bool includeNamedObjectRoot{false};
    };
    static bool validateDwgAssociativeCompletePreflight(dx_data*,bool);
    template<typename Report> bool validateDxfExportModelDocPreflight(
        dx_data*,DRW::Version,DxfExportPreflightState&,const Report&);
    void resetDxfExportStyleAndSortState();
    void resetDxfExportGraphPreparationState();
    bool validateDxfExportGraphAfterSun(
        DRW::Version v, bool binary, bool debug, bool requireResolvedOwners,
        dx_dwgReadCompletenessPolicy readCompletenessPolicy,
        DRW::DxfTextWritePolicy targetTextPolicy,
        dx_dxfProxyGraphicsPolicy proxyGraphicsPolicy,
        DxfExportPreflightState& preflightState,
        std::map<std::uint32_t, std::uint32_t>& selectedBlockRecordXdicts,
        std::vector<std::pair<std::string, std::uint32_t>>& backgroundRootEntries,
        std::vector<std::uint32_t>& sunDictionaryHandles,
        std::string& sunGraphFailure);
    bool validateDxfMLeaderReferenceGraph(DRW::Version v, bool debug,
                                          bool requireResolvedOwners);
    bool validateDxfMLineReferenceGraph(bool debug, bool requireResolvedOwners);
    bool prepareDxfExportPreflight(
        dx_data* data, DRW::Version version, bool binary, bool debug,
        bool requireResolvedOwners,
        dx_dwgReadCompletenessPolicy readCompletenessPolicy,
        bool requireCompleteDwgRead, bool ac1027GuardStrict,
        DxfExportPreflightState& state);
    bool validateDxfExportCoreGraphPreflight(
        dx_data* data, DRW::Version version, bool debug,
        bool requireResolvedOwners, DxfExportPreflightState& state);
    bool validateDxfOutputCaptureProfiles(
        dx_data* data, DRW::Version version, bool debug,
        bool requireResolvedOwners);
    bool prepareDxfExportOutputRootProfile(
        dx_data* data, DRW::Version version, bool debug,
        bool requireResolvedOwners, DxfExportPreflightState& state);
    template<typename Report> bool stageDxfExportGeoData(
        DRW::Version,bool,bool,std::map<std::uint32_t,std::uint32_t>&,const Report&);
    template<typename Report> bool stageDxfExportSpatialViewAndBackground(
        dx_data*,DRW::Version,DxfExportPreflightState&,
        std::vector<std::pair<std::string,std::uint32_t>>&,const Report&);
    bool prepareDxfExportNamedObjectGraph(
        dx_data* data, DRW::Version version, bool binary, bool debug,
        bool requireResolvedOwners,
        dx_dwgReadCompletenessPolicy readCompletenessPolicy,
        DRW::DxfTextWritePolicy targetTextPolicy,
        DxfExportPreflightState& state,
        std::map<std::uint32_t, std::uint32_t>& selectedBlockRecordXdicts,
        std::vector<std::pair<std::string, std::uint32_t>>& backgroundRootEntries);
    bool registerDxfMeshClass(DRW::Version version,
        std::vector<DRW_Class>& classes);
    bool registerDxfMLeaderStyleClass(std::vector<DRW_Class>& classes);
    bool registerDxfNamedResourceClasses(std::vector<DRW_Class>& classes);
    bool registerDxfSunClass(std::vector<DRW_Class>& classes);
    bool registerDxfAssociativeClasses(std::vector<DRW_Class>& classes,
        std::string& failureDetail);
    bool registerDxfDictionaryDefaultClasses(
        std::vector<DRW_Class>& classes);
    bool registerDxfProxyEntityClasses(DRW::Version version,
        std::vector<DRW_Class>& classes);
    bool registerDxfLayoutClass(DRW::Version version,
        std::vector<DRW_Class>& classes);
    bool prepareDxfExportHandleRemap(
        const DRW_Dictionary* sourceImageDictionary,
        const std::vector<DRW_AssociativeObject>* associativeSourceObjects);
    template<typename Report> bool prepareDxfExportAcdsClassOutput(
        DRW::Version,bool,std::vector<std::uint32_t>&,std::vector<DRW_Dictionary>&,
        std::vector<std::pair<std::string,std::string>>&,std::string&,const Report&);
    bool prepareDxfExportClassAndMaterialOutput(
        DRW::Version version, bool debug, bool requireResolvedOwners,
        std::map<std::uint32_t, std::uint32_t>& selectedBlockRecordXdicts,
        bool& appendedAcdsDataSection,
        std::vector<DRW_Dictionary>& materialDictionaries,
        std::vector<std::pair<std::string, std::string>>& materialRootEntries);
    bool prepareDxfExportRootDictionaryOutput(
        DRW::Version version, bool debug, bool requireResolvedOwners,
        DxfExportPreflightState& state,
        const DRW_Dictionary* sourceImageDictionary,
        std::vector<std::pair<std::string, std::uint32_t>>& backgroundRootEntries,
        std::vector<DRW_Dictionary>& materialDictionaries,
        std::vector<std::pair<std::string, std::string>>& materialRootEntries);
    bool runDxfExport(const std::string& file, DRW::Version, bool binary, dx_data*,
        bool debug, bool requireResolvedOwners, dx_dxfSourceTextPolicy, DRW::DxfTextWritePolicy,
        dx_dxfProxyGraphicsPolicy, dx_dwgReadCompletenessPolicy, bool ac1027GuardStrict,
        const char*& exportStage, bool& exportComplete);
    bool prepareDxfExportWriterInputPlan(
        const std::string& file, DRW::Version version, bool binary, bool debug,
        bool requireResolvedOwners, DRW::DxfTextWritePolicy targetTextPolicy,
        const char*& exportStage,
        const DRW_Dictionary*& sourceImageDictionary);
    bool reserveDxfExportSourceHandles(const std::vector<DRW_AssociativeObject>*);
    struct DxfExportInspection;
    bool prepareDxfExportInspectors(const DRW_Dictionary*, bool debug, bool requireResolvedOwners,
                                    const char*& exportStage);
    bool prepareDxfExportTableInspectors(const DxfExportInspection&);
    bool prepareDxfExportObjectInspectors(const DRW_Dictionary*, DxfExportInspection);
    bool inspectDxfExportObjects(const dxfRW::DxfObjectsWriteView&, const DxfExportInspection&,
                                 const std::vector<DRW_UnderlayDefinition>&);
    bool prepareDxfExportOutputAndWrite(
        DRW::Version version, bool binary, bool debug,
        bool requireResolvedOwners, const char*& exportStage,
        bool& exportComplete, DxfExportPreflightState& state,
        const DRW_Dictionary* sourceImageDictionary,
        std::vector<std::pair<std::string, std::uint32_t>>& backgroundRootEntries,
        std::vector<DRW_Dictionary>& materialDictionaries,
        std::vector<std::pair<std::string, std::string>>& materialRootEntries,
        bool appendedAcdsDataSection);
    bool writeObjectsDictionaryRecords(const char*& objectWritePhase,
        std::uint32_t layoutDictionaryHandle,
        std::unordered_set<std::uint32_t>& emittedDictionaryHandles);
    bool writeObjectsStyleFamilyRecords(const char*& objectWritePhase);
    bool writeObjectsScalarAndStyleRecords(const char*& objectWritePhase);
    bool writeObjectsStyleRecords(const char*& objectWritePhase,
        std::uint32_t layoutDictionaryHandle,
        std::unordered_set<std::uint32_t>& emittedDictionaryHandles);
    bool writeObjectsLayoutsAndXRecords(const char*& objectWritePhase,
        std::uint32_t layoutDictionaryHandle,
        std::unordered_set<std::uint32_t>& emittedDictionaryHandles);
    bool writeObjectsDimensionAssociations();
    bool writeObjectsProxyAndAcdsRecords(const char*& objectWritePhase,
        std::unordered_set<std::uint32_t>& rawProxyHandles);
    bool writeObjectsFieldAndTableContentRecords(const char*& objectWritePhase,
        std::unordered_set<std::uint32_t>& tableFieldHandles);
    bool writeObjectsRemainingRecords(const char*& objectWritePhase);
    struct PendingMLinePreview {
        std::uint32_t entity{0u}, style{0u};
        std::string name;
        bool seen{false};
    };
    PendingMLinePreview m_pendingMLinePreview;
    bool m_requireMLinePreview{false}, m_mlinePreviewFailed{false};
    std::uint32_t m_previewFailedEntity{0u}, m_previewFailedStyle{0u};
    void noteMLinePreviewFailure(std::uint32_t entity, std::uint32_t style) noexcept {
        if (!m_mlinePreviewFailed) { m_previewFailedEntity = entity; m_previewFailedStyle = style; }
        m_mlinePreviewFailed = true;
    }
    // Opt-in observation only; never used as an output eligibility decision.
    struct Ac1024LineLayerObservation {
        const dx_data* owner{nullptr};
        std::uint64_t generation{0u};
        std::uint64_t attempt{0u};
        std::shared_ptr<const DwgVerifiedLineLayerRead> readToken;
        std::uint32_t selectedLine{0u};
        std::uint32_t layer{0u};
        std::uint32_t publications{0u};
        std::uint32_t sources{0u};
        bool matched{false};
        bool completed{false};
        bool failed{false};
        DRW_DwgFramePublication publication{};
    };
    Ac1024LineLayerObservation m_ac1024LineLayerObservation{};
    mutable std::uint32_t m_ac1024LineLayerSelection{0u};
    bool m_ac1024LineLayerObservationEnabled{false};
    bool wantsDwgAc1024PlanarSource() const override;
    bool selectDwgAc1024PlanarSource(DRW_DwgAc1024PlanarSource::Kind,
                                     std::uint32_t) const override;
    void addDwgAc1024PlanarSource(const DRW_DwgAc1024PlanarSource&) override;
    void endDwgAc1024PlanarSource(bool) override;
    std::uint32_t dwgLineLayerControl(std::uint32_t line, std::uint32_t layer) const noexcept override;
    void verifiedDwgLineLayer(const DwgVerifiedLineLayerTicket&) noexcept override;
    static bool hasGeneratedLineProfile(const DwgVerifiedLineLayerRead&) noexcept;
    bool hasAc1024LineLayerObservation(const dx_data&) const noexcept;
    bool m_ac1024BoundLineRequired{false}, m_ac1024BoundLineLayerInspected{false};
    bool m_ac1024BoundLineEntitiesInspected{false};
    std::uint32_t m_ac1024BoundLineEmitted{0u}, m_ac1024BoundLayerEmitted{0u};
    bool hasAc1024BoundLineSource() const noexcept;
    bool inspectAc1024BoundLineLayer(const dxfRW::DxfTablesWriteView&) noexcept;
    bool inspectAc1024BoundLineEntity(const dxfRW::DxfObjectsWriteView&, std::string_view) noexcept;
    bool finalizeAc1024BoundLine() const noexcept;
    DRW::DwgEedLayerByteOrder m_dwgEedLayerByteOrder{DRW::DwgEedLayerByteOrder::LegacyLittleEndian};
    DRW::DwgEedLayerByteOrder m_activeDwgEedLayerByteOrder{DRW::DwgEedLayerByteOrder::LegacyLittleEndian};
    // Keep the generated AC1018 profile isolated from existing opt-ins and
    // subclasses. Legacy snapshots are not general identity/output evidence.
    bool legacyPlotAc1018Enabled() const noexcept {
        return typeid(*this)==typeid(dx_iface) && !m_legacyIdentityObservationEnabled && !m_wholeEnabled;
    }
    static IdentitySourceReport identitySourceReportInternal(const dx_data&, bool allowLegacyPlot) noexcept;
    bool writeXRecordWithSourceCompatibility(
            DRW_XRecord& record,
            bool* useAdskMaterialCompatibility = nullptr,
            bool* useDwgCompatibilityOut = nullptr,
            bool* hasDwgCompatibilityCodeOut = nullptr,
            bool* hasLayerStateCompatibilityCodeOut = nullptr,
            bool* useAdskMaterialWideCompatibilityOut = nullptr) {
        if (dxfW == nullptr || cData == nullptr)
            return false;
        const auto& values = record.m_dataEntries.empty()
            ? record.m_values : record.m_dataEntries;
        const bool hasDwgCompatibilityCode = std::any_of(
            values.cbegin(), values.cend(), [](const auto& value) {
                return isDxfXRecordDwgCompatibilityCode(value.code());
            });
        const bool hasLayerStateCompatibilityCode = std::any_of(
            values.cbegin(), values.cend(), [](const auto& value) {
                return isDxfXRecordLayerStateCompatibilityCode(value.code());
            });
        const bool hasAdskMaterialCompatibilityCode = std::any_of(
            values.cbegin(), values.cend(), [](const auto& value) {
                return isDxfXRecordAdskMaterialCompatibilityCode(value.code());
            });
        const bool hasAdskMaterialWideCompatibilityCode = std::any_of(
            values.cbegin(), values.cend(), [](const auto& value) {
                return isDxfXRecordAdskMaterialWideCompatibilityCode(value.code());
            });
        const bool isSelectedLayerStateCompatibilityRecord =
            hasLayerStateCompatibilityCode
            && (isDwgLayerStateCompatibilityRecord(record)
                || isDxfLayerStateCompatibilityReplaySource(record));
        const bool useDwgCompatibility = hasDwgCompatibilityCode
            && !hasLayerStateCompatibilityCode
            && ((cData->sourceFormat == dx_source_format::DWG
                 && cData->sourceVersion >= DRW::AC1021
                 && cData->sourceVersion == dxfW->getVersion())
                || isDxfXRecordCompatibilityReplaySource(record));
        if (useDwgCompatibilityOut != nullptr)
            *useDwgCompatibilityOut = useDwgCompatibility;
        if (hasDwgCompatibilityCodeOut != nullptr)
            *hasDwgCompatibilityCodeOut = hasDwgCompatibilityCode;
        if (hasLayerStateCompatibilityCodeOut != nullptr)
            *hasLayerStateCompatibilityCodeOut = hasLayerStateCompatibilityCode;
        const auto profile = std::find_if(
            dx_ac1024_aerial_advmaterial_wire::profiles.cbegin(),
            dx_ac1024_aerial_advmaterial_wire::profiles.cend(),
            [&record](const auto& candidate) {
                return candidate.recordHandle == record.handle;
            });
        const auto qualifiedSourceRecord = std::find_if(
            cData->xRecords.cbegin(), cData->xRecords.cend(),
            [&record](const DRW_XRecord& candidate) {
                return &candidate == &record;
            });
        const bool useAdsk = hasAdskMaterialCompatibilityCode
            && !hasDwgCompatibilityCode
            && !hasLayerStateCompatibilityCode
            && profile != dx_ac1024_aerial_advmaterial_wire::profiles.cend()
            && qualifiedSourceRecord != cData->xRecords.cend()
            && cData->sourceFormat == dx_source_format::DWG
            && cData->sourceVersion == DRW::AC1024
            && dxfW->getVersion() == DRW::AC1024
            && hasQualifiedAc1024AerialAdvMaterial(*cData, *profile);
        const auto wideProfile = std::find_if(
            dx_ac1024_aerial_material_wide_wire::profiles.cbegin(),
            dx_ac1024_aerial_material_wide_wire::profiles.cend(),
            [&record](const auto& candidate) {
                return candidate.recordHandle == record.handle;
            });
        const auto wideProfileEnd =
            dx_ac1024_aerial_material_wide_wire::profiles.cend();
        const bool useAdskWide = hasAdskMaterialWideCompatibilityCode
            && !hasAdskMaterialCompatibilityCode
            && !hasDwgCompatibilityCode
            && !hasLayerStateCompatibilityCode
            && wideProfile != wideProfileEnd
            && qualifiedSourceRecord != cData->xRecords.cend()
            && cData->sourceFormat == dx_source_format::DWG
            && cData->sourceVersion == DRW::AC1024
            && dxfW->getVersion() == DRW::AC1024
            && hasQualifiedAc1024AerialDiffuseBump(*cData);
        if (useAdskMaterialCompatibility != nullptr)
            *useAdskMaterialCompatibility = useAdsk;
        if (useAdskMaterialWideCompatibilityOut != nullptr)
            *useAdskMaterialWideCompatibilityOut = useAdskWide;
        if (isSelectedLayerStateCompatibilityRecord)
            return dxfW->writeXRecordLayerStateCompatibility(&record);
        if (useDwgCompatibility)
            return dxfW->writeXRecordDwgCompatibility(&record);
        if (useAdsk)
            return dxfW->writeXRecordAdskMaterialCompatibility(&record);
        if (useAdskWide)
            return dxfW->writeXRecordAdskMaterialWideCompatibility(&record);
        return dxfW->writeXRecord(&record);
    }

    bool wantsVerifiedXRecord(std::uint32_t handle) const noexcept override;
    void verifiedXRecord(const DwgVerifiedXRecordTicket&) noexcept override;
    std::uint32_t verifiedTableEntitySelection() const noexcept override;
    std::uint32_t verifiedStyleExtensionDictionarySelection() const noexcept override;
    bool wantsVerifiedTableEntityModel() const noexcept override;
    bool wantsVerifiedTableCandidate(std::uint32_t handle) const noexcept override;
    void verifiedTableCandidate(const DwgVerifiedTableCandidateTicket&) noexcept override;
    void finishVerifiedXRecordSource(bool successfulRead) noexcept;
    static bool verifiedXRecordMemberUnchanged(const dx_data&,
        const dx_data::VerifiedXRecordSource&) noexcept;
    static bool verifiedXRecordSelectionMatches(const dx_data::VerifiedXRecordSources&,
        const std::vector<std::uint32_t>& handles) noexcept;
    static bool validateVerifiedTableCandidates(const dx_data&,
        const dx_data::VerifiedXRecordSources&,const dx_data::VerifiedTableCandidateSources&,
        std::uint32_t tableContent,std::uint32_t dataTable,std::uint32_t tableGeometry,
        DwgTableContentAc1018Candidate::Result& content,
        DwgDataTableAc1018Candidate::Result& table,
        DwgTableGeometryAc1018Candidate::Result* geometry) noexcept;
    std::vector<std::uint32_t> m_verifiedXRecordSelected;
    dx_data* m_verifiedXRecordReadData{nullptr};
    std::shared_ptr<const unsigned char> m_verifiedXRecordReadToken;
    std::uint64_t m_verifiedXRecordReadGeneration{0u};
    bool m_verifiedXRecordFailed{false};
    std::vector<dx_data::VerifiedXRecordSource> m_verifiedXRecordPending;
    std::size_t m_verifiedXRecordPendingBytes{0u};
    std::uint32_t m_verifiedTableContentSelected{0u},m_verifiedDataTableSelected{0u},m_verifiedTableGeometrySelected{0u};
    bool m_verifiedTableRoundtripSelected{false};
    bool m_verifiedTableRoundtripChildrenSelected{false};
    std::uint32_t m_verifiedTableEntitySelected{0u},m_verifiedTableDictionarySelected{0u};
    std::uint32_t m_verifiedTableCacheBlockRecordSelected{0u};
    std::uint32_t m_verifiedTableCacheBlockSelected{0u};
    bool m_verifiedReciprocalTableSelected{false};
    bool m_verifiedTableModelSelected{false};
    bool m_verifiedTableProjectionSelected{false};
    std::uint32_t m_verifiedTableStyleSelected{0u};
    std::uint32_t m_verifiedStyleDictionarySelected{0u},m_verifiedStyleXRecordSelected{0u},m_verifiedCellStyleMapSelected{0u};
    std::uint32_t m_verifiedStyleControlSelected{0u},m_verifiedStyleRecordSelected{0u};
    std::uint32_t m_verifiedLTypeControlSelected{0u};
    std::uint32_t m_verifiedLTypeOrdinarySelected{0u};
    std::uint32_t m_verifiedLTypeByBlockSelected{0u};
    std::uint32_t m_verifiedLTypeByLayerSelected{0u};
    bool m_verifiedStyleXRecordRequired{false};
    bool m_verifiedCellStyleMapRequired{false};
    std::vector<dx_data::VerifiedTableCandidateSource> m_verifiedTableCandidatePending;
    std::size_t m_verifiedTableCandidatePendingBytes{0u};
    std::vector<dx_data::VerifiedTableCandidateSource>
        m_verifiedStyleResourcePending;
    std::size_t m_verifiedStyleResourcePendingBytes{0u};
    std::vector<dx_data::VerifiedTableCandidateSource>
        m_verifiedLTypeResourcePending;
    std::size_t m_verifiedLTypeResourcePendingBytes{0u};
    friend class DxWholeSourceTestAccess;
    friend class DxIfaceStyleResourceTestAccess;
    friend class DxIfaceMlineDependencyTestAccess;
    friend class DxIfaceDwgLtypeControlOutputTestAccess;
    friend class DxIfaceStandardDwgCaptureTestAccess;
    bool mayOmitUnreferencedEmptyTextStyle(
        const DRW_Textstyle& style) const noexcept;
    bool hasUnchangedVerifiedSourceObservations(
        const dx_data& data) const noexcept;
    bool mlineRootDictionarySourceLiveProof(const dx_data&,std::size_t,std::size_t*) const noexcept;
    bool mlineStyleDictionarySourceLiveProof(const dx_data&,std::size_t,std::size_t*) const noexcept;
    bool mlineStyleBodiesSourceLiveProof(const dx_data&,std::size_t,std::size_t*) const noexcept;
    template<class Model>
    bool mlineResourceSourceLiveProof(const dx_data&, const std::list<Model>&,
                                      std::size_t, std::size_t*) const noexcept;
    bool mlineLayerSourceLiveProof(const dx_data&,std::size_t,std::size_t*) const noexcept;
    bool mlineLtypeSourceLiveProof(const dx_data&,std::size_t,std::size_t*) const noexcept;
    bool hasTableContentFieldOutputProfile(
        const dx_data&, DRW::Version outputVersion) const noexcept;
    bool validateDxfBlockRecordInsertReferences(
        bool outputReady) const noexcept;
    bool tableContentDirectReferencesClosed(
        const DRW_TableContentObject&,
        const std::unordered_set<std::uint32_t>&) const noexcept;
    dx_mline_source_dependency::Proof mlineDependencySourceProof(const dx_data&,
        dx_mline_source_dependency::Limits={}) const noexcept;
    // Source relation only; no target uniqueness, graph or output authority.
    static bool legacyBlockRefSourceRelation(const dx_data&,std::uint32_t,std::uint32_t,
        std::size_t,std::size_t,blockref_source_relation::Result&) noexcept;
    // Selected source-name uniqueness only; no BLOCK or output authority.
    static bool legacyBlockRefUniqueSourceName(const dx_data&,std::uint32_t,std::uint32_t,
        std::size_t,std::size_t) noexcept;
    // Selected ATTDEF XDICTIONARY source-to-live-model binding only; no
    // recursive graph or emitted-output authority.
    static bool legacyAttdefExtensionDictionaryLiveSource(const dx_data&,
        std::uint32_t) noexcept;
    // Selected original BLOCK/ENDBLK identities only; no geometry or output authority.
    static bool legacyBlockTargetSource(const dx_data&,std::uint32_t,std::uint32_t,
        std::size_t,std::size_t,std::array<std::uint32_t,2>&) noexcept;
    // Selected original ATTRIB-to-ATTDEF tag source, no output authority.
    static bool legacyCompoundAttdefSource(const dx_data&,std::uint32_t,std::uint32_t,
        std::size_t,std::size_t,std::uint32_t&) noexcept;
    // Selected original APPID provider name, not semantic/output authority.
    static bool legacyCompoundAppIdSource(const dx_data&,std::uint32_t,std::uint32_t,
        std::size_t,std::size_t,std::uint32_t&) noexcept;
    // Selected original BLOCK_RECORD EED APPID dependency, source-only.
    enum class LegacyBlockRecordAppIdResult : std::uint8_t {NotSelected,Matched,Rejected,Failed};
    struct LegacyBlockRecordAppIdCandidate {
        std::size_t record{DRW_DxfIdentitySource::NoIndex};
        std::uint32_t handle{0u};std::size_t matches{0u};
    };
    template<typename Context> static LegacyBlockRecordAppIdResult
    indexLegacyBlockRecordAppIdProviders(Context&,std::array<LegacyBlockRecordAppIdCandidate,4>&);
    static LegacyBlockRecordAppIdResult legacyBlockRecordAppIdSource(const dx_data&,std::uint32_t,
        std::size_t,std::size_t,
        std::shared_ptr<const dx_data::TableDxfSourceCapture::LegacyBlockRecordAppIdJoin>&) noexcept;
    void finishLegacyBlockRecordAppIdJoins(dx_data&) noexcept;
    // Selected original INSERT/ATTRIB/SEQEND layer providers only.
    static bool legacyCompoundLayerSources(const dx_data&,std::uint32_t,std::uint32_t,
        std::size_t,std::size_t,std::array<std::uint32_t,3>&) noexcept;
    bool m_wholeEnabled{false};WholeSourceV2::Limits m_wholeLimits{};
    bool m_dxfWideGraphProjectionEnabled{false};
    void captureTableInput(const DRW_Table&,const DRW_RawDxfObject*,bool typed) noexcept;
    using TableBody=dx_data::TableDxfSourceCapture::TableBody;
    void finishTableBodies(dx_data&) noexcept;
    void finishTableReferences(dx_data&) noexcept;
    void finishDependencies(dx_data&) noexcept;
    void observeViewUcsSource(const DRW_TableEntry*,const DRW_RawDxfObject*) noexcept;
    void observeRenderingInput(const DRW_TableEntry*,const DRW_RawDxfObject*) noexcept;
    void finishRenderingInputs(dx_data&) noexcept;
    void replayRenderingInput(dx_data&,dx_data::TableDxfSourceCapture::RenderingInputRow&) noexcept;
    void finishRenderingSources(dx_data&) noexcept;
    void finishViewUcsSources(dx_data&) noexcept;
    void observeResourceOrigin(const DRW_TableEntry*,const DRW_RawDxfObject*) noexcept;
    void finishResourceOrigins(dx_data&) noexcept;
    void observePlotStyleSource(const DRW_TableEntry*,const DRW_RawDxfObject*) noexcept;
    void finishPlotStyleSources(dx_data&) noexcept;
    bool replayTableBody(dx_data&,TableBody&,bool entitiesReady);
    static bool sameTableBodyModel(const DRW_Table&,const DRW_Table&,DRW::Version) noexcept;
    static bool sameDwgTableModel(const DRW_Table&,const DRW_Table&) noexcept;
    static bool hasUnchangedDwgTableProjection(const dx_data&,const DRW_Table&) noexcept;
    static bool hasMatchedTableSource(const dx_data&,const std::shared_ptr<const TableBody>&) noexcept;
    static bool chargeTableBody(dx_data&,std::size_t,std::size_t,std::size_t=0u) noexcept;
    dx_data* m_tableSourceReadData{nullptr};
    bool m_legacyIdentityObservationEnabled{false};
    bool m_entitiesTableProjection{false};
    bool chargeEntitiesDelivery(std::size_t,std::size_t) noexcept;
    bool startEntitiesDeliveryScope(std::uint64_t) noexcept;
    bool captureEntitiesReadContext() noexcept;
    using EntitiesObservedValue=dx_data::TableDxfSourceCapture::EntitiesObservedValue;
    EntitiesObservedValue* observeDxfEntitiesValue(std::int32_t,std::uint32_t,std::uint32_t,DRW_DxfEntitiesCallback) noexcept;
    void observeDxfEntitiesRaw(const DRW_RawDxfObject&,DRW_DxfEntitiesCallback) noexcept;
    static bool concreteEntitiesBodyChildren(const DRW_Entity&) noexcept;
    void captureEntitiesCompoundStates(EntitiesObservedValue&,const DRW_Entity&) noexcept;
    using EntitiesCompoundAudit=dx_data::TableDxfSourceCapture::EntitiesCompoundAudit;
    using EntitiesCompoundProof=dx_data::TableDxfSourceCapture::EntitiesCompoundProof;
    void finishEntitiesCompoundAudits(dx_data&) noexcept;
    bool chargeEntitiesCompound(std::size_t,std::size_t,std::size_t=0u) noexcept;
    bool replayEntitiesCompound(EntitiesCompoundAudit&,EntitiesCompoundProof&);
    bool chargeLayoutSource(std::size_t,std::size_t,std::size_t) noexcept;
    void pairLayoutSource(const DRW_Layout&) noexcept;
    void finishLayoutSourceAudits(dx_data&) noexcept;
    template<class Model,class Value>void observeDxfEntitiesTyped(const Value& value,
                            DRW_DxfEntitiesCallback route=DRW_DxfEntitiesCallback::Count) noexcept {
        auto* observed=observeDxfEntitiesValue(static_cast<std::int32_t>(value.eType),value.handle,value.parentHandle,route);
        if(!observed)return;
        // Do not slice a richer unknown subtype or freeze a converter-only
        // IMAGE wrapper as if it were the actual reader's model.
        const auto* typed=dynamic_cast<const Model*>(&value);
        if(!typed||typeid(value)!=typeid(Model)){observed->modelUnavailable=true;return;}
        std::size_t bytes=0u;
        if(!estimateTypedEntityRetainedBytes(*typed,sizeof(Model),bytes)
            ||bytes>((std::numeric_limits<std::size_t>::max)()-64u-8u*sizeof(void*))/2u
            ||!chargeEntitiesDelivery(bytes*2u+8u*sizeof(void*),bytes*2u+64u)) {
            cData->m_tableDxfSource.entitiesDeliveryCaptureFailed=true;return;
        }
        if(!concreteEntitiesBodyChildren(value)){observed->modelUnavailable=true;return;}
        captureEntitiesCompoundStates(*observed,value);
        if(cData->m_tableDxfSource.entitiesDeliveryCaptureFailed||observed->modelUnavailable)return;
        try {observed->model=std::make_shared<const Model>(*typed);++cData->m_tableDxfSource.entitiesDeliveryModels;}
        catch(...){cData->m_tableDxfSource.entitiesDeliveryCaptureFailed=true;}
    }
    void observeDxfBlockDeliveryValue(std::int32_t,std::uint32_t,std::uint32_t,
                                    DRW_DxfBlockCallback,const DRW_RawDxfObject* = nullptr,const DRW_Entity* = nullptr) noexcept;
    using AttdefOriginResource=dx_data::TableDxfSourceCapture::Resource;
    using AttdefOriginBlock=dx_data::TableDxfSourceCapture::BlockSource;
    void captureDxfBlockReadContext(AttdefOriginBlock&) noexcept;
    void observeDxfBlockReadContext(AttdefOriginBlock&) noexcept;
    void observeDxfBlockOrigin(AttdefOriginBlock&,dxfRW::DxfBlockSourceView::Phase,const DRW_Entity* model=nullptr,
        const DRW_RawDxfObject* raw=nullptr,const DRW_DxfBlockChildrenSource* physical=nullptr,
        const DRW_DxfBlockDeliverySource* delivery=nullptr,const DRW_DxfBlockDeliveryEvent* event=nullptr,
        std::uint64_t scope=0u,std::size_t index=0u) noexcept;
    void finishDxfBlockOriginAudits(dx_data&) noexcept;
    void finishBlockRoleAudit(dx_data&) noexcept;
    void captureDxfBlockMembership(AttdefOriginBlock&) noexcept;
    void observeDxfBlockMembership(AttdefOriginBlock&,const DRW_DxfBlockDeliveryEvent&,const DRW_Entity*) noexcept;
    static bool hasMatchedBlockMembership(const dx_data&,std::uint32_t) noexcept;
    using CompoundBody=dx_data::TableDxfSourceCapture::CompoundBody;
    using AttdefSourcePins=dx_data::TableDxfSourceCapture::AttdefSourcePins;
    static bool attdefPinsCurrent(const dx_data&,const AttdefSourcePins&) noexcept;
    static bool attdefPairReady(const dx_data&,const AttdefSourcePins&,std::uint32_t block) noexcept;
    void captureDxfCompoundBody(AttdefOriginBlock&,const DRW_DxfBlockDeliveryEvent&,const DRW_Entity*) noexcept;
    bool replayDxfCompoundBody(CompoundBody&);
    static bool hasMatchedCompoundBody(const dx_data&,std::uint32_t,std::size_t) noexcept;
    static bool hasMatchedCompoundSource(const dx_data&,std::uint32_t,std::size_t) noexcept;
    static TableBindingState inspectTableBlockSource(const dx_data&,std::uint32_t,std::uint32_t,TableContentBindingReport&) noexcept;
    bool chargeAttdefOrigin(std::size_t,std::size_t,bool) noexcept;
    void captureAttdefOrigin(AttdefOriginResource&) noexcept;
    void pairAttdefOrigin(AttdefOriginResource&,const DRW_Attdef&) noexcept;
    void closeAttdefOrigins(std::uint32_t) noexcept;
    static bool consistentAttdefOrigin(const dx_data::TableDxfSourceCapture&,const AttdefOriginResource&,const AttdefOriginBlock&,
                                      const dx_data::TableDxfSourceCapture::AttdefOrigin&) noexcept;
    static bool hasMatchedAttdefOrigin(const dx_data&,std::uint32_t) noexcept;
    bool tableSourceCaptureOpen() const noexcept;
    bool chargeTableSource(std::size_t bytes, std::size_t groups,
                           std::size_t records = 1u) noexcept;
    void finishTableSourceRead(bool success) noexcept;
    void finishIdentitySourceAudit(dx_data&) noexcept;
    void finishLegacyAttdefScopeJoins(dx_data&) noexcept;
    void finishLegacyBlockRecordXDictionaryChains(dx_data&) noexcept;
    void finishLegacyEntitiesCompoundJoins(dx_data&) noexcept;
    void observeStructuralSource(const DRW_TableEntry&,bool source,const DRW_RawDxfObject* raw=nullptr,
                                 bool legacyBlockOptIn=false) noexcept;
    void finishStructuralSourceAudits(dx_data&) noexcept;
    void finishLayoutRoleAudit(dx_data&) noexcept;
    void finishEntitiesRoleAudit(dx_data&) noexcept;
    void retainTableSourceDictionary(const DRW_Dictionary& data);
    void retainTableSourceXRecord(const DRW_XRecord& data);
    bool retainTableSourceRaw(const DRW_RawDxfObject& data);
    bool proveTableContentSource(const DRW_RawDxfObject& data);
    bool chargeTableResource(std::size_t bytes, std::size_t items) noexcept;
    template<class T> void retainTableResource(dx_tableResourceFamily family,const T& data) noexcept;
    void retainTableEntityIdentity(const DRW_Entity& data) noexcept;
    void retainTableResourceSource(const DRW_RawDxfObject& data,const DRW_TableEntry* symbol=nullptr) noexcept;
    void proveTableResourceSource(std::uint32_t handle) noexcept;
    void proveAttdefSourceFields(std::uint32_t handle) noexcept;
    void retainDxfBlockSource(const DRW_Block&,const DRW_RawDxfObject&,bool footer) noexcept;
    void pairDxfBlockSource(const DRW_Block&,bool footer) noexcept;
    void closeDxfBlockSource() noexcept;
    void proveDxfBlockSource(std::uint32_t handle) noexcept;
    bool chargeDxfBlockSource(const DRW_Block&,const DRW_RawDxfObject*) noexcept;
    friend class DxIfaceDwgClassSourceTestAccess;
    dx_data* m_classEvidenceReadData{nullptr};
    std::uint64_t m_classEvidenceReadAttempt{0};
    void rejectDwgClassEvidence(dx_data& data, dx_class_evidence::State reason) noexcept;
    dx_data::ClassEvidenceImport* activeDwgClassEvidence() noexcept;
    void beginDwgClassEvidenceRead(dx_data& data) noexcept;
    void retainDwgClassEvidenceRows(const DRW_DwgClassCoverageReport& data) noexcept;
    void retainDwgClassEvidenceSource(const DRW_DwgClassSourceReport& data) noexcept;
    void finishDwgClassEvidenceRead(bool success, DRW::Version version, std::uint16_t codePage,
                                   bool present, bool recognized) noexcept;
    void abortDwgClassEvidenceRead() noexcept;
    friend class DxIfaceExtensionGraphTestAccess;
    friend class DxIfaceStandardDwgCaptureTestAccess;
    static bool testAc1024DynamicBlockOwnerDictionary(
        const dx_data& data, std::uint32_t dictionaryHandle) noexcept;
    friend class DxIfaceTableSourceTestAccess;
    friend class DxIfaceMaterialReferenceTestAccess;
    void retainDwgClassPublications(const DRW_DwgFramePublication& data);
    bool retainDwgControlPublication(const DRW_DwgFramePublication& data);
    void rejectStandardDwgObjectCapture() noexcept;
    void retainStandardDwgObjectFrame(const DRW_UnsupportedObject& data);
    void finishStandardDwgObjectCapture(bool successfulRead) noexcept;
    void retainRasterDwgSource(const DRW_UnsupportedObject& data) noexcept;
    void retainRasterDwgPublication(const DRW_DwgFramePublication& data) noexcept;
    std::uint64_t rasterClassReadAttempt() noexcept;
    dx_class_evidence::RasterBinding rasterClassBinding(const dx_data::RasterDwgObjectFrame& frame) const noexcept;
    std::shared_ptr<dx_data::RasterDwgNameImport> m_rasterDwgNameRead;
    void beginRasterDwgNamesRead(dx_data& data) noexcept;
    void finishRasterDwgNamesRead(bool successfulRead, DRW::Version version, std::uint16_t page,
                                 bool present, bool recognized) noexcept;
    void retainRasterDwgName(std::uint32_t handle, const UTF8STRING& name,
                            const std::shared_ptr<const DRW_DwgTableNameSource>& source, bool layer) noexcept;
    std::shared_ptr<const dx_data::RasterDwgNameImport> rasterDwgNameImport(
        const dx_data::RasterDwgObjectFrame& frame) const noexcept;
    void finishRasterDwgSources(bool successfulRead, std::size_t appIdBegin = 0u, std::size_t layerBegin = 0u) noexcept;
    bool hasUnchangedRasterDwgSources() const noexcept;
    struct StandardDwgObjectImportRange {
        std::size_t dictionaryBegin{0};
        std::size_t groupBegin{0};
        std::size_t xRecordBegin{0};
        std::size_t appIdBegin{0};
        std::size_t layerBegin{0};
    };
    void retainStandardDwgAppIdSource(const DRW_AppId& data);
    void retainStandardDwgLayerSource(const DRW_Layer& data);
    void validateStandardDwgObjectPayloads(
        const StandardDwgObjectImportRange& range) noexcept;
    bool hasLegacyDictionaryWireSource(const dx_data::StandardDwgObjectFrame& frame,
                                       const DRW_Dictionary& dictionary) const noexcept;
    bool hasUnchangedStandardDwgObjectSources() const noexcept;
    bool hasBoundLegacyLayoutSources() const noexcept;
    bool hasBoundLegacyEmptyClass(const DRW_DwgClassCoverageEntry&) const noexcept;
    bool appendLegacyEmptyClasses(std::vector<DRW_Class>&) const noexcept;
    const std::vector<DRW_Group>* m_standardDwgBorrowedGroups{nullptr};
    struct StandardDwgOutputProof {
        std::uint64_t generation{0};
        std::uint32_t emitted{0}, owner{0}, extensionDictionary{0};
        int objectType{0};
        bool identityOnlyDictionary{false}, ownerIsBlockRecord{false};
        bool ownerIsLayerControl{false};
        std::vector<std::uint32_t> references;
    };
    std::map<std::uint32_t, StandardDwgOutputProof> m_standardDwgOutputProofs;
    struct StandardDwgLayerControlOutputProof {
        std::uint64_t generation{0};
        std::uint32_t sourceControl{0}, sourceDictionary{0};
        std::uint32_t emittedTable{0}, emittedDictionary{0};
        bool inspected{false}, matched{false};
    };
    StandardDwgLayerControlOutputProof m_standardDwgLayerControlOutputProof;
    struct StandardDwgOutputNameProof {
        std::uint64_t generation{0};
        std::uint32_t source{0}, emitted{0}, table{0};
        bool layer{false}, eligible{true}, matched{false};
        unsigned nameRows{0u}, handleRows{0u};
    };
    using StandardDwgOutputNameKey = std::pair<std::uint64_t, std::uint32_t>;
    std::map<StandardDwgOutputNameKey, StandardDwgOutputNameProof> m_standardDwgOutputNameProofs;
    std::size_t m_standardDwgOutputNameBytes{0u};
    bool m_standardDwgOutputNamesInspected{false};
    std::size_t m_standardDwgOutputObserved{0};
    bool m_standardDwgOutputInspected{false};
    bool m_standardDwgOutputFinalized{false};
    bool m_standardDwgOutputPublished{false};
    struct DwgPlotSettingsOutputProof {
        std::uint64_t generation{0u};
        std::uint32_t source{0u}, emitted{0u}, owner{0u};
        std::vector<std::uint32_t> references;
    };
    std::map<std::uint32_t, DwgPlotSettingsOutputProof>
        m_dwgPlotSettingsOutputProofs;
    std::size_t m_dwgPlotSettingsOutputBytes{0u};
    bool m_dwgPlotSettingsOutputInspected{false};
    bool m_dwgPlotSettingsOutputFinalized{false};
    bool m_dwgPlotSettingsOutputPublished{false};
    struct RasterOutputProof {
        dxfRW::ImageDefinitionKey definition;
        std::uint32_t sourceReactor{0}, emitted{0}, owner{0}, extension{0};
        bool reactor{false};
        std::vector<std::uint32_t> references;
    };
    std::vector<RasterOutputProof> m_rasterOutputProofs;
    std::vector<std::uint32_t> m_rasterDictionaryReferences;
    std::uint32_t m_rasterDictionaryEmitted{0u};
    bool m_rasterDictionaryCommonCompared{false};
    bool inspectRasterDictionaryOutput(const dxfRW::DxfObjectsWriteView& view) noexcept;
    bool hasUnchangedRasterDictionaryOutputSource(bool final = false) const;
    struct GeneratedRootOutputProof {
        std::uint32_t source{0u}, emitted{0u}, owner{0u}, extension{0u};
        bool groups{false}, commonCompared{false};
        std::vector<std::uint32_t> references;
    };
    std::vector<GeneratedRootOutputProof> m_generatedRootOutputProofs;
    std::size_t m_generatedRootOutputBytes{0u};
    std::size_t m_generatedRootOutputByteLimit{ImageDefinitionCaptureMaxRetainedBytes};
    bool m_generatedRootOutputInspected{false}, m_generatedRootOutputFinalized{false}, m_generatedRootOutputPublished{false};
    bool m_ac1024EmptyNodChildrenSelected{false};
    bool hasUnchangedAc1024EmptyNodChildren(bool final) const;
    bool inspectGeneratedRootOutput(const dxfRW::DxfObjectsWriteView& view) noexcept;
    bool hasUnchangedGeneratedRootSources(bool final) const;
    bool finalizeGeneratedRootOutput() noexcept;
    // Per-write typed snapshots, not independent import/support evidence.
    std::vector<DRW_XRecord> m_xrecordWriteSources;
    std::vector<std::uint32_t> m_xrecordWriteSourceHandles;
    // Freeze the selecting ordinary dictionary closure as well as its leaves.
    // Generated NOD/GROUP roots retain their separate source/output guards.
    std::vector<DRW_Dictionary> m_xrecordWriteDictionaries;
    std::vector<std::uint32_t> m_xrecordWriteDictionaryHandles;
    const dx_data* m_xrecordWriteSourceOwner{nullptr};
    dx_source_format m_xrecordWriteSourceFormat{dx_source_format::Unknown};
    DRW::Version m_xrecordWriteSourceVersion{DRW::UNKNOWNV};
    std::uint64_t m_xrecordWriteSourceGeneration{0u};
    std::size_t m_xrecordWriteSourceBytes{0u};
    std::size_t m_xrecordWriteSourceByteLimit{ImageDefinitionCaptureMaxRetainedBytes};
    bool captureXrecordWriteSources() noexcept;
    bool hasUnchangedXrecordWriteSources() const noexcept;
    bool isDxfXRecordCompatibilityReplaySource(
        const DRW_XRecord& record) const noexcept;
    bool isDxfLayerStateCompatibilityReplaySource(
        const DRW_XRecord& record) const noexcept;
    struct RasterImageEdges {
        std::uint32_t source{0}, emitted{0}, owner{0}, definition{0}, reactor{0};
        dxfRW::ImageDefinitionKey sourceDefinition;
        std::uint32_t sourceReactor{0};
        bool blocks{false};
    };
    std::map<std::uint32_t, RasterImageEdges> m_rasterImageEdges;
    unsigned m_rasterEntitySectionsInspected{0};
    std::size_t m_rasterOutputBytes{0u};
    std::size_t m_rasterOutputByteLimit{ImageDefinitionCaptureMaxRetainedBytes};
    bool m_rasterOutputInspected{false}, m_rasterOutputFinalized{false}, m_rasterOutputPublished{false};
    bool m_dwgOle2FrameOutputInspected{false};
    bool m_requireCompleteDwgOutputQualification{false};
    bool m_debugDwgOutputQualification{false};
    using OpaqueDwgOutputKey = std::pair<std::uint64_t, std::uint32_t>;
    std::set<OpaqueDwgOutputKey>
        m_pendingOpaqueDwgOutputQualificationFrameIdentities;
    bool prepareImportAttempt(dx_data* fData);
    void initializeImportReceipts(dx_data* fData);
    static void finishVisualStyleImport(dx_data* fData, bool success);
    static void finishNamedResourceImport(dx_data* fData, bool success);
    static void finishMaterialImport(dx_data* fData, bool success);
    static void finishModelDocViewStyleImport(dx_data* fData, bool success);
    static void finishDictionaryDefaultImport(dx_data* fData, bool success);
    static void finishFieldCarrierImport(dx_data* fData, bool success);
    bool inspectRasterOutput(const dxfRW::DxfObjectsWriteView& view) noexcept;
    bool inspectRasterImageEdges(const dxfRW::DxfObjectsWriteView& view, std::string_view section) noexcept;
    bool inspectDwgOle2FrameOutput(
        const dxfRW::DxfObjectsWriteView& view,
        std::string_view section) noexcept;
    bool finalizeRasterOutputProofs() noexcept;
    void resetStandardDwgOutputProofs() noexcept;
    enum class BlockRecordMapping { NotBlockRecord, Mapped, Invalid };
    BlockRecordMapping mapStandardDwgBlockRecord(
        const DRW_WritingContext* context, std::uint32_t source,
        std::uint32_t& output);
    bool mapStandardDwgOutputHandle(const DRW_WritingContext* context,
                                    std::uint32_t source, std::uint32_t& output);
    bool isStandardDwgAseHierarchyIndexCache(const DRW_XRecord& source);
    bool inspectStandardDwgOutput(const dxfRW::DxfObjectsWriteView& view) noexcept;
    bool inspectDxfSunStudyOutput(const dxfRW::DxfObjectsWriteView& view) noexcept;
    bool hasUnchangedSunStudyOutputGraph() const noexcept;
    bool inspectStandardDwgTablesOutput(const dxfRW::DxfTablesWriteView& view) noexcept;
    bool retainDwgPlotSettingsPublication(
        const DRW_DwgFramePublication& publication) noexcept;
    bool hasUnchangedDwgPlotSettingsSources() const noexcept;
    bool inspectDwgPlotSettingsOutput(
        const dxfRW::DxfObjectsWriteView& view) noexcept;
    bool verifyDwgPlotSettingsOutputEedDependencies(
        const DRW_PlotSettings& source, const DRW_PlotSettings& actual,
        std::uint64_t generation) const;
    bool finalizeDwgPlotSettingsOutputProofs() noexcept;
    bool hasQualifiedStandardDwgOutputNames(std::uint64_t generation,
                                          std::uint32_t handle, bool finalizing) const;
    bool verifyStandardDwgOutputLayer(const dx_data::StandardDwgObjectFrame& frame,
        const DRW_Variant& source, const DRW_Variant& actual,
        std::vector<std::uint32_t>& references) const;
    bool finalizeStandardDwgOutputProofs() noexcept;
    bool recordOpaqueDwgSourceFrameIdentity(
        const DRW_UnsupportedObject& data) noexcept;
    // Call only after an exact source identity has passed its writer-output
    // and fresh-readback proof; a callback or aggregate count is insufficient.
    bool recordOpaqueDwgOutputQualification(
        std::uint32_t sourceHandle) noexcept;
    bool hasCompletePendingOpaqueDwgOutputQualification() const noexcept;
    bool retainOpaqueDwgSourceFrame(
        const DRW_UnsupportedObject& data) noexcept;
    bool estimateTypedEntityRetainedBytes(
        const DRW_Entity& entity, std::size_t inlineBytes,
        std::size_t& estimatedBytes) const noexcept;
    bool estimateTypedBlockRetainedBytes(
        const DRW_Block& block, bool includeContainerStorage,
        std::size_t& estimatedBytes) const noexcept;
    bool prepareDwgViewportProjection(std::string& failure);
    bool validateOutputLayoutGraph(DRW::Version version, std::string& failure);
    bool projectLegacyOutputBlockLayouts(DRW::Version version,
        std::vector<DRW_Block_Record>& identities, std::string& failure) const;
    bool inspectDwgViewportXrecords(
        const dxfRW::DxfObjectsWriteView& view) noexcept;
    bool finalizeDwgViewportOutputQualifications() noexcept;
    bool planLeaderAnnotationHandles();
    std::string dwgProxyEntityRecordName(const DRW_Entity* entity) const;
    bool planDwgProxyEntityObjectIds();
    bool finalizeDwgProxyEntityObjectIds();
    bool preallocateBlockRecordXdataEntityHandles();

    dx_dxfSourceTextAdmission m_sourceTextAdmission;
    void countDwgReadCallback(std::size_t& count) noexcept {
        if (count != std::numeric_limits<std::size_t>::max())
            ++count;
        else
            cData->dwgReadOutcome.callbackCountsSaturated = true;
    }
    template <typename EntityT, typename SourceT>
    EntityT* retainTypedEntity(SourceT&& source) noexcept {
        if (cData == nullptr)
            return nullptr;
        observeDxfBlockDeliveryValue(static_cast<std::int32_t>(source.eType),source.handle,source.parentHandle,
                                    DRW_DxfBlockCallback::Count,nullptr,&source);
        using OriginalModel=typename std::conditional<
            std::is_same<EntityT,dx_ifaceImg>::value, DRW_Image,
            typename std::conditional<
                std::is_same<EntityT, dx_ifaceUnderlay>::value,
                DRW_Underlay, typename std::conditional<
                    std::is_same<EntityT, dx_ifaceDwgLight>::value,
                    DRW_Light, EntityT>::type>::type>::type;
        observeDxfEntitiesTyped<OriginalModel>(source);
        retainTableEntityIdentity(static_cast<const DRW_Entity&>(source));
        if (currentBlock == nullptr
            || cData->typedEntityRetainedRecords
                >= TypedEntityCaptureMaxRecords) {
            cData->typedEntityCaptureFailed = true;
            return nullptr;
        }

        std::size_t estimatedBytes = 0u;
        if (!estimateTypedEntityRetainedBytes(
                static_cast<const DRW_Entity&>(source), sizeof(EntityT),
                estimatedBytes)
            || estimatedBytes > TypedEntityCaptureMaxRetainedBytes
                - TypedEntityListNodeBytes
            || cData->typedEntityRetainedBytes
                > TypedEntityCaptureMaxRetainedBytes
            || estimatedBytes + TypedEntityListNodeBytes
                > TypedEntityCaptureMaxRetainedBytes
                - cData->typedEntityRetainedBytes) {
            cData->typedEntityCaptureFailed = true;
            return nullptr;
        }
        estimatedBytes += TypedEntityListNodeBytes;

        EntityT* entity = nullptr;
        try {
            entity = new EntityT(std::forward<SourceT>(source));
            currentBlock->ent.push_back(entity);
            ++cData->typedEntityRetainedRecords;
            cData->typedEntityRetainedBytes += estimatedBytes;
            if (cData->sourceFormat == dx_source_format::DWG
                && cData->importGeneration != 0u
                && entity->hasDwgAcDbColorHandle()) {
                const std::uint32_t colorHandle =
                    entity->dwgAcDbColorHandle();
                const dx_data::DwgDbColorKey key{
                    cData->importGeneration, colorHandle};
                constexpr std::size_t mapNodeOverhead = 4u * sizeof(void*);
                constexpr std::size_t referenceNodeBytes =
                    sizeof(std::pair<const dx_data::DwgDbColorKey,
                                     DRW_Entity*>)
                    + mapNodeOverhead;
                if (colorHandle == 0u || colorHandle == DRW::NoHandle
                    || cData->dwgDbColorReferenceRetainedRecords
                        >= DwgDbColorReferenceMaxRecords
                    || cData->dwgDbColorReferenceRetainedBytes
                        > DwgDbColorReferenceMaxRetainedBytes
                    || referenceNodeBytes
                        > DwgDbColorReferenceMaxRetainedBytes
                            - cData->dwgDbColorReferenceRetainedBytes) {
                    cData->dwgDbColorCaptureFailed = true;
                    cData->typedEntityCaptureFailed = true;
                    return entity;
                }
                try {
                    cData->dwgDbColorEntityReferences.emplace(key, entity);
                    ++cData->dwgDbColorReferenceRetainedRecords;
                    cData->dwgDbColorReferenceRetainedBytes +=
                        referenceNodeBytes;
                } catch (...) {
                    cData->dwgDbColorCaptureFailed = true;
                    cData->typedEntityCaptureFailed = true;
                }
            }
            return entity;
        } catch (...) {
            delete entity;
            cData->typedEntityCaptureFailed = true;
            return nullptr;
        }
    }
    std::shared_ptr<dx_dwgLightImport> m_dwgLightImport;
    bool m_collectDwgLightImport{false};
    std::shared_ptr<dx_dwgDimensionImport> m_dwgDimensionImport;
    bool m_collectDwgDimensionImport{false};
    template<class Dimension>
    void retainDimension(const DRW_Dimension& value) noexcept {
        if (!m_collectDwgDimensionImport || cData == nullptr
            || cData->sourceFormat != dx_source_format::DWG) {
            retainTypedEntity<Dimension>(value);
            return;
        }
        try {
            if (!m_dwgDimensionImport) {
                constexpr std::size_t originBytes =
                    sizeof(dx_dwgDimensionImport) + 2u * sizeof(void*);
                if (cData->typedEntityRetainedBytes > TypedEntityCaptureMaxRetainedBytes
                    || originBytes > TypedEntityCaptureMaxRetainedBytes
                        - cData->typedEntityRetainedBytes) {
                    cData->typedEntityCaptureFailed = true;
                    return;
                }
                m_dwgDimensionImport = std::make_shared<dx_dwgDimensionImport>();
                m_dwgDimensionImport->generation = cData->importGeneration;
                cData->typedEntityRetainedBytes += originBytes;
            }
            auto* entity = retainTypedEntity<dx_ifaceDwgDimension<Dimension>>(value);
            if (entity != nullptr) {
                entity->source = m_dwgDimensionImport;
                entity->capturedSource = m_dwgDimensionImport;
                entity->sourceGeneration = cData->importGeneration;
            }
        } catch (...) {
            cData->typedEntityCaptureFailed = true;
        }
    }
    void clearExtensionGraphOutputs();
    void captureDwgModelDocViewStyleGraphOutput(
        dx_data* data,
        const std::unordered_map<std::uint32_t,
            const DRW_Dictionary*>& dictionaries,
        const std::unordered_map<std::uint32_t,
            const DRW_XRecord*>& xrecords,
        const std::unordered_map<std::uint32_t,
            const DRW_DetailViewStyle*>& detailViewStyles,
        const std::unordered_map<std::uint32_t,
            const DRW_SectionViewStyle*>& sectionViewStyles);
    template<typename Reject>
    bool captureDwgDictionaryDefaultGraphOutput(
        dx_data* data,
        const std::unordered_map<std::uint32_t,
            const DRW_DictionaryWithDefault*>& dictionariesWithDefault,
        const std::unordered_map<std::uint32_t,
            const DRW_AcDbPlaceholder*>& placeholders,
        Reject&& reject);
    template<typename GraphFrame, typename Reject>
    bool validateExtensionGraphRenderingSource(
        dx_data* data, const GraphFrame& frame, const DRW_TableEntry& entry,
        Reject&& reject);
    template<typename GraphFrame, typename Reject>
    bool validateExtensionGraphMaterialColorSource(
        dx_data* data, const GraphFrame& frame, const DRW_TableEntry& entry,
        Reject&& reject);
    template<typename GraphFrame, typename GraphState, typename Reject, typename ExamineEdge, typename PreflightEdgeCandidateCount, typename ExamineXRecordPayloadSlot>
    bool processExtensionGraphEnterPhase(
        dx_data* data,
        GraphFrame& frame,
        const DRW_TableEntry& entry,
        std::vector<GraphFrame>& frames,
        GraphState& graphState,
        Reject&& reject,
        ExamineEdge&& examineEdge,
        PreflightEdgeCandidateCount&& preflightEdgeCandidateCount,
        ExamineXRecordPayloadSlot&& examineXRecordPayloadSlot);
    template<typename GraphFrame, typename GraphState,
             typename BlockRepIterator, typename Reject, typename ExamineEdge>
    bool processExtensionGraphBlockRepresentationEntry(
        dx_data* data, GraphFrame& frame, GraphState& graphState,
        std::uint32_t child, const std::string& dictionaryKey,
        const BlockRepIterator& blockRepresentation, Reject&& reject,
        ExamineEdge&& examineEdge);
    template<typename GraphFrame, typename GraphState,
             typename CellStyleMapIterator, typename Reject>
    bool processExtensionGraphCellStyleMapEntry(
        dx_data* data, GraphFrame& frame, GraphState& graphState,
        std::uint32_t child, bool isCellStyleMapKey,
        const CellStyleMapIterator& cellStyleMap, Reject&& reject);
    template<typename GraphFrame, typename GraphState, typename Reject,
             typename ExamineEdge, typename QueueTarget,
             typename FindDictionaryEntryTargetOwner>
    bool processExtensionGraphEntriesPhase(
        dx_data* data,
        GraphFrame& frame,
        GraphState& graphState,
        Reject&& reject,
        ExamineEdge&& examineEdge,
        QueueTarget&& queueTarget,
        FindDictionaryEntryTargetOwner&& findDictionaryEntryTargetOwner);
    template<typename GraphFrame, typename GraphState, typename Reject>
    bool queueExtensionGraphTarget(
        dx_data* data, std::uint32_t handle, bool requireDictionary,
        std::vector<GraphFrame>& frames, GraphState& graphState, Reject&& reject);
    template<typename GraphState>
    std::uint32_t extensionGraphDictionaryEntryOwner(
        std::uint32_t handle, std::size_t& matches, GraphState& graphState);
    template<typename GraphFrame, typename GraphState, typename Reject,
             typename ExamineEdge, typename QueueTarget>
    bool processExtensionGraphAssociativeActions(
        dx_data* data, GraphFrame& frame, GraphState& graphState,
        Reject&& reject, ExamineEdge&& examineEdge, QueueTarget&& queueTarget);
    template<typename GraphState, typename Reject, typename ExamineEdge,
             typename PreflightEdgeCandidateCount,
             typename ExamineXRecordPayloadSlot>
    bool visitExtensionGraphTarget(
        dx_data* data, std::uint32_t handle, bool requireDictionary,
        GraphState& graphState, Reject&& reject, ExamineEdge&& examineEdge,
        PreflightEdgeCandidateCount&& preflightEdgeCandidateCount,
        ExamineXRecordPayloadSlot&& examineXRecordPayloadSlot);
    template<typename GraphState, typename Reject, typename ExamineEdge, typename CompletePrefix>
    bool validateAssociativeNetworkProfile(
        dx_data* data,
        const DRW_AssociativeObject& object,
        GraphState& graphState,
        Reject&& reject,
        ExamineEdge&& examineEdge,
        CompletePrefix&& completePrefix);
    template<typename GraphState, typename Reject, typename ExamineEdge, typename CompletePrefix>
    bool validateAssociativeConstraintGroupProfile(
        dx_data* data,
        const DRW_AssociativeObject& object,
        GraphState& graphState,
        Reject&& reject,
        ExamineEdge&& examineEdge,
        CompletePrefix&& completePrefix);
    template<typename GraphState, typename Reject, typename CompletePrefix>
    bool validateAssociativeDependencyProfile(
        dx_data* data,
        const DRW_AssociativeObject& object,
        GraphState& graphState,
        Reject&& reject,
        CompletePrefix&& completePrefix);
    template<typename GraphState, typename Reject>
    bool validateAssociativeDimensionDependencyBodyProfile(
        const DRW_AssociativeObject& object,
        GraphState& graphState,
        Reject&& reject);
    template<typename GraphState, typename Reject, typename CompletePrefix>
    bool validateAssociativeGeometryDependencyProfile(
        dx_data* data,
        const DRW_AssociativeObject& object,
        GraphState& graphState,
        Reject&& reject,
        CompletePrefix&& completePrefix);
    template<typename GraphState, typename Reject, typename CompletePrefix, typename ValidVariableOwnedDependencies>
    bool validateAssociativeVariableProfile(
        dx_data* data,
        const DRW_AssociativeObject& object,
        GraphState& graphState,
        Reject&& reject,
        CompletePrefix&& completePrefix,
        ValidVariableOwnedDependencies&& validVariableOwnedDependencies);
    template<typename GraphState, typename Reject, typename CompletePrefix, typename CompleteValueDependency, typename VariableOwnsDependency>
    bool validateAssociativeValueDependencyProfile(
        dx_data* data,
        const DRW_AssociativeObject& object,
        GraphState& graphState,
        Reject&& reject,
        CompletePrefix&& completePrefix,
        CompleteValueDependency&& completeValueDependency,
        VariableOwnsDependency&& variableOwnsDependency);
    template<typename GraphState, typename Reject, typename ExamineEdge>
    bool validateAssociativeExtensionGraphTarget(
        dx_data* data, const DRW_AssociativeObject& object,
        GraphState& graphState, Reject&& reject,
        ExamineEdge&& examineEdge);
    template<typename SourceInventoryContext>
    bool indexExtensionGraphRootAndOwnedRecords(SourceInventoryContext& graphContext);
    template<typename SourceInventoryContext>
    bool indexExtensionGraphDictionaryAndOwnedRecords(SourceInventoryContext& graphContext);
    template<typename SourceInventoryContext>
    bool indexExtensionGraphNamedResourceRecords(SourceInventoryContext& graphContext);
    template<typename SourceInventoryContext>
    bool indexExtensionGraphStyleResourceRecords(SourceInventoryContext& graphContext);
    template<typename SourceInventoryContext>
    bool indexExtensionGraphVersionedRecordsAndOwners(SourceInventoryContext& graphContext);
    template<typename SourceInventoryContext>
    bool indexExtensionGraphGeneratedOwners(SourceInventoryContext& graphContext);
    template<typename GraphContext>
    bool validateExtensionGraphXRecordOutputReferences(GraphContext& graphContext);
    static bool extensionGraphStandardFrameMatches(
        const dx_data*, const DRW_TableEntry&, int);
    template<typename GraphContext>
    bool validateExtensionGraphNamedRecordOwners(GraphContext& graphContext);
    template<typename GraphContext>
    bool validateExtensionGraphRemainingOutputClosure(GraphContext& graphContext);
    template<typename GraphContext>
    bool captureExtensionGraphMaterialSources(GraphContext& graphContext);
    template<typename GraphContext>
    bool captureExtensionGraphOutputSources(GraphContext& graphContext);
    template<typename GraphContext>
    bool validateExtensionGraphSelectedObjectOwnership(
        GraphContext& graphContext);
    template<typename SourceContainsEntityHandle, typename Reject>
    bool validatePreservedAseHierarchyIndexProfiles(
        dx_data* data,
        const std::unordered_map<std::uint32_t, const DRW_XRecord*>& xrecords,
        const std::unordered_map<std::uint32_t, const DRW_Dictionary*>& dictionaries,
        const std::unordered_set<std::uint32_t>& sourceHandles,
        const std::unordered_set<std::uint32_t>& sourceEntityHandles,
        const std::unordered_set<std::uint32_t>& groupReferenceHandles,
        std::unordered_set<std::uint32_t>& preservedAseHierarchyIndexDanglingTargets,
        std::unordered_set<std::uint32_t>& preservedAseHierarchyIndexEntityTargets,
        SourceContainsEntityHandle&& sourceContainsEntityHandle,
        Reject&& reject);
    template<typename Inventory, typename Visit, typename Reject,
             typename ExamineEdge, typename ExamineSourceRecord>
    bool visitExtensionGraphOwnerRoots(
        dx_data* data, std::string& inventoryFamily,
        std::uint32_t& activeGraphHandle, const char*& activeGraphPhase,
        Inventory& sourceInventoryState,
        const std::unordered_set<std::uint32_t>& visiting,
        const Visit& visit, const Reject& reject,
        const ExamineEdge& examineEdge,
        const ExamineSourceRecord& examineSourceRecord);
    template<typename Inventory, typename GraphState>
    bool extensionGraphHasAdmittedParent(
        dx_data* data, bool includeNamedObjectRoot,
        Inventory& sourceInventoryState, GraphState& graphState,
        std::uint32_t parent) const;
    template<typename Reject>
    bool validateExtensionGraphSourceAdmission(
        dx_data* data, std::string& inventoryFamily, const Reject& reject);
    bool prepareExtensionObjectGraph(dx_data* data,
                                     bool includeNamedObjectRoot);
    bool hasUnchangedDwgDbColorEedDependencies(const dx_data& data) const noexcept;
    bool isDxfWriteInsertTargetBlockOutputBound(
        std::uint32_t blockRecordHandle, const DRW_Entity* target) const;
    bool finalizeDxfWriteScaleDictionaryOutput(const char*& finalizationPhase);
    bool finalizeDxfWriteRendererAndTableSnapshots(const char*& finalizationPhase);
    bool finalizeDxfWriteMaterialAndExtensionBindings(const char*& finalizationPhase);
    bool finalizeDxfWriteAcdsHistoryBindings(const char*& finalizationPhase);
    bool finalizeDxfWriteGeoDataAndHatchBindings(const char*& finalizationPhase);
    bool preparePointCloudExOutputGraph(dx_data& data,
                                        DRW::Version targetVersion,
                                        bool debug);
    static bool pointCloudClassicSourceDictionaryMatches(
        dx_data& data, bool importedDxf, std::uint32_t handle,
        dxfRW::DxfStructuralSourceView::Kind expectedKind,
        const DRW_Dictionary& live);
    bool preparePointCloudClassicOutputGraph(dx_data& data,
                                             DRW::Version targetVersion,
                                             bool debug);
    bool preparePointCloudOutputGraph(dx_data& data,
                                      DRW::Version targetVersion,
                                      bool debug);
    bool validateImportedDxfPointCloudSourceBindings(
        dx_data& data, std::size_t& boundCount,
        const char*& failure,
        bool allowDefinitionReferences = false) noexcept;
    bool validateImportedDxfPointCloudExSourceBindings(
        dx_data& data, std::size_t& boundCount,
        const char*& failure) noexcept;
    bool prepareDwgGeoDataOutput(bool debug);
    bool prepareDwgRasterVariablesOutput(DRW::Version targetVersion,
                                         bool debug);
    bool prepareDwgWipeoutVariablesOutput(DRW::Version targetVersion,
                                          bool debug);
    bool prepareTableFallbackGraph(dx_data& data, DRW::Version targetVersion);
    void writeEntityOrTableFallback(DRW_Entity* entity);
    struct SortEntsGraph;
    void clearSortEntsOutput() noexcept;
    bool validateSortEntsGraph(const dx_data& data, bool debug = false);
    bool validateHatchBoundaryGraph(const dx_data& data);
    void recordHatchBlockPublication(const std::string& name, bool written);
    void failHatchPublication() noexcept;
    bool validateVisualStyleReferences(const dx_data& data,
                                       DRW::Version targetVersion,
                                       const char** failure) const;
    bool validatePlotSettingsGraph(const dx_data& data,
                                   DRW::Version targetVersion,
                                   const char** failure) const;
    bool validateRenderSettingsGraph(const dx_data& data,
                                     DRW::Version targetVersion,
                                     const char** failure) const;
    static bool collectAcdsHistoryProxyObjects(
        const dx_data& data, std::vector<DRW_RawDxfObject>& objects,
        std::vector<std::uint32_t>& materialHandles, bool debug);
    static bool collectAc1024AcdsOpaqueProxyObjects(
        const dx_data& data, std::vector<DRW_RawDxfObject>& objects,
        std::vector<std::uint32_t>& materialHandles, bool debug);
    static bool isQualifiedAc1021InlineSabModeler(
        const DRW_ModelerGeometry& modeler);
    static bool collectAcdsTypedPrimitiveHistoryObjects(
        const dx_data& data, std::vector<DRW_RawDxfObject>& objects,
        std::vector<DRW_EvaluationGraph>& graphs,
        std::vector<std::uint32_t>& materialHandles, bool debug);
    std::vector<DRW_RawDxfObject> m_acdsHistoryObjects;
    std::vector<DRW_RawDxfObject> m_acdsDxfHistoryObjects;
    std::vector<DRW_Class> m_acdsDxfHistoryClasses;
    dx_acdsHistoryDxfImportReceipt m_acdsDxfHistoryReceipt;
    std::uint64_t m_acdsDxfHistoryGeneration{0};
    bool m_acdsDxfHistoryInspected{false};
    bool prepareAcdsDxfHistory(DRW::Version version);
    bool hasUnchangedAcdsDxfHistorySources() const noexcept;
    bool inspectAcdsDxfHistory(const dxfRW::DxfObjectsWriteView& view) noexcept;
    std::vector<DRW_RawDxfObject> m_acdsTypedHistoryObjects;
    std::vector<DRW_EvaluationGraph> m_acdsTypedEvaluationGraphs;
    std::vector<std::uint32_t> m_acdsMaterialHandles;
    std::vector<std::uint32_t> m_dxfMaterialHandles;
    struct DxfMaterialWriteSource {
        std::shared_ptr<const DRW_RawDxfObject> baseline;
        DRW_RawDxfObject raw;
        DRW_Material common;
        DRW_RawDxfObject output;
        UTF8STRING outputName;
    };
    std::vector<DxfMaterialWriteSource> m_dxfMaterialWriteSources;
    struct DxfDictionaryVarSource {
        DRW_DictionaryVar model;
        DRW_RawDxfObject raw, output;
        std::shared_ptr<const DRW_RawDxfObject> baseline;
        int schema{0};
        UTF8STRING value;
        std::vector<std::pair<std::size_t,UTF8STRING>> stringOverrides;
    };
    std::unordered_set<std::uint32_t> m_customDxfDictionaryVarHandles;
    std::unordered_map<std::uint32_t,DxfDictionaryVarSource> m_dxfDictionaryVars;
    const dx_data* m_dxfDictionaryVarOwner{nullptr};
    std::uint64_t m_dxfDictionaryVarGeneration{0};
    bool m_dxfDictionaryVarsInspected{false};
    DRW::Version m_dxfDictionaryVarOutputVersion{DRW::UNKNOWNV};
    UTF8STRING m_dxfDictionaryVarOutputPage, m_dxfDictionaryVarOutputDeclaration;
    bool m_dxfDictionaryVarDeclarationPresent{false};
    bool m_dxfDictionaryVarOutputBinary{false};
    bool prepareDxfDictionaryVars(DRW::Version version,bool binary,
        DRW::DxfTextWritePolicy policy=DRW::DxfTextWritePolicy::Compatible) noexcept;
    bool hasUnchangedDxfDictionaryVars() const noexcept;
    bool inspectDxfDictionaryVars(const dxfRW::DxfObjectsWriteView&) noexcept;
    struct DxfNamedResourceState {
        const dx_data* owner{nullptr};
        std::uint64_t generation{0u};
        DRW::Version version{DRW::UNKNOWNV};
        UTF8STRING codePage, declaration;
        bool declarationPresent{false}, binary{false}, nodPresent{false};
        std::unordered_map<std::uint32_t,DRW_Dictionary> dictionaries;
    };
    bool prepareDxfNamedResourceState(DxfNamedResourceState&, DRW::Version,
        bool binary, std::size_t& chargedBytes);
    bool hasUnchangedDxfNamedResourceState(const DxfNamedResourceState&) const noexcept;
    struct DxfScaleSource {
        DRW_Scale model, projection;
        DRW_RawDxfObject raw, output;
        std::shared_ptr<const DRW_RawDxfObject> baseline;
        std::vector<std::pair<std::size_t,UTF8STRING>> stringOverrides;
    };
    struct DwgScaleOutputSource {
        DRW_Scale model;
    };
    struct DwgDictionaryVarOutputSource {
        DRW_DictionaryVar model;
    };
    std::map<std::uint32_t,DwgDictionaryVarOutputSource>
        m_dwgDictionaryVarOutputSources;
    std::map<std::uint32_t,DRW_Dictionary> m_dwgDictionaryVarOutputDictionaries;
    const dx_data* m_dwgDictionaryVarOutputOwner{nullptr};
    std::uint64_t m_dwgDictionaryVarOutputGeneration{0u};
    DRW::Version m_dwgDictionaryVarOutputVersion{DRW::UNKNOWNV};
    DRW::Version m_dwgDictionaryVarTargetVersion{DRW::UNKNOWNV};
    bool m_dwgDictionaryVarOutputBinary{false};
    bool m_dwgDictionaryVarsInspected{false};
    std::size_t m_dwgDictionaryVarOutputBytes{0u};
    bool prepareDwgDictionaryVars(DRW::Version version, bool binary,
                                  bool debug) noexcept;
    bool hasUnchangedDwgDictionaryVars() const noexcept;
    bool hasClosedDwgCurrentTableStyle() const noexcept;
    bool inspectDwgDictionaryVars(
        const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept;
    std::unordered_map<std::uint32_t,DxfScaleSource> m_dxfScales;
    std::map<std::uint32_t,DwgScaleOutputSource> m_dwgScaleOutputSources;
    std::map<std::uint32_t,DRW_Dictionary> m_dwgScaleOutputDictionaries;
    const dx_data* m_dwgScaleOutputOwner{nullptr};
    std::uint64_t m_dwgScaleOutputGeneration{0u};
    DRW::Version m_dwgScaleOutputVersion{DRW::UNKNOWNV};
    DRW::Version m_dwgScaleTargetVersion{DRW::UNKNOWNV};
    bool m_dwgScaleOutputBinary{false};
    bool m_dwgScalesInspected{false};
    std::size_t m_dwgScaleOutputBytes{0u};
    DxfNamedResourceState m_dxfScaleState;
    bool m_dxfScalesInspected{false};
    bool prepareDxfScales(DRW::Version version, bool binary,
        DRW::DxfTextWritePolicy policy=DRW::DxfTextWritePolicy::Compatible) noexcept;
    bool prepareDwgScales(DRW::Version version, bool binary,
                          bool debug) noexcept;
    bool hasUnchangedDwgScales() const noexcept;
    bool inspectDwgScales(const dxfRW::DxfObjectsWriteView&, bool debug) noexcept;
    bool hasUnchangedDxfScales() const noexcept;
    bool inspectDxfScales(const dxfRW::DxfObjectsWriteView&) noexcept;
    struct DxfMLeaderStyleSource {
        DRW_MLeaderStyle model, projection;
        DRW_RawDxfObject raw, output;
        std::shared_ptr<const dx_data::NamedResourceBodyBaseline> baseline;
        std::vector<int> editedFieldCodes;
    };
    struct DwgMLeaderStyleOutputSource {
        DRW_MLeaderStyle model;
        std::vector<DRW_Variant> eed;
    };
    std::unordered_map<std::uint32_t,DxfMLeaderStyleSource> m_dxfMLeaderStyles;
    std::unordered_map<std::uint32_t,DwgMLeaderStyleOutputSource>
        m_dwgMLeaderStyleOutputSources;
    const dx_data* m_dwgMLeaderStyleOutputOwner{nullptr};
    std::uint64_t m_dwgMLeaderStyleOutputGeneration{0u};
    bool m_dwgMLeaderStylesInspected{false};
    DxfNamedResourceState m_dxfMLeaderStyleState;
    bool m_dxfMLeaderStylesInspected{false};
    bool prepareDxfMLeaderStyles(DRW::Version version, bool binary,
        DRW::DxfTextWritePolicy policy=DRW::DxfTextWritePolicy::Compatible) noexcept;
    bool hasUnchangedDxfMLeaderStyles() const noexcept;
    bool hasUnchangedDwgMLeaderStyleOutputSources() const noexcept;
    bool inspectDxfMLeaderStyles(const dxfRW::DxfObjectsWriteView&) noexcept;
    bool mapDwgMLeaderStyleOutputHandle(
        std::uint32_t source, std::uint32_t& emitted);
    bool inspectDwgMLeaderStyles(const dxfRW::DxfObjectsWriteView&) noexcept;
    struct DwgMLineStyleOutputSource {
        DRW_MLineStyle model;
        DRW_Dictionary rootOwner;
        std::uint32_t nodHandle{0u};
        int nodHardOwner{0};
        DRW_Dictionary::Entry nodRootEntry;
        std::vector<std::pair<std::uint32_t, std::string>> linetypeDependencies;
        bool ac1024WireProof{false};
        bool ac1015WireProof{false};
    };
    std::map<std::uint32_t,DwgMLineStyleOutputSource>
        m_dwgMLineStyleOutputSources;
    const dx_data* m_dwgMLineStyleOutputOwner{nullptr};
    std::uint64_t m_dwgMLineStyleOutputGeneration{0u};
    bool m_dwgMLineStylesInspected{false};
    bool prepareDwgMLineStyles(DRW::Version version) noexcept;
    bool hasUnchangedDwgMLineStyleOutputSources() const noexcept;
    bool inspectDwgMLineStyles(const dxfRW::DxfObjectsWriteView&,
                               bool debug) noexcept;
    struct DwgLayoutOutputSource {
        DRW_Layout model;
        DRW_Block_Record blockRecord;
        DRW_Dictionary extensionDictionary;
        std::vector<std::uint32_t> extensionXRecordHandles;
        std::vector<DRW_XRecord> extensionXRecordModels;
    };
    struct DwgNodDictionaryOutputSource {
        DRW_Dictionary model;
        DRW_Dictionary::Entry nodEntry;
    };
    std::map<std::uint32_t,DwgLayoutOutputSource>
        m_dwgLayoutOutputSources;
    std::map<std::uint32_t,DwgNodDictionaryOutputSource>
        m_dwgNodDictionaryOutputSources;
    DRW_Dictionary m_dwgLayoutOutputDictionary;
    DRW_Dictionary m_dwgLayoutOutputNod;
    bool m_dwgLayoutOutputNodComplete{false};
    std::uint32_t m_dwgLayoutOutputNodHandle{0u};
    int m_dwgLayoutOutputNodHardOwner{0};
    DRW_Dictionary::Entry m_dwgLayoutOutputNodEntry;
    const dx_data* m_dwgLayoutOutputOwner{nullptr};
    std::uint64_t m_dwgLayoutOutputGeneration{0u};
    DRW::Version m_dwgLayoutOutputSourceVersion{DRW::UNKNOWNV};
    bool m_dwgLayoutsObjectsInspected{false};
    bool m_dwgLayoutBlocksInspected{false};
    bool m_legacyLayoutBlocksInspected{false};
    void clearDwgLayoutOutput();
    const DRW_XRecord* boundAerialLayoutThumbnail(const DRW_Dictionary& extension) const;
    void stageDwgLayoutNodProfile(
        const DRW_Dictionary& nod, bool expandedNod,
        bool debug, std::map<std::uint32_t, DwgNodDictionaryOutputSource>& selectedNodDictionaries,
        bool& completeNodProfile);
    bool stageDwgLayoutSourceProfiles(
        const DRW_Dictionary* layoutDictionary,
        const std::vector<const char*>& expected,
        bool ac1024AerialProfile, bool debug,
        std::map<std::uint32_t, DwgLayoutOutputSource>& selected,
        std::set<std::string>& selectedNames,
        std::vector<std::uint32_t>& stagedLayoutExtensionDictionaries,
        std::vector<std::uint32_t>& stagedLayoutExtensionXRecords);
    bool prepareDwgLayouts(DRW::Version version, bool debug) noexcept;
    bool hasUnchangedDwgLayoutOutputSources(bool debug=false) const noexcept;
    bool inspectDwgLayouts(const dxfRW::DxfObjectsWriteView&,
                           bool debug) noexcept;
    bool inspectDwgLayoutBlockRecords(const dxfRW::DxfTablesWriteView&,
                                     bool debug) noexcept;
    bool legacyLayoutOutputLinks(std::vector<dxfRW::DxfLayoutOutputLinks>&) const noexcept;
    bool inspectLegacyLayoutBlockRecords(const dxfRW::DxfTablesWriteView&) noexcept;
    bool inspectLegacyLayoutObjects(const dxfRW::DxfObjectsWriteView&, bool debug) const noexcept;
    bool inspectLegacyLayoutBodies(const dxfRW::DxfObjectsWriteView&,
        const std::vector<dxfRW::DxfLayoutOutputLinks>&, bool debug) const noexcept;
    struct DwgLayerStateOutputSource {
        std::uint32_t layerControlHandle{0u};
        DRW_Dictionary extensionDictionary;
        DRW_Dictionary layerStatesDictionary;
        std::vector<DRW_Dictionary> layerStateCompanionDictionaries;
        DRW_XRecord layerStateRecord;
        bool hasLayerStateRecord{false};
        std::optional<DRW_Dictionary> nestedDictionary;
        std::optional<DRW_XRecord> nestedRecord;
        std::uint32_t nestedScaleHandle{0u};
    };
    DwgLayerStateOutputSource m_dwgLayerStateOutputSource;
    const dx_data* m_dwgLayerStateOutputOwner{nullptr};
    std::uint64_t m_dwgLayerStateOutputGeneration{0u};
    DRW::Version m_dwgLayerStateOutputSourceVersion{DRW::UNKNOWNV};
    bool m_dwgLayerStateOutputPrepared{false};
    bool m_dwgLayerStateOutputInspected{false};
    bool m_dwgLayerStateAppIdTableInspected{false};
    bool m_dwgLayerStateNestedInspected{false};
    bool inspectDwgLayerStateAppIdTables(const dxfRW::DxfTablesWriteView&) noexcept;
    bool inspectDwgLayerStateNestedObjects(const dxfRW::DxfObjectsWriteView&) noexcept;
    bool finalizeDwgLayerStateOutputDependencies() const noexcept;
    // Class and frame publication recorded during the same DWG read.
    using DwgClassObjectPublication = dx_data::DwgClassObjectPublication;
    const DRW_UnsupportedObject* boundDwgClassObject(
        const dx_data& data, std::uint32_t handle, const DwgClassObjectPublication& receipt,
        DRW_Class* outputClass, DRW::Version expectedVersion) const;
    const DRW_UnsupportedObject* boundAc1024DwgClassObject(
        const dx_data& data, std::uint32_t handle, const DwgClassObjectPublication& receipt,
        DRW_Class* outputClass) const;
    // Exact source-only AC1021 CTABLESTYLE observation; not output admission.
    bool hasBoundAc1021DictionaryVarSource(const dx_data& data) const noexcept;
    const DRW_UnsupportedObject* boundAc1024DwgStandardObject(
        const dx_data& data, const DRW_TableEntry& live, int objectType) const;
    std::map<std::uint32_t, DwgClassObjectPublication>
        m_dwgLayerStateScalePublications;
    const dx_data* m_dwgLayerStateScaleSourceOwner{nullptr};
    bool m_dwgLayerStateScaleCaptureFailed{false};
    bool hasQualifiedDwgLayerStateScaleClass(
        const DRW_UnsupportedObject& raw) const noexcept;
    // Source-only APPID dependency check; not an output admission proof.
    bool hasQualifiedDwgStandardAppIdSource(
        std::uint32_t handle, std::string_view name) const noexcept;
    bool hasQualifiedArchitecturalMaterialAppIdTargets() const noexcept;
    bool hasQualifiedDwgLayerStateAppId(std::uint32_t handle,
                                       std::string_view name) const noexcept;
    // Source-only consistency for the witnessed AC1024 graph shape. It is
    // deliberately disconnected from export admission and staged DXF output.
    bool hasConsistentAc1024LayerStateSourceGraph() const noexcept;
    // Independent section-view check; no writer-ledger or publication proof.
    bool inspectAc1024LayerStateDependencyViews(
        const dxfRW::DxfTablesWriteView& tables,
        const dxfRW::DxfObjectsWriteView& objects) const noexcept;
    bool hasAc1021LayerStateFrameProvenance(const DRW_TableEntry& model,
                                           int objectType) const noexcept;
    bool prepareDwgLayerStateOutput(DRW::Version targetVersion,
                                    bool debug) noexcept;
    bool isDwgLayerStateCompatibilityRecord(
        const DRW_XRecord& record) const noexcept;
    bool hasUnchangedDwgLayerStateOutputSource() const noexcept;
    bool mapDwgLayerStateOutputHandle(
        std::uint32_t input, std::uint32_t& output);
    bool inspectDwgLayerStateOutput(const dxfRW::DxfObjectsWriteView&,
                                    bool debug) noexcept;
    struct DxfMLineStyleSource {
        DRW_MLineStyle model, projection;
        DRW_RawDxfObject raw, output;
        std::shared_ptr<const DRW_RawDxfObject> baseline;
        std::shared_ptr<const dx_data::TableDxfSourceCapture::StructuralAudit> dictionaryOrigin;
        std::vector<std::pair<std::size_t,UTF8STRING>> stringOverrides;
        bool geometryChanged{false};
        bool referencesChanged{false};
        bool linetypesBound{false};
        bool countChanged{false};
    };
    std::unordered_map<std::uint32_t,DxfMLineStyleSource> m_dxfMLineStyles;
    DxfNamedResourceState m_dxfMLineStyleState;
    bool m_dxfMLineStylesInspected{false};
    // Selected LAYER, dictionary, LTYPE and MLINESTYLE body proofs are cached
    // only within one export; finalization repeats them after writer callbacks.
    mutable bool m_dxfMLineDependencySourceLivePreflightPassed{false};
    static bool chargeMlineComparisonWork(const std::vector<DRW_MLineElement>& elements,
        std::size_t passes,std::size_t& work,std::size_t limit) noexcept;
    bool validateDxfMLineRemoval(const DRW_MLineStyle&,const DRW_MLineStyle&,const DRW_MLineStyle&,
        const DRW_RawDxfObject&,const DRW_RawDxfObject&,std::size_t&,std::size_t&,
        std::size_t,std::size_t,std::array<std::size_t,UINT8_MAX>&);
    bool prepareDxfMLineStyles(DRW::Version version, bool binary,
        DRW::DxfTextWritePolicy policy=DRW::DxfTextWritePolicy::Compatible) noexcept;
    bool hasUnchangedDxfMLineStyles(bool deferConsumedGeometry=false) const noexcept;
    bool hasCompleteDxfMLineConsumerCensus(bool requireUnchangedModels) const noexcept;
    bool needsDxfMLineNoRawSectionsGuard() const noexcept;
    bool needsDxfMLineConsumerInspection() const noexcept;
    bool inspectDxfMLineStyles(const dxfRW::DxfObjectsWriteView&) noexcept;
    enum class DxfMLineXdataEntitySection : std::uint8_t {
        Entities,
        Blocks
    };
    struct DxfMLineLinetypeSource {
        const DRW_LType* live{nullptr};
        DRW_LType model;
        std::shared_ptr<const dx_data::TableDxfSourceCapture::ResourceOriginAudit> origin;
        std::vector<std::uint32_t> appIdHandles;
        std::vector<std::uint32_t> layerHandles;
        std::vector<std::uint32_t> xdataEntityHandles;
        std::vector<const DRW_Entity*> xdataEntityModels;
        std::vector<std::uint32_t> xdataEntityOwners;
        std::vector<DRW::ETYPE> xdataEntityTypes;
        std::vector<DxfMLineXdataEntitySection> xdataEntitySourceSections;
        std::vector<std::uint32_t> xdataEntityBlockRecords;
        std::uint32_t emitted{0},table{0};
    };
    struct DxfMLineXdataEntitySource {
        const DRW_Entity* live{nullptr};
        std::uint32_t owner{0u};
        DRW::ETYPE entityType{DRW::UNKNOWN};
        std::uint32_t referencedBlockRecord{0u};
        DxfMLineXdataEntitySection sourceSection{
            DxfMLineXdataEntitySection::Entities};
    };
    struct DxfMLineAppIdSource {
        const DRW_AppId* live{nullptr};
        DRW_AppId model;
        std::shared_ptr<const dx_data::TableDxfSourceCapture::ResourceOriginAudit> origin;
        std::uint32_t emitted{0},table{0};
    };
    struct DxfMLineLayerSource {
        const DRW_Layer* live{nullptr};
        DRW_Layer model;
        std::shared_ptr<const dx_data::TableDxfSourceCapture::ResourceOriginAudit> origin;
        std::uint32_t emitted{0},table{0};
    };
    std::map<std::uint32_t,DxfMLineLinetypeSource> m_dxfMLineLinetypes;
    std::map<std::uint32_t,DxfMLineAppIdSource> m_dxfMLineAppIds;
    std::map<std::uint32_t,DxfMLineLayerSource> m_dxfMLineLayers;
    bool m_dxfMLineLinetypesInspected{false};
    std::size_t m_dxfMLineLinetypeCount{0u};
    std::size_t m_dxfMLineLayerCount{0u};
    struct DwgLtypeOutputBinding {
        std::uint32_t sourceHandle{0u};
        std::uint32_t emittedHandle{0u};
        std::string sourceName;
        std::string outputName;
    };
    struct DwgLayerOutputBinding {
        std::uint32_t sourceHandle{0u};
        std::uint32_t emittedHandle{0u};
        std::string sourceName;
        std::string outputName;
    };
    bool m_dwgLtypeControlOutputRequired{false};
    bool m_dwgLtypeControlOutputInspected{false};
    std::vector<DwgLtypeOutputBinding> m_dwgLtypeControlOutputBindings;
    std::unordered_map<std::uint32_t, std::size_t>
        m_dwgLtypeControlOutputBindingIndex;
    bool m_dwgLayerOutputInspected{false};
    std::vector<DwgLayerOutputBinding> m_dwgLayerOutputBindings;
    std::unordered_map<std::uint32_t, std::size_t>
        m_dwgLayerOutputBindingIndex;
    enum class DxfMLineAppIdResult {Bound,Unqualified,LimitFailure};
    enum class DxfMLineLayerResult {Bound,Unqualified,LimitFailure};
    template<typename Visit> DxfMLineAppIdResult resolveDxfMLineAppId(
        std::string_view, std::uint32_t&, std::size_t&, const Visit&);
    template<typename Visit> DxfMLineLayerResult resolveDxfMLineLayer(
        std::string_view, std::uint32_t&, std::size_t&, const Visit&);
    bool prepareDxfMLineLinetypes(std::size_t chargedBytes=0u) noexcept;
    bool hasUnchangedDxfMLineLinetypes() const noexcept;
    bool resolveDxfMLineXdataInsertBlock(
        const dx_data& data,
        const std::map<std::uint32_t,const dx_ifaceBlock*>& liveBlocks,
        std::size_t& work, std::string_view name,
        std::uint32_t& blockRecordHandle) const;
    bool collectDxfMLineXdataEntities(
        const dx_data& data,
        const std::unordered_set<std::uint32_t>& requiredBlockTargets,
        const std::map<std::uint32_t,std::pair<const DRW_Entity*,std::size_t>>& liveTargets,
        const std::map<std::uint32_t,const dx_ifaceBlock*>& liveBlocks,
        const std::unordered_set<std::uint32_t>& rawTargetHandles,
        std::map<std::uint32_t,DxfMLineXdataEntitySource>& result,
        std::size_t& work, std::size_t& retainedBytes) const;
    bool collectDxfMLineXdataBlocks(
        const dx_data& data,
        const std::unordered_set<std::uint32_t>& requiredBlockTargets,
        const std::map<std::uint32_t,std::pair<const DRW_Entity*,std::size_t>>& liveTargets,
        const std::map<std::uint32_t,const dx_ifaceBlock*>& liveBlocks,
        const std::unordered_set<std::uint32_t>& rawTargetHandles,
        std::map<std::uint32_t,DxfMLineXdataEntitySource>& result,
        std::size_t& work, std::size_t& retainedBytes) const;
    bool collectDxfMLineXdataEntitySources(
        std::map<std::uint32_t,DxfMLineXdataEntitySource>&,
        std::size_t&,std::size_t&) const noexcept;
    bool inspectDxfMLineLinetypes(const dxfRW::DxfTablesWriteView&) noexcept;
    bool inspectDwgLineTypeControlOutput(
        const dxfRW::DxfTablesWriteView&) noexcept;
    bool finalizeDwgLineTypeControlOutput() const noexcept;
    bool hasClosedDwgLinetypeReference(std::uint32_t, const std::string&,
                                       bool allowImplicit) const noexcept;
    bool hasClosedDwgLayerLinetypeReference(
        const DRW_Layer&) const noexcept;
    bool hasClosedDwgEntityLayerReferenceTree(
        const DRW_Entity*) const noexcept;
    bool hasClosedDwgEntityLinetypeReferenceTree(
        const DRW_Entity*) const noexcept;
    bool preallocateDxfMLineLinetypeXdataEntityHandles();
    struct DxfMLineConsumerSource {
        const DRW_MLine* live{nullptr};
        const dx_ifaceBlock* block{nullptr};
        DRW_MLine model,projection;
        bool geometryProjected{false};
        std::shared_ptr<const DRW_MLine> original;
        std::shared_ptr<const dx_data::TableDxfSourceCapture::EntitiesDelivery::Certificate> entities;
        std::shared_ptr<const dx_data::TableDxfSourceCapture::BlockOriginAudit> blocks;
        std::size_t dispatch{0};
    };
    std::unordered_map<std::uint32_t,DxfMLineConsumerSource> m_dxfMLineConsumers;
    std::uint8_t m_dxfMLineConsumerInspected{0};
    struct DxfMLineLiveConsumer {const DRW_MLine* model;const dx_ifaceBlock* block;};
    struct DxfMLineGeometrySourceStyle {DRW_MLineStyle model;};
    bool collectDxfMLineLiveBlock(const dx_ifaceBlock*,
        std::unordered_map<std::uint32_t,DxfMLineLiveConsumer>&,std::size_t&);
    template<typename Visit> const DRW_MLineStyle* dxfMLineGeometrySourceStyle(
        std::uint32_t,std::unordered_map<std::uint32_t,DxfMLineGeometrySourceStyle>&,
        std::size_t&,const Visit&);
    bool dispatchCoreDxfEntity(DRW_Entity*,bool& written);
    bool dispatchAnnotationDxfEntity(DRW_Entity*,bool& written);
    bool dispatchGraphicalDxfEntity(DRW_Entity*,bool& written);
    bool prepareDxfMLineConsumers(DRW::Version,bool) noexcept;
    bool hasUnchangedDxfMLineConsumers() const noexcept;
    std::uint32_t dxfMLineConsumerOwnerToWrite(const DxfMLineConsumerSource&) const;
    bool inspectDxfMLineConsumers(const dxfRW::DxfObjectsWriteView&,std::string_view) noexcept;
    std::vector<DRW_Dictionary> m_dxfMaterialWriteDictionaries;
    dx_materialImportReceipt m_dxfMaterialWriteReceipt;
    bool m_dxfMaterialWriteInspected{false};
    bool m_dxfMaterialWriteRequired{false};
    bool prepareDxfMaterialSources(DRW::Version version,bool binary);
    bool writeDxfMaterialSource(std::uint32_t handle);
    bool hasUnchangedDxfMaterialSources() const noexcept;
    bool inspectDxfMaterialOutput(const dxfRW::DxfObjectsWriteView& view) noexcept;
    struct AerialDwgByBlockMaterialSource {
        DwgClassObjectPublication frame;
        const dx_data* owner{nullptr};
        std::optional<DRW_Material> material;
        std::array<std::vector<std::uint8_t>, 4> bodies;
    };
    struct AerialDwgMaterialEedSource {
        DwgClassObjectPublication frame;
        const dx_data* owner{nullptr};
        std::optional<DRW_Material> material;
        std::vector<std::uint8_t> body;
        bool captureFailed{false};
    };
    AerialDwgMaterialEedSource m_dwgAerialGlobalMaterialEed;
    std::array<AerialDwgMaterialEedSource, 6> m_dwgAerialOtherMaterialEed;
    std::array<AerialDwgMaterialEedSource, 2> m_dwgMechanicalBasicMaterials;
    bool m_dwgAerialGlobalMaterialEedTablesInspected{false};
    bool m_dwgAerialGlobalMaterialEedObjectsInspected{false};
    AerialDwgByBlockMaterialSource m_dwgAerialByBlockMaterial;
    AerialDwgByBlockMaterialSource m_dwgAerialByLayerMaterial;
    bool m_dwgAerialByBlockMaterialInspected{false};
    void retainAerialDwgMaterialEedPublication(
        const DRW_DwgFramePublication&) noexcept;
    void finishAerialDwgMaterialEedSources() noexcept;
    bool hasAerialMaterialEedSnapshot(
        const dx_data&, const AerialDwgMaterialEedSource&) const noexcept;
    void finishMechanicalBasicMaterialSources() noexcept;
    bool hasQualifiedMechanicalBasicMaterialSource(
        const dx_data&, std::uint32_t handle) const noexcept;
    bool hasQualifiedAc1024AerialGlobalMaterialEed(
        const dx_data&) const noexcept;
    bool hasQualifiedAc1024MechanicalGlobalTileSources(
        const dx_data&) const noexcept;
    bool hasQualifiedAc1024MechanicalGlobalTileSources(
        const dx_data&, bool includeArchitectural) const noexcept;
    bool hasQualifiedAc1024AerialOtherMaterialEed(
        const dx_data&, std::uint32_t handle) const noexcept;
    bool hasQualifiedAc1024AerialTileFrames(const dx_data&) const noexcept;
    bool hasQualifiedAc1024AerialFbxAssetFrames(const dx_data&) const noexcept;
    bool hasQualifiedAc1024AerialAdvMaterial(
        const dx_data&,
        const dx_ac1024_aerial_advmaterial_wire::Profile& =
            dx_ac1024_aerial_advmaterial_wire::first) const noexcept;
    bool hasQualifiedAc1024AerialDiffuseBump(
        const dx_data&) const noexcept;
    bool requiresAc1024AerialGlobalMaterialEedOutput() const noexcept;
    bool inspectAc1024AerialGlobalMaterialEedTables(
        const dxfRW::DxfTablesWriteView&) noexcept;
    bool finalizeAc1024AerialGlobalMaterialEedOutput() const noexcept;
    void retainAerialDwgByBlockMaterialPublication(const DRW_DwgFramePublication&) noexcept;
    void finishAerialDwgByBlockMaterialSource() noexcept;
    bool requiresAc1024AerialDwgByBlockMaterialProof(const dx_data&, std::uint32_t materialHandle = 0x97u) const noexcept;
    std::array<const DRW_UnsupportedObject*, 4> boundAerialDwgByBlockMaterialFrames(
        const dx_data&, const DRW_Material&, DRW_Class*) const;
    bool hasQualifiedAc1024AerialDwgByBlockMaterial(const dx_data&,
        DRW_Class* outputClass = nullptr, std::uint32_t materialHandle = 0x97u) const noexcept;
    bool inspectAc1024AerialDwgByBlockMaterial(const dxfRW::DxfObjectsWriteView&) noexcept;
    bool inspectAc1024MechanicalMaterial(const dxfRW::DxfObjectsWriteView&) noexcept;
    bool finalizeAc1024AerialDwgByBlockMaterial() const noexcept;
    struct DwgIdBufferOutput {
        DRW_RawDxfObject object;
        DRW_UnsupportedObject sourceFrame;
        std::vector<std::uint32_t> members;
    };
    struct DwgIdBufferState {
        const dx_data* source{nullptr};
        const dx_ifaceBlock* modelSpace{nullptr};
        std::uint64_t generation{0u};
        std::uint32_t owner{0u};
        DRW_Class outputClass;
        std::unordered_map<std::uint32_t, DRW_Line> lines;
        std::vector<DwgIdBufferOutput> outputs;
        bool inspected{false};
    } m_dwgIdBufferState;
    bool hasUnchangedDwgIdBufferOutputSources() const noexcept;
    bool prepareDwgIdBufferOutput(DRW::Version) noexcept;
    bool inspectDwgIdBufferOutput(const dxfRW::DxfObjectsWriteView&) noexcept;
    bool finalizeDwgIdBufferOutput() noexcept;
    struct DxfHeaderMaterialState {
        const dx_data* owner{nullptr};
        std::uint64_t generation{0};
        dx_source_format format{dx_source_format::Unknown};
        DRW::Version version{DRW::UNKNOWNV};
        std::uint32_t target{0}, targetOwner{0};
        bool present{false}, active{false}, inspected{false};
    } m_dxfHeaderMaterialState;
    bool prepareDxfHeaderMaterial(DRW::Version) noexcept;
    bool hasUnchangedDxfHeaderMaterial() const noexcept;
    bool inspectDxfHeaderMaterial(const dxfRW::DxfHeaderWriteView&) noexcept;
    bool finalizeDxfHeaderMaterial() const noexcept;
    struct DxfLayerMaterialState {
        struct Row {
            const DRW_Layer* layer{nullptr};
            std::uint32_t handle{0}, owner{0}, target{0}, emitted{0};
            std::string name;
            bool present{false}, named{false}, inspected{false};
        };
        struct Provider { std::uint32_t owner{0}; bool observed{false}; };
        std::vector<Row> rows;
        std::unordered_map<const DRW_Layer*,std::size_t> layers;
        std::unordered_map<std::uint32_t,Provider> providers;
        const dx_data* owner{nullptr};
        std::uint64_t generation{0};
        dx_source_format format{dx_source_format::Unknown};
        DRW::Version version{DRW::UNKNOWNV};
        std::size_t bytes{0}, byteLimit{64u*1024u*1024u}, recordLimit{100000u};
        bool active{false}, inspected{false};
        bool plotActive{false}, plotObjectsInspected{false};
        std::uint32_t plotTarget{0u}, plotOwner{0u};
        bool legacyPlotCrossVersion{false}, legacyTablesInspected{false}, legacyObjectsInspected{false};
        bool legacyMultipleNullLayers{false};
        DRW::Version legacyPlotTargetVersion{DRW::UNKNOWNV};
        bool defaultPlotSourceActive{false};
        bool auditedDefaultPlotSource{false};
        std::uint32_t defaultPlotDictionarySource{0u};
        std::uint32_t defaultPlotPlaceholderSource{0u};
        void clear() noexcept {
            decltype(rows){}.swap(rows); decltype(layers){}.swap(layers);
            decltype(providers){}.swap(providers);
            owner=nullptr; generation=0u; version=DRW::UNKNOWNV;
            format=dx_source_format::Unknown;
            bytes=0u; active=false; inspected=false; plotActive=false; plotObjectsInspected=false; plotTarget=plotOwner=0u;
            legacyPlotCrossVersion=legacyTablesInspected=legacyObjectsInspected=false;
            legacyMultipleNullLayers=false;
            legacyPlotTargetVersion=DRW::UNKNOWNV;defaultPlotSourceActive=false; auditedDefaultPlotSource=false; defaultPlotDictionarySource=0u;
            defaultPlotPlaceholderSource=0u;
        }
    } m_dxfLayerMaterialState;
    bool prepareDxfLayerMaterials(DRW::Version) noexcept;
    bool hasUnchangedLegacyPlot() const noexcept;
    bool inspectLegacyPlotTables(const dxfRW::DxfTablesWriteView&) noexcept;
    static bool hasLegacyNullPlotLayerProfile(const dx_data&) noexcept;
    static bool inspectLegacyNullPlotLayers(const dxfRW::DxfTablesWriteView&,
                                           const std::map<std::uint32_t, UTF8STRING>&) noexcept;
    bool inspectLegacyPlotObjects(const dxfRW::DxfObjectsWriteView&) noexcept;
    bool finalizeLegacyPlot() const noexcept;
    bool prepareDxfLayerPlot(DRW::Version, bool) noexcept;
    bool hasUnchangedDxfAuditedDefaultPlot() const noexcept;
    bool hasUnchangedDxfWideProjection(bool inspectOutput) const noexcept;
    bool hasUnchangedDxfLayerPlot() const noexcept;
    bool inspectDxfLayerPlotObjects(const dxfRW::DxfObjectsWriteView&) noexcept;
    bool hasUnchangedDxfLayerMaterials() const noexcept;
    bool checkDxfLayerMaterial(const DRW_Layer&) const noexcept;
    bool inspectDxfLayerMaterials(const dxfRW::DxfTablesWriteView&) noexcept;
    bool finalizeDxfLayerMaterials() const noexcept;
    struct DxfVisualStyleWriteSource {
        DRW_VisualStyle model;
        DRW_RawDxfObject output;
    };
    std::map<std::uint32_t, DxfVisualStyleWriteSource> m_dxfVisualStyles;
    const dx_data* m_dxfVisualStyleOwner{nullptr};
    std::uint64_t m_dxfVisualStyleGeneration{0u};
    DRW::Version m_dxfVisualStyleOutputVersion{DRW::UNKNOWNV};
    bool m_dxfVisualStyleOutputBinary{false};
    bool m_dxfVisualStylesInspected{false};
    std::size_t m_dxfVisualStyleOutputBytes{0u};
    struct AerialDwgVisualStyleSource {
        DwgClassObjectPublication frame;
        std::optional<DRW_VisualStyle> model;
        std::vector<std::uint8_t> body;
    };
    std::map<std::uint32_t, AerialDwgVisualStyleSource> m_dwgAerialVisualStyleSources;
    std::vector<std::uint8_t> m_dwgAerialVisualStyleDictionaryBody;
    const dx_data* m_dwgAerialVisualStyleReadOwner{nullptr};
    bool m_dwgAerialVisualStyleCaptureFailed{false};
    void retainAerialDwgVisualStylePublication(const DRW_DwgFramePublication& event) noexcept;
    void finishAerialDwgVisualStyleSource() noexcept;
    bool requiresAc1024AerialDwgVisualStyleProof(const dx_data& data) const noexcept;
    bool hasQualifiedAc1024AerialDwgVisualStyles(const dx_data& data,
        DRW_Class* outputClass = nullptr) const noexcept;
    bool prepareDxfVisualStyles(DRW::Version version, bool binary) noexcept;
    bool hasUnchangedDxfVisualStyles() const noexcept;
    bool inspectDxfVisualStyles(const dxfRW::DxfObjectsWriteView&,
                                bool debug) noexcept;
    struct DxfRenderPresetWriteSource {
        DRW_RenderSettings live;
        UTF8STRING name;
        bool renamed{false};
        DRW_RawDxfObject output;
        std::shared_ptr<const DRW_RawDxfObject> original;
    };
    std::map<std::uint32_t, DxfRenderPresetWriteSource> m_dxfRenderPresetSources;
    const dx_data* m_dxfRenderPresetOwner{nullptr};
    std::uint64_t m_dxfRenderPresetGeneration{0};
    std::size_t m_dxfRenderPresetCount{0}, m_dxfRenderPresetBytes{0};
    std::size_t m_dxfRenderPresetByteLimit{64u * 1024u * 1024u};
    std::size_t m_dxfRenderPresetRecordLimit{100000u};
    bool m_dxfRenderPresetInspected{false};
    bool prepareDxfRenderPresetSources(DRW::Version version, bool binary) noexcept;
    bool hasUnchangedDxfRenderPresetSources() const noexcept;
    bool writeDxfRenderPreset(DRW_RawDxfObject& raw);
    bool inspectDxfRenderSettingsOutput(const dxfRW::DxfObjectsWriteView& view) noexcept;
    std::array<DwgClassObjectPublication, 3> m_dwgRenderPublications;
    std::array<std::vector<std::uint8_t>, 3> m_dwgRenderBodyBaselines;
    const dx_data* m_dwgRenderReadOwner{nullptr};
    bool m_dwgRenderSettingsInspected{false};
    const DRW_UnsupportedObject* boundAc1024DwgRenderClass(
        const dx_data& data, std::size_t index, DRW_Class* outputClass) const;
    const DRW_UnsupportedObject* boundAc1024DwgRenderCompanion(
        const dx_data& data, const DRW_TableEntry& live, int objectType) const;
    bool hasQualifiedAc1024DwgRenderGlobal(const dx_data& data,
                                          DRW_Class* outputClass = nullptr) const noexcept;
    bool hasQualifiedAc1024DwgMentalRay(const dx_data& data,
                                       DRW_Class* outputClass = nullptr) const noexcept;
    bool hasQualifiedAc1024DwgRenderSelection(const dx_data& data,
        DRW_Class* globalClass = nullptr, DRW_Class* mentalRayClass = nullptr) const noexcept;
    bool writeDwgRenderSettings();
    std::array<DwgClassObjectPublication, 2> m_dwgAerialMLeaderPublications;
    std::array<std::vector<std::uint8_t>, 2> m_dwgAerialMLeaderBodies;
    std::optional<DRW_LType> m_dwgAerialMLeaderLType;
    std::optional<DRW_Textstyle> m_dwgAc1024StandardTextStyle;
    const dx_data* m_dwgAerialMLeaderReadOwner{nullptr};
    bool m_dwgAerialMLeaderTableCaptureFailed{false};
    bool m_dwgAerialMLeaderSourceRecognized{false};
    bool m_dwgAerialMLeaderProofRequired{false};
    bool m_dwgAerialMLeaderTablesInspected{false};
    void retainAerialDwgMLeaderPublication(const DRW_DwgFramePublication& event) noexcept;
    void finishAerialDwgMLeaderSource() noexcept;
    bool hasQualifiedAc1024DwgAerialMLeaderStyles(DRW_Class* outputClass = nullptr) const noexcept;
    bool inspectAerialDwgMLeaderStyleTables(const dxfRW::DxfTablesWriteView& view) noexcept;
    bool finalizeAerialDwgMLeaderStyleOutput() noexcept;
    bool inspectDwgRenderSettingsOutput(const dxfRW::DxfObjectsWriteView& view) noexcept;
    bool finalizeDwgRenderSettingsOutput() noexcept;
    struct DxfCommonReferenceSource {
        enum Kind { Entity, Child, BlockBegin, BlockEnd, Raw } kind{Entity};
        const DRW_Entity* entity{nullptr};
        const DRW_RawDxfObject* raw{nullptr};
        const DRW_Entity* parent{nullptr};
        const dx_ifaceBlock* block{nullptr};
        std::uint32_t handle{0}, owner{0}, target{0}, targetOwner{0}, parentHandle{0};
        int space{0};
        std::string name, ownerName, parentName;
        bool blocks{false}, inspected{false};
        std::uint32_t emitted{0}, emittedOwner{0};
    };
    struct DxfCommonReferenceState {
        std::vector<DxfCommonReferenceSource> sources;
        std::unordered_map<const DRW_Entity*,std::size_t> entities;
        struct Provider {std::uint32_t owner{0};bool observed{false};};
        std::unordered_map<std::uint32_t,Provider> providers;
        std::size_t observedFields{0};
        const dx_data* owner{nullptr};std::uint64_t generation{0};
        dx_source_format sourceFormat{dx_source_format::Unknown};DRW::Version sourceVersion{DRW::UNKNOWNV};
        std::size_t bytes{0},byteLimit{64u*1024u*1024u},recordLimit{100000u};
        unsigned sections{0};
        void clear() noexcept {
            decltype(sources){}.swap(sources);decltype(entities){}.swap(entities);decltype(providers){}.swap(providers);
            observedFields=0u;owner=nullptr;generation=0u;bytes=0u;sections=0u;sourceFormat=dx_source_format::Unknown;sourceVersion=DRW::UNKNOWNV;
        }
    } m_dxfFullStyleState,m_dxfMaterialReferenceState;
    bool visitDxfCommonReferences(const dx_data&,int,const DxfCommonReferenceState&,
        const std::function<bool(DxfCommonReferenceSource&&)>&) const noexcept;
    bool prepareDxfCommonReferences(DRW::Version,int,DxfCommonReferenceState&) noexcept;
    bool hasUnchangedDxfCommonReferences(int,const DxfCommonReferenceState&) const noexcept;
    bool inspectDxfCommonReferences(const dxfRW::DxfObjectsWriteView&,std::string_view,int,DxfCommonReferenceState&) noexcept;
    bool finalizeDxfCommonReferences(int,const DxfCommonReferenceState&) const noexcept;
    bool checkDxfCommonEntity(const DRW_Entity*,int,const DxfCommonReferenceState&) const noexcept;
    bool visitDxfFullStyles(const dx_data& data,const std::function<bool(DxfCommonReferenceSource&&)>& visitor) const noexcept {
        return visitDxfCommonReferences(data,348,m_dxfFullStyleState,visitor);
    }
    bool prepareDxfFullStyles(DRW::Version version) noexcept {return prepareDxfCommonReferences(version,348,m_dxfFullStyleState);}
    bool hasUnchangedDxfFullStyles() const noexcept {return hasUnchangedDxfCommonReferences(348,m_dxfFullStyleState);}
    bool inspectDxfFullStyles(const dxfRW::DxfObjectsWriteView& view,std::string_view section) noexcept {
        return inspectDxfCommonReferences(view,section,348,m_dxfFullStyleState);
    }
    bool finalizeDxfFullStyles() const noexcept {return finalizeDxfCommonReferences(348,m_dxfFullStyleState);}
    bool checkDxfCommonEntity(const DRW_Entity* entity) const noexcept {
        return checkDxfCommonEntity(entity,348,m_dxfFullStyleState)&&checkDxfCommonEntity(entity,347,m_dxfMaterialReferenceState);
    }
    struct DxfShadeConsumerSource {
        enum Kind { PlotSettings, Layout, Viewport } kind{PlotSettings};
        std::uint32_t handle{0}, owner{0}, target{0}, visualStyle{0};
        std::uint32_t targetOwner{0}, visualStyleOwner{0};
        unsigned targetKind{0}; // 0 none, 1 VisualStyle, 2/3/4 render engines.
        int mode{0}, space{0};
        const dx_ifaceBlock* block{nullptr};
        std::string ownerName;
        bool blocks{false}, inspected{false};
        std::uint32_t emitted{0}, emittedOwner{0};
    };
    std::vector<DxfShadeConsumerSource> m_dxfShadeConsumers;
    const dx_data* m_dxfShadeConsumerOwner{nullptr};
    std::uint64_t m_dxfShadeConsumerGeneration{0};
    std::size_t m_dxfShadeConsumerBytes{0};
    std::size_t m_dxfShadeConsumerByteLimit{64u * 1024u * 1024u};
    std::size_t m_dxfShadeConsumerRecordLimit{100000u};
    unsigned m_dxfShadeConsumerSections{0};
    bool m_dxfShadeConsumerActive{false};
    bool m_dxfShadeConsumerEntities{false};
    bool visitDxfShadeConsumers(const std::function<bool(DxfShadeConsumerSource&&)>& visit) const;
    bool prepareDxfShadeConsumers(DRW::Version version) noexcept;
    bool hasUnchangedDxfShadeConsumers() const noexcept;
    bool inspectDxfShadeConsumers(const dxfRW::DxfObjectsWriteView& view,
                                 std::string_view section) noexcept;
    bool finalizeDxfShadeConsumers() const noexcept;

    struct DxfAssociativeGeometrySource {
        DRW_AssociativeObject source;
        std::uint32_t targetHandle{0u};
        std::string targetRecordName;
        std::string targetSection;
    };
    struct DxfAssociativeGeometryOutputProof {
        std::uint32_t sourceHandle{0u}, emittedHandle{0u}, emittedOwner{0u};
        std::uint32_t targetHandle{0u}, emittedTarget{0u};
        std::string targetRecordName, targetSection;
    };
    std::vector<DxfAssociativeGeometrySource>
        m_dxfAssociativeGeometrySources;
    std::vector<DxfAssociativeGeometryOutputProof>
        m_dxfAssociativeGeometryOutputProofs;
    const dx_data* m_dxfAssociativeGeometrySourceOwner{nullptr};
    std::uint64_t m_dxfAssociativeGeometrySourceGeneration{0u};
    std::size_t m_dxfAssociativeGeometrySourceBytes{0u};
    bool m_dxfAssociativeGeometryOutputInspected{false};
    bool prepareDxfAssociativeGeometrySources() noexcept;
    bool hasUnchangedDxfAssociativeGeometrySources() const noexcept;
    bool inspectDxfAssociativeGeometryOutput(
        const dxfRW::DxfObjectsWriteView& view) noexcept;
    bool finalizeDxfAssociativeGeometryOutput() const noexcept;

    struct DxfAssociativeValueSource {
        DRW_AssociativeObject source;
        std::string ownerRecordName;
        std::uint32_t ownerParentHandle{0u};
        std::uint32_t ownerNetworkHandle{0u};
        std::string targetRecordName;
        std::uint32_t targetParentHandle{0u};
        std::uint32_t targetNetworkHandle{0u};
    };
    struct DxfAssociativeValueOutputProof {
        std::uint32_t sourceHandle{0u}, emittedHandle{0u};
        std::uint32_t ownerHandle{0u}, emittedOwner{0u};
        std::uint32_t ownerParent{0u}, emittedOwnerParent{0u};
        std::string ownerRecordName;
        std::uint32_t targetHandle{0u}, emittedTarget{0u};
        std::uint32_t targetParent{0u}, emittedTargetParent{0u};
        std::uint32_t readDependencyHandle{0u}, emittedReadDependency{0u};
        std::uint32_t readDependencyOwner{0u}, emittedReadDependencyOwner{0u};
        std::uint32_t nodeDependencyHandle{0u}, emittedNodeDependency{0u};
        std::uint32_t nodeDependencyOwner{0u}, emittedNodeDependencyOwner{0u};
    };
    std::vector<DxfAssociativeValueSource>
        m_dxfAssociativeValueSources;
    std::vector<DxfAssociativeValueOutputProof>
        m_dxfAssociativeValueOutputProofs;
    const dx_data* m_dxfAssociativeValueSourceOwner{nullptr};
    std::uint64_t m_dxfAssociativeValueSourceGeneration{0u};
    std::size_t m_dxfAssociativeValueSourceBytes{0u};
    bool m_dxfAssociativeValueOutputInspected{false};
    bool prepareDxfAssociativeValueSources() noexcept;
    bool hasUnchangedDxfAssociativeValueSources() const noexcept;
    bool inspectDxfAssociativeValueOutput(
        const dxfRW::DxfObjectsWriteView& view) noexcept;
    bool finalizeDxfAssociativeValueOutput() const noexcept;

    struct DwgAssociativeVariableSource {
        DRW_AssociativeObject model;
    };
    struct DwgAssociativeVariableNetworkSource {
        DRW_AssociativeObject model;
    };
    struct DwgAssociativeVariableOutputProof {
        std::uint32_t sourceHandle{0u}, emittedHandle{0u};
        std::uint32_t sourceNetwork{0u}, emittedNetwork{0u};
        std::uint32_t sourceNetworkDictionary{0u};
        std::uint32_t emittedNetworkDictionary{0u};
        std::uint32_t sourceDictionaryOwner{0u};
        std::uint32_t emittedDictionaryOwner{0u};
    };
    struct DwgAssociativeVariableGraphOutputProof {
        std::uint32_t sourceHandle{0u}, emittedHandle{0u};
        std::uint32_t sourceOwner{0u}, emittedOwner{0u};
        bool dictionary{false};
    };
    std::map<std::uint32_t, DwgAssociativeVariableSource>
        m_dwgAssociativeVariableSources;
    std::map<std::uint32_t, DwgAssociativeVariableNetworkSource>
        m_dwgAssociativeVariableNetworks;
    std::map<std::uint32_t, DRW_Dictionary>
        m_dwgAssociativeVariableDictionaries;
    std::vector<DwgAssociativeVariableOutputProof>
        m_dwgAssociativeVariableOutputProofs;
    std::vector<DwgAssociativeVariableGraphOutputProof>
        m_dwgAssociativeVariableGraphOutputProofs;
    const dx_data* m_dwgAssociativeVariableSourceOwner{nullptr};
    std::uint64_t m_dwgAssociativeVariableSourceGeneration{0u};
    std::size_t m_dwgAssociativeVariableSourceBytes{0u};
    DRW::Version m_dwgAssociativeVariableOutputVersion{DRW::UNKNOWNV};
    bool m_dwgAssociativeVariableOutputBinary{false};
    bool m_dwgAssociativeVariablesInspected{false};
    bool prepareDwgAssociativeVariables(DRW::Version version, bool binary,
                                        bool debug) noexcept;
    bool hasUnchangedDwgAssociativeVariables() const noexcept;
    bool inspectDwgAssociativeVariables(
        const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept;
    bool finalizeDwgAssociativeVariables() const noexcept;

    struct DwgAssociativeDimensionDependencySource {
        DRW_AssociativeObject dependency;
        DRW_AssociativeObject body;
        DRW_AssociativeObject constraintGroup;
        std::uint32_t constraintGroupHandle{0u};
        std::uint32_t constraintGroupOwnerHandle{0u};
        std::string constraintGroupRecordName;
        std::uint16_t constraintGroupClassVersion{0u};
        std::int32_t constraintGroupVersion{0};
        std::vector<std::uint32_t> constraintGroupActions;
        std::vector<DRW_AssociativePrefixStatus>
            constraintGroupPrefixStatuses;
        std::uint32_t dimensionHandle{0u};
        std::string dimensionSection;
    };
    struct DwgAssociativeDimensionDependencyOutputProof {
        std::uint32_t sourceDependency{0u}, emittedDependency{0u};
        std::uint32_t sourceBody{0u}, emittedBody{0u};
        std::uint32_t sourceGroup{0u}, emittedGroup{0u};
        std::uint32_t sourceDimension{0u}, emittedDimension{0u};
    };
    std::map<std::uint32_t, DwgAssociativeDimensionDependencySource>
        m_dwgAssociativeDimensionDependencies;
    std::vector<DwgAssociativeDimensionDependencyOutputProof>
        m_dwgAssociativeDimensionDependencyOutputProofs;
    const dx_data* m_dwgAssociativeDimensionDependencySourceOwner{nullptr};
    std::uint64_t m_dwgAssociativeDimensionDependencySourceGeneration{0u};
    std::size_t m_dwgAssociativeDimensionDependencySourceBytes{0u};
    DRW::Version m_dwgAssociativeDimensionDependencyOutputVersion{DRW::UNKNOWNV};
    bool m_dwgAssociativeDimensionDependencyOutputBinary{false};
    bool m_dwgAssociativeDimensionDependenciesInspected{false};
    bool prepareDwgAssociativeDimensionDependencies(
        DRW::Version version, bool binary, bool debug) noexcept;
    bool hasUnchangedDwgAssociativeDimensionDependencies() const noexcept;
    bool inspectDwgAssociativeDimensionDependencies(
        const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept;
    bool finalizeDwgAssociativeDimensionDependencies() const noexcept;

    struct ExtensionDictionaryOwnerSource {
        enum class Kind : std::uint8_t {
            Entity, Layer, Layout, LayerTableControl
        };
        Kind kind{Kind::Entity};
        std::uint32_t handle{0u};
        std::uint32_t parentHandle{0u};
        std::uint32_t dictionaryHandle{0u};
    };
    std::vector<ExtensionDictionaryOwnerSource>
        m_extensionDictionaryOwnerSources;
    const dx_data* m_extensionDictionaryOwnerSourceOwner{nullptr};
    std::uint64_t m_extensionDictionaryOwnerSourceGeneration{0u};
    bool hasUnchangedExtensionDictionaryOwnerSources() const noexcept;
    bool hasCurrentDwgLayerControlSourceProof(
        const dx_data& data) const noexcept;
    struct DwgAerialMaterialAppIdFrame {
        const dx_data* owner{nullptr};
        std::uint64_t generation{0u};
        std::uint64_t attempt{0u};
        DRW_UnsupportedObject raw;
        DRW_DwgFramePublication publication;
        std::uint32_t sourceOffset{0u};
        std::uint64_t sourceMapOrdinal{0u};
        DRW_DwgFrameOffsetSpace sourceOffsetSpace{
            DRW_DwgFrameOffsetSpace::Unknown};
        bool rawSeen{false};
        bool publicationSeen{false};
        bool failed{false};
    };
    DwgAerialMaterialAppIdFrame m_dwgAerialMaterialAppId;
    DwgAerialMaterialAppIdFrame m_dwgAerialMaterialAppIdControl;
    std::uint64_t aerialMaterialAppIdClassAttempt() const noexcept;
    void finishAerialMaterialAppIdSource(bool success) noexcept;
    void retainAerialMaterialAppIdPublication(
        const DRW_DwgFramePublication& publication) noexcept;
    void retainAc1021DictionaryVarPublication(
        const DRW_DwgFramePublication& publication);
    bool hasQualifiedAerialMaterialAppIdSource() const noexcept;
    bool hasQualifiedMechanicalMaterialAppIdSource() const noexcept;
    bool hasQualifiedMaterialAppIdSource(bool mechanical) const noexcept;
    std::optional<DRW_DwgAc1024LayerControlSource>
        m_dwgLayerControlSourceProof;
    const dx_data* m_dwgLayerControlSourceOwner{nullptr};
    std::uint64_t m_dwgLayerControlSourceGeneration{0u};
    bool m_dwgLayerControlSourceCaptureFailed{false};
    bool hasUnchangedDynamicBlockOutputProfile() const noexcept;

    std::vector<std::uint32_t> m_extensionDictionaryHandles;
    std::vector<std::uint32_t> m_extensionGeoDataHandles;
    const dx_data* m_dwgGeoDataSourceOwner{nullptr};
    std::uint64_t m_dwgGeoDataSourceGeneration{0u};
    struct DwgGeoDataGraphBinding {
        std::uint32_t object{0u}, dictionary{0u}, host{0u};
    };
    std::vector<DwgGeoDataGraphBinding> m_dwgGeoDataGraphs;
    bool m_dwgGeoDataTablesInspected{false};
    bool m_dwgGeoDataObjectsInspected{false};
    bool isClosedDwgGeoDataGraph(const DRW_GeoData& geo) const noexcept;
    bool hasUnchangedDwgGeoDataGraphs() const noexcept;
    bool inspectDwgGeoDataTables(const dxfRW::DxfTablesWriteView& view) noexcept;
    bool inspectDwgGeoDataObjects(const dxfRW::DxfObjectsWriteView& view) noexcept;
    std::vector<std::uint32_t> m_extensionRasterVariablesHandles;
    std::vector<std::uint32_t> m_extensionDbColorHandles;
    std::vector<std::uint32_t> m_extensionWipeoutVariablesHandles;
    std::vector<std::uint32_t> m_extensionSunStudyHandles;
    bool m_sunStudyOutputInspected{false};
    std::unique_ptr<DRW_Dictionary> m_sunStudyRootSnapshot;
    std::unique_ptr<DRW_Dictionary> m_sunStudyOwnerSnapshot;
    std::uint32_t m_pointCloudExDictionaryHandle{0u};
    std::vector<std::uint32_t> m_pointCloudExDefinitionHandles;
    std::vector<std::uint32_t> m_pointCloudExReactorHandles;
    std::uint32_t m_pointCloudClassicDictionaryHandle{0u};
    std::string m_pointCloudClassicRootKey;
    std::vector<std::uint32_t> m_pointCloudClassicDefinitionHandles;
    std::vector<std::uint32_t> m_pointCloudClassicReactorHandles;
    std::vector<dx_data::UnderlayDefinitionKey>
        m_underlayDefinitionKeysToWrite;
    std::vector<std::uint32_t> m_extensionAssociativeHandles;
    const dx_data* m_selectedDwgAssociativeSource{nullptr};
    std::uint64_t m_selectedDwgAssociativeGeneration{0u};
    std::uint32_t m_selectedDwgAssociativeRootHandle{0u};
    DRW_AssociativeObject m_selectedDwgAssociativeRootSource;
    DRW_AssociativeObject m_selectedDwgAssociativeRootOutput;
    std::unordered_map<std::uint32_t, DRW_AssociativeObject>
        m_selectedDwgAssociativeChildSources;
    std::unordered_map<std::uint32_t, std::uint32_t>
        m_selectedDwgAssociativeChildDictionaries;
    std::unordered_map<std::uint32_t, DRW_Dictionary>
        m_selectedDwgAssociativeDictionarySources;
    std::unordered_map<std::uint32_t, DRW_Dictionary>
        m_selectedDwgAssociativeDictionaryOutputs;
    std::unordered_map<std::uint32_t, std::uint32_t>
        m_selectedDwgAssociativeExcludedDictionaryEdges;
    std::unordered_set<std::uint32_t>
        m_selectedDwgAssociativeExcludedHandles;
    bool hasUnchangedSelectedDwgAssociativeNetworks() const noexcept;
    std::vector<std::uint32_t> m_extensionBlockRepresentationDataHandles;
    std::vector<DRW_BlockRepresentationData>
        m_extensionBlockRepresentationDataSources;
    bool m_extensionBlockRepresentationDataOutputInspected{false};
    bool m_extensionBlockRepresentationDataOutputDebug{false};
    std::vector<std::uint32_t> m_extensionDictionaryWithDefaultHandles;
    std::vector<std::uint32_t> m_extensionPlaceholderHandles;
    std::vector<std::uint32_t> m_extensionXRecordHandles;
    std::vector<std::uint32_t> m_extensionDictionaryVarHandles;
    std::vector<std::uint32_t> m_extensionScaleHandles;
    std::vector<std::uint32_t> m_extensionMLineStyleHandles;
    std::vector<std::uint32_t> m_extensionMLeaderStyleHandles;
    std::unordered_map<std::uint32_t, std::string>
        m_mlineStyleNamesToWrite;
    std::vector<std::uint32_t> m_extensionVisualStyleHandles;
    std::vector<std::uint32_t> m_extensionMaterialHandles;
    std::vector<DRW_Material> m_extensionMaterialSources;
    std::vector<std::uint32_t> m_extensionMaterialDictionaryHandles;
    std::vector<DRW_Dictionary> m_extensionMaterialDictionaries;
    const dx_data* m_extensionMaterialSourceOwner{nullptr};
    DRW::Version m_extensionMaterialSourceVersion{DRW::UNKNOWNV};
    std::uint64_t m_extensionMaterialSourceGeneration{0u};
    std::size_t m_extensionMaterialSourceBytes{0u};
    bool hasUnchangedExtensionMaterialSources() const noexcept;
    std::vector<std::uint32_t> m_extensionTableStyleHandles;
    std::vector<std::uint32_t> m_extensionCellStyleMapHandles;
    std::vector<std::pair<std::uint32_t, std::int32_t>>
        m_extensionTableStyleBaseIds;
    std::vector<std::uint32_t> m_extensionDetailViewStyleHandles;
    std::vector<std::uint32_t> m_extensionSectionViewStyleHandles;
    std::vector<std::uint32_t> m_extensionPlotSettingsHandles;
    std::vector<std::uint32_t> m_extensionRenderSettingsHandles;
    std::vector<std::uint32_t> m_spatialFilterHandlesToWrite;
    std::vector<std::uint32_t> m_backgroundHandlesToWrite;
    std::vector<std::uint32_t> m_sunHandlesToWrite;
    std::vector<std::uint32_t> m_liveSectionHandlesToWrite;
    std::vector<std::uint32_t> m_sortDictionaryHandles;
    std::vector<std::uint32_t> m_sortOwnerHandles;
    std::unordered_map<std::uint32_t, DRW_Dictionary>
        m_sortDictionaryOutputs;
    std::vector<DRW_SortEntsTable> m_sortEmissionTables;
    struct DwgSortEntsOutputSource {
        DRW_SortEntsTable table;
        DRW_SortEntsTable emission;
        DRW_DwgSortEntsMembership membership;
        DRW_Dictionary ownerDictionary;
        DRW_Block_Record ownerBlock;
        int objectType{0};
        std::string recordName;
        std::string className;
    };
    std::map<std::uint32_t, DwgSortEntsOutputSource>
        m_dwgSortEntsOutputSources;
    struct DwgOmittedSortEntsOutputSource {
        DRW_SortEntsTable table;
        DRW_DwgSortEntsMembership membership;
        DRW_Dictionary ownerDictionary;
        DRW_Dictionary projectedOwnerDictionary;
        DRW_Block_Record ownerBlock;
        std::uint32_t emittedTable{0u};
        std::uint32_t emittedDictionary{0u};
        std::uint32_t emittedBlock{0u};
        int objectType{0};
        std::string recordName;
        std::string className;
    };
    std::map<std::uint32_t, DwgOmittedSortEntsOutputSource>
        m_dwgOmittedSortEntsOutputSources;
    const dx_data* m_dwgSortEntsOutputSourceOwner{nullptr};
    std::uint64_t m_dwgSortEntsOutputGeneration{0u};
    bool m_dwgSortEntsOutputInspected{false};
    bool hasUnchangedDwgSortEntsOutputSources() const noexcept;
    bool inspectDwgSortEntsOutput(
        const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept;
    struct DwgDynamicBlockOutputSource {
        std::string recordName;
        std::uint32_t ownerHandle{0u};
        std::vector<DRW_Variant> groups;
    };
    struct DwgDynamicBlockEntityOutputSource {
        std::uint32_t handle{0u};
        std::uint32_t ownerBlockHandle{0u};
        std::string recordName;
    };
    struct DwgDynamicBlockOwnerOutputSource {
        std::uint32_t blockHandle{0u};
        std::uint32_t graphHandle{0u};
        std::uint32_t sortEntsHandle{0u};
        std::uint32_t purgeHandle{0u};
        std::uint32_t nestedNetworkDictionaryHandle{0u};
        std::string blockName;
    };
    struct DwgDynamicAssociativeDependencySource {
        DRW_AssociativeObject dependency;
        DRW_AssociativeObject constraintGroup;
        std::uint32_t dependencyBodyHandle{0u};
        std::uint32_t parameterHandle{0u};
    };
    struct DwgDynamicAssociativeOutputProof {
        std::uint32_t sourceDependency{0u}, emittedDependency{0u};
        std::uint32_t sourceGroup{0u}, emittedGroup{0u};
        std::uint32_t sourceBody{0u}, emittedBody{0u};
        std::uint32_t sourceParameter{0u}, emittedParameter{0u};
    };
    struct DxfDynamicBlockReplaySource {
        bool hasTypedModel{false};
        bool hasBlockRepresentationModel{false};
        DRW_DynamicBlockObject model;
        DRW_RawDxfObject raw;
    };
    struct DxfAssociativeReplaySource {
        DRW_AssociativeObject model;
        DRW_RawDxfObject raw;
    };
    std::vector<DxfDynamicBlockReplaySource>
        m_dxfDynamicBlockReplaySources;
    std::vector<DxfAssociativeReplaySource>
        m_dxfAssociativeReplaySources;
    const dx_data* m_dxfDynamicReplayOwner{nullptr};
    std::uint64_t m_dxfDynamicReplayGeneration{0u};
    DRW::Version m_dxfDynamicReplayVersion{DRW::UNKNOWNV};
    bool m_dxfDynamicReplayPrepared{false};
    bool m_dxfDynamicReplayInspected{false};
    const dx_data* m_dxfAssociativeReplayOwner{nullptr};
    std::uint64_t m_dxfAssociativeReplayGeneration{0u};
    DRW::Version m_dxfAssociativeReplayVersion{DRW::UNKNOWNV};
    std::size_t m_dxfAssociativeReplayPreparedRecords{0u};
    bool m_dxfAssociativeReplayPrepared{false};
    bool m_dxfAssociativeReplayInspected{false};
    bool prepareDxfDynamicBlockReplaySources(DRW::Version version,
                                             bool debug) noexcept;
    bool hasUnchangedDxfDynamicBlockReplaySources() const noexcept;
    bool prepareDxfAssociativeReplaySources(DRW::Version version,
                                             bool debug) noexcept;
    bool hasUnchangedDxfAssociativeReplaySources() const noexcept;
    bool inspectDxfDynamicBlockReplay(
        const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept;
    bool inspectDxfAssociativeReplay(
        const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept;
    std::map<std::uint32_t, std::uint32_t>
        m_dwgDynamicBlockOutputDictionaries;
    std::map<std::uint32_t, std::string> m_dwgDynamicBlockOutputBlocks;
    std::map<std::uint32_t, DwgDynamicBlockOwnerOutputSource>
        m_dwgDynamicBlockOutputOwners;
    std::map<std::uint32_t, DwgDynamicBlockOutputSource>
        m_dwgDynamicBlockOutputSources;
    std::map<std::uint32_t, DwgDynamicAssociativeDependencySource>
        m_dwgDynamicAssociativeDependencies;
    std::map<std::uint32_t, DRW_AssociativeObject>
        m_dwgDynamicAssociativeGroups;
    std::vector<DwgDynamicAssociativeOutputProof>
        m_dwgDynamicAssociativeOutputProofs;
    std::map<std::uint32_t, DRW_UnsupportedObject>
        m_dwgDynamicBlockSourceFrameSnapshots;
    std::vector<DwgDynamicBlockEntityOutputSource>
        m_dwgDynamicBlockEntityOutputSources;
    const dx_data* m_dwgDynamicBlockOutputSourceOwner{nullptr};
    std::uint64_t m_dwgDynamicBlockOutputGeneration{0u};
    std::uint32_t m_dwgDynamicBlockOutputDictionary{0u};
    std::uint32_t m_dwgDynamicBlockOutputBlock{0u};
    bool m_dwgDynamicBlockOutputPrepared{false};
    bool m_dwgDynamicBlockOutputInspected{false};
    bool prepareDwgDynamicBlockOutputSources(bool debug) noexcept;
    bool indexDwgDynamicGraphIdentities(
        std::unordered_map<std::uint32_t,std::uint32_t>&,
        std::unordered_map<std::uint32_t,const DRW_Entity*>&,
        std::unordered_map<std::uint32_t,std::uint32_t>&,bool debug);
    bool prepareDwgDynamicBlockOutputGraphSet(bool debug) noexcept;
    bool hasUnchangedDwgDynamicBlockOutputSources() const noexcept;
    bool hasUnchangedDwgDynamicBlockOutputGraphSet() const noexcept;
    bool inspectDwgDynamicBlockOutput(
        const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept;
    bool inspectDwgDynamicBlockOutputGraphSet(
        const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept;
    bool isProjectedEmptyNamedSortTable(std::uint32_t handle) const;
    bool hasUnchangedDwgDynamicAssociativeSources() const noexcept;
    bool inspectDwgDynamicAssociativeOutput(
        const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept;
    bool finalizeDwgDynamicBlockOutput() const noexcept;
    bool finalizeDwgDynamicBlockOutputGraphSet() const noexcept;
    bool inspectDwgBlockRepresentationDataOutput(
        const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept;
    bool finalizeDwgBlockRepresentationDataOutput() const noexcept;
    std::unordered_map<std::uint32_t, DRW_Table*> m_tableFallbacks;
    std::unordered_set<std::uint32_t> m_emittedTableHandles;
    std::vector<std::uint32_t> m_tableStylesToEmit;
    std::vector<std::uint32_t> m_tableStyleDictionaryHandles;
    std::map<std::uint32_t, DRW_TableStyle>
        m_dwgTableStyleOutputSources;
    std::map<std::uint32_t, DRW_Dictionary>
        m_dwgTableStyleDictionarySources;
    std::map<std::uint32_t, DRW_Dictionary>
        m_dwgTableStyleCellMapDictionarySources;
    std::map<std::uint32_t, DRW_CellStyleMap>
        m_dwgTableStyleCellMapSources;
    DRW_Dictionary m_dwgTableStyleNamedObjectDictionarySource;
    bool m_dwgTableStyleRootSourceCaptured{false};
    const dx_data* m_dwgTableStyleOutputSourceOwner{nullptr};
    DRW::Version m_dwgTableStyleOutputSourceVersion{DRW::UNKNOWNV};
    std::uint64_t m_dwgTableStyleOutputSourceGeneration{0u};
    bool m_dwgTableStylesInspected{false};
    DwgClassObjectPublication m_dwgAerialTableStylePublication;
    std::vector<std::uint8_t> m_dwgAerialTableStyleBody;
    const dx_data* m_dwgAerialTableStyleReadOwner{nullptr};
    bool m_dwgAerialTableStyleTablesInspected{false};
    void retainAerialDwgTableStylePublication(const DRW_DwgFramePublication& event) noexcept;
    void finishAerialDwgTableStyleSource() noexcept;
    bool requiresAc1024AerialDwgTableStyleProof(const dx_data& data) const noexcept;
    bool hasQualifiedAc1024AerialDwgTableStyle(const dx_data& data,
                                              DRW_Class* outputClass = nullptr) const noexcept;
    bool inspectAerialDwgTableStyleTables(const dxfRW::DxfTablesWriteView& view) noexcept;
    bool finalizeAerialDwgTableStyleOutput() const noexcept;
    bool hasUnchangedDwgTableStyleOutputSources() const noexcept;
    bool inspectDwgTableStylesOutput(
        const dxfRW::DxfObjectsWriteView& view) noexcept;
    std::map<std::uint32_t, DRW_DetailViewStyle>
        m_dwgDetailViewStyleOutputSources;
    std::map<std::uint32_t, DRW_SectionViewStyle>
        m_dwgSectionViewStyleOutputSources;
    std::map<std::uint32_t, DRW_Dictionary>
        m_dwgModelDocViewStyleDictionarySources;
    std::map<std::uint32_t, DRW_XRecord>
        m_dwgModelDocViewStyleXRecordSources;
    DRW_Dictionary m_dwgModelDocViewStyleNamedObjectDictionarySource;
    const dx_data* m_dwgModelDocViewStyleOutputOwner{nullptr};
    std::uint64_t m_dwgModelDocViewStyleOutputGeneration{0u};
    bool m_dwgModelDocViewStyleRootCaptured{false};
    bool m_dwgModelDocViewStylesInspected{false};
    bool hasUnchangedDwgModelDocViewStyleOutputSources() const noexcept;
    bool inspectDwgModelDocViewStylesOutput(
        const dxfRW::DxfObjectsWriteView& view) noexcept;
    struct DwgDictionaryDefaultOutputSource {
        DRW_DictionaryWithDefault dictionary;
        DRW_AcDbPlaceholder placeholder;
        DRW_Dictionary namedObjectDictionary;
        int objectType{0};
        std::string recordName;
        std::string className;
        int placeholderObjectType{0};
        std::string placeholderRecordName;
        std::string placeholderClassName;
        bool ac1024OneReactorWireProof{false};
    };
    std::map<std::uint32_t, DwgDictionaryDefaultOutputSource>
        m_dwgDictionaryDefaultOutputSources;
    const dx_data* m_dwgDictionaryDefaultOutputSourceOwner{nullptr};
    DRW::Version m_dwgDictionaryDefaultOutputSourceVersion{DRW::UNKNOWNV};
    std::uint64_t m_dwgDictionaryDefaultOutputGeneration{0u};
    bool m_ac1027DefaultLayerInspected = false;
    bool m_ac1024DefaultLayersInspected = false;
    bool m_dwgDictionaryDefaultOutputInspected{false};
    static bool hasAc1024ReactorPlotStyleSource(const dx_data& data,
        const DRW_DictionaryWithDefault& dictionary,
        const DRW_AcDbPlaceholder& placeholder) noexcept;
    bool hasUnchangedDwgDictionaryDefaultOutputSources() const noexcept;
    bool inspectDwgDictionaryDefaultOutput(
        const dxfRW::DxfObjectsWriteView& view) noexcept;
    // Output-only DXF group 68/69 values for DWG-origin paper viewports.
    // Keys are borrowed source records and are cleared at fileExport exit.
    std::unordered_map<const DRW_Viewport*, std::pair<int, int>>
        m_dwgViewportProjections;
    struct DwgViewportXrecordOutputProof {
        std::uint32_t emitted{0u};
        std::uint32_t sourceViewport{0u};
        std::uint32_t sourceExtensionDictionary{0u};
        std::uint32_t emittedExtensionDictionary{0u};
    };
    std::map<std::uint32_t, DwgViewportXrecordOutputProof>
        m_dwgViewportXrecordOutputProofs;
    bool m_dwgViewportXrecordsInspected{false};
    ExtensionGraphLimits m_extensionGraphLimits;
    ExtensionGraphStats m_extensionGraphStats;
    ExtensionGraphFailure m_extensionGraphFailure{ExtensionGraphFailure::None};
    std::string m_extensionGraphFailureDetail;
    ExtensionGraphLimits m_hatchGraphLimits;
    ExtensionGraphStats m_hatchGraphStats;
    ExtensionGraphFailure m_hatchGraphFailure{ExtensionGraphFailure::None};
    std::vector<std::uint32_t> m_hatchSourceHandles;
    bool m_hatchPlanningFailed{false};
    struct HatchPublication {
        DRW::ETYPE type{DRW::UNKNOWN};
        std::string owner;
        std::uint32_t emitted{0};
        bool published{false};
    };
    std::unordered_map<std::uint32_t, HatchPublication> m_hatchTargets;
    // DWG proxy group-91 class numbers are source identifiers; DXF group 91
    // is an ordinal in the emitted CLASSES row list. Built per export only
    // after the matching source class metadata has been validated.
    std::unordered_map<std::uint32_t, std::uint32_t>
        m_dwgProxyEntityClassIdToOutput;
    struct DwgProxyEntityTarget {
        const DRW_Entity* entity{nullptr};
        const dx_ifaceBlock* block{nullptr};
        std::uint32_t sourceHandle{0u};
        std::uint32_t sourceOwnerHandle{DRW::NoHandle};
        std::uint32_t blockSourceHandle{DRW::NoHandle};
        std::uint32_t emittedHandle{0u};
        DRW::ETYPE type{DRW::UNKNOWN};
        std::string recordName;
        std::string sectionName;
        std::uint32_t ownerHandle{0u};
        std::size_t occurrences{0u};
    };
    struct DwgProxyEntityReference {
        std::uint8_t handleCode{0u};
        int dxfCode{0};
        std::uint32_t sourceHandle{0u};
        std::uint64_t rawHandle{0u};
    };
    struct DwgProxyEntityOutput {
        const DRW_ProxyEntity* entity{nullptr};
        const dx_ifaceBlock* block{nullptr};
        std::uint32_t sourceHandle{0u};
        std::uint32_t sourceOwnerHandle{DRW::NoHandle};
        std::uint32_t blockSourceHandle{DRW::NoHandle};
        std::uint32_t sourceClassId{0u};
        std::uint32_t outputClassId{0u};
        std::string sectionName;
        std::uint32_t ownerHandle{0u};
        std::vector<DwgProxyEntityReference> references;
    };
    std::unordered_map<std::uint32_t, DwgProxyEntityTarget>
        m_dwgProxyEntityTargets;
    std::unordered_map<const DRW_ProxyEntity*, DwgProxyEntityOutput>
        m_dwgProxyEntityOutputs;
    bool m_dwgProxyEntityGraphPlanned{false};
    std::unordered_map<std::uint32_t, std::string> m_hatchOwnerAliases;
    std::unordered_map<std::string, bool> m_hatchOwnerBlocks;
    std::string m_hatchOwnerContext;
    bool m_preserveGraphSourceIdentities{false};

    static bool isFixedSpaceBlock(const dx_ifaceBlock* block) {
        if (block == nullptr)
            return false;
        // DWG producers also use the uppercase reserved spellings. Match
        // only these ASCII names, without locale-dependent UTF-8 casing.
        const auto equal = [block](std::string_view expected) noexcept {
            if (block->name.size() != expected.size()) return false;
            for (std::size_t i = 0u; i < expected.size(); ++i) {
                char ch = block->name[i];
                if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
                if (ch != expected[i]) return false;
            }
            return true;
        };
        return equal("*MODEL_SPACE") || equal("*PAPER_SPACE");
    }
