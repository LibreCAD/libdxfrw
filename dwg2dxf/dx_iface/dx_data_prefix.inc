namespace WholeSourceV2 { struct Source; }

// CLI-owned metadata prefixes. Full physical declaration bytes remain in the
// delivered headerC capsule; a prefix is never a complete declaration identity.
struct dx_dxfTextPrefix {
    std::array<char, 64> bytes{};
    std::size_t length{0};
    std::size_t sourceBytes{0};
    bool truncated{false};
};

enum class dx_dxfCodePageKind : std::uint8_t {
    Unspecified, Canonical, ExactAlias, CompatibilityAlias, Unavailable, Unknown
};

// Source-text admission is independent of owner resolution, target transport
// and whole-drawing completeness. Only the CLI opts in by default.
enum class dx_dxfSourceTextPolicy : std::uint8_t { Compatible, RequireValidSource };
// The generic writer replays only explicitly acknowledged, same-profile,
// complete primitive streams. Unsupported caches keep the compatibility
// drop behavior; strict complete conversions fail before publication.
enum class dx_dxfProxyGraphicsPolicy : std::uint8_t {
    Compatible,
    FailIfNotPreserved
};
// Read-result completeness is independent of owner closure. Legacy preserves
// the existing coupling to requireResolvedOwners; explicit partial mode may
// waive only semantic read completeness after bounded frame finalization.
enum class dx_dwgReadCompletenessPolicy : std::uint8_t {
    Legacy,
    RequireComplete,
    AllowPartial
};
enum class dx_dxfSourceTextStatus : std::uint8_t {
    NotChecked, NotApplicable, Admitted, ImportNotSuccessful,
    EvidenceUnavailable, ObservedIssues, UnsupportedProfile, UnknownRevision
};
struct dx_dxfSourceTextAdmission {
    dx_dxfSourceTextStatus status{dx_dxfSourceTextStatus::NotChecked};
    std::uint32_t issueMask{0};
    bool admitted() const noexcept {
        return status == dx_dxfSourceTextStatus::Admitted
            || status == dx_dxfSourceTextStatus::NotApplicable;
    }
};

// One DXF import attempt, not a charset/support or export-completeness verdict.
// Final HEADER metadata describes only the last delivered header; cumulative
// observations preserve earlier semantic decode events independently.
struct dx_dxfReadOutcome {
    bool attempted{false};
    bool readReturned{false};
    bool readThrew{false};
    bool operationSucceeded{false};
    DRW::Version sourceVersion{DRW::UNKNOWNV}; // accepted, not raw HEADER spelling
    DRW::Version codecVersion{DRW::UNKNOWNV}; // distinct compatibility channel
    DRW::error error{DRW::BAD_NONE};
    DRW_DxfTextReadObservations observations;
    bool headerDelivered{false};
    bool hasCodePageDeclaration{false};
    dx_dxfCodePageKind finalDeclarationKind{dx_dxfCodePageKind::Unspecified};
    dx_dxfTextPrefix finalDeclaration;
    // Classifier's compatibility selection, not an actual per-field decoder.
    // Absent declarations leave this empty; modern DXF can ignore it entirely.
    dx_dxfTextPrefix finalDeclarationSelection;
    dx_dxfTextPrefix finalNormalizedCodePage;
    // Read diagnostics contain only fixed implementation strings and at most
    // 16 secondary rows (no source names/payloads). Copying can still allocate;
    // failure is explicit and never changes the read Boolean/original throw.
    bool diagnosticAvailable{false};
    bool diagnosticCaptureFailed{false};
    DRW_OperationDiagnostic diagnostic;
    // Request exists even if setup fails before read entry. Applied policy is
    // observations.codePagePolicy and is meaningful with the read status.
    DRW::DxfCodePagePolicy requestedCodePagePolicy{DRW::DxfCodePagePolicy::Compatible};
};

// Immutable parse-time model for a DXF XRECORD carrying compatibility-only
// payload codes (AC1021+ 1070/1071 or the exact LayerStates 370 profile). This
// is an adapter replay witness, not a claim that those codes are generally
// valid in standard DXF XRECORD syntax.
struct dx_dxfXRecordCompatibilitySource {
    std::uint64_t generation{0u};
    DRW_XRecord model;
};

// Read result and observations have separate meanings. This envelope belongs
// to one CLI import, not a support claim or an output-completeness verdict.
struct dx_dwgReadOutcome {
    bool attempted{false};
    bool operationSucceeded{false};
    DRW::Version sourceVersion{DRW::UNKNOWNV};
    DRW::error error{DRW::BAD_NONE};
    std::uint16_t sourceCodePageId{0};
    bool sourceCodePageFieldPresent{false};
    bool sourceCodePageRecognized{false};
    DwgReadObservations observations;
    // Receipt callbacks precede some companion callbacks and final ledger
    // marking. These are observed deliveries, not unique terminal counts.
    std::array<std::size_t, 4> observedReceiptCarriers{};
    std::size_t opaqueViewCallbacks{0};
    // Exact source callback bodies copied by the adapter. This closes only
    // reader-side retention; it is not proof that a DXF writer emitted them.
    std::size_t opaqueSourceFramesCaptured{0};
    // Incremented only by a source-bound writer proof for the callback frame.
    std::size_t opaqueFramesOutputQualified{0};
    bool opaqueSourceCaptureFailed{false};
    // Legacy correlation count for specialized ACDS history diagnostics.
    std::size_t opaqueFramesRetainedByAdapter{0};
    // Standard-object bytes and source receipts use a separate staging lane.
    // A successful exact raw-body capture contributes to source retention;
    // typed/output matching remains separate and does not itself qualify DXF.
    std::size_t standardObjectFramesCaptured{0};
    std::size_t standardObjectSourceReceiptsMatched{0};
    bool standardObjectCaptureFailed{false};
    // Reparse/callback equality only, never serializer or semantic evidence.
    std::size_t standardObjectTypedPayloadsMatched{0};
    std::size_t standardObjectOpaquePayloadsMatched{0};
    bool standardObjectPayloadValidationFailed{false};
    bool callbackCountsSaturated{false};
    // Optional debug-only observation of the first selected AC1024 LINE.
    // This is source-edge evidence, not an output or completeness claim.
    bool firstLineLayerSourceSelected{false};
    bool firstLineLayerSourceVerified{false};

    bool hasUnsupportedSourceCodePage() const noexcept {
        return sourceCodePageFieldPresent && !sourceCodePageRecognized
            && sourceCodePageId != 0 && sourceCodePageId != 0x00ffu;
    }
};

//class to store image data and path from DRW_ImageDef
class dx_ifaceImg : public DRW_Image {
public:
    dx_ifaceImg(){}
    dx_ifaceImg(const DRW_Image& p):DRW_Image(p){}
    ~dx_ifaceImg(){}
    std::string path; //stores the image path
    // Prevent a later read into a reused dx_data from binding this image to
    // an identically numbered definition from an earlier source file.
    std::uint64_t sourceImportGeneration{0};
    // Bytes charged when linkImage copies the delayed IMAGEDEF path into this
    // retained entity; the path is populated after addImage returns.
    std::size_t retainedPathBytes{0};
};

// Keeps a typed underlay entity's definition identity tied to the source read
// that delivered it. The source definition callback arrives later in OBJECTS.
class dx_ifaceUnderlay : public DRW_Underlay {
public:
    dx_ifaceUnderlay() = default;
    dx_ifaceUnderlay(const DRW_Underlay& source) : DRW_Underlay(source) {}
    std::uint64_t sourceImportGeneration{0};
    bool sourceDwgPdfRotationRadians{false};
    DRW::Version sourceDwgPdfVersion{DRW::UNKNOWNV};
};

// Private to the converter: LIGHT's DWG angles are radians while DXF's
// group 50/51 values are degrees. Bind the unit convention to each retained
// record, including when drawings from multiple imports are combined.
class dx_dwgLightImport {
    friend class dx_iface;
    friend class DxIfaceLightAngleTestAccess;
    std::uint64_t generation{0};
    DRW::Version version{DRW::UNKNOWNV};
    DRW::Version sealedVersion{DRW::UNKNOWNV};
    bool accepted{false};
};
class dx_ifaceDwgLight final : public DRW_Light {
    friend class dx_iface;
    friend class DxIfaceLightAngleTestAccess;
    std::shared_ptr<dx_dwgLightImport> source;
    std::weak_ptr<dx_dwgLightImport> capturedSource;
    std::uint64_t sourceGeneration{0};
public:
    explicit dx_ifaceDwgLight(const DRW_Light& value) : DRW_Light(value) {}
};

// Converter-only provenance travels with the retained dimension, so removing
// or replacing a block entity cannot leave a dangling pointer-key association.
class dx_dwgDimensionImport {
    friend class dx_iface;
    friend class DxIfaceDimensionAngleTestAccess;
    std::uint64_t generation{0};
    DRW::Version version{DRW::UNKNOWNV};
    DRW::Version sealedVersion{DRW::UNKNOWNV};
    bool accepted{false};
};
class dx_ifaceDwgDimensionOrigin {
    friend class dx_iface;
    friend class DxIfaceDimensionAngleTestAccess;
    std::shared_ptr<dx_dwgDimensionImport> source;
    std::weak_ptr<dx_dwgDimensionImport> capturedSource;
    std::uint64_t sourceGeneration{0};
public:
    virtual ~dx_ifaceDwgDimensionOrigin() = default;
};
template<class Dimension>
class dx_ifaceDwgDimension final : public Dimension, public dx_ifaceDwgDimensionOrigin {
public:
    explicit dx_ifaceDwgDimension(const DRW_Dimension& value) : Dimension(value) {}
    dx_ifaceDwgDimension(const dx_ifaceDwgDimension& value)
        : Dimension(static_cast<const DRW_Dimension&>(value)),
          dx_ifaceDwgDimensionOrigin(value) {}
};

struct dx_ifaceRawEntityEvent {
    std::size_t typedEntityIndex {0};
    DRW_RawDxfObject record;
};

//container class to store entites.
class dx_ifaceBlock : public DRW_Block {
public:
    dx_ifaceBlock(){}
    dx_ifaceBlock(const DRW_Block& p):DRW_Block(p){}
    ~dx_ifaceBlock(){
        for (std::list<DRW_Entity*>::const_iterator it=ent.begin(); it!=ent.end(); ++it)
            delete *it;
    }
    std::list<DRW_Entity*>ent; //stores the entities list
    DRW_Block endBlockData;
    bool hasEndBlockData{false};
    // Keep opaque entity callbacks interleaved with typed callbacks. The index
    // names the number of typed records already delivered when the raw record
    // arrived, preserving physical record order during same-version replay.
    std::vector<dx_ifaceRawEntityEvent> rawEntities;
};

enum class dx_source_format : std::uint8_t {
    Unknown,
    DXF,
    DWG
};

// Source-wire observation only. A missing R13/R14 plain-DICTIONARY field is
// not the same thing as an explicitly stored cloning value of zero.
enum class dx_dwgDictionaryCloningPresence : std::uint8_t {
    Unknown, Absent, Present
};
struct dx_dwgDictionaryCloningSource {
    dx_dwgDictionaryCloningPresence presence{
        dx_dwgDictionaryCloningPresence::Unknown};
    DRW::Version version{DRW::UNKNOWNV};
    std::optional<int> sourceValue;
    bool currentValueMatchesBaseline{false};
};

// Converter-private source families. These are callback/model identities,
// never binary DWG type numbers or output/support qualification.
enum class dx_tableResourceFamily : std::uint8_t {
    TextStyle, LineType, TableStyle, CellStyleMap, Field, DataLink,
    BlockRecord, AppId, Layer, Dictionary, XRecord, AttributeDefinition,
    Entity, Table, TableContent, TableGeometry, Layout, View, Ucs
};

enum class dx_tableResourceRole : std::uint8_t {
    Self, Owner, Reactor, ExtensionDictionary, TextStyle, LineType,
    LocalStyleDefinition, XdataObjectId, AppIdName, LayerName, Unknown,
    TextStyleName, LTypeTextStyle, LTypeShapeStyle,
    FieldChild, FieldObject, FieldValueObject, DataLinkCustomTarget, DataLinkHardOwner,
    DictionarySoftOwner, DictionaryHardOwner, XRecordHandle, XRecordSoftPointer,
    XRecordHardPointer, XRecordSoftOwner, XRecordHardOwner, BlockInsert, BlockLayout,
    LineTypeName, LayerMaterial, LayerPlotStyle,
    TableStyle, TableGeometryBlock, TableCellBlock, TableCellField,
    TableCellAttributeDefinition, TableValueObject, BlockName, Material, PlotStyle, VisualStyle, LayoutName, DictionaryDefault,
    LayoutBlockRecord,LayoutViewport,LayoutNamedUcs,LayoutBaseUcs,LayoutShadePlot,PlotViewName,ViewBackground,ViewLiveSection,ViewSun,ViewportFrozenLayer,ViewportClip,ViewportShade
};
struct dx_tableResourceReference {
    dx_tableResourceRole kind;
    std::size_t groupIndex;
    int code;
    std::uint32_t value;
};

// Binds the visual-style records appended during one successful import to
// that import's source profile. This is provenance only: it does not certify
// the decoded payload or make an unsupported profile writable.
struct dx_visualStyleImportReceipt {
    std::uint64_t generation{0};
    dx_source_format sourceFormat{dx_source_format::Unknown};
    DRW::Version sourceVersion{DRW::UNKNOWNV};
    std::size_t visualStyleBegin{0};
    std::size_t visualStyleEnd{0};
    std::size_t rawVisualStyleBegin{0};
    std::size_t rawVisualStyleEnd{0};
    std::size_t rawGroupCount{0};
    std::size_t rawRetainedBytes{0};
    std::size_t typedRetainedRecords{0};
    std::size_t typedRetainedBytes{0};
    bool typedResourceLimitExceeded{false};
    bool typedCaptureFailed{false};
    bool resourceLimitExceeded{false};
    bool captureFailed{false};
    bool successful{false};
};

struct dx_importedRecordRange {
    std::size_t begin{0};
    std::size_t end{0};
};

// Binds FIELD/FIELDLIST typed callbacks to their raw DXF tag carriers from
// one import. This receipt proves only record identity/owner pairing, not
// reference closure, wire semantics, or serializer readiness.
struct dx_fieldCarrierImportReceipt {
    std::uint64_t generation{0};
    dx_source_format sourceFormat{dx_source_format::Unknown};
    DRW::Version sourceVersion{DRW::UNKNOWNV};
    dx_importedRecordRange fieldRange;
    dx_importedRecordRange fieldListRange;
    dx_importedRecordRange rawFieldRange;
    dx_importedRecordRange rawFieldListRange;
    std::size_t typedCallbacks{0};
    std::size_t typedItemCount{0};
    std::size_t typedRetainedBytes{0};
    bool typedResourceLimitExceeded{false};
    bool typedCaptureFailed{false};
    std::size_t rawCallbacks{0};
    std::size_t rawGroupCount{0};
    std::size_t retainedBytes{0};
    bool resourceLimitExceeded{false};
    bool captureFailed{false};
    bool successful{false};
};

// Binds associative DXF callback pairs and retained payloads to one import
// generation. Capture completeness is distinct from serializer qualification.
struct dx_associativeDxfImportReceipt {
    std::uint64_t generation{0};
    dx_source_format sourceFormat{dx_source_format::Unknown};
    DRW::Version sourceVersion{DRW::UNKNOWNV};
    dx_importedRecordRange typedRange;
    dx_importedRecordRange rawRange;
    dx_importedRecordRange dictionaryRange;
    bool namedObjectDictionaryCallbackSeen{false};
    bool namedObjectDictionaryCallbackAmbiguous{false};
    std::size_t typedCallbacks{0};
    std::size_t rawCallbacks{0};
    std::size_t rawGroupCount{0};
    // Count of generic DXF handle-code positions in retained raw groups.
    // Associative class grammar has not established their field meaning, so
    // these remain unclassified and are never treated as graph edges.
    std::size_t unclassifiedHandleCodeGroups{0};
    // Number of associative records whose owner chain was proven to reach the
    // position-identified NOD through retained DICTIONARY/associative nodes.
    // This does not prove class-specific reachability or reference closure.
    std::size_t rootedOwnerChains{0};
    std::size_t retainedBytes{0};
    std::size_t retainedRecords{0};
    std::size_t qualifiedRecords{0};
    bool resourceLimitExceeded{false};
    bool captureFailed{false};
    bool captureComplete{false};
    bool handleCodeScanComplete{false};
    bool ownerChainScanComplete{false};
    bool successful{false};
};

// Binds typed DWG associative callbacks to one import attempt. This records
// bounded source-model retention only; graph closure and DXF output admission
// remain separate gates.
struct dx_associativeDwgImportReceipt {
    std::uint64_t generation{0};
    DRW::Version sourceVersion{DRW::UNKNOWNV};
    dx_importedRecordRange typedRange;
    std::size_t typedCallbacks{0};
    std::size_t retainedBytes{0};
    std::size_t dimensionDependencyBodies{0};
    std::size_t bodyDependencyEdges{0};
    std::size_t dependencyGroupEdges{0};
    std::size_t groupNetworkEdges{0};
    std::size_t constraintGroupRecords{0};
    std::size_t constraintGroupActionListsParsed{0};
    std::size_t constraintGroupActionReferences{0};
    std::size_t constraintGroupActionTargetsVerified{0};
    bool constraintGroupActionLimitExceeded{false};
    bool constraintGroupActionClosureComplete{false};
    std::size_t constraintGroupNodeRecords{0};
    std::size_t constraintGroupNodeConnectionReferences{0};
    std::size_t constraintGroupNodeConnectionTargetsVerified{0};
    std::size_t constraintGroupNodeUndirectedEdgesVerified{0};
    std::size_t constraintGroupRigidSetMemberReferences{0};
    std::size_t constraintGroupRigidSetMembersVerified{0};
    std::size_t constraintGroupRigidSetOwnershipEdgesVerified{0};
    bool constraintGroupNodeLimitExceeded{false};
    bool constraintGroupNodeGraphClosureComplete{false};
    std::size_t constraintGroupGeometryDependencyReferences{0};
    std::size_t constraintGroupGeometryDependencyTargetsVerified{0};
    std::size_t constraintGroupGeometryDependencyActionEdgesVerified{0};
    std::size_t constraintGroupDependentOnObjectReferences{0};
    std::size_t constraintGroupDependentOnObjectTargetsVerified{0};
    std::size_t constraintGroupDependentOnObjectOwnerRoutesVerified{0};
    std::size_t constraintGroupDependentOnObjectReactorBacklinksVerified{0};
    std::size_t constraintGroupReadDependencyReferences{0};
    std::size_t constraintGroupNodeHandleReferences{0};
    std::size_t constraintGroupDependencyLinkReferences{0};
    std::size_t constraintGroupDependencyLinkTargetsVerified{0};
    std::size_t constraintGroupDependencyLinkActionEdgesVerified{0};
    std::size_t constraintGroupDependencyLinkReciprocalEdgesVerified{0};
    std::size_t constraintGroupDependencyLinkEntityTargetsVerified{0};
    std::size_t constraintGroupDependencyLinkEntityOwnerRoutesVerified{0};
    std::size_t constraintGroupDependencyLinkEntityReactorBacklinksVerified{0};
    std::size_t constraintGroupNestedReadOwnerEdgesVerified{0};
    bool constraintGroupGeometryDependencyLimitExceeded{false};
    bool constraintGroupGeometryDependencyClosureComplete{false};
    std::size_t associativeNetworkRecords{0};
    std::size_t associativeNetworkActionListsParsed{0};
    std::size_t associativeNetworkActionReferences{0};
    std::size_t associativeNetworkActionTargetsVerified{0};
    std::size_t associativeNetworkParentEdgesVerified{0};
    std::size_t associativeNetworkRootRecords{0};
    std::size_t associativeNetworkDictionaryEntryReferences{0};
    std::size_t associativeNetworkDictionaryEntriesVerified{0};
    std::size_t associativeNetworkDictionaryOwnerChainReferences{0};
    std::size_t associativeNetworkDictionaryOwnerEdgesVerified{0};
    std::size_t associativeNetworkDictionaryNodAnchorsVerified{0};
    std::size_t associativeNetworkDictionaryBlockRecordAnchorsVerified{0};
    bool associativeNetworkActionLimitExceeded{false};
    bool associativeNetworkDictionaryOwnerChainLimitExceeded{false};
    bool associativeNetworkActionClosureComplete{false};
    bool associativeNetworkDictionaryEntryClosureComplete{false};
    bool associativeNetworkDictionaryOwnerChainsComplete{false};
    bool associativeNetworkParentChainsComplete{false};
    std::size_t associativeActionRecords{0};
    std::size_t associativeActionBodyReferences{0};
    std::size_t associativeActionDependencyReferences{0};
    std::size_t associativeActionOwnedParamReferences{0};
    bool associativeActionReferenceLimitExceeded{false};
    bool associativeActionEmptyReferenceProfileComplete{false};
    std::size_t associativeValueDependencyRecords{0};
    std::size_t associativeValueDependencyReferences{0};
    std::size_t associativeValueDependencyTargetsVerified{0};
    std::size_t associativeValueDependencyOwnerRoutesVerified{0};
    std::size_t associativeValueDependencyGroupActionEdgesVerified{0};
    std::size_t associativeValueDependencyVariableOwnerEdgesVerified{0};
    std::size_t associativeValueDependencyNetworkEdgesVerified{0};
    std::size_t associativeValueDependencyReactorBacklinksVerified{0};
    std::size_t associativeValueDependencyLinkReferences{0};
    std::size_t associativeValueDependencyLinkTargetsVerified{0};
    std::size_t associativeValueDependencyLinkReciprocalEdgesVerified{0};
    std::size_t associativeValueDependencyLinkSourceEdgesVerified{0};
    std::size_t associativeValueDependencyLinkNetworkEdgesVerified{0};
    bool associativeValueDependencyLimitExceeded{false};
    bool associativeValueDependencyClosureComplete{false};
    std::size_t associativeDependencyRecords{0};
    std::size_t associativeDependencyTargetReferences{0};
    std::size_t associativeDependencyDimensionTargetsVerified{0};
    std::size_t associativeDependencyBlockParameterTargetsVerified{0};
    std::size_t associativeDependencyTargetOwnerRoutesVerified{0};
    std::size_t associativeDependencyOwnerGroupRoutesVerified{0};
    std::size_t associativeDependencyNetworkEdgesVerified{0};
    std::size_t associativeDependencyBodyReferences{0};
    std::size_t associativeDependencyDimensionBodiesVerified{0};
    std::size_t associativeDependencyBlockParameterBodiesVerified{0};
    std::size_t associativeDependencyBodyOwnerEdgesVerified{0};
    std::size_t associativeDependencyReactorBacklinksVerified{0};
    std::size_t associativeDependencyLinkReferences{0};
    std::size_t associativeDependencyLinkTargetsVerified{0};
    std::size_t associativeDependencyLinkReciprocalEdgesVerified{0};
    std::size_t associativeDependencyLinkTargetEdgesVerified{0};
    std::size_t associativeDependencyLinkOwnerRoutesVerified{0};
    bool associativeDependencyLimitExceeded{false};
    bool associativeDependencyClosureComplete{false};
    bool resourceLimitExceeded{false};
    bool captureFailed{false};
    bool successful{false};
    bool captureComplete{false};
    bool graphAuditAttempted{false};
    bool selectedGraphEdgesComplete{false};
};

// Import provenance for the four named-resource records whose raw DXF
// companions are retained by this adapter. Payload/profile qualification is a
// separate gate and is intentionally not represented here.
struct dx_namedResourceImportReceipt {
    std::uint64_t generation{0};
    dx_source_format sourceFormat{dx_source_format::Unknown};
    DRW::Version sourceVersion{DRW::UNKNOWNV};
    dx_importedRecordRange scaleRange;
    dx_importedRecordRange dictionaryVarRange;
    dx_importedRecordRange mLineStyleRange;
    dx_importedRecordRange mLeaderStyleRange;
    dx_importedRecordRange rawRange;
    std::size_t typedRetainedRecords{0};
    std::size_t typedRetainedBytes{0};
    bool typedResourceLimitExceeded{false};
    bool typedCaptureFailed{false};
    std::size_t rawCallbacks{0};
    std::size_t rawGroupCount{0};
    std::size_t retainedBytes{0};
    bool resourceLimitExceeded{false};
    bool captureFailed{false};
    bool successful{false};
};

// Binds MATERIAL's typed projection to its complete ordered DXF tag carrier
// for one import generation. This proves capture identity/owner pairing only;
// dictionary closure and payload replay remain separate gates.
struct dx_materialImportReceipt {
    std::uint64_t generation{0};
    dx_source_format sourceFormat{dx_source_format::Unknown};
    DRW::Version sourceVersion{DRW::UNKNOWNV};
    dx_importedRecordRange typedRange;
    dx_importedRecordRange rawRange;
    std::size_t rawCallbacks{0};
    std::size_t rawGroupCount{0};
    std::size_t retainedBytes{0};
    bool resourceLimitExceeded{false};
    bool captureFailed{false};
    bool successful{false};
};

// CLI-only raw ACSH/EvaluationGraph capture; retained bytes are not serializer
// or semantic qualification. One successful source generation is required.
struct dx_acdsHistoryDxfImportReceipt {
    std::uint64_t generation{0};
    DRW::Version version{DRW::UNKNOWNV};
    std::size_t callbacks{0}, historyCallbacks{0}, groups{0}, bytes{0};
    bool failed{false}, successful{false};
};

// Binds the typed model-document view-style callbacks to their complete
// ordered DXF carriers for one import. This proves capture pairing only; the
// styles' resource edges and any writer route remain separate gates.
struct dx_modelDocViewStyleImportReceipt {
    std::uint64_t generation{0};
    dx_source_format sourceFormat{dx_source_format::Unknown};
    DRW::Version sourceVersion{DRW::UNKNOWNV};
    dx_importedRecordRange detailRange;
    dx_importedRecordRange sectionRange;
    dx_importedRecordRange rawDetailRange;
    dx_importedRecordRange rawSectionRange;
    dx_importedRecordRange dictionaryRange;
    std::size_t typedCallbacks{0};
    std::size_t typedItemCount{0};
    std::size_t typedRetainedBytes{0};
    bool typedResourceLimitExceeded{false};
    bool typedCaptureFailed{false};
    // DWG style names are stored on the owning NOD child-dictionary edge,
    // not in the typed style object body. True only after the post-read join
    // completed without ambiguous or wrong-owner edges.
    bool nameAssociationsResolved{false};
    std::size_t rawCallbacks{0};
    std::size_t rawGroupCount{0};
    std::size_t retainedBytes{0};
    bool resourceLimitExceeded{false};
    bool captureFailed{false};
    bool successful{false};
};

// Binds typed DICTIONARYWDFLT/PLACEHOLDER callbacks and retained DXF raw
// companions to one import generation. This proves origin and identity
// pairing only; root reachability and output closure are separate gates.
struct dx_dictionaryDefaultImportReceipt {
    std::uint64_t generation{0};
    dx_source_format sourceFormat{dx_source_format::Unknown};
    DRW::Version sourceVersion{DRW::UNKNOWNV};
    dx_importedRecordRange dictionaryWithDefaultRange;
    dx_importedRecordRange placeholderRange;
    dx_importedRecordRange rawDictionaryWithDefaultRange;
    dx_importedRecordRange rawPlaceholderRange;
    std::size_t rawCallbacks{0};
    std::size_t rawGroupCount{0};
    std::size_t retainedBytes{0};
    bool resourceLimitExceeded{false};
    bool captureFailed{false};
    bool successful{false};
};

// Captures typed SPATIAL_FILTER callbacks and, for DXF input, their complete
// ordered raw companions. This receipt binds provenance and record identity;
// owner-graph closure and export support are separate gates.
struct dx_spatialFilterImportReceipt {
    std::uint64_t generation{0};
    dx_source_format sourceFormat{dx_source_format::Unknown};
    DRW::Version sourceVersion{DRW::UNKNOWNV};
    dx_importedRecordRange typedRange;
    dx_importedRecordRange rawRange;
    dx_importedRecordRange dictionaryRange;
    std::size_t typedCallbacks{0};
    std::size_t rawCallbacks{0};
    std::size_t rawGroupCount{0};
    std::size_t retainedBytes{0};
    bool resourceLimitExceeded{false};
    bool captureFailed{false};
    bool captureComplete{false};
    bool ownerGraphComplete{false};
    std::string ownerGraphFailure;
    bool successful{false};
};

//container class to store full dwg/dxf data.
