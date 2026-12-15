    DRW_Header headerC;                 //stores a copy of the header vars
    DRW::Version sourceVersion;          //detected source DXF/DWG revision
    dx_source_format sourceFormat {dx_source_format::Unknown};
    // DWG proxy resource indices address the declared control-table slots,
    // not the compact callback vectors. Keep the exact source order so a
    // future same-revision DXF cache projection can remap those indices.
    std::vector<std::string> dwgProxyLayerNameOrder;
    std::vector<std::string> dwgProxyLinetypeNameOrder;
    bool dwgProxyResourceOrderCaptured{false};
    bool dwgProxyResourceOrderCaptureFailed{false};
    // Monotonic per-container import attempt identity. Zero means no attempt.
    std::uint64_t importGeneration{0};
    dx_dxfReadOutcome dxfReadOutcome;     //owned most-recent DXF import evidence
    dx_dwgReadOutcome dwgReadOutcome;     //bounded most-recent-import evidence
    // Container-lifetime adapter admission counters. Typed entity and block
    // callback copies use conservative aggregate retained-byte estimates.
    std::size_t typedEntityRetainedRecords{0};
    std::size_t typedEntityRetainedBytes{0};
    std::size_t typedBlockRetainedBytes{0};
    std::size_t typedTableRetainedRecords{0};
    std::size_t typedTableRetainedBytes{0};
    bool typedEntityCaptureFailed{false};
    dx_associativeDxfImportReceipt associativeDxfImport;
    dx_associativeDwgImportReceipt associativeDwgImport;
    dx_visualStyleImportReceipt visualStyleImport;
    dx_namedResourceImportReceipt namedResourceImport;
    dx_materialImportReceipt materialImport;
    dx_modelDocViewStyleImportReceipt modelDocViewStyleImport;
    dx_dictionaryDefaultImportReceipt dictionaryDefaultImport;
    dx_fieldCarrierImportReceipt fieldCarrierImport;
    dx_spatialFilterImportReceipt spatialFilterImport;
    std::list<DRW_LType>lineTypes;      //stores a copy of all line types
    std::list<DRW_Layer>layers;         //stores a copy of all layers
    std::list<DRW_Dimstyle>dimStyles;   //stores a copy of all dimension styles
    std::list<DRW_Vport>VPorts;         //stores a copy of all vports
    std::list<DRW_View>views;            //stored views and visual-style links
    std::list<DRW_UCS>ucsList;          //named UCS table records
    std::list<DRW_Textstyle>textStyles; //stores a copy of all text styles
    std::list<DRW_AppId>appIds;         //stores a copy of all line types
    std::vector<DRW_Block_Record> blockRecords; //owned source identity/metadata
    std::vector<DRW_Layout> layouts; //typed DXF LAYOUT graph records
    // SECTIONMANAGER/SECTIONSETTINGS callbacks are retained separately from
    // BLOCK-owned SECTIONOBJECT entities. Export validates and closes their
    // shared handle graph before replaying these object records.
    std::list<DRW_Section> sectionRecords;
    std::size_t sectionRecordsRetainedRecords{0};
    std::size_t sectionRecordsRetainedBytes{0};
    bool sectionRecordsCaptureFailed{false};
    // DXF source companions are held only to reject unmodeled section fields
    // and pair each parsed source record with its typed callback.
    std::list<DRW_RawDxfObject> rawSectionRecords;
    std::size_t rawSectionRecordsRetainedGroups{0};
    std::size_t rawSectionRecordsRetainedBytes{0};
    bool rawSectionRecordsCaptureFailed{false};
    // Standalone OBJECTS PLOTSETTINGS records. Keep distinct from the
    // AcDbPlotSettings prefix embedded in each LAYOUT; export requires the
    // ACAD_PLOTSETTINGS owner graph and a qualified null-shade-reference path.
    std::list<DRW_PlotSettings> plotSettings;
    // Adapter-owned standalone PLOTSETTINGS callback copies are bounded
    // independently of Layout's embedded plot prefix.
    std::size_t plotSettingsRetainedRecords{0};
    std::size_t plotSettingsRetainedBytes{0};
    bool plotSettingsCaptureFailed{false};
    // Typed DWG GEODATA callbacks are retained by import generation and source
    // handle. The raw source-frame lane remains responsible for class/frame
    // identity and output-qualification accounting.
    using GeoDataKey = std::pair<std::uint64_t, std::uint32_t>;
    std::map<GeoDataKey, DRW_GeoData> geoDataObjects;
    std::size_t geoDataRetainedRecords{0};
    std::size_t geoDataRetainedBytes{0};
    bool geoDataCaptureFailed{false};
    using RasterVariablesKey = std::pair<std::uint64_t, std::uint32_t>;
    std::map<RasterVariablesKey, DRW_RasterVariables> dwgRasterVariables;
    std::map<RasterVariablesKey, DRW_RasterVariables> dxfRasterVariables;
    std::size_t dxfRasterVariablesRetainedRecords{0u};
    std::size_t dxfRasterVariablesRetainedBytes{0u};
    bool dxfRasterVariablesCaptureFailed{false};
    std::size_t rasterVariablesRetainedRecords{0};
    std::size_t rasterVariablesRetainedBytes{0};
    bool rasterVariablesCaptureFailed{false};
    using WipeoutVariablesKey = std::pair<std::uint64_t, std::uint32_t>;
    std::map<WipeoutVariablesKey, DRW_WipeoutVariables>
        dwgWipeoutVariables;
    std::size_t wipeoutVariablesRetainedRecords{0};
    std::size_t wipeoutVariablesRetainedBytes{0};
    bool wipeoutVariablesCaptureFailed{false};
    using DimensionAssociationKey = std::pair<std::uint64_t, std::uint32_t>;
    std::map<DimensionAssociationKey, DRW_DimensionAssociation>
        dwgDimensionAssociations;
    std::size_t dimensionAssociationsRetainedRecords{0};
    std::size_t dimensionAssociationsRetainedBytes{0};
    bool dimensionAssociationCaptureFailed{false};
    // Render-settings callbacks are paired with raw positional DXF carriers;
    // export only replays complete rooted graphs at the exact source version.
    std::list<DRW_RenderSettings> renderSettings;
    std::list<DRW_RawDxfObject> rawRenderSettingsObjects;
    // Adapter-owned typed RenderSettings copies are budgeted independently
    // from their raw DXF companion carriers.
    std::size_t renderSettingsRetainedRecords{0};
    std::size_t renderSettingsRetainedValues{0};
    std::size_t renderSettingsRetainedBytes{0};
    bool renderSettingsCaptureFailed{false};
    // Background and SUN callback data are retained separately from their raw
    // DXF carriers. Same-version Background records can be replayed only
    // through a validated ACAD_BACKGROUND dictionary; VIEW table-record,
    // VPORT and VIEWPORT references require rooted, remapped targets, with
    // viewport non-sharing.
    // IBL group-340 edges admit only uniquely owned rooted Solid/Gradient/Image
    // targets. Skylight-to-SUN and common reactor/extension-dictionary edges
    // remain fail-closed.
    std::list<DRW_Background> backgrounds;
    std::list<DRW_Sun> suns;
    std::list<DRW_RawDxfObject> rawBackgroundObjects;
    std::list<DRW_RawDxfObject> rawSunObjects;
    // Aggregate admission for the raw RenderSettings/Background/SUN DXF
    // companions. These counters and the failure flag persist across imports
    // appended to this container; typed graph validation remains separate.
    std::size_t rawRenderCompanionRetainedRecords{0};
    std::size_t rawRenderCompanionRawGroups{0};
    std::size_t rawRenderCompanionRetainedBytes{0};
    bool rawRenderCompanionCaptureFailed{false};
    // Typed Background/SUN callback copies have a separate aggregate budget
    // from their raw DXF companions and from typed RenderSettings values.
    std::size_t backgroundSunTypedRetainedRecords{0};
    std::size_t backgroundSunTypedRetainedBytes{0};
    bool backgroundSunTypedCaptureFailed{false};
    std::list<DRW_Dictionary>dictionaries; //typed OBJECTS dictionaries
    // MotionPath/CurvePath/PointPath/ObjectPtr OBJECTS callbacks are retained
    // for source inspection. Capture does not qualify graph roles or output.
    std::list<DRW_MotionPath> motionPaths;
    std::list<DRW_CurvePath> curvePaths;
    std::list<DRW_PointPath> pointPaths;
    std::list<DRW_ObjectPtr> objectPtrs;
    std::size_t actionPathObjectRetainedRecords{0};
    std::size_t actionPathObjectRetainedBytes{0};
    bool actionPathObjectCaptureFailed{false};
    // SUNSTUDY callbacks are retained separately from generated rendering
    // transport evidence; their references and native meaning stay gated.
    std::list<DRW_SunStudy> sunStudies;
    std::list<DRW_RawDxfObject> rawSunStudies;
    std::size_t sunStudyRetainedRecords{0};
    std::size_t sunStudyRetainedBytes{0};
    bool sunStudyCaptureFailed{false};
    // LIGHTLIST retains named LIGHT references for later source-graph work;
    // callback capture alone does not qualify lighting output or semantics.
    std::list<DRW_LightList> lightLists;
    std::size_t lightListRetainedRecords{0};
    std::size_t lightListRetainedItems{0};
    std::size_t lightListRetainedBytes{0};
    bool lightListCaptureFailed{false};
    // GEOMAPIMAGE retains decoded display scalars for later geospatial source
    // binding; payload and native-map semantics remain unqualified.
    std::list<DRW_GeoMapImage> geoMapImages;
    std::size_t geoMapImageRetainedRecords{0};
    std::size_t geoMapImageRetainedBytes{0};
    bool geoMapImageCaptureFailed{false};
    // Common DICTIONARY and named-object-root callback copies share one
    // aggregate budget because both retain the same entry-name/handle graph.
    std::size_t dictionaryRetainedRecords{0};
    std::size_t dictionaryRetainedEntries{0};
    std::size_t dictionaryRetainedBytes{0};
    bool dictionaryCaptureFailed{false};
    // APPID/VIEW/UCS/VPORT callback copies share a container-lifetime budget.
    // Other baseline TABLES families have additional dynamic members and are
    // admitted by separate family-specific accounting.
    std::size_t basicTableRetainedRecords{0};
    std::size_t basicTableRetainedItems{0};
    std::size_t basicTableRetainedBytes{0};
    bool basicTableCaptureFailed{false};
    std::list<DRW_SortEntsTable>sortEntsTables; //typed draw-order tables
    // Adapter-owned typed SORTENTSTABLE copies have independent aggregate
    // bounds from the raw companion and graph-validation work budgets.
    std::size_t sortEntsRetainedRecords{0};
    std::size_t sortEntsRetainedEntries{0};
    std::size_t sortEntsRetainedBytes{0};
    // DWG parser receipts preserve the null-sort => entity-handle fallback
    // distinction needed when projecting SORTENTSTABLE into DXF semantics.
    // They are bounded separately from the typed table and raw DXF carrier.
    std::list<DRW_DwgSortEntsMembership> dwgSortEntsMemberships;
    std::size_t dwgSortEntsMembershipRetainedRecords{0};
    std::size_t dwgSortEntsMembershipRetainedEntries{0};
    std::size_t dwgSortEntsMembershipRetainedBytes{0};
    bool sortEntsCaptureFailed{false};
    // Typed GROUP objects retain their dictionary-derived identity and member
    // entity edges. Name association is resolved only after the complete
    // OBJECTS callback sequence has been read.
    std::list<DRW_Group> groups;
    std::size_t groupRetainedRecords{0};
    std::size_t groupRetainedMembers{0};
    std::size_t groupRetainedBytes{0};
    bool groupCaptureFailed{false};
    bool groupNameResolutionFailed{false};
    // Semantic ACAD_TABLE snapshots retained separately from the established
    // DRW_Insert geometry fallback stored in each block's entity sequence.
    std::list<DRW_Table>tables;
    // Standalone TABLECONTENT callbacks are retained for the bounded DXF
    // object writer route. Their nested model and optional DXF companions are
    // admitted under a container-lifetime record/byte budget.
    std::vector<DRW_TableContentObject> tableContents;
    std::size_t tableContentRetainedRecords{0};
    std::size_t tableContentRetainedBytes{0};
    bool tableContentCaptureFailed{false};
    // Standalone TABLEGEOMETRY cache callbacks are retained separately from
    // TABLECONTENT. Writer support is limited to source-observed flags 3/4/7,
    // planar cells with null soft pointers; unsupported metadata is a sticky
    // export refusal.
    std::vector<DRW_TableGeometry> tableGeometries;
    std::size_t tableGeometryRetainedRecords{0};
    std::size_t tableGeometryRetainedBytes{0};
    bool tableGeometryCaptureFailed{false};
    // Retain decoded DATALINK callbacks so export can reject an unqualified
    // object graph instead of silently dropping external-data connections.
    std::vector<DRW_DataLink> dataLinks;
    // Callback copies have a container-lifetime budget; a failed capture
    // remains sticky so partial DATALINK state cannot pass export preflight.
    std::size_t dataLinkRetainedRecords{0};
    std::size_t dataLinkRetainedItems{0};
    std::size_t dataLinkRetainedBytes{0};
    bool dataLinkCaptureFailed{false};
    // Point-cloud definitions/reactors and the shared color map are required
    // to interpret their 3D entity callbacks. Retain their typed callbacks
    // under one bounded budget; output remains gated on a closed object graph.
    std::list<DRW_PointCloudDef> pointCloudDefinitions;
    std::list<DRW_NavisworksModelDef> navisworksModelDefinitions;
    std::list<DRW_PointCloudColorMap> pointCloudColorMaps;
    std::size_t pointCloudObjectRetainedRecords{0};
    std::size_t pointCloudObjectRetainedItems{0};
    std::size_t pointCloudObjectRetainedBytes{0};
    bool pointCloudObjectCaptureFailed{false};
    // Current-import output-preflight observation for the bounded physical
    // field profile and physical-record/callback/retained-model association.
    // Not support or semantic qualification.
    std::size_t pointCloudExSourceBoundEntities{0u};
    bool pointCloudExSourceBindingAttempted{false};
    bool pointCloudExSourceBindingComplete{false};
    bool pointCloudExSourceFieldProfileComplete{false};
    std::size_t pointCloudSourceBoundEntities{0u};
    bool pointCloudSourceBindingAttempted{false};
    bool pointCloudSourceBindingComplete{false};
    bool pointCloudSourceFieldProfileComplete{false};
    // Typed FIELD/FIELDLIST callbacks are retained for a later graph-aware
    // writer gate; raw DXF companions remain separate and are not emitted yet.
    std::list<DRW_Field>fields;
    std::list<DRW_FieldList>fieldLists;
    std::list<DRW_DictionaryWithDefault>dictionaryWithDefaults;
    std::list<DRW_AcDbPlaceholder>placeholders;
    // Typed DICTIONARYWDFLT/PLACEHOLDER copies share a lifetime budget
    // separate from their already-bounded raw DXF companion carriers.
    std::size_t dictionaryDefaultTypedRetainedRecords{0};
    std::size_t dictionaryDefaultTypedRetainedItems{0};
    std::size_t dictionaryDefaultTypedRetainedBytes{0};
    bool dictionaryDefaultTypedCaptureFailed{false};
    std::list<DRW_MLineStyle>mLineStyles;
    // Aggregate admission for typed MLineStyle callback copies, independent
    // of the named-resource raw DXF carrier receipt.
    std::size_t mLineStyleRetainedRecords{0};
    std::size_t mLineStyleRetainedItems{0};
    std::size_t mLineStyleRetainedBytes{0};
    bool mLineStyleCaptureFailed{false};
    std::list<DRW_MLeaderStyle>mLeaderStyles;
    // One container-lifetime budget covers all four typed named-resource
    // callback stores. Per-family graph/wire qualification remains separate.
    std::size_t namedResourceTypedRetainedRecords{0};
    std::size_t namedResourceTypedRetainedBytes{0};
    bool namedResourceTypedResourceLimitExceeded{false};
    bool namedResourceTypedCaptureFailed{false};
    std::list<DRW_TableStyle>tableStyles;
    // Adapter-owned typed TABLESTYLE copies are bounded independently from
    // their raw carrier and the parser's per-object item limits.
    std::size_t tableStylesRetainedRecords{0};
    std::size_t tableStylesRetainedItems{0};
    std::size_t tableStylesRetainedBytes{0};
    bool tableStylesCaptureFailed{false};
    // CELLSTYLEMAP is a separate object that owns custom TABLESTYLE cell
    // definitions. Typed callbacks and DXF raw carriers are retained
    // separately. Same-version DXF replay additionally requires private,
    // bounded typed/raw baselines and the rooted TABLESTYLE owner graph.
    std::list<DRW_CellStyleMap>cellStyleMaps;
    std::size_t cellStyleMapsRetainedRecords{0};
    std::size_t cellStyleMapsRetainedItems{0};
    std::size_t cellStyleMapsRetainedBytes{0};
    bool cellStyleMapsCaptureFailed{false};
    std::list<DRW_DetailViewStyle>detailViewStyles;
    std::list<DRW_SectionViewStyle>sectionViewStyles;
    // Typed detail/section callbacks share aggregate record/item/byte limits;
    // raw companions, reference closure, and replay qualification stay separate.
    std::size_t modelDocViewStyleTypedRetainedRecords{0};
    std::size_t modelDocViewStyleTypedRetainedItems{0};
    std::size_t modelDocViewStyleTypedRetainedBytes{0};
    bool modelDocViewStyleTypedResourceLimitExceeded{false};
    bool modelDocViewStyleTypedCaptureFailed{false};
    // Complete DXF-origin carriers remain paired with typed projections for
    // lossless same-version replay; DWG-origin styles have no raw companion
    // and use the separately gated typed-only serializer.
    std::list<DRW_RawDxfObject>rawDetailViewStyles;
    std::list<DRW_RawDxfObject>rawSectionViewStyles;
    std::list<DRW_Scale>scales;
    std::list<DRW_DictionaryVar>dictionaryVars;
    DRW_Dictionary namedObjectDictionary; //position-identified DXF NOD
    bool hasNamedObjectDictionary {false};
    std::list<DRW_XRecord>xRecords;      //typed XRECORD objects
    // Adapter-owned XRECORD callback copies are bounded for their full
    // lifetime, including duplicated payload retained by an immutable DWG
    // source snapshot. A failed capture makes DXF export fail closed.
    std::size_t xRecordRetainedRecords{0};
    std::size_t xRecordRetainedItems{0};
    std::size_t xRecordRetainedBytes{0};
    bool xRecordCaptureFailed{false};
    std::list<dx_dxfXRecordCompatibilitySource>
        dxfXRecordCompatibilitySources;
    std::size_t dxfXRecordCompatibilitySourceBytes{0u};
    bool dxfXRecordCompatibilitySourceCaptureFailed{false};
    std::list<DRW_Material>materials;    //typed MATERIAL objects
    // Aggregate admission for adapter-owned MATERIAL callback copies. The
    // per-import raw-carrier receipt remains separate from this typed budget.
    std::size_t materialRetainedRecords{0};
    std::size_t materialRetainedBytes{0};
    bool materialCaptureFailed{false};
    std::list<DRW_RawDxfObject>rawMaterialObjects; //DXF-only ordered carriers
    std::list<DRW_VisualStyle>visualStyles; //typed visual style metadata
    // Typed VISUALSTYLE payload copies have an aggregate budget independent
    // of their bounded ordered raw companions.
    std::size_t visualStyleTypedRetainedRecords{0};
    std::size_t visualStyleTypedRetainedBytes{0};
    bool visualStyleTypedCaptureFailed{false};
    std::list<DRW_RawDxfObject>rawVisualStyleObjects; //full DXF style tag carrier
    // Adapter-owned raw VISUALSTYLE companion accounting is aggregate across
    // imports appended to this data container; these counters are not reset
    // with the per-import provenance receipt.
    std::size_t rawVisualStyleRetainedRecords{0};
    std::size_t rawVisualStyleRawGroups{0};
    std::size_t rawVisualStyleRetainedBytes{0};
    bool rawVisualStyleCaptureFailed{false};
    // Opaque associative DXF source records and their partial typed shells.
    // Strict output remains closed until a replay profile is qualified.
    std::vector<DRW_AssociativeObject> associativeObjects;
    std::vector<DRW_RawDxfObject> rawAssociativeObjects;
    // DWG typed associative callbacks are retained separately from DXF
    // callback pairs so a DWG source graph can be joined without weakening
    // the DXF raw/typed receipt contract.
    std::vector<DRW_AssociativeObject> dwgAssociativeObjects;
    std::size_t dwgAssociativeTypedRetainedBytes{0};
    bool dwgAssociativeCaptureFailed{false};
    // Preserve clipped-reference filter callbacks and DXF tag companions.
    // Export remains fail-closed until graph admission and serialization exist.
    std::vector<DRW_SpatialFilter> spatialFilters;
    std::vector<DRW_RawDxfObject> rawSpatialFilterObjects;
    std::list<DRW_RawDxfObject>rawTableStyles; //full DXF TABLESTYLE carrier
    std::list<DRW_RawDxfObject>rawCellStyleMaps; //full DXF CELLSTYLEMAP carrier
    std::list<DRW_RawDxfObject>rawSortEntsTables; //source-ordered DXF SORT carriers
    // SORTENTSTABLE/TABLESTYLE/CELLSTYLEMAP raw callback copies share a
    // container-lifetime resource budget. CELLSTYLEMAP DXF baseline copies
    // are charged as additional records/groups/bytes; owner-graph and
    // serializer rules remain distinct.
    std::size_t rawSortTableStyleRetainedRecords{0};
    std::size_t rawSortTableStyleRawGroups{0};
    std::size_t rawSortTableStyleRetainedBytes{0};
    bool rawSortTableStyleCaptureFailed{false};
    std::list<DRW_RawDxfObject>rawFields; //full DXF FIELD tag carriers
    std::list<DRW_RawDxfObject>rawFieldLists; //full DXF FIELDLIST tag carriers
    // Aggregate admission for FIELD/FIELDLIST raw DXF companions. The
    // per-import receipt resets independently; these lifetime counters and
    // sticky failure stay with the retained carriers.
    std::size_t rawFieldCarrierRetainedRecords{0};
    std::size_t rawFieldCarrierRawGroups{0};
    std::size_t rawFieldCarrierRetainedBytes{0};
    bool rawFieldCarrierCaptureFailed{false};
    // FIELD/FIELDLIST typed callback admission is separate from the raw
    // carrier copy budget and persists across appended imports.
    std::size_t fieldCarrierTypedRetainedRecords{0};
    std::size_t fieldCarrierTypedItemCount{0};
    std::size_t fieldCarrierTypedRetainedBytes{0};
    bool fieldCarrierTypedCaptureFailed{false};
    // DXF tag companions for the named-resource families whose adapter
    // callbacks also retain typed values. DWG bodies are never stored here.
    std::list<DRW_RawDxfObject>rawNamedResourceObjects;
    // Aggregate admission for SCALE/DICTIONARYVAR/MLINESTYLE/MLEADERSTYLE
    // raw DXF tag companions, independent of import-scoped counters.
    std::size_t rawNamedResourceRetainedRecords{0};
    std::size_t rawNamedResourceRawGroups{0};
    std::size_t rawNamedResourceRetainedBytes{0};
    bool rawNamedResourceCaptureFailed{false};
    // DXF-origin dictionary-with-default and placeholder tags are separate
    // from the four ordinary named-resource classes above because their
    // default-pointer/owner graph has a different closure contract.
    std::list<DRW_RawDxfObject>rawDictionaryWithDefaults;
    std::list<DRW_RawDxfObject>rawPlaceholders;
    // Aggregate admission for the paired raw DXF carriers. These counters
    // persist across imports appended to this container; a prior failed
    // capture must not be cleared by resetting the per-import receipt.
    std::size_t rawDictionaryDefaultRetainedRecords{0};
    std::size_t rawDictionaryDefaultRawGroups{0};
    std::size_t rawDictionaryDefaultRetainedBytes{0};
    bool rawDictionaryDefaultCaptureFailed{false};
    std::list<DRW_ProxyObject>proxyObjects; //typed ACAD_PROXY_OBJECT records
    std::list<DRW_RawDxfObject>rawProxyObjects; //lossless DXF proxy passthrough
    std::size_t proxyObjectRetainedBytes{0};
    bool proxyObjectCaptureFailed{false};
    // Generic OBJECTS callbacks without a typed or explicitly bounded raw
    // adapter route are not retained. Strict conversion must not silently
    // publish a document after observing one of these records.
    bool unmodeledDxfObjectSeen{false};
    // Standalone table dependencies have typed read callbacks, but no
    // converter-owned replay/semantic writer yet. Refuse rather than drop
    // them in either compatible or strict conversion (DXF or native DWG).
    bool standaloneTableContentPresent{false};
    bool standaloneTableGeometryPresent{false};
    bool rawDxfEntityCaptureFailed {false}; //fail closed on incomplete capture
    std::size_t rawDxfEntityRetainedRecords{0};
    std::size_t rawDxfEntityRawGroups{0};
    std::size_t rawDxfEntityRetainedBytes{0};
    std::vector<DRW_RawDxfSection> rawDxfSections; //opaque DXF section passthrough
    // Adapter-owned opaque DXF section copies are bounded independently of
    // the parser's source-text lease and the section parser's per-record cap.
    // Managed ACDSDATA imports charge their immutable replay baseline as a
    // second group/byte owner, not as an additional source callback.
    std::size_t rawDxfSectionRetainedRecords{0};
    std::size_t rawDxfSectionRetainedGroups{0};
    std::size_t rawDxfSectionRetainedBytes{0};
    bool rawDxfSectionCaptureFailed{false};
    std::vector<DRW_Class> dxfClasses; //readback of emitted CLASS metadata
    // Adapter-owned CLASSES callback copies are bounded across this data
    // container's lifetime.
    std::size_t dxfClassRetainedRecords{0};
    std::size_t dxfClassRetainedBytes{0};
    bool dxfClassCaptureFailed{false};
    DRW_DwgClassCoverageReport dwgClassCoverage; //source DWG class-number binding
    std::vector<DRW_DataStorageSection> dataStorageSections; //typed DWG AcDs data
    // Adapter-owned section transfers/copies are independently budgeted from
    // parser admission and the DataStorage payload-retention cap.
    std::size_t dataStorageRetainedSections{0};
    std::size_t dataStorageRetainedBytes{0};
    bool dataStorageCaptureFailed{false};
    // Typed DWG callbacks needed to inspect bounded ACIS history closures.
    // The unsupported-object companions are DWG frame bodies, not DXF groups;
    // they are retained only for correlation/diagnostics, never DXF replay.
    std::vector<DRW_EvaluationGraph> evaluationGraphs;
    std::vector<DRW_RawDxfObject> rawAcdsHistoryObjects;
    dx_acdsHistoryDxfImportReceipt acdsHistoryDxfImport;
    std::size_t evaluationGraphRetainedBytes{0};
    bool evaluationGraphCaptureFailed{false};
    // The BLOCKREPRESENTATION fixed record is also emitted as a file-local
    // custom class in some AC1024 sources. Keep its typed source projection
    // separate from the dynamic-block parameter/action family.
    std::vector<DRW_BlockRepresentationData> blockRepresentationData;
    std::size_t blockRepresentationDataRetainedBytes{0};
    bool blockRepresentationDataCaptureFailed{false};
    std::vector<DRW_AcShHistoryObject> acshHistoryObjects;
    // Adapter accounting for typed AcSh history callbacks. A rejected
    // callback makes export fail closed instead of silently omitting it.
    std::size_t acshHistoryRetainedBytes{0};
    bool acshHistoryCaptureFailed{false};
    std::vector<DRW_UnsupportedObject> acdsHistoryDwgFrames;
    std::size_t acdsHistoryDwgFrameRetainedBytes{0};
    bool acdsHistoryDwgFrameCaptureFailed{false};
    // Standalone DWG annotation-context frames have no qualified DXF replay
    // route. Keep a sticky presence marker so conversion cannot silently drop
    // a typed shell or its opaque companion.
    bool standaloneObjectContextDataPresent{false};
    // Non-DXF ACAD_PROXY_ENTITY callbacks are retained for output planning;
    // unsupported class, payload, and reference profiles still fail closed.
    // DXF-origin proxies continue through their complete raw-carrier route.
    bool dwgProxyEntityPresent{false};
    // Retain dynamic-block callbacks so export can fail closed rather than
    // silently discarding the graph. No dynamic-block DXF writer is qualified.
    std::vector<DRW_DynamicBlockObject> dynamicBlockObjects;
    std::size_t dynamicBlockRetainedBytes{0};
    bool dynamicBlockCaptureFailed{false};
    // Keep complete DXF callback carriers alongside typed dynamic-block
    // objects. These container-lifetime counters are independent of a
    // particular import receipt and fail closed with the typed capture.
    std::vector<DRW_RawDxfObject> rawDynamicBlockObjects;
    std::size_t rawDynamicBlockRetainedRecords{0};
    std::size_t rawDynamicBlockRawGroups{0};
    std::size_t rawDynamicBlockRetainedBytes{0};
    bool rawDynamicBlockCaptureFailed{false};
    std::list<dx_ifaceBlock*>blocks;    //stores a copy of all blocks and the entities in it
    std::list<dx_ifaceImg*>images;      //temporary list to find images for link with DRW_ImageDef. Do not delete it!!
    std::list<dx_ifaceUnderlay*> underlays; //non-owning indexes into BLOCK entity lists

    // IMAGEDEF is delivered after IMAGE entities. Preserve full definitions
    // under their import generation and source handle; a filename is not a
    // complete definition and is not an identity.
    using ImageDefinitionKey = std::pair<std::uint64_t, std::uint32_t>;
    std::map<ImageDefinitionKey, DRW_ImageDef> imageDefinitions;
    std::map<ImageDefinitionKey, DRW_ImageDefinitionReactor> imageDefinitionReactors;
    std::size_t imageDefinitionReactorRetainedRecords{0u};
    std::size_t imageDefinitionReactorRetainedBytes{0u};
    bool imageDefinitionReactorCaptureFailed{false};
    // Callback-owned IMAGEDEF map copies are bounded across this container's
    // lifetime. Filename paths copied into IMAGE entities use the separate
    // typed-entity aggregate counter because they live with those entities.
    std::size_t imageDefinitionRetainedRecords{0};
    std::size_t imageDefinitionRetainedBytes{0};
    static constexpr std::size_t ImageDefinitionAuxiliaryStatusKeyMax =
        100000u;
    // Bounds both invalid-generation and conflicting-key status sets together.
    std::size_t imageDefinitionAuxiliaryStatusKeysRetained{0};
    bool imageDefinitionCaptureFailed{false};
    std::set<ImageDefinitionKey> conflictingImageDefinitions;
    std::set<std::uint64_t> invalidImageDefinitionGenerations;

    // DWG entity callbacks precede OBJECTS callbacks. Keep a bounded index
    // from each source AcDbColor reference to its already-retained entity so
    // the later DBCOLOR callback can restore the inline DXF color appearance.
    // This is callback transport only; it does not qualify the source object
    // graph or strict DWG-to-DXF output.
    using DwgDbColorKey = std::pair<std::uint64_t, std::uint32_t>;
    struct DwgDbColorAppearance {
        std::int32_t rgb{-1};
        std::string displayName;
    };
    std::map<DwgDbColorKey, DwgDbColorAppearance> dwgDbColors;
    std::map<DwgDbColorKey, DRW_DbColor> dwgDbColorObjects;
    // DXF imports retain typed DBCOLOR callbacks separately from the DWG
    // appearance/EED capture above. The raw DXF record remains the emitted
    // source; this generation-scoped map supplies typed identity and graph
    // roles for preflight only.
    std::map<DwgDbColorKey, DRW_DbColor> dxfDbColorObjects;
    std::size_t dxfDbColorObjectRetainedRecords{0u};
    std::size_t dxfDbColorObjectRetainedBytes{0u};
    bool dxfDbColorCaptureFailed{false};
    // DXF DBCOLOR has both a typed graph view and an exact raw carrier. The
    // latter is required for same-version replay so unmodeled groups survive.
    std::map<DwgDbColorKey, DRW_RawDxfObject> dxfDbColorRawObjects;
    std::map<DwgDbColorKey, DRW_RawDxfObject> m_dxfDbColorRawBaselines;
    std::size_t dxfDbColorRawRetainedRecords{0u};
    std::size_t dxfDbColorRawRetainedGroups{0u};
    std::size_t dxfDbColorRawRetainedBytes{0u};
    bool dxfDbColorRawCaptureFailed{false};
    bool hasUnchangedDxfDbColorRawObjects() const noexcept;
    struct DwgDbColorEedSource {
        DRW::Version version{DRW::UNKNOWNV};
        std::vector<DRW_TableEntry::PendingHandleRef> appIds;
        std::vector<DRW_TableEntry::PendingHandleRef> layers;
    private:
        friend class dx_iface;
        // Resolved typed callback as delivered; immutable even if caller
        // later edits the live DBCOLOR model. Never expose the pointer:
        // const DRW_TableEntry still contains mutable variant pointees.
        std::shared_ptr<const DRW_DbColor> typedBaseline;
    };
    const std::map<DwgDbColorKey, DwgDbColorEedSource>&
    dwgDbColorEedSourceRecords() const noexcept {
        return dwgDbColorEedSources;
    }
    std::size_t dwgDbColorEedSourceBytes() const noexcept {
        return dwgDbColorEedRetainedBytes;
    }
    bool dwgDbColorEedSourceCaptureFailed() const noexcept {
        return dwgDbColorEedCaptureFailed;
    }
    std::multimap<DwgDbColorKey, DRW_Entity*> dwgDbColorEntityReferences;
    std::size_t dwgDbColorRetainedRecords{0u};
    std::size_t dwgDbColorRetainedBytes{0u};
    std::size_t dwgDbColorObjectRetainedRecords{0u};
    std::size_t dwgDbColorObjectRetainedBytes{0u};
    std::size_t dwgDbColorReferenceRetainedRecords{0u};
    std::size_t dwgDbColorReferenceRetainedBytes{0u};
    bool dwgDbColorCaptureFailed{false};

    bool hasCompleteDwgDbColorTypedCapture() const noexcept {
        if (dwgDbColorCaptureFailed
            || dwgDbColors.size() != dwgDbColorObjects.size())
            return false;
        for (const auto& color : dwgDbColors) {
            if (dwgDbColorObjects.find(color.first)
                == dwgDbColorObjects.end())
                return false;
        }
        return true;
    }

    bool hasCompleteDwgDbColorAppearanceBindings() const noexcept {
        if (dwgDbColorCaptureFailed)
            return false;
        for (const auto& reference : dwgDbColorEntityReferences) {
            if (dwgDbColors.find(reference.first) == dwgDbColors.end())
                return false;
        }
        return true;
    }

    using UnderlayDefinitionKey = std::pair<std::uint64_t, std::uint32_t>;
    std::map<UnderlayDefinitionKey, DRW_UnderlayDefinition>
        underlayDefinitions;
    std::set<UnderlayDefinitionKey> conflictingUnderlayDefinitions;
    std::size_t underlayDefinitionRetainedRecords{0};
    std::size_t underlayDefinitionRetainedBytes{0};
    bool underlayDefinitionCaptureFailed{false};

    bool retainImageDefinition(std::uint64_t generation,
                               const DRW_ImageDef& definition) {
        if (definition.handle == 0 || definition.handle == DRW::NoHandle) {
            if (invalidImageDefinitionGenerations.find(generation)
                == invalidImageDefinitionGenerations.end()) {
                if (!admitImageDefinitionAuxiliaryStatusKey())
                    return false;
                invalidImageDefinitionGenerations.insert(generation);
                ++imageDefinitionAuxiliaryStatusKeysRetained;
            }
            return false;
        }
        const ImageDefinitionKey key{generation, definition.handle};
        const auto inserted = imageDefinitions.emplace(key, definition);
        if (!inserted.second) {
            if (conflictingImageDefinitions.find(key)
                == conflictingImageDefinitions.end()) {
                if (!admitImageDefinitionAuxiliaryStatusKey())
                    return false;
                conflictingImageDefinitions.insert(key);
                ++imageDefinitionAuxiliaryStatusKeysRetained;
            }
            return false;
        }
        return true;
    }

    bool admitImageDefinitionAuxiliaryStatusKey() {
        const std::size_t conflicting = conflictingImageDefinitions.size();
        const std::size_t invalid = invalidImageDefinitionGenerations.size();
        if (conflicting > ImageDefinitionAuxiliaryStatusKeyMax
            || invalid > ImageDefinitionAuxiliaryStatusKeyMax - conflicting) {
            imageDefinitionCaptureFailed = true;
            return false;
        }
        const std::size_t actualCount = conflicting + invalid;
        if (imageDefinitionAuxiliaryStatusKeysRetained < actualCount)
            imageDefinitionAuxiliaryStatusKeysRetained = actualCount;
        if (imageDefinitionAuxiliaryStatusKeysRetained
            >= ImageDefinitionAuxiliaryStatusKeyMax) {
            imageDefinitionCaptureFailed = true;
            return false;
        }
        return true;
    }

    const DRW_ImageDef* findImageDefinition(std::uint64_t generation,
                                            std::uint32_t sourceHandle) const {
        const ImageDefinitionKey key{generation, sourceHandle};
        if (conflictingImageDefinitions.find(key)
            != conflictingImageDefinitions.end())
            return nullptr;
        const auto found = imageDefinitions.find(key);
        return found == imageDefinitions.end() ? nullptr : &found->second;
    }

    dx_ifaceBlock* mBlock;              //container to store model entities

    // True only while the entire typed/raw style set still belongs to one
    // successful, versioned import. Authored/mixed/reused containers fail
    // closed; this does not gate the existing DXF raw-replay path.
    bool hasSingleSuccessfulVisualStyleImport() const noexcept {
        const dx_visualStyleImportReceipt& receipt = visualStyleImport;
        if (!receipt.successful || receipt.captureFailed
            || receipt.resourceLimitExceeded || rawVisualStyleCaptureFailed
            || receipt.typedCaptureFailed
            || receipt.typedResourceLimitExceeded
            || visualStyleTypedCaptureFailed
            || receipt.generation != 1
            || receipt.visualStyleBegin != 0 || receipt.rawVisualStyleBegin != 0
            || receipt.visualStyleEnd != visualStyles.size()
            || receipt.rawVisualStyleEnd != rawVisualStyleObjects.size()
            || receipt.visualStyleBegin > receipt.visualStyleEnd
            || receipt.typedRetainedRecords
                != receipt.visualStyleEnd - receipt.visualStyleBegin
            || receipt.typedRetainedRecords
                != visualStyleTypedRetainedRecords
            || receipt.typedRetainedBytes
                != visualStyleTypedRetainedBytes
            || receipt.typedRetainedRecords
                > kMaxVisualStyleTypedRetainedRecords
            || receipt.typedRetainedBytes
                > kMaxVisualStyleTypedRetainedBytes
            || visualStyleTypedRetainedRecords
                > kMaxVisualStyleTypedRetainedRecords
            || visualStyleTypedRetainedBytes
                > kMaxVisualStyleTypedRetainedBytes
            || receipt.visualStyleEnd == 0
            || receipt.sourceVersion == DRW::UNKNOWNV
            || sourceFormat != receipt.sourceFormat
            || sourceVersion != receipt.sourceVersion)
            return false;

        if (receipt.sourceFormat == dx_source_format::DXF) {
            return dxfReadOutcome.attempted && dxfReadOutcome.readReturned
                && dxfReadOutcome.operationSucceeded
                && dxfReadOutcome.sourceVersion == receipt.sourceVersion
                && receipt.rawVisualStyleEnd - receipt.rawVisualStyleBegin
                    == receipt.visualStyleEnd - receipt.visualStyleBegin;
        }
        if (receipt.sourceFormat == dx_source_format::DWG) {
            return dwgReadOutcome.attempted && dwgReadOutcome.operationSucceeded
                && dwgReadOutcome.sourceVersion == receipt.sourceVersion
                && receipt.rawVisualStyleEnd == receipt.rawVisualStyleBegin;
        }
        return false;
    }

    static constexpr std::size_t kMaxVisualStyleTypedRetainedRecords =
        100000u;
    // Keep the adapter header independent of src/intern's parser-limit header.
    static constexpr std::size_t kMaxVisualStyleTypedRetainedBytes =
        64u * 1024u * 1024u;

    // Structural source-capture gate for the first DWG-origin VISUALSTYLE
    // serializer profile. This verifies one successful AC1032 import and the
    // complete 58-operation / 8-CMC R2013b body. It does not prove that body
    // values remain unedited, map to DXF tags, or satisfy the separate CMC
    // output policy; those are serializer-admission checks.
    bool hasCompleteAc1032VisualStyleSourceProfile() const noexcept {
        if (!hasSingleSuccessfulVisualStyleImport()
            || visualStyleImport.sourceFormat != dx_source_format::DWG
            || visualStyleImport.sourceVersion != DRW::AC1032
            || visualStyles.empty() || !rawVisualStyleObjects.empty())
            return false;

        for (const DRW_VisualStyle& style : visualStyles) {
            const DRW_VisualStyleBody& body = style.m_body;
            const DRW_VisualStyleEncoding& encoding = body.m_encoding;
            if (!style.m_bodyDecoded || !body.hasR2013bExpansion
                || encoding.companionCount
                    != DRW_VisualStyleEncoding::kPropertyCount
                || encoding.colorCount != DRW_VisualStyleEncoding::kColorCount
                || !encoding.hasSourceIsolines
                || encoding.sourceIsolines < 0
                || encoding.sourceIsolines > DRW_VisualStyleBody::kMaxEdgeIsolines
                || body.edgeIsolines != encoding.sourceIsolines
                || body.extLightingModel < 0
                || body.extLightingModel > 0xFFFF)
                return false;

            for (const DRW_VisualStyleColor& color : encoding.colors) {
                if (!color.present || !color.modern)
                    return false;
            }
        }
        return true;
    }

    // Structural gate for the physical AC1024 typed-to-DXF profile. The
    // serializer maps the 28 captured property companions and five CMC roles
    // only when common metadata is representable by the same-version DXF
    // carrier: each style is owned/reacted by the ACAD_VISUALSTYLE dictionary,
    // with no EED, extension-dictionary target, or data-storage payload.
    bool hasCompleteAc1024VisualStyleSourceProfile() const noexcept {
        if (!hasSingleSuccessfulVisualStyleImport()
            || visualStyleImport.sourceFormat != dx_source_format::DWG
            || visualStyleImport.sourceVersion != DRW::AC1024
            || visualStyles.empty() || !rawVisualStyleObjects.empty())
            return false;

        for (const DRW_VisualStyle& style : visualStyles) {
            const DRW_VisualStyleBody& body = style.m_body;
            const DRW_VisualStyleEncoding& encoding = body.m_encoding;
            if (!style.m_bodyDecoded || body.hasR2013bExpansion
                || encoding.companionCount != 28u
                || encoding.colorCount != 5u
                || !encoding.hasSourceIsolines
                || encoding.sourceIsolines < 0
                || encoding.sourceIsolines > DRW_VisualStyleBody::kMaxEdgeIsolines
                || body.edgeIsolines != encoding.sourceIsolines
                || body.extLightingModel < 0
                || body.extLightingModel > 0xFFFF
                || style.handle == 0u || style.handle == DRW::NoHandle
                || style.parentHandle == 0u
                || style.parentHandle == DRW::NoHandle
                || style.reactorCount() != 1u
                || style.reactorHandles.size() != 1u
                || style.reactorHandles.front() != style.parentHandle
                // DWG's xDictFlag is inverted: 1 means no extension
                // dictionary handle follows the reactor list.
                || ((style.xDictHandle == 0u)
                    != (style.extensionDictionaryFlag() == 1u))
                || style.hasDataStorageBinaryData()
                || !style.extData.empty() || !style.appData.empty()
                || !style.pendingAppIdResolutions.empty()
                || !style.pendingLayerRefResolutions.empty())
                return false;

            // Admit only a source-matched, single-XRECORD extension graph.
            if (style.xDictHandle == 0u) {
                if (style.extensionDictionaryFlag() != 1u)
                    return false;
            } else {
                if (style.extensionDictionaryFlag() != 0u)
                    return false;
                const DRW_Dictionary* extension = nullptr;
                std::size_t extensionMatches = 0u;
                for (const DRW_Dictionary& candidate : dictionaries) {
                    if (candidate.handle != style.xDictHandle)
                        continue;
                    extension = &candidate;
                    ++extensionMatches;
                }
                if (extensionMatches != 1u || extension == nullptr
                    || extension->parentHandle != style.handle
                    || extension->hardOwner != 1
                    || extension->cloning != 1
                    || extension->xDictHandle != 0u
                    || extension->reactorCount() != 0u
                    || !extension->reactorHandles.empty()
                    || !extension->hasCompleteDwgEntries()
                    || extension->m_entries.size() != 1u
                    || extension->m_entries.front().m_name
                        != "ACAD_XREC_ROUNDTRIP"
                    || extension->m_entries.front().m_handle == 0u
                    || extension->m_entries.front().m_handle == DRW::NoHandle
                    || !extension->extData.empty()
                    || !extension->appData.empty())
                    return false;

                const std::uint32_t recordHandle =
                    extension->m_entries.front().m_handle;
                const DRW_XRecord* record = nullptr;
                std::size_t recordMatches = 0u;
                for (const DRW_XRecord& candidate : xRecords) {
                    if (candidate.handle != recordHandle)
                        continue;
                    record = &candidate;
                    ++recordMatches;
                }
                if (recordMatches != 1u || record == nullptr
                    || record->parentHandle != extension->handle
                    || record->m_cloning != 1
                    || record->xDictHandle != 0u
                    || record->reactorCount() != 1u
                    || record->reactorHandles.size() != 1u
                    || record->reactorHandles.front() != extension->handle
                    || !record->m_handleValues.empty()
                    || !record->extData.empty() || !record->appData.empty()
                    || record->m_dataEntries.size() != 126u
                    || record->m_rawDataValid)
                    return false;

                const StandardDwgFrameKey dictionaryKey{
                    importGeneration, extension->handle};
                const StandardDwgFrameKey recordKey{
                    importGeneration, record->handle};
                const auto dictionaryFrame = m_standardDwgObjectFrames.find(
                    dictionaryKey);
                const auto recordFrame = m_standardDwgObjectFrames.find(
                    recordKey);
                if (dictionaryFrame == m_standardDwgObjectFrames.end()
                    || recordFrame == m_standardDwgObjectFrames.end()
                    || dictionaryFrame->second.generation != importGeneration
                    || recordFrame->second.generation != importGeneration
                    || !dictionaryFrame->second.payloadMatched
                    || !recordFrame->second.payloadMatched
                    || dictionaryFrame->second.raw.m_objectType
                        != DRW_Dictionary::kDwgFixedType
                    || recordFrame->second.raw.m_objectType
                        != 79u)
                    return false;
            }

            for (std::size_t index = 0u; index < encoding.colorCount; ++index) {
                const DRW_VisualStyleColor& color = encoding.colors[index];
                const std::uint8_t method =
                    static_cast<std::uint8_t>(color.rawRgb >> 24u);
                // Physical AC1024 style 0xA3 carries C2787878 in CMC role 4;
                // its emitted group 424 is checked against LibreDWG output.
                if (!color.present || !color.modern || color.rawIndex != 0u
                    || color.flags != 0u || !color.name.empty()
                    || !color.bookName.empty()
                    || (method != 0xC2u && method != 0xC3u
                        && method != 0xC8u)
                    || (method == 0xC2u
                        && color.rawRgb != 0xC2FFFFFFu
                        && color.rawRgb != 0xC2787878u
                        && color.rawRgb != 0xC2808080u))
                    return false;
                if ((method == 0xC2u && color.normalizedIndex != 256)
                    || (method == 0xC3u
                        && color.normalizedIndex
                            != static_cast<int>(color.rawRgb & 0xFFu))
                    || (method == 0xC8u && color.normalizedIndex != 256))
                    return false;
            }
            for (std::size_t index = encoding.colorCount;
                 index < encoding.colors.size(); ++index)
                if (encoding.colors[index].present)
                    return false;
        }
        return true;
    }
