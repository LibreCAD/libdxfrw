/******************************************************************************
**  dwg2dxf - Program to convert dwg/dxf to dxf(ascii & binary)              **
**                                                                           **
**  Copyright (C) 2015 José F. Soriano, rallazz@gmail.com                    **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/

#ifndef DX_DATA_H
#define DX_DATA_H
#include "libdxfrw.h"
#include "libdwgr.h"
#include "dx_raster_dwg_wire.h"
#include "dx_dwg_class_evidence.h"
#include "dx_legacy_frame_census.h"
#include "intern/dxftablereferences.h"
#include "intern/dxfattdef.h"
#include "intern/dxfcompound.h"
#include "intern/dxftable.h"
#include "intern/dxflayout.h"
#include "dx_attdef_source_profile.h"
#include "dx_block_source_profile.h"
#include "dx_legacy_block_record_source_profile.h"
#include "dx_block_membership.h"
#include "dx_compound_source_profile.h"
#include "dx_table_source_profile.h"
#include "dx_layout_source_profile.h"
#include "dx_viewucs_source_profile.h"
#include "dx_visualstyle_source_profile.h"
#include "dx_rendersettings_source_profile.h"
#include "dx_rendering_roots.h"
#include "intern/dwgobjectframe.h"
#include "intern/dwg_xrecord_verified_source.h"
#include "intern/dwg_verified_line_layer_source.h"

#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <list>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <utility>
#include <vector>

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
class dx_data {
public:
    dx_data(){
        sourceVersion = DRW::UNKNOWNV;
        mBlock = new dx_ifaceBlock();
    }
    ~dx_data(){
        //cleanup,
        for (std::list<dx_ifaceBlock*>::const_iterator it=blocks.begin(); it!=blocks.end(); ++it)
            delete *it;
        delete mBlock;
    }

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

    // Bounded legacy R2007 profile. Its DXF property order differs from the
    // R2010 companion-coded form, and the R2007 reserved double is retained
    // explicitly so the same-version writer cannot silently replace it.
    bool hasCompleteAc1021VisualStyleSourceProfile() const noexcept {
        if (!hasSingleSuccessfulVisualStyleImport()
            || visualStyleImport.sourceFormat != dx_source_format::DWG
            || visualStyleImport.sourceVersion != DRW::AC1021
            || visualStyles.empty() || !rawVisualStyleObjects.empty())
            return false;

        for (const DRW_VisualStyle& style : visualStyles) {
            const DRW_VisualStyleBody& body = style.m_body;
            const DRW_VisualStyleEncoding& encoding = body.m_encoding;
            if (!style.m_bodyDecoded || body.hasR2013bExpansion
                || encoding.companionCount != 0u
                || encoding.colorCount != 5u
                || encoding.hasSourceIsolines
                || body.edgeIsolines < 0
                || body.edgeIsolines > DRW_VisualStyleBody::kMaxEdgeIsolines
                || !body.hasLegacyReserved
                || !std::isfinite(body.legacyReserved)
                || style.handle == 0u || style.handle == DRW::NoHandle
                || style.parentHandle == 0u
                || style.parentHandle == DRW::NoHandle
                || style.reactorCount() != 1u
                || style.reactorHandles.size() != 1u
                || style.reactorHandles.front() != style.parentHandle
                || style.hasDataStorageBinaryData()
                || !style.appData.empty()
                || !style.pendingAppIdResolutions.empty()
                || !style.pendingLayerRefResolutions.empty())
                return false;

            if ((style.xDictHandle == 0u) != style.extData.empty())
                return false;
            if (!style.extData.empty()) {
                if (style.extData.size() != 3u
                    || style.extData[0] == nullptr
                    || style.extData[1] == nullptr
                    || style.extData[2] == nullptr
                    || style.extData[0]->code() != 1001
                    || style.extData[0]->type() != DRW_Variant::STRING
                    || std::strcmp(style.extData[0]->c_str(), "ACAD") != 0
                    || style.extData[1]->code() != 1000
                    || style.extData[1]->type() != DRW_Variant::STRING
                    || std::strcmp(style.extData[1]->c_str(),
                                   "AcDbSavedByObjectVersion") != 0
                    || style.extData[2]->code() != 1070
                    || style.extData[2]->type() != DRW_Variant::INTEGER
                    || style.extData[2]->i_val() != 0
                    || std::count_if(appIds.begin(), appIds.end(),
                        [](const DRW_AppId& appId) {
                            return appId.name == "ACAD"
                                && appId.handle != 0u
                                && appId.handle != DRW::NoHandle;
                        }) != 1)
                    return false;
            }

            // The first AC1021 profile had no per-style extension dictionary.
            // The children-room source adds one exact graph shape: each style
            // owns one DICTIONARY, which owns one XRECORD under the witnessed
            // ACAD_XREC_ROUNDTRIP key. Admit it only when the physical source
            // object frames independently match the typed dictionary/XRECORD
            // payloads. The graph writer still performs its ordinary closure
            // and output/readback checks; this gate does not generalize the
            // XRECORD schema or other extension-dictionary contents.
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
                    || record->m_dataEntries.size() != 252u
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
                if (!color.present || !color.modern || color.rawIndex != 0u
                    || color.flags != 0u || !color.name.empty()
                    || !color.bookName.empty()
                    || (method != 0xC2u && method != 0xC3u
                        && method != 0xC8u))
                    return false;
                // This source profile contains three exact C2 colors. The
                // fallback ACI is 256 for the non-palette RGB value; keep the
                // admitted color set explicit until the general palette
                // conversion has independent coverage.
                if (method == 0xC2u
                    && color.rawRgb != 0xC2FFFFFFu
                    && color.rawRgb != 0xC2787878u
                    && color.rawRgb != 0xC2808080u)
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

    bool hasCompleteDwgVisualStyleSourceProfile() const noexcept {
        return visualStyleImport.sourceVersion == DRW::AC1021
            ? hasCompleteAc1021VisualStyleSourceProfile()
            : hasCompleteAc1024VisualStyleSourceProfile();
    }

    // Verifies one fresh, successful import and (for DXF) a one-to-one
    // type/handle/owner join between typed values and their raw carriers.
    // It does not certify each family's decoded payload or writer profile.
    bool hasSingleSuccessfulNamedResourceImport() const;
    // Verifies one successful import and, for DXF, one raw MATERIAL carrier
    // per typed handle/owner. It does not certify dictionary closure or replay.
    bool hasSingleSuccessfulMaterialImport() const;
    bool hasSingleSuccessfulModelDocViewStyleImport() const;
    // Resolve DWG Detail/SectionViewStyle names from their validated NOD child
    // dictionaries after object decoding has collected the complete graph.
    // The operation is transactional: ambiguous graphs leave all names as-is.
    bool resolveDwgModelDocViewStyleNames();
    // Verifies the captured ModelDocViewStyle references resolve uniquely to
    // the expected STYLE, LTYPE, or BLOCK_RECORD table-entry family. It does
    // not certify dictionary rooting, handle remapping, or writer support.
    bool hasClosedModelDocViewStyleResourceReferences() const;
    bool hasSingleSuccessfulDictionaryDefaultImport() const;

    // Verifies one fresh DXF import and a one-to-one class/handle/owner join
    // between FIELD/FIELDLIST values and their raw tag carriers. It does not
    // certify reference closure, field expression semantics, or writeability.
    bool hasSingleSuccessfulFieldCarrierImport() const;

    // Verifies a bounded AutoCAD FIELD graph: one NOD FIELDLIST, exact FIELD
    // membership, roots owned through entity extension dictionaries (including
    // TABLE group-344 references), and an acyclic, closed child-FIELD graph.
    // Object-pointer/CadValue handles must resolve locally; emitted/remapped
    // output closure and FIELD serialization remain unqualified.
    bool hasCompleteAutoCadFieldGraph() const;

    bool hasStandardDwgObjectCaptureFailure() const noexcept {
        return m_standardDwgObjectCaptureFailed;
    }
    // Checks one exact, import-matched fixed DICTIONARY membership edge.
    // It does not prove that the dictionary itself is rooted or writable.
    bool hasCompleteDwgDictionaryEntry(std::uint32_t dictionaryHandle,
                                       const char* entryName,
                                       std::uint32_t targetHandle) const noexcept;
    // Reads an import-bound plain-DICTIONARY field-presence observation.
    // Value equality cannot detect a caller assigning the same value, and the
    // result does not choose a DXF default or qualify graph/output semantics.
    bool getDwgDictionaryCloningSource(
        std::uint32_t dictionaryHandle,
        dx_dwgDictionaryCloningSource& observation) const noexcept;
    // Returns an import-matched dictionary's common owner handle only when its
    // common-link evidence and typed/raw dictionary payload both agree.
    bool getCompleteDwgDictionaryOwner(std::uint32_t dictionaryHandle,
                                       std::uint32_t& ownerHandle) const noexcept;
    // Confirms the current source-matched BLOCK_CONTROL handle list is an
    // exact, duplicate-free membership of the retained BLOCK_RECORD table.
    bool hasCompleteDwgBlockRecordControlMembership() const noexcept;
    // Confirms the current source-matched LTYPE_CONTROL slots name every
    // retained LTYPE row, with CONTINUOUS counted and BYBLOCK/BYLAYER in the
    // two final phantom slots. Source handles are not assumed to equal the
    // canonical values used by this library's DWG writer.
    bool hasCompleteDwgLineTypeControlMembership() const noexcept;
    // Allows only an explicitly selected DWG MLEADERSTYLE dependency slice
    // when a malformed LTYPE_CONTROL is excluded. The selected source LTYPEs
    // must be exact hard-pointer targets with matching control owners and
    // source-bound names. This never qualifies control membership or a whole
    // drawing.
    bool hasBoundedDwgLinetypeDependencySubset() const noexcept;
    // Returns the current Layer TABLE control identity and extension-dictionary
    // handle only when the imported control/header is uniquely tied to every
    // retained LAYER row.
    bool getLayerTableControlExtensionDictionary(
        std::uint32_t& controlHandle,
        std::uint32_t& dictionaryHandle) const noexcept;
    // Read-only current-import source lease; null means no report, never an
    // empty/qualified CLASSES section. Mutable public class rows are separate.
    const DRW_DwgClassSourceReport* dwgClassSource() const noexcept {
        if (importGeneration != 0u && m_classSourceFailureGeneration == importGeneration)
            return &m_classSourceFailure;
        const auto found = m_classSourceReports.find(importGeneration);
        return found == m_classSourceReports.end() ? nullptr : &found->second;
    }
    // Actual import-owned correlation, not the advisory public-generation
    // lookup above. Even Joined does not qualify a schema or support claim.
    const dx_class_evidence::Result& dwgClassEvidence() const noexcept {
        if (!m_classEvidenceFallback) {
            const auto found = m_classEvidenceImports.find(m_classEvidenceGeneration);
            if (found != m_classEvidenceImports.end()
                && found->second.result.attempt == m_classEvidenceAttempt)
                return found->second.result;
        }
        return m_classEvidenceFailure;
    }
    // Checks public coverage/profile observations against the private actual
    // read. It does not certify editable CLASS output, raster objects or DWG.
    bool hasUnchangedDwgClassEvidence() const noexcept;
    bool hasStandardDwgObjectPayloadFailure() const noexcept {
        return m_standardDwgObjectPayloadFailed;
    }
    bool hasCompleteOpaqueDwgSourceCapture() const noexcept;
    bool hasCompleteOpaqueDwgOutputQualification() const noexcept;
    // Pre-export source check, while this container owns its sections (not
    // during their temporary synchronous transfer into the writer).
    bool hasUnchangedAcdsRawDxfSections() const noexcept;
    // Confirms the mutable section raw carriers still match their exact
    // import-time snapshots before they authorize typed SECTION replay.
    bool hasUnchangedRawSectionRecords() const noexcept;

private:
    // Private, immutable source/alias proof for the opt-in wide DXF route.
    struct DxfWideProjection;
    friend class DxWideProjectionTestAccess;
    std::shared_ptr<const DxfWideProjection> m_dxfWideProjection;
    bool m_dxfWideProjectionRequired{false};
    bool hasBoundDxfSunStudyGraph() const noexcept;
    std::list<DRW_RawDxfObject> m_sunStudyRawBaselines;
    std::list<DRW_SunStudy> m_sunStudyTypedBaselines;
    std::uint64_t m_sunStudyRawGeneration{0};
    // Source-bound proof for the exact AC1018 minimal NOD/ACAD_GROUP pair.
    bool hasAc1018MinimalRootGroupSource(std::uint32_t handle) const noexcept;
    bool hasAc1018WipeoutRootGroupSource(std::uint32_t handle) const noexcept;
    bool hasAc1018RasterRootGroupSource(std::uint32_t handle) const noexcept;
    // Immutable import-time version and host roles for DWG GEODATA. The
    // editable callback model must not be able to change the source profile.
    std::map<GeoDataKey, std::pair<std::int32_t, std::uint32_t>>
        m_dwgGeoDataSourceRoles;
    // Immutable-to-consumers source evidence: unlike the live color model,
    // handles and callback snapshots cannot be edited into a false proof.
    std::map<DwgDbColorKey, DwgDbColorEedSource> dwgDbColorEedSources;
    std::size_t dwgDbColorEedRetainedBytes{0u};
    bool dwgDbColorEedCaptureFailed{false};
    // Original DXF scalar-resource bodies for represented three-way edits. Retention
    // has a private lifetime allowance independent of mutable import receipts.
    struct NamedResourceBodyBaseline final : DRW_RawDxfObject {
        explicit NamedResourceBodyBaseline(const DRW_RawDxfObject& raw,
                                           const dxfRW::DxfReadContext& context)
            : DRW_RawDxfObject(raw), codePage(context.codecCodePage),
              encoding(context.textEncoding), policy(context.codePagePolicy),
              compatibility(context.compatibilityProfile), codecVersion(context.codecVersion) {}
        UTF8STRING codePage;
        DRW::DxfTextEncoding encoding;
        DRW::DxfCodePagePolicy policy;
        dxfRW::DxfCompatibilityProfile compatibility;
        DRW::Version codecVersion;
    };
    std::map<std::uint32_t,std::shared_ptr<const NamedResourceBodyBaseline>> m_dictionaryVarBodyBaselines;
    std::map<std::uint32_t,std::shared_ptr<const NamedResourceBodyBaseline>> m_scaleBodyBaselines;
    std::map<std::uint32_t,std::shared_ptr<const NamedResourceBodyBaseline>> m_mlineStyleBodyBaselines;
    std::map<std::uint32_t,std::shared_ptr<const NamedResourceBodyBaseline>> m_mleaderStyleBodyBaselines;
    std::size_t m_namedResourceBaselineBytes{0u};
    // Immutable-by-API callback baselines for three-way MATERIAL body edits.
    // These do not certify original producers or native rendering semantics.
    std::map<std::uint32_t,std::shared_ptr<const DRW_RawDxfObject>> m_materialBodyBaselines;
    // Lifetime allowance: an appended import cannot reset retained raw/baseline
    // storage by replacing its public per-import receipt counters.
    std::size_t m_materialRawRetainedBytes{0u};
    // Proof identity is not an address (which can be reused) and is not copied
    // or assigned with another container's retained import evidence.
    struct EntitiesContainerIdentity {
        static std::uint64_t next() noexcept {
            static std::atomic<std::uint64_t> counter{1u};auto id=counter.load(std::memory_order_relaxed);
            while(id!=(std::numeric_limits<std::uint64_t>::max)())
                if(counter.compare_exchange_weak(id,id+1u,std::memory_order_relaxed))return id;
            return 0u;
        }
        std::uint64_t value{next()};
        EntitiesContainerIdentity()=default;
        EntitiesContainerIdentity(const EntitiesContainerIdentity&) noexcept:value(next()){}
        EntitiesContainerIdentity& operator=(const EntitiesContainerIdentity&) noexcept {return *this;}
    } m_entitiesContainerIdentity;
    // Immutable-by-API import baselines, not editable drawing state or an
    // output certificate. Never reset these to launder an appended import.
    struct TableDxfSourceCapture {
        std::array<bool,3> repeatClassSeen{{false,false,false}};
        std::size_t repeatClassCount{0u};
        bool repeatClassValid{true};
        bool legacyPlotAc1018Selected{false};
        std::array<bool,2> legacyPlotClassSeen{{false,false}};
        bool legacyPlotClassDictionaryAlias{false};
        std::size_t legacyPlotClassCount{0u};
        bool legacyPlotClassValid{true};
        struct Table {
            Table(const DRW_Table& model, const DRW_RawDxfObject& source)
                : typed(model), raw(source) {}
            DRW_Table typed;
            DRW_RawDxfObject raw;
        };
        std::uint64_t generation{0};
        DRW::Version version{DRW::UNKNOWNV};
        const void* reader{nullptr};
        bool closed{false}, successful{false}, failed{false}, contextFailed{false};
        bool contentPayloadMismatch{false};
        std::size_t records{0}, groups{0}, bytes{0}, selectionWork{0};
        std::size_t maxRecords{100000u}, maxGroups{4000000u};
        std::size_t maxBytes{64u * 1024u * 1024u}, maxWork{4000000u};
        std::size_t maxContentProofWork{4000000u};
        std::map<std::uint32_t, Table> tables;
        std::map<std::uint32_t, DRW_TableContentObject> contents;
        std::map<std::uint32_t, DRW_TableGeometry> geometries;
        std::map<std::uint32_t, DRW_Dictionary> dictionaries;
        std::map<std::uint32_t, DRW_XRecord> xrecords;
        std::map<std::uint32_t, DRW_RawDxfObject> rawObjects;
        std::map<std::uint32_t, std::vector<dxfTableContent::Reference>> contentReferences;
        std::size_t contentProofWork{0};
        struct AttdefOrigin {
            std::uint64_t generation{0},scopeId{0};
            std::uint32_t block{0},blockRecord{0},handle{0},owner{0};
            std::size_t dispatch{0},sourceEvent{0},typedEvent{0},physical{0},index{0};
            DRW_DxfPhysicalRecordSpan begin,end;
            std::shared_ptr<const DRW_DxfBlockDeliverySource> delivery;
            std::shared_ptr<const DRW_DxfBlockChildrenSource> children;
            std::shared_ptr<const dx_block_membership::Audit> membership;
            std::shared_ptr<const DRW_Attdef> model;
            std::shared_ptr<const DRW_RawDxfObject> raw,blockBegin,blockEnd;
            std::shared_ptr<const DRW_Block> original,effective,footer;
        };
        struct EntitiesReadContext;
        struct Resource {
            dx_tableResourceFamily family{dx_tableResourceFamily::Entity};
            std::uint32_t owner{0};
            std::shared_ptr<const DRW_TableEntry> model;
            // ATTDEF is an entity, never a forged DRW_TableEntry. Pairing
            // capture is not raw replay, target/profile or output proof.
            std::shared_ptr<const DRW_Attdef> attdefModel;
            dxfAttdef::SourceState attdefState;
            DRW_DxfAttdefSourceContext attdefContext;
            std::shared_ptr<const EntitiesReadContext> attdefReadContext;
            std::uint32_t attdefBlockHandle{0},attdefBlockRecord{0};
            UTF8STRING attdefBlockName;
            bool awaitingAttdef{false},attdefPairMatched{false};
            bool attdefFieldsMatched{false},attdefFieldMismatch{false};
            dx_attdef_source::Audit attdefProfile;
            // Immutable original membership, not a handle-only association or
            // complete compound/dependency/live/output certificate.
            std::shared_ptr<const AttdefOrigin> attdefOrigin;
            enum class OriginState : std::uint8_t {NotCaptured,Standalone,Unavailable,SourceBound,PairBound,EnclosingMatched,Failed};
            OriginState attdefOriginState{OriginState::NotCaptured};
            std::set<int> styleIds;
            bool duplicateStyleId{false}, invalidStyleId{false}, namespaceComplete{false};
            std::uint32_t cellMapTarget{0};
            unsigned cellMapEntries{0};
            bool cellMapOwnerEdge{false};
            bool invalidName{false}, ambiguousName{false};
            std::shared_ptr<const DRW_RawDxfObject> raw;
            std::vector<dx_tableResourceReference> references;
            std::vector<UTF8STRING> referenceNameKeys;
            bool invalidTextStyleName{false};
            bool rawTypedMatched{false}, rawTypedMismatch{false};
            bool legacyPlotLayerRawTypedMatched{false},legacyPlotRootRawTypedMatched{false};
            bool awaitingSymbol{false};
        };
        std::map<std::uint32_t,Resource> resources;
        std::map<std::pair<dx_tableResourceFamily,UTF8STRING>,std::uint32_t> resourceNames;
        // Independent from compound callback counters: these freeze inputs
        // even when TABLE follows the symbol tables/OBJECTS in the source.
        std::size_t resourceRecords{0}, resourceItems{0}, resourceBytes{0};
        std::size_t maxResourceRecords{100000u}, maxResourceItems{4000000u};
        std::size_t maxResourceBytes{64u*1024u*1024u}, maxBindingWork{4000000u};
        bool resourceCaptureFailed{false};
        std::size_t resourceProofRecords{0}, resourceProofGroups{0}, resourceProofBytes{0}, resourceProofWork{0};
        std::size_t maxResourceProofRecords{100000u}, maxResourceProofGroups{4000000u};
        std::size_t maxResourceProofBytes{64u*1024u*1024u}, maxResourceProofWork{4000000u};
        bool resourceProofCaptureFailed{false};
        std::size_t attdefPending{0};
        struct IdentityInput;
        struct IdentityAudit;
        struct AttdefSourcePins {
            std::shared_ptr<const DRW_Attdef> model;
            std::shared_ptr<const DRW_RawDxfObject> raw;
            std::shared_ptr<const AttdefOrigin> origin;
            std::shared_ptr<const EntitiesReadContext> readContext;
            dxfAttdef::SourceState state;DRW_DxfAttdefSourceContext context;
        };
        struct CompoundBody {
            enum class State : std::uint8_t { Captured, ModeledReplayMatched, ModelMismatch, SourceStateMismatch, DecodeFailed, ContextMismatch };
            std::shared_ptr<const DRW_Entity> model;
            std::shared_ptr<const dx_block_membership::Audit> membership;
            std::shared_ptr<const EntitiesReadContext> context;
            std::size_t dispatch{0};
            std::vector<dxfCompound::SourceState> sourceStates;
            std::vector<dxfCompound::SourceState> replayStates;
            std::vector<dx_attdef_source::Audit> profiles;
            AttdefSourcePins attdef;
            bool profilesComplete{false};
            State state{State::Captured};
        };
        // Original BLOCK versus reconciled callback and distinct ENDBLK.
        // Closure/pairing are transport facts, NOT raw/profile/child/graph proof.
        struct BlockSource {
            std::shared_ptr<const DRW_Block> original,effective,footer;
            std::shared_ptr<const DRW_RawDxfObject> beginRaw,endRaw;
            std::shared_ptr<const EntitiesReadContext> context,contextOwner;
            bool contextMatched{false};
            std::uint16_t originPhases{0};std::size_t originEvents{0};bool originFailed{false},originPending{false},originValue{false};
            const DRW_Block* publishedEndpoint{nullptr};const DRW_RawDxfObject* publishedEndpointRaw{nullptr};
            const DRW_DxfBlockChildrenSource* publishedChildren{nullptr};const DRW_DxfBlockDeliverySource* publishedDelivery{nullptr};
            // Exact table-row owners used by endpoint reconciliation, not a
            // later handle-only lookup of an interchangeable model/raw pair.
            std::shared_ptr<const DRW_TableEntry> recordModel;
            std::shared_ptr<const DRW_RawDxfObject> recordRaw;
            dxfAttdef::SourceState::Cursor originalCursor,footerCursor;
            bool beginPaired{false},footerPaired{false},closed{false};
            bool beginFieldsMatched{false},footerFieldsMatched{false};
            dx_attdef_source::Audit beginProfile,endProfile;
            enum class Reconciliation : std::uint8_t { NotChecked, MissingBlockRecord, SourceMismatch, WrongOwner, Matched };
            Reconciliation reconciliation{Reconciliation::NotChecked};
            std::shared_ptr<const DRW_DxfBlockChildrenSource> children;
            std::shared_ptr<const DRW_DxfBlockDeliverySource> delivery;
            std::size_t deliveryNext{0};
            bool deliveryExpected{false},deliveryPending{false},deliveryObserved{false},deliveryFinished{false};
            std::shared_ptr<const dx_block_membership::Audit> membership;
            std::size_t membershipObserved{0};
            std::map<std::size_t,std::shared_ptr<const CompoundBody>> compoundBodies;
            std::map<std::size_t,std::shared_ptr<const CompoundBody>> compoundBodyOwners;
            // Original typed MLINE callbacks, keyed by their actual delivery
            // dispatch. These pin redundant group-2/reference state only;
            // they do not certify the full MLINE body or its geometry.
            // Keep the observed owners separately so a substituted query row
            // cannot borrow the enclosing block's provenance certificate.
            std::map<std::size_t,std::shared_ptr<const DRW_MLine>> mlineModels;
            std::map<std::size_t,std::shared_ptr<const DRW_MLine>> mlineModelOwners;
            // Original bounded POINTCLOUDEX callback snapshots, keyed by the
            // actual staged BLOCK dispatch. These bind the parser callback to
            // the physical child record; they do not qualify its schema or
            // authorize output.
            std::map<std::size_t,std::shared_ptr<const DRW_PointCloudEx>> pointCloudExModels;
            std::map<std::size_t,std::shared_ptr<const DRW_PointCloudEx>> pointCloudExModelOwners;
            std::vector<std::uint32_t> attdefOrigins;
        };
        std::map<std::uint32_t,BlockSource> blockSources;
        std::uint32_t blockSourceActive{0};
        std::size_t blockSourcePending{0},blockSourceBytes{0},blockSourceGroups{0},blockSourceWork{0};
        std::size_t maxBlockSourceRecords{100000u},maxBlockSourceBytes{64u*1024u*1024u};
        std::size_t maxBlockSourceGroups{4000000u},maxBlockSourceWork{4000000u};
        bool blockSourceCaptureFailed{false};
        struct BlockOriginAudit {
            const void* container{nullptr};std::uint64_t generation{0},containerId{0};
            std::shared_ptr<const DRW_Block> original,effective,footer;
            std::shared_ptr<const DRW_RawDxfObject> beginRaw,endRaw;
            std::shared_ptr<const DRW_DxfBlockChildrenSource> children;
            std::shared_ptr<const DRW_DxfBlockDeliverySource> delivery;
            std::shared_ptr<const EntitiesReadContext> context;
            std::shared_ptr<const IdentityInput> identity;
            std::shared_ptr<const IdentityAudit> identities;
            std::size_t events{0},first{0},last{0};bool publications{false},bound{false};
        };
        std::map<std::uint32_t,std::shared_ptr<const BlockOriginAudit>> blockOriginAudits,blockOriginOwners;
        std::size_t blockOriginBytes{0},blockOriginWork{0};
        std::size_t maxBlockOriginBytes{64u*1024u*1024u},maxBlockOriginWork{64u*1024u*1024u};
        bool blockOriginCaptureFailed{false};
        std::size_t blockChildrenRecords{0},blockChildrenGroups{0},blockChildrenBytes{0},blockChildrenWork{0};
        std::size_t maxBlockChildrenRecords{100000u},maxBlockChildrenGroups{4000000u};
        std::size_t maxBlockChildrenBytes{64u*1024u*1024u},maxBlockChildrenWork{4000000u};
        bool blockChildrenCaptureFailed{false};
        std::size_t blockDeliveryDispatches{0},blockDeliveryEvents{0},blockDeliveryBytes{0},blockDeliveryWork{0};
        std::size_t maxBlockDeliveryDispatches{100000u},maxBlockDeliveryEvents{400000u};
        std::size_t maxBlockDeliveryBytes{64u*1024u*1024u},maxBlockDeliveryWork{64u*1024u*1024u};
        bool blockDeliveryCaptureFailed{false};
        std::size_t attdefOriginRecords{0},attdefOriginBytes{0},attdefOriginWork{0};
        std::size_t maxAttdefOriginRecords{100000u},maxAttdefOriginBytes{64u*1024u*1024u},maxAttdefOriginWork{64u*1024u*1024u};
        bool attdefOriginCaptureFailed{false};
        std::size_t blockMembershipRecords{0},blockMembershipBytes{0},blockMembershipWork{0};
        std::size_t maxBlockMembershipRecords{100000u},maxBlockMembershipBytes{64u*1024u*1024u},maxBlockMembershipWork{64u*1024u*1024u};
        bool blockMembershipCaptureFailed{false};
        std::size_t compoundBodyRecords{0},compoundBodyBytes{0},compoundBodyWork{0};
        std::size_t maxCompoundBodyRecords{100000u},maxCompoundBodyBytes{64u*1024u*1024u},maxCompoundBodyWork{64u*1024u*1024u};
        bool compoundBodyCaptureFailed{false};
        std::size_t maxBlockBindingBytes{64u*1024u*1024u};
        struct EntitiesSource {
            const void* container{nullptr};std::uint64_t generation{0},containerId{0};
            std::shared_ptr<const DRW_DxfEntitiesSource> physical;
            dxfRW::DxfEntitiesDeliveryTicketPtr ticket;
        };
        struct EntitiesTableOrigin {
            std::size_t section{0},record{0};
            std::shared_ptr<const DRW_DxfEntitiesSource> physical;
        };
        std::vector<EntitiesSource> entitiesSources;
        std::map<std::uint32_t,EntitiesTableOrigin> entitiesTables;
        std::size_t entitiesRecords{0},entitiesGroups{0},entitiesBytes{0},entitiesWork{0};
        std::size_t maxEntitiesSections{1024u},maxEntitiesRecords{100000u},maxEntitiesGroups{4000000u};
        std::size_t maxEntitiesBytes{64u*1024u*1024u},maxEntitiesWork{64u*1024u*1024u};
        bool entitiesCaptureFailed{false},entitiesTableIdentityFailed{false};
        struct EntitiesObservedValue {
            DRW_DxfEntitiesDeliveryEvent event;
            bool valueObserved{false},modelUnavailable{false};
            std::shared_ptr<const DRW_Entity> model;
            std::shared_ptr<const DRW_RawDxfObject> raw;
            std::vector<dxfCompound::SourceState> compoundStates;
            bool compoundStatesCaptured{false};
        };
        struct EntitiesReadContext {
            DRW::Version sourceVersion{DRW::UNKNOWNV},codecVersion{DRW::UNKNOWNV};
            UTF8STRING codecCodePage,declaration;
            dxfRW::DxfCompatibilityProfile compatibilityProfile{dxfRW::DxfCompatibilityProfile::StandaloneSafe};
            DRW::DxfTextEncoding textEncoding{DRW::DxfTextEncoding::Declared};
            DRW::DxfCodePagePolicy codePagePolicy{DRW::DxfCodePagePolicy::Compatible};
            bool hasDeclaration{false},applyExtrusion{false},binary{false},captured{false};
        };
        struct WholeSourceInput {
            const void* container{nullptr};std::uint64_t generation{0},containerId{0};
            const void* codec{nullptr};EntitiesReadContext context;
            std::shared_ptr<const WholeSourceV2::Source> source;
        };
        std::shared_ptr<const WholeSourceInput> wholeInput,wholeInputOwner;
        std::shared_ptr<const WholeSourceV2::Source> wholeSourceOwner;
        bool wholeSelected{false},wholePending{false},wholeFinished{false},wholeFailed{false};
        struct TableInput {
            const void* container{nullptr};std::uint64_t generation{0},containerId{0};
            std::uint32_t block{0};std::uint64_t scope{0};std::size_t event{0},section{0};bool inBlock{false},typed{false};
            std::shared_ptr<const DRW_Table> model;
            std::shared_ptr<const DRW_RawDxfObject> raw;
            std::shared_ptr<const EntitiesReadContext> context;
            std::shared_ptr<const TableInput> source;
            std::shared_ptr<const DRW_DxfBlockChildrenSource> blockPhysical;
            std::shared_ptr<const DRW_DxfBlockDeliverySource> blockDelivery;
            std::shared_ptr<const dx_block_membership::Audit> membership;
            std::shared_ptr<const DRW_Block> blockBegin,blockEffective,blockEnd;
            dxfTable::SourceState state;
            std::vector<dxfCompound::SourceState> linked;
        };
        struct TablePendingInput {
            const DRW_Table* model{nullptr};const DRW_RawDxfObject* raw{nullptr};
        };
        std::map<std::uint32_t,std::shared_ptr<const TableInput>> tableInputs,tableInputOwners,tableTypedInputs,tableTypedOwners;
        std::map<std::uint32_t,TablePendingInput> tablePendingInputs;
        std::size_t tableInputRecords{0},tableInputBytes{0},tableInputWork{0},tableInputUnavailable{0};
        std::size_t maxTableInputRecords{100000u},maxTableInputBytes{64u*1024u*1024u},maxTableInputWork{64u*1024u*1024u};
        bool tableInputCaptureFailed{false},tableInputIncomplete{false};
        struct TableBody {
            enum class State : std::uint8_t {EnclosureUnavailable,ContextMismatch,SourceMismatch,SequenceMismatch,SourceStateMismatch,DecodeFailed,ModelMismatch,Matched};
            State state{State::EnclosureUnavailable};
            std::shared_ptr<const TableInput> source,typed;
            std::shared_ptr<const DRW_DxfEntitiesSource> entitiesPhysical;
            std::shared_ptr<const DRW_DxfEntitiesDeliverySource> entitiesDelivery;
            std::size_t dispatch{0},first{0},next{0},failedRecord{0};
            dxfTable::SourceState replay;
            std::vector<dxfCompound::SourceState> linked;
            std::vector<dx_attdef_source::Audit> profiles;
            bool sourceMatched{false},typedMatched{false},semanticComplete{false},profilesMatched{false};
        };
        std::map<std::uint32_t,std::shared_ptr<const TableBody>> tableBodies,tableBodyOwners;
        std::size_t tableBodyRecords{0},tableBodyBytes{0},tableBodyWork{0};
        std::size_t maxTableBodyRecords{100000u},maxTableBodyBytes{64u*1024u*1024u},maxTableBodyWork{64u*1024u*1024u};
        bool tableBodyCaptureFailed{false};
        struct EntitiesCompoundProof {
            enum class State : std::uint8_t {OtherPrimary,Raw,NoCallback,ModelUnavailable,Identity,Sequence,Owner,DuplicateIdentity,
                Callback,FollowFlag,DecodeFailed,SourceStateMismatch,ModelMismatch,ProfileMismatch,SpaceMismatch,LayoutUnresolved,Matched};
            State state{State::OtherPrimary};
            std::size_t dispatch{0},first{0},next{0},event{0},failedRecord{0};
            std::vector<dx_attdef_source::Audit> profiles;
            std::vector<dxfCompound::SourceState> replayStates;
            AttdefSourcePins attdef;
            std::shared_ptr<const TableBody> table;
            bool attributeDefinition{false};
            bool tablePrimary{false},compound{false},primary{false},modeledMatched{false},profilesMatched{false},spaceMatched{false};
        };
        struct EntitiesCompoundAudit {
            const void* container{nullptr};std::uint64_t generation{0},containerId{0};std::size_t section{0};
            std::shared_ptr<const DRW_DxfEntitiesSource> physical;
            std::shared_ptr<const DRW_DxfEntitiesDeliverySource> delivery;
            std::shared_ptr<const std::vector<EntitiesObservedValue>> observed;
            std::shared_ptr<const EntitiesReadContext> context;
            std::vector<dx_block_membership::Member> members;
            std::vector<EntitiesCompoundProof> proofs;
        };
        struct EntitiesDelivery {
            struct Certificate {
                const void* container{nullptr};std::uint64_t generation{0},containerId{0};std::size_t section{0},values{0},models{0},raw{0};
                std::shared_ptr<const DRW_DxfEntitiesSource> physical;
                std::shared_ptr<const DRW_DxfEntitiesDeliverySource> delivery;
                std::shared_ptr<const std::vector<EntitiesObservedValue>> observed;
                std::shared_ptr<const EntitiesReadContext> context;
            };
            const void* container{nullptr};std::uint64_t generation{0},containerId{0};std::size_t section{0};
            std::shared_ptr<const DRW_DxfEntitiesSource> physical;
            std::shared_ptr<const DRW_DxfEntitiesDeliverySource> delivery;
            std::shared_ptr<const std::vector<EntitiesObservedValue>> observed;
            std::shared_ptr<const Certificate> certificate;
            std::shared_ptr<const EntitiesReadContext> context;
        };
        struct EntitiesPending {
            const void* container{nullptr};std::uint64_t generation{0},scope{0},containerId{0};std::size_t section{0},next{0};
            bool pending{false};std::vector<EntitiesObservedValue> observed;
            std::shared_ptr<const EntitiesReadContext> context;
        } entitiesPending;
        std::vector<EntitiesDelivery> entitiesDeliveries;
        std::size_t entitiesDeliveryScopes{0},entitiesDeliveryDispatches{0},entitiesDeliveryEvents{0};
        std::size_t entitiesDeliveryBytes{0},entitiesDeliveryWork{0},entitiesDeliveryModels{0},entitiesDeliveryRaw{0};
        std::size_t maxEntitiesDeliveryScopes{1024u},maxEntitiesDeliveryDispatches{100000u},maxEntitiesDeliveryEvents{4000000u};
        std::size_t maxEntitiesDeliveryBytes{64u*1024u*1024u},maxEntitiesDeliveryWork{64u*1024u*1024u};
        bool entitiesDeliveryCaptureFailed{false};
        const dxfRW* entitiesReadInput{nullptr}; // borrowed only within actual fileImport
        std::vector<std::shared_ptr<const EntitiesCompoundAudit>> entitiesCompoundAudits;
        // Pin the actual published audit owners separately from the query rows.
        // A copied/substituted cache must not borrow its input certificates.
        std::vector<std::shared_ptr<const EntitiesCompoundAudit>> entitiesCompoundOwners;
        std::size_t entitiesCompoundRecords{0},entitiesCompoundBytes{0},entitiesCompoundWork{0};
        std::size_t maxEntitiesCompoundRecords{100000u},maxEntitiesCompoundBytes{64u*1024u*1024u},maxEntitiesCompoundWork{64u*1024u*1024u};
        bool entitiesCompoundCaptureFailed{false};
        struct LayoutInput {
            const void* container{nullptr};std::uint64_t generation{0},containerId{0};
            std::shared_ptr<const DRW_Layout> model;
            std::shared_ptr<const DRW_RawDxfObject> raw;
            std::shared_ptr<const EntitiesReadContext> context;
            dxfLayout::SourceState state;
        };
        enum class LayoutPair : std::uint8_t {Pending,Matched,ModelMismatch,StateMismatch};
        struct LayoutCaptured {std::shared_ptr<const LayoutInput> input;LayoutPair pair{LayoutPair::Pending};};
        struct LayoutAudit {
            enum class State : std::uint8_t {DecodeFailed,PairMismatch,StateMismatch,ModelMismatch,ProfileMismatch,Matched};
            State state{State::DecodeFailed};std::size_t index{0};
            std::shared_ptr<const LayoutInput> input;dx_layout_source::Audit profile;dxfLayout::SourceState replayState;
            bool modeledMatched{false},profilesMatched{false};
        };
        std::map<std::uint32_t,LayoutCaptured> layoutInputs;
        std::map<std::uint32_t,std::shared_ptr<const LayoutAudit>> layoutAudits;
        std::vector<std::shared_ptr<const LayoutAudit>> layoutAuditOwners;
        const DRW_Layout* layoutPendingModel{nullptr};std::uint32_t layoutPendingHandle{0};
        std::size_t layoutRecords{0},layoutGroups{0},layoutBytes{0},layoutWork{0};
        std::size_t maxLayoutRecords{100000u},maxLayoutGroups{4000000u},maxLayoutBytes{64u*1024u*1024u},maxLayoutWork{64u*1024u*1024u};
        bool layoutCaptureFailed{false};
        struct IdentityInput {
            const void* container{nullptr};std::uint64_t generation{0},containerId{0};
            std::shared_ptr<const DRW_DxfIdentitySource> source;
            std::shared_ptr<const EntitiesReadContext> context;
            dxfRW::DxfIdentityDeliveryTicketPtr deliveryTicket;
        };
        struct IdentityAudit {
            std::shared_ptr<const IdentityInput> input;
            std::map<std::uint64_t,std::size_t> identities;
            std::size_t missing{0},duplicates{0},unknown{0},admitted{0},unobserved{0},duplicateAdmissions{0},opaque{0},dimstyleNames{0};
            bool namespaceReady{false};
        };
        // AC1018 selected, source-bound ATTDEF ownership evidence only.
        // No namespace, graph or output eligibility is derived from this map.
        struct StructuralInput;
        struct LegacyAttdefScopeJoin {
            std::shared_ptr<const IdentityInput> identity;
            std::shared_ptr<const StructuralInput> structural;
            std::shared_ptr<const StructuralInput> extensionDictionaryStructural;
            // Copy of the uniquely delivered typed DICTIONARY callback. This
            // binds the source child to the model actually retained by the
            // importer; it is still not recursive graph or output authority.
            std::shared_ptr<const DRW_Dictionary> extensionDictionaryModel;
            std::shared_ptr<const AttdefOrigin> origin;
            std::size_t attdef{DRW_DxfIdentitySource::NoIndex},block{DRW_DxfIdentitySource::NoIndex};
            std::size_t endblk{DRW_DxfIdentitySource::NoIndex},record{DRW_DxfIdentitySource::NoIndex},table{DRW_DxfIdentitySource::NoIndex};
            std::size_t extensionDictionary{DRW_DxfIdentitySource::NoIndex};
            std::uint32_t extensionDictionaryHandle{0};
        };
        std::map<std::uint32_t,std::shared_ptr<const LegacyAttdefScopeJoin>> legacyAttdefScopeJoins;
        std::size_t legacyAttdefScopeBytes{0},legacyAttdefScopeWork{0};
        std::size_t maxLegacyAttdefScopeBytes{64u*1024u*1024u},maxLegacyAttdefScopeWork{64u*1024u*1024u};
        bool legacyAttdefScopeFailed{false};
        // Selected AC1018 ENTITIES source/dispatch evidence only; no output
        // or generic compound/namespace authority consumes this map.
        struct LegacyEntitiesCompoundJoin {
            std::shared_ptr<const IdentityInput> identity;
            std::shared_ptr<const EntitiesCompoundAudit> audit;
            std::size_t proof{0},ownerRecord{DRW_DxfIdentitySource::NoIndex};
            std::uint32_t root{0},attribute{0},footer{0};
        };
        std::map<std::uint32_t,std::shared_ptr<const LegacyEntitiesCompoundJoin>> legacyEntitiesCompoundJoins;
        std::size_t legacyEntitiesCompoundBytes{0},legacyEntitiesCompoundWork{0};
        std::size_t maxLegacyEntitiesCompoundBytes{64u*1024u*1024u},maxLegacyEntitiesCompoundWork{64u*1024u*1024u};
        bool legacyEntitiesCompoundFailed{false};
        // AC1018 opt-in observation only. Never consumed by modern identity,
        // structural-origin, graph or output authority paths.
        std::shared_ptr<const IdentityInput> legacyIdentityObservation,legacyIdentityObservationOwner;
        // Independent private copies bind the context and source owners until
        // successful import completion. No diagnostic accessor is provided.
        std::shared_ptr<const EntitiesReadContext> legacyIdentityContextSnapshot;
        std::shared_ptr<const DRW_DxfIdentitySource> legacyIdentitySourceOwner;
        const dxfRW* legacyIdentityReadInput{nullptr};
        std::size_t legacyIdentityBytes{0},legacyIdentityWork{0};
        bool legacyIdentityCaptureFailed{false};
        std::shared_ptr<const IdentityInput> identityInput,identityInputOwner;
        std::shared_ptr<const IdentityAudit> identityAudit,identityAuditOwner;
        std::size_t identityBytes{0},identityWork{0};
        std::size_t maxIdentityBytes{64u*1024u*1024u},maxIdentityWork{64u*1024u*1024u};
        bool identityCaptureFailed{false};
        struct StructuralInput {
            const void* container{nullptr};std::uint64_t generation{0},containerId{0};
            std::size_t index{0};
            dxfRW::DxfStructuralSourceView::Kind kind{dxfRW::DxfStructuralSourceView::Kind::None};
            std::pair<bool,std::uint8_t> originalState;
            std::shared_ptr<const DRW_TableEntry> model;
            std::shared_ptr<const DRW_RawDxfObject> raw;
            std::shared_ptr<const EntitiesReadContext> context;
            std::shared_ptr<const DRW_DxfObjectPhysicalSource> physical,physicalOwner;
            DRW_DxfObjectPhysicalSource::Status physicalStatus{DRW_DxfObjectPhysicalSource::Status::NotCaptured};
            bool paired{false};
            // AC1018 opt-in captured-field replay diagnostic only: it does
            // not qualify the resource, its graph, or output eligibility.
            bool legacyBlockRecordReplayMatched{false};
            // Diagnostic inventory only; all owner and output gates remain separate.
            dx_legacy_block_record_source::Audit legacyBlockRecordProfile;
        };
        struct StructuralPending {
            StructuralInput input;const DRW_TableEntry* model{nullptr};const DRW_RawDxfObject* raw{nullptr};
        };
        struct StructuralAudit {
            std::shared_ptr<const StructuralInput> input;
            std::shared_ptr<const IdentityAudit> identities;
            std::size_t physical{DRW_DxfIdentitySource::None};
            std::size_t index{0};
            bool bodyMatched{false},stateComplete{false},originBound{false};
            bool legacyPlotRootBodyMatched{false},legacyPlotRootOriginBound{false};
        };
        std::map<std::uint32_t,StructuralPending> structuralPending;
        std::map<std::uint32_t,std::shared_ptr<const StructuralInput>> structuralInputs;
        std::vector<std::shared_ptr<const StructuralInput>> structuralInputOwners;
        // Opt-in AC1018 BLOCK_RECORD XDICTIONARY targets only. Value zero
        // records multiple owners; it is retained as ambiguous evidence and
        // can never satisfy the selected source/owner join.
        std::map<std::uint32_t,std::uint32_t> legacyBlockRecordExtensionDictionaries;
        // Selected hard-owner descendants of an opted-in AC1018 BLOCK_RECORD
        // XDICTIONARY. This is source capture only; it does not admit output.
        std::map<std::uint32_t,std::uint32_t> legacyBlockRecordDictionaryOwners;
        std::map<std::uint32_t,std::shared_ptr<const StructuralAudit>> structuralAudits;
        std::vector<std::shared_ptr<const StructuralAudit>> structuralAuditOwners;
        std::size_t structuralRecords{0},structuralBytes{0},structuralWork{0};
        std::size_t maxStructuralRecords{100000u},maxStructuralBytes{64u*1024u*1024u},maxStructuralWork{64u*1024u*1024u};
        bool structuralCaptureFailed{false};
        struct LegacyBlockRecordXDictionaryChain {
            std::shared_ptr<const IdentityInput> identity;
            std::shared_ptr<const StructuralInput> ownerStructural,rootStructural,childStructural;
            std::shared_ptr<const DRW_Dictionary> rootModel,childModel;
            std::shared_ptr<const DRW_SortEntsTable> sortEntsModel;
            std::shared_ptr<const DRW_RawDxfObject> sortEntsRaw;
            std::shared_ptr<const DRW_XRecord> xrecordModel;
            std::shared_ptr<const DRW_RawDxfObject> xrecordRaw;
            std::size_t blockRecord{DRW_DxfIdentitySource::NoIndex};
            std::size_t root{DRW_DxfIdentitySource::NoIndex};
            std::size_t sortEnts{DRW_DxfIdentitySource::NoIndex};
            std::size_t child{DRW_DxfIdentitySource::NoIndex};
            std::size_t xrecord{DRW_DxfIdentitySource::NoIndex};
            std::uint32_t ownerHandle{0},rootHandle{0},sortEntsHandle{0},childHandle{0},xrecordHandle{0};
        };
        std::map<std::uint32_t,std::shared_ptr<const LegacyBlockRecordXDictionaryChain>>
            legacyBlockRecordXDictionaryChains;
        std::size_t legacyBlockRecordXDictionaryBytes{0},legacyBlockRecordXDictionaryWork{0};
        std::size_t maxLegacyBlockRecordXDictionaryBytes{64u*1024u*1024u};
        std::size_t maxLegacyBlockRecordXDictionaryWork{64u*1024u*1024u};
        bool legacyBlockRecordXDictionaryFailed{false};
        struct LegacyBlockRecordAppIdProvider {
            std::shared_ptr<const DRW_TableEntry> model;
            std::shared_ptr<const DRW_RawDxfObject> raw;
            std::size_t ownerNameGroup{DRW_DxfIdentitySource::NoIndex};
            std::size_t providerRecord{DRW_DxfIdentitySource::NoIndex};
            std::size_t providerNameGroup{DRW_DxfIdentitySource::NoIndex};
            std::uint64_t ownerNameOrdinal{0},ownerNameBegin{0},ownerNameEnd{0};
            std::uint64_t providerNameOrdinal{0},providerNameBegin{0},providerNameEnd{0};
            std::uint32_t handle{0};
        };
        struct LegacyBlockRecordAppIdJoin {
            struct XdataObjectId {
                std::shared_ptr<const DRW_TableEntry> targetModel;
                std::shared_ptr<const DRW_RawDxfObject> targetRaw;
                std::shared_ptr<const StructuralInput> targetStructural;
                std::size_t ownerGroup{DRW_DxfIdentitySource::NoIndex};
                std::size_t targetRecord{DRW_DxfIdentitySource::NoIndex};
                std::size_t targetNameGroup{DRW_DxfIdentitySource::NoIndex};
                std::uint64_t ownerOrdinal{0},ownerBegin{0},ownerEnd{0};
                std::uint64_t targetNameOrdinal{0},targetNameBegin{0},targetNameEnd{0};
                std::uint32_t handle{0},tableHandle{0};
            };
            std::shared_ptr<const IdentityInput> identity;
            std::shared_ptr<const WholeSourceInput> wholeInput;
            std::shared_ptr<const StructuralInput> ownerStructural;
            std::size_t ownerRecord{DRW_DxfIdentitySource::NoIndex};
            std::size_t tableRecord{DRW_DxfIdentitySource::NoIndex};
            std::uint32_t ownerHandle{0},tableHandle{0},providerHandle{0};
            std::array<LegacyBlockRecordAppIdProvider,4> providers{};
            std::size_t providerCount{0};
            bool hasXdataObjectId{false};
            XdataObjectId xdataObjectId;
            std::size_t retainedBytes{0},work{0};
        };
        std::map<std::uint32_t,std::shared_ptr<const LegacyBlockRecordAppIdJoin>>
            legacyBlockRecordAppIdJoins;
        std::size_t legacyBlockRecordAppIdBytes{0},legacyBlockRecordAppIdWork{0};
        std::size_t maxLegacyBlockRecordAppIdBytes{64u*1024u*1024u};
        std::size_t maxLegacyBlockRecordAppIdWork{64u*1024u*1024u};
        bool legacyBlockRecordAppIdCaptureFailed{false};
        struct LayoutRoleAudit {
            enum class State {NotCaptured,Reading,ImportFailed,ContextMismatch,SourceNotReady,CaptureFailed,NoLayouts,
                MissingRoot,AmbiguousRoot,MissingBody,MissingLayoutDictionary,WrongOwner,InvalidNames,ReferenceMismatch,Matched};
            State state{State::SourceNotReady};
            const void* container{nullptr};std::uint64_t generation{0},containerId{0};
            std::shared_ptr<const IdentityInput> identity;
            std::shared_ptr<const IdentityAudit> identities;
            std::vector<std::shared_ptr<const StructuralAudit>> structural;
            std::vector<std::shared_ptr<const LayoutAudit>> layouts;
            std::size_t blocks{0},dictionaryEntries{0},associations{0};
            std::uint32_t root{0},layoutDictionary{0},firstHandle{0};
        };
        std::shared_ptr<const LayoutRoleAudit> layoutRoleAudit,layoutRoleOwner;
        std::size_t layoutRoleBytes{0},layoutRoleWork{0};
        std::size_t maxLayoutRoleBytes{64u*1024u*1024u},maxLayoutRoleWork{64u*1024u*1024u};
        bool layoutRoleCaptureFailed{false};
        struct EntitiesRoleAudit {
            enum class State {NotCaptured,Reading,ImportFailed,ContextMismatch,CaptureFailed,SourceNotReady,NoSelected,SelectedRolesReady,Unqualified};
            enum class Reason {Matched,UnsupportedPrimary,BodyNotReady,OriginMismatch,OwnerMissing,NotLayoutBlock,InactivePaper,SpaceConflict,LayoutConflict,TextUnqualified};
            struct Row {
                std::size_t section{0},record{0},physical{0},layoutGroup{0};
                std::uint32_t self{0},wireOwner{0},block{0},layout{0};
                Reason reason{Reason::BodyNotReady};bool primary{false},paper{false},spacePresent{false},layoutPresent{false};
            };
            State state{State::SourceNotReady};
            const void* container{nullptr};std::uint64_t generation{0},containerId{0};
            std::shared_ptr<const LayoutRoleAudit> graph;
            std::vector<std::shared_ptr<const EntitiesCompoundAudit>> scopes;
            std::vector<Row> rows;
            std::size_t selected{0},matched{0},unsupported{0};
        };
        std::shared_ptr<const EntitiesRoleAudit> entitiesRoleAudit,entitiesRoleOwner;
        std::size_t entitiesRoleBytes{0},entitiesRoleWork{0};
        std::size_t maxEntitiesRoleBytes{64u*1024u*1024u},maxEntitiesRoleWork{64u*1024u*1024u};
        bool entitiesRoleCaptureFailed{false};
        struct BlockRoleAudit {
            enum class State {NotCaptured,Reading,ImportFailed,ContextMismatch,CaptureFailed,SourceNotReady,NoScopes,RolesReady,Unqualified};
            enum class Reason {Matched,InvalidBoundary,NotPublished,SourceNotReady,OriginMismatch,BodyNotReady,UnsupportedPrimary,
                OwnerMissing,WrongPlacement,DuplicateDefinition,SpaceConflict,LayoutConflict,LayoutUnresolved,TextUnqualified};
            struct Scope {
                std::size_t section{0},first{0},last{0};std::uint32_t handle{0},block{0},layout{0};
                Reason reason{Reason::NotPublished};bool boundary{false},paper{false},definition{false};
                std::shared_ptr<const BlockOriginAudit> origin;
                std::shared_ptr<const dx_block_membership::Audit> membership;
                std::shared_ptr<const StructuralAudit> record;
                std::vector<std::pair<std::size_t,std::shared_ptr<const CompoundBody>>> bodies;
                std::vector<std::pair<std::size_t,std::shared_ptr<const TableBody>>> tableBodies;
            };
            struct Row {
                std::size_t scope{0},physical{0},parent{0},layoutGroup{0};std::uint32_t self{0},wireOwner{0},block{0},layout{0};
                Reason reason{Reason::BodyNotReady};bool endpoint{false},primary{false},selected{false},paper{false},definition{false},spacePresent{false},layoutPresent{false};
                int space{0};
            };
            State state{State::SourceNotReady};const void* container{nullptr};std::uint64_t generation{0},containerId{0};
            std::shared_ptr<const IdentityInput> identity;std::shared_ptr<const IdentityAudit> identities;
            std::shared_ptr<const LayoutRoleAudit> graph;
            std::vector<Scope> scopes;std::vector<Row> rows;
            std::size_t records{0},published{0};bool censusComplete{false};
        };
        std::shared_ptr<const BlockRoleAudit> blockRoleAudit,blockRoleOwner;
        std::size_t blockRoleBytes{0},blockRoleWork{0};
        std::size_t maxBlockRoleBytes{64u*1024u*1024u},maxBlockRoleWork{64u*1024u*1024u};
        bool blockRoleCaptureFailed{false};
        struct ResourceOriginInput {
            const void* container{nullptr};std::uint64_t generation{0},containerId{0};std::size_t index{0};
            dxfRW::DxfResourceSourceView::Kind kind{dxfRW::DxfResourceSourceView::Kind::None};
            std::shared_ptr<const DRW_TableEntry> model;std::shared_ptr<const DRW_RawDxfObject> raw;
            std::shared_ptr<const DRW_TableEntry> sourceModel;
            std::shared_ptr<const EntitiesReadContext> context;
            std::pair<bool,std::uint8_t> state;bool payloadComplete{false},paired{false};
        };
        struct ResourceOriginPending {
            ResourceOriginInput input;const DRW_TableEntry* model{nullptr};const DRW_RawDxfObject* raw{nullptr};
        };
        struct ResourceOriginAudit {
            std::shared_ptr<const ResourceOriginInput> input;std::shared_ptr<const IdentityAudit> identities;
            std::size_t index{0},physical{DRW_DxfIdentitySource::None};bool bodyMatched{false},stateComplete{false},originBound{false};
            bool legacyPlotLayerBodyMatched{false},legacyPlotLayerOriginBound{false};
        };
        std::map<std::uint32_t,ResourceOriginPending> resourceOriginPending;
        std::map<std::uint32_t,std::shared_ptr<const ResourceOriginInput>> resourceOriginInputs;
        std::vector<std::shared_ptr<const ResourceOriginInput>> resourceOriginInputOwners;
        std::map<std::uint32_t,std::shared_ptr<const ResourceOriginAudit>> resourceOriginAudits;
        std::vector<std::shared_ptr<const ResourceOriginAudit>> resourceOriginAuditOwners;
        std::size_t resourceOriginRecords{0},resourceOriginRawOnly{0},resourceOriginBytes{0},resourceOriginWork{0};
        std::size_t maxResourceOriginRecords{100000u},maxResourceOriginBytes{64u*1024u*1024u},maxResourceOriginWork{64u*1024u*1024u};
        bool resourceOriginCaptureFailed{false};
        struct PlotSourceInput {
            const void* container{nullptr};std::uint64_t generation{0},containerId{0};std::size_t index{0};
            std::shared_ptr<const DRW_RawDxfObject> raw;
            std::shared_ptr<const DRW_DictionaryWithDefault> model;
            std::shared_ptr<const EntitiesReadContext> context;
            std::pair<bool,std::uint8_t> originalState{};
            bool dictionary{false},paired{false};
        };
        struct PlotSourcePending {PlotSourceInput input;const DRW_TableEntry* model{nullptr};const DRW_RawDxfObject* raw{nullptr};};
        struct PlotSourceRecord {
            std::shared_ptr<const PlotSourceInput> input;std::size_t physical{DRW_DxfIdentitySource::None};
            std::vector<dx_tableResourceReference> references;
            bool bodyMatched{false},originBound{false};
        };
        struct PlotSourceAudit {
            enum class State {NotCaptured,Reading,ImportFailed,ContextMismatch,CaptureFailed,SourceNotReady,NoSources,SourcesReady,Unqualified};
            State state{State::SourceNotReady};const void* container{nullptr};std::uint64_t generation{0},containerId{0};
            std::shared_ptr<const IdentityInput> identity;std::shared_ptr<const IdentityAudit> identities;
            std::shared_ptr<const StructuralAudit> root;
            std::size_t rootKeyGroup{DRW_DxfIdentitySource::None},rootTargetGroup{DRW_DxfIdentitySource::None};
            std::map<std::uint32_t,std::shared_ptr<const PlotSourceRecord>> records;
            std::set<std::uint32_t> plotTargets;
            std::uint32_t dictionary{0},defaultTarget{0};std::size_t physicalRecords{0},namedTargets{0};
        };
        std::map<std::uint32_t,PlotSourcePending> plotSourcePending;
        std::map<std::uint32_t,std::shared_ptr<const PlotSourceInput>> plotSourceInputs;
        std::vector<std::shared_ptr<const PlotSourceInput>> plotSourceInputOwners;
        std::shared_ptr<const PlotSourceAudit> plotSourceAudit,plotSourceOwner;
        std::size_t plotSourceRecords{0},plotSourceGroups{0},plotSourceBytes{0},plotSourceWork{0};
        std::size_t maxPlotSourceRecords{100000u},maxPlotSourceGroups{4000000u},maxPlotSourceBytes{64u*1024u*1024u},maxPlotSourceWork{128u*1024u*1024u};
        bool plotSourceCaptureFailed{false};
        struct ViewUcsAudit;
        struct ViewUcsRecord;
        struct RenderingSourceAudit;
        struct RenderingSourceRecord;
        struct TableReferenceAudit {
            enum class State {NotCaptured,Reading,ImportFailed,ContextMismatch,CaptureFailed,SourceNotReady,NoTables,NoReferences,ReferencesReady,Unqualified};
            enum class Reason {Matched,NullValue,NullRequired,MissingTarget,WrongKind,OriginalTargetUnavailable,AmbiguousOrigin,WrongCellBlock};
            enum class Provider {Structural,Layout,Entities,Blocks,Resource,PlotSource,ViewUcs,Rendering};
            struct Target {
                Provider provider{Provider::Structural};std::size_t physical{DRW_DxfIdentitySource::None};
                std::uint32_t block{0};bool ambiguous{false};
                std::shared_ptr<const StructuralAudit> structural;
                std::shared_ptr<const LayoutAudit> layout;
                std::shared_ptr<const ViewUcsRecord> viewUcs;
                std::shared_ptr<const ResourceOriginAudit> resource;
                std::shared_ptr<const PlotSourceRecord> plot;
                std::shared_ptr<const RenderingSourceRecord> rendering;
            };
            struct Row {
                std::uint32_t table{0},target{0},cellBlock{0};std::size_t group{0},physical{DRW_DxfIdentitySource::None};
                dx_attdef_source::Role role{dx_attdef_source::Role::None};Reason reason{Reason::OriginalTargetUnavailable};
            };
            State state{State::SourceNotReady};const void* container{nullptr};std::uint64_t generation{0},containerId{0};
            std::shared_ptr<const IdentityInput> identity;std::shared_ptr<const IdentityAudit> identities;
            std::shared_ptr<const EntitiesRoleAudit> entities;std::shared_ptr<const BlockRoleAudit> blocks;
            std::shared_ptr<const PlotSourceAudit> plots;
            std::shared_ptr<const ViewUcsAudit> views;
            std::shared_ptr<const RenderingSourceAudit> renderings;
            std::vector<std::shared_ptr<const TableBody>> tables;
            std::map<std::uint32_t,Target> targets;
            std::vector<Row> rows;
        };
        std::shared_ptr<const TableReferenceAudit> tableReferenceAudit,tableReferenceOwner;
        std::size_t tableReferenceBytes{0},tableReferenceWork{0};
        std::size_t maxTableReferenceBytes{64u*1024u*1024u},maxTableReferenceWork{64u*1024u*1024u},maxTableReferenceRows{200000u};
        bool tableReferenceCaptureFailed{false};
        struct RenderingInput {
            const void* container{nullptr};std::uint64_t generation{0},containerId{0};std::size_t index{0};
            // Owned observation has null model/source and Phase::None; no
            // borrowed callback pointer survives in an immutable input.
            dxfRW::DxfRenderingSourceView original;
            DRW_DxfVisualStyleProperties typedVisualProperties,rawVisualProperties;
            bool visualPropertiesCaptured{false};
            std::shared_ptr<const DRW_TableEntry> typedModel,rawModel;
            std::shared_ptr<const DRW_RawDxfObject> typedRaw,rawRaw;
            std::shared_ptr<const EntitiesReadContext> context;
            std::shared_ptr<const DRW_DxfObjectPhysicalSource> physical,physicalOwner;
            DRW_DxfObjectPhysicalSource::Status physicalStatus{DRW_DxfObjectPhysicalSource::Status::NotCaptured};
            bool actualPair{false},rawStable{false},stateStable{false};
        };
        struct RenderingPending {RenderingInput input;const DRW_TableEntry* model{nullptr};const DRW_RawDxfObject* raw{nullptr};};
        struct RenderingInputRow {
            std::shared_ptr<const RenderingInput> input;
            std::size_t physical{DRW_DxfIdentitySource::None};bool originBound{false};
            std::shared_ptr<const DRW_TableEntry> replayedModel;
            dxfRW::DxfRenderingSourceView replayedState;
            DRW_DxfVisualStyleProperties replayedVisualProperties;
            bool replayDecoded{false},modeledStateMatched{false};
        };
        struct RenderingInputAudit {
            enum class State {NotCaptured,Reading,ImportFailed,ContextMismatch,CaptureFailed,SourceNotReady,NoInputs,InputsCaptured,Unqualified};
            State state{State::SourceNotReady};const void* container{nullptr};std::uint64_t generation{0},containerId{0};
            std::shared_ptr<const IdentityInput> identity;std::shared_ptr<const IdentityAudit> identities;
            std::map<std::uint32_t,RenderingInputRow> rows;std::size_t physicalRecords{0};
        };
        std::map<std::uint32_t,RenderingPending> renderingPending;
        std::map<std::uint32_t,std::shared_ptr<const RenderingInput>> renderingInputs;
        std::vector<std::shared_ptr<const RenderingInput>> renderingInputOwners;
        std::shared_ptr<const RenderingInputAudit> renderingAudit,renderingAuditOwner;
        std::size_t renderingRecords{0},renderingGroups{0},renderingBytes{0},renderingWork{0};
        std::size_t renderingInputBytes{0},renderingInputWork{0};
        std::size_t maxRenderingRecords{100000u},maxRenderingGroups{4000000u},maxRenderingBytes{64u*1024u*1024u},maxRenderingWork{128u*1024u*1024u};
        bool renderingCaptureFailed{false};
        std::size_t renderingReplayRecords{0},renderingReplayBytes{0},renderingReplayWork{0};
        std::size_t maxRenderingReplayBytes{64u*1024u*1024u},maxRenderingReplayWork{128u*1024u*1024u};
        bool renderingReplayFailed{false},renderingReplayLimited{false};
        struct RenderingPresetRoot {
            std::shared_ptr<const StructuralAudit> dictionary;
            std::vector<std::size_t> fields;
            std::string key;std::size_t keyGroup{DRW_DxfIdentitySource::None},targetGroup{DRW_DxfIdentitySource::None};
        };
        struct RenderingSourceRecord {
            std::shared_ptr<const RenderingInput> input;
            dx_visualstyle_source::Audit profile;
            dx_rendersettings_source::Audit preset;
            std::shared_ptr<const RenderingPresetRoot> presetRoot;
            std::vector<dx_tableResourceReference> references;
            std::vector<std::size_t> physicalFields;
            std::size_t index{0},physical{DRW_DxfIdentitySource::None},nameGroup{DRW_DxfIdentitySource::None},targetGroup{DRW_DxfIdentitySource::None};
            bool bodyMatched{false},originBound{false},namedTarget{false},wrongOwner{false};
        };
        struct RenderingSourceAudit {
            enum class State {NotCaptured,Reading,ImportFailed,ContextMismatch,CaptureFailed,Limited,SourceNotReady,NoSources,SourcesReady,Unqualified};
            State state{State::SourceNotReady};const void* container{nullptr};std::uint64_t generation{0},containerId{0};
            std::shared_ptr<const RenderingInputAudit> inputs;
            std::shared_ptr<const StructuralAudit> root,dictionary;
            std::vector<std::size_t> rootFields,dictionaryFields;
            std::size_t rootKeyGroup{DRW_DxfIdentitySource::None},rootTargetGroup{DRW_DxfIdentitySource::None};
            std::map<std::uint32_t,std::shared_ptr<const RenderingSourceRecord>> records;
            std::map<std::uint32_t,std::shared_ptr<const RenderingPresetRoot>> presetRoots;
            std::vector<std::shared_ptr<const RenderingSourceRecord>> owners;
            std::size_t physicalRecords{0};
        };
        std::shared_ptr<const RenderingSourceAudit> renderingSourceAudit,renderingSourceOwner;
        std::size_t renderingSourceBytes{0},renderingSourceWork{0};
        std::size_t maxRenderingSourceBytes{64u*1024u*1024u},maxRenderingSourceWork{128u*1024u*1024u};
        bool renderingSourceFailed{false},renderingSourceLimited{false};
        struct ViewUcsInput {
            const void* container{nullptr};std::uint64_t generation{0},containerId{0};std::size_t index{0};
            bool view{false},paired{false},payloadComplete{false};std::pair<bool,std::uint8_t> state;
            std::shared_ptr<const DRW_TableEntry> model;std::shared_ptr<const DRW_RawDxfObject> raw;
            std::shared_ptr<const EntitiesReadContext> context;
        };
        struct ViewUcsPending {ViewUcsInput input;const DRW_TableEntry* model{nullptr};const DRW_RawDxfObject* raw{nullptr};};
        struct ViewUcsRecord {
            std::shared_ptr<const ViewUcsInput> input;dx_viewucs_source::Audit profile;
            std::size_t physical{DRW_DxfIdentitySource::None};bool bodyMatched{false},originBound{false},stateComplete{false};
            std::vector<dx_tableResourceReference> references;
        };
        struct ViewUcsAudit {
            enum class State {NotCaptured,Reading,ImportFailed,ContextMismatch,CaptureFailed,SourceNotReady,NoSources,SourcesReady,Unqualified};
            State state{State::SourceNotReady};const void* container{nullptr};std::uint64_t generation{0},containerId{0};
            std::shared_ptr<const IdentityInput> identity;std::shared_ptr<const IdentityAudit> identities;
            std::map<std::uint32_t,std::shared_ptr<const ViewUcsRecord>> records;std::size_t physicalRecords{0};
        };
        std::map<std::uint32_t,ViewUcsPending> viewUcsPending;
        std::map<std::uint32_t,std::shared_ptr<const ViewUcsInput>> viewUcsInputs;
        std::vector<std::shared_ptr<const ViewUcsInput>> viewUcsInputOwners;
        std::shared_ptr<const ViewUcsAudit> viewUcsAudit,viewUcsOwner;
        std::size_t viewUcsRecords{0},viewUcsGroups{0},viewUcsBytes{0},viewUcsWork{0};
        std::size_t viewUcsInputBytes{0},viewUcsInputWork{0};
        std::size_t maxViewUcsRecords{100000u},maxViewUcsGroups{4000000u},maxViewUcsBytes{64u*1024u*1024u},maxViewUcsWork{128u*1024u*1024u};
        bool viewUcsCaptureFailed{false};
        struct DependencyAudit {
            enum class State {NotCaptured,Reading,ImportFailed,ContextMismatch,CaptureFailed,SourceNotReady,NoSources,OriginalTargetsMatched,Unqualified};
            enum class Reason {Matched,NullOptional,Inherited,Literal,OriginalTableOwner,MissingTarget,WrongKind,OriginalUnavailable,
                MissingName,AmbiguousName,NameSourceUnavailable,InvalidName,UnknownRole,NullRequired,WrongOwner,OwnershipCycle,OwnershipUnknown,
                CoupledTargetMismatch,CoupledTargetUnavailable,Inactive};
            // Effective original edge policy, separate from its physical code.
            enum class Ownership {None,PhysicalHard,DictionaryFlagHard,ExplicitSoft,Unqualified};
            struct Node {
                std::uint32_t handle{0};std::size_t physical{DRW_DxfIdentitySource::None};
                dx_tableResourceFamily family{dx_tableResourceFamily::Entity};
                std::shared_ptr<const ResourceOriginAudit> resource;
                std::shared_ptr<const StructuralAudit> structural;
                std::shared_ptr<const PlotSourceRecord> plot;
                std::shared_ptr<const LayoutAudit> layout;
                std::shared_ptr<const ViewUcsRecord> viewUcs;
                std::shared_ptr<const RenderingSourceRecord> rendering;
                std::array<int,3> layoutModes{{-1,-1,-1}};
                std::array<std::size_t,3> layoutModeGroups{{DRW_DxfIdentitySource::None,DRW_DxfIdentitySource::None,DRW_DxfIdentitySource::None}};
                std::shared_ptr<const TableBody> table;std::size_t tableRecord{0};
                std::shared_ptr<const EntitiesRoleAudit> entities;
                std::shared_ptr<const BlockRoleAudit> blocks;std::size_t entityRow{0};
                bool entity{false};std::uint32_t originalOwner{0};
                std::vector<dx_tableResourceReference> references;
            };
            struct Row {
                std::uint32_t source{0},target{0};std::size_t group{DRW_DxfIdentitySource::None};int code{0};
                dx_tableResourceRole role{dx_tableResourceRole::Unknown};Reason reason{Reason::OriginalUnavailable};
                Ownership ownership{Ownership::None};std::size_t dictionaryFlagGroup{DRW_DxfIdentitySource::None};
                int mode{-1};std::size_t modeGroup{DRW_DxfIdentitySource::None};
                // Original TABLE geometry pair only; preserve each physical
                // role and its own target even when the other side disagrees.
                bool geometryCoupled{false};std::size_t coupledGroup{DRW_DxfIdentitySource::None};std::uint32_t coupledTarget{0};
                bool present{true},name{false};UTF8STRING key;
            };
            struct NamedTarget {std::uint32_t handle{0};bool ambiguous{false};};
            State state{State::SourceNotReady};const void* container{nullptr};std::uint64_t generation{0},containerId{0};
            std::shared_ptr<const TableReferenceAudit> targets;
            std::map<std::uint32_t,Node> nodes;
            std::map<std::pair<dx_tableResourceFamily,UTF8STRING>,NamedTarget> names;
            std::array<std::size_t,7> physicalNames{},backedNames{};
            std::array<bool,7> nameCensusComplete{};
            std::vector<Row> rows;std::size_t unavailableSources{0};
            std::size_t physicalEntityRows{0},backedEntityRows{0},entityReferences{0};
            std::size_t physicalLayoutRows{0},backedLayoutRows{0},layoutReferences{0};
        };
        std::shared_ptr<const DependencyAudit> dependencyAudit,dependencyOwner;
        std::size_t dependencyBytes{0},dependencyWork{0},dependencyRowsReserved{0};
        std::size_t maxDependencyBytes{128u*1024u*1024u},maxDependencyWork{128u*1024u*1024u},maxDependencyRows{400000u};
        bool dependencyCaptureFailed{false};
    } m_tableDxfSource;
    friend class DxIfaceTableSourceTestAccess;
    struct ClassEvidenceImport {
        dx_class_evidence::Result result;
        DRW_DwgClassSourceReport source;
        std::shared_ptr<const dx_class_evidence::Rows> rows;
        std::size_t retainedBytes{0};
        std::uint16_t codePage{0};
        bool codePagePresent{false}, codePageRecognized{false};
        bool rowsSeen{false}, sourceSeen{false}, closed{false};
    };
    std::map<std::uint64_t, ClassEvidenceImport> m_classEvidenceImports;
    dx_class_evidence::Result m_classEvidenceFailure;
    std::uint64_t m_classEvidenceAttempt{0}, m_classEvidenceGeneration{0}, m_classEvidenceHighWater{0};
    std::shared_ptr<const DwgVerifiedLineLayerRead> m_ac1024LineLayerReadToken;
    std::shared_ptr<const DwgVerifiedLineLayerRead> m_ac1024BlockWitnessReadToken;
    const dx_data* m_ac1024BlockWitnessOwner{nullptr};
    std::uint64_t m_ac1024BlockWitnessGeneration{0u};
    bool m_ac1024BlockWitnessRequired{false};
    bool m_ac1024GeneratedBlockCandidate{false};
    const void* m_classEvidenceOwner{nullptr};
    std::size_t m_classEvidenceBytes{0}, m_classEvidenceByteLimit{DRW::kMaxDwgClassSourceBytes};
    std::size_t m_classEvidenceCountLimit{1024u};
    bool m_classEvidenceFallback{true};
    std::map<std::uint64_t, DRW_DwgClassSourceReport> m_classSourceReports;
    DRW_DwgClassSourceReport m_classSourceFailure;
    std::uint64_t m_classSourceFailureGeneration{0};
    std::size_t m_classSourceRetainedBytes{0};
    std::size_t m_classSourceByteLimit{DRW::kMaxDwgClassSourceBytes};
    std::size_t m_classSourceReportLimit{1024u};
    friend class DxIfaceDwgClassSourceTestAccess;
    // Bounded evidence for one legacy import; never changes import success or
    // authorizes output on its own.
    dx_legacy_frame_census::Capture m_legacyFrameTypeCensus;
    bool legacyClassFrameCount(std::uint16_t classNumber,
                               std::size_t& count) const noexcept;
    struct AcdsRawDxfSectionBaseline {
        std::uint64_t generation{0};
        std::size_t sectionIndex{0};
        DRW_RawDxfSection section;
    };
    // Exact import-time opaque carrier, not a semantic/kernel verdict. Charged
    // as a second owner to the existing raw-section groups/bytes budget.
    std::list<AcdsRawDxfSectionBaseline> m_acdsRawDxfSectionBaselines;
    bool m_acdsRawDxfSectionCaptureFailed{false};
    // Captured only by the original reader during the active class-read
    // attempt. The self owner makes copied/moved containers ineligible.
    struct DwgClassObjectPublication {
        DRW_DwgFramePublication publication;
        std::uint64_t generation{0u};
        std::uint64_t attempt{0u};
    };
    DwgClassObjectPublication m_ac1021DictionaryVarPublication;
    const dx_data* m_ac1021DictionaryVarSourceOwner{nullptr};
    bool m_ac1021DictionaryVarCaptureFailed{false};
    std::optional<DRW_DwgAc1027LayerSource> m_ac1027DefaultLayerSource;
    struct Ac1027LayerPublication {
        std::uint32_t handle{0u}, offset{0u};
        std::uint64_t ordinal{0u}, generation{0u};
        DRW_DwgFrameOffsetSpace space{DRW_DwgFrameOffsetSpace::Unknown};
        bool duplicate{false}, valid{false};
    } m_ac1027LayerPublication;
    std::uint64_t m_ac1027DefaultLayerGeneration{0u};
    bool m_ac1027DefaultLayerDuplicate{false};
    struct Ac1024LayerPublication {
        std::uint32_t handle{0u}, offset{0u};
        std::uint64_t ordinal{0u}, generation{0u};
        DRW_DwgFrameOffsetSpace space{DRW_DwgFrameOffsetSpace::Unknown};
        bool valid{false};
    };
    std::map<std::uint32_t, DRW_DwgAc1024LayerSource> m_ac1024LayerSources;
    std::map<std::uint32_t, Ac1024LayerPublication> m_ac1024LayerPublications;
    std::uint64_t m_ac1024LayerGeneration{0u};
    bool m_ac1024LayerEvidenceFailed{false};
    std::optional<dwgHandle> m_ac1027HeaderMaterialSource;
    std::uint64_t m_ac1027HeaderMaterialGeneration{0u};
    bool m_ac1027HeaderMaterialDuplicate{false};
    std::optional<dwgHandle> m_ac1024HeaderMaterialSource;
    std::shared_ptr<const dwgHandle> m_ac1024HeaderMaterialBaseline;
    std::uint64_t m_ac1024HeaderMaterialGeneration{0u};
    bool m_ac1024HeaderMaterialDuplicate{false};
    // Sticky while this aggregate may retain data from an AC1027 DWG import.
    bool m_unqualifiedAc1027DwgImport{false};
    struct StandardDwgObjectFrame {
        DRW_UnsupportedObject raw;
        DRW_DwgFramePublication publication;
        DRW_DwgDictionaryMembership dictionaryMembership;
        DRW_DwgGroupMembership groupMembership;
        // Import-matched canonical model. Never refreshed from editable state
        // at export, and never itself evidence of actual output preservation.
        std::shared_ptr<const DRW_TableEntry> typedBaseline;
        std::uint64_t generation{0};
        std::uint16_t sourceCodePageId{0};
        bool sourceCodePageFieldPresent{false};
        bool sourceCodePageRecognized{false};
        bool sourceProfileBound{false};
        bool publicationSeen{false};
        bool membershipSeen{false};
        bool payloadMatched{false};
        bool opaquePayload{false};
        // Frozen import-time source proof; never upgraded during export.
        bool legacyEedWireAtImport{false};
        bool legacyEedWireSealed{false};
        // Frozen observations from the import-matched raw reparse, never
        // inferred from the resulting scalar or refreshed at export.
        bool textDecodeObserved{false};
        std::uint32_t textDecodeIssues{0u};
        std::vector<std::uint32_t> appIdDependencies;
        std::vector<std::uint64_t> layerDependencies;
        bool hasNoObservedTextDecodeIssues() const noexcept {
            return textDecodeObserved && textDecodeIssues == 0u;
        }
    };
    // Opt-in provenance groundwork, not a replay/output certificate. The
    // immutable owner binds one actual read attempt to all selected frames.
    struct VerifiedXRecordSource {
        std::shared_ptr<const unsigned char> importToken;
        std::uint64_t generation{0u};
        DRW_UnsupportedObject raw;
        DRW_DwgFramePublication publication;
        std::shared_ptr<const DRW_TableEntry> typedBaseline;
        std::uint16_t codePage{0u};
        bool codePagePresent{false}, codePageRecognized{false};
        bool textObserved{false};
        std::uint32_t textIssues{0u};
    };
    struct VerifiedXRecordSources {
        std::shared_ptr<const unsigned char> importToken;
        std::uint64_t generation{0u};
        bool requiresTableCandidates{false};
        bool requiresTableRoundtripRoot{false};
        bool requiresTableRoundtripChildren{false};
        std::uint32_t selectedExtensionDictionary{0u},selectedTableEntity{0u};
        bool requiresReciprocalTableSource{false};
        bool requiresUnchangedTableModel{false};
        bool requiresUnchangedTableProjection{false};
        std::uint32_t selectedTableStyle{0u};
        std::uint32_t selectedStyleDictionary{0u},selectedStyleXRecord{0u},selectedCellStyleMap{0u};
        bool requiresVerifiedStyleXRecord{false};
        bool requiresVerifiedCellStyleMap{false};
        std::vector<VerifiedXRecordSource> records;
    };
    struct VerifiedTableCandidateSource {
        enum class Kind : std::uint8_t { TableContent, DataTable, TableGeometry, ExtensionDictionary, TableEntity, TableStyle, StyleExtensionDictionary, CellStyleMap, StyleControl, StyleRecord, LTypeControl, LTypeRecord };
        DRW_UnsupportedObject raw;
        std::uint64_t ordinal{0u};
        DRW_DwgFrameOffsetSpace space{DRW_DwgFrameOffsetSpace::Unknown};
        Kind kind{Kind::TableContent};
        DRW_DwgFramePublication publication;
        std::shared_ptr<const DRW_TableEntry> typedBaseline;
        std::shared_ptr<const DRW_Table> tableModel;
        std::shared_ptr<const DRW_Textstyle> styleModel;
        std::shared_ptr<const DRW_LType> ltypeModel;
    };
    struct VerifiedTableCandidateSources {
        std::shared_ptr<const unsigned char> importToken;
        std::uint64_t generation{0u};
        std::vector<VerifiedTableCandidateSource> records;
    };
    std::shared_ptr<const unsigned char> m_verifiedXRecordImportToken;
    std::shared_ptr<const VerifiedXRecordSources> m_verifiedXRecordSource;
    std::shared_ptr<const VerifiedTableCandidateSources> m_verifiedTableCandidateSource;
    struct VerifiedTableCacheSourceFrame {
        DwgVerifiedTableCacheSourceKind kind{DwgVerifiedTableCacheSourceKind::BlockRecord};
        DRW::Version version{DRW::UNKNOWNV};
        std::uint32_t handle{0u}, offset{0u};
        std::uint64_t ordinal{0u};
        DRW_DwgFrameOffsetSpace space{DRW_DwgFrameOffsetSpace::Unknown};
        std::uint32_t objectDataBitSize{0u}, handleStreamBitSize{0u};
        std::vector<std::uint8_t> body;
        std::shared_ptr<const DRW_Block_Record> blockRecordModel;
        std::shared_ptr<const DRW_Block> blockModel;
    };
    struct VerifiedTableCacheSource {
        std::shared_ptr<const unsigned char> importToken;
        std::uint64_t generation{0u};
        std::uint32_t selectedBlockRecord{0u}, selectedBlock{0u};
        std::vector<VerifiedTableCacheSourceFrame> frames;
        std::size_t retainedBytes{0u};
        bool failed{false};
    };
    std::shared_ptr<const VerifiedTableCacheSource> m_verifiedTableCacheSource;
    struct VerifiedStyleResourceSources {
        std::shared_ptr<const unsigned char> importToken;
        std::uint64_t generation{0u};
        std::vector<VerifiedTableCandidateSource> records;
    };
    std::shared_ptr<const VerifiedStyleResourceSources>
        m_verifiedStyleResourceSource;
    struct VerifiedLTypeResourceSources {
        std::shared_ptr<const unsigned char> importToken;
        std::uint64_t generation{0u};
        std::uint32_t controlHandle{0u};
        std::uint32_t ordinaryHandle{0u};
        std::uint32_t byBlockHandle{0u};
        std::uint32_t byLayerHandle{0u};
        bool normativePhantomOrder{false};
        std::vector<VerifiedTableCandidateSource> records;
    };
    std::shared_ptr<const VerifiedLTypeResourceSources>
        m_verifiedLTypeResourceSource;
    // Source-bound staging only. Never replay these bytes as DXF, and never
    // use these counts to waive strict semantic/output completeness.
    using StandardDwgFrameKey = std::pair<std::uint64_t, std::uint32_t>;
    using StandardDwgOrdinalKey = std::pair<std::uint64_t, std::uint64_t>;
    using StandardDwgLocationKey = std::pair<std::uint64_t,
        std::pair<DRW_DwgFrameOffsetSpace, std::uint32_t>>;
    struct DwgPlotSettingsSourceFrame {
        DRW_PlotSettings typedBaseline;
        DRW_DwgFramePublication publication;
        std::size_t callbackOrdinal{0u};
        bool publicationSeen{false};
    };
    std::map<StandardDwgFrameKey, DwgPlotSettingsSourceFrame>
        m_dwgPlotSettingsSources;
    std::size_t m_dwgPlotSettingsSourceRetainedBytes{0u};
    bool m_dwgPlotSettingsSourceCaptureFailed{false};
    // IMAGEDEF/reactor source correlation is deliberately separate from the
    // qualified standard-object output lane. These records never increase its
    // completeness counters or acquire output certificates by self-readback.
    struct RasterDwgNameEvent {
        std::uint64_t ordinal{0u};
        std::uint32_t handle{0u};
        UTF8STRING name;
        std::shared_ptr<const DRW_DwgTableNameSource> source;
        bool duplicate{false};
    };
    struct RasterDwgNameImport {
        std::uint64_t attempt{0u}, generation{0u}, appEvents{0u}, layerEvents{0u};
        DRW::Version version{DRW::UNKNOWNV};
        std::uint16_t codePage{0u};
        bool codePagePresent{false}, codePageRecognized{false}, closed{false}, valid{true};
        std::map<std::uint32_t, RasterDwgNameEvent> apps, layers;
        std::size_t retainedBytes{0u};
    };
    std::map<std::uint64_t, std::shared_ptr<RasterDwgNameImport>> m_rasterDwgNameImports;
    std::size_t m_rasterDwgNameBytes{0u}, m_rasterDwgNameByteLimit{64u * 1024u * 1024u};
    std::size_t m_rasterDwgNameImportLimit{1024u};
    struct RasterDwgDependency {
        enum class Binding { MissingSource, WideLayer, UnboundNameProfile, UnboundReadContext, SourceName };
        dx_raster_wire::EedToken wire;
        // Shared immutable callback owner, not another copy of its name bytes.
        std::shared_ptr<const DRW_TableEntry> source;
        // Stable map entry owned by the closed actual-read receipt. Neither
        // the entry nor its buffers may be refreshed after publication.
        std::shared_ptr<const RasterDwgNameImport> read;
        const RasterDwgNameEvent* event{nullptr};
        Binding binding{Binding::MissingSource};
    };
    struct RasterDwgObjectFrame : StandardDwgObjectFrame {
        std::uint64_t classReadAttempt{0}, classPublicationAttempt{0};
        dx_class_evidence::RasterBinding classBinding;
        bool classBindingObserved{false};
        std::shared_ptr<const RasterDwgNameImport> nameImport;
        std::size_t appIdBegin{0u}, layerBegin{0u};
        dx_raster_wire::Proof wire;
        dx_raster_wire::Profile profile;
        std::vector<RasterDwgDependency> eedDependencies;
        std::vector<dx_raster_wire::EedToken> eedStrings;
        std::uint32_t profileIssues{0};
        bool dependenciesObserved{false};
        bool wireObserved{false};
    };
    std::map<StandardDwgFrameKey, RasterDwgObjectFrame> m_rasterDwgSources;
    std::map<StandardDwgOrdinalKey, std::uint32_t> m_rasterDwgOrdinals;
    std::map<StandardDwgLocationKey, std::uint32_t> m_rasterDwgLocations;
    std::size_t m_rasterDwgSourceBytes{0};
    std::uint64_t m_rasterDwgClosedThrough{0};
    bool m_rasterDwgSourceFailed{false};
    // Import-callback snapshots, separate from editable symbol-table rows.
    // Name source bytes/profile/issues remain immutable inside DRW_AppId.
    std::map<StandardDwgFrameKey, std::shared_ptr<const DRW_AppId>>
        m_standardDwgAppIdSources;
    std::map<StandardDwgFrameKey, std::shared_ptr<const DRW_Layer>>
        m_standardDwgLayerSources;
    std::uint64_t m_standardDwgNamesClosedThrough{0u};
    std::map<StandardDwgFrameKey, StandardDwgObjectFrame> m_standardDwgObjectFrames;
    // Full raw bodies for unsupported callback families without a dedicated
    // source lane. Keyed by import generation and DWG handle; never replayed
    // to DXF without a separate output qualification proof.
    std::map<StandardDwgFrameKey, DRW_UnsupportedObject>
        m_opaqueDwgSourceFrames;
    // Immutable typed and byte payload baseline for the narrowly qualified
    // DWG OLE2FRAME-to-DXF route. Kept apart from the editable entity list.
    std::map<StandardDwgFrameKey, DRW_Ole2Frame> m_dwgOle2FrameSources;
    std::uint64_t m_dwgOle2FrameSourceGeneration{0u};
    std::size_t m_dwgOle2FrameSourceRetainedBytes{0u};
    bool m_dwgOle2FrameSourceCaptureFailed{false};
    std::set<StandardDwgFrameKey> m_opaqueDwgSourceFrameIdentities;
    std::set<StandardDwgFrameKey> m_opaqueDwgOutputQualifiedFrameIdentities;
    std::size_t m_opaqueDwgSourceFrameRetainedBytes{0u};
    std::map<StandardDwgOrdinalKey, std::uint32_t> m_standardDwgObjectOrdinals;
    std::map<StandardDwgLocationKey, std::uint32_t> m_standardDwgObjectLocations;
    std::size_t m_standardDwgObjectRetainedBytes{0};
    std::size_t m_standardDwgObjectMembershipEntries{0};
    bool m_standardDwgObjectCaptureFailed{false};
    bool m_standardDwgObjectPayloadFailed{false};
    DRW_DwgFramePublication m_dwgBlockControlPublication;
    struct LegacyBlockRecordSource {
        std::uint64_t generation{0u};
        DRW::Version version{DRW::UNKNOWNV};
        std::uint32_t handle{0u}, offset{0u};
        std::uint64_t ordinal{0u};
        DRW_DwgFrameOffsetSpace space{DRW_DwgFrameOffsetSpace::Unknown};
        std::vector<std::uint8_t> body;
    };
    std::map<std::uint32_t, LegacyBlockRecordSource> m_legacyBlockRecordSources;
    std::size_t m_legacyBlockRecordSourceBytes{0u};
    bool m_legacyBlockRecordSourceFailed{false};
    // Import-time model-space BLOCK_RECORD extension link. Keep this private
    // so an editable table row cannot manufacture a source graph edge.
    std::uint64_t m_dwgGeoHostGeneration{0u};
    std::uint32_t m_dwgGeoHostHandle{0u};
    std::uint32_t m_dwgGeoHostParent{0u};
    std::uint32_t m_dwgGeoHostDictionary{0u};
    bool m_dwgGeoHostSeen{false};
    bool m_dwgGeoHostCaptureFailed{false};
    bool m_dwgGeoHostProfile{false};
    std::uint64_t m_dwgBlockControlGeneration{0u};
    bool m_dwgBlockControlPublicationSeen{false};
    bool m_dwgBlockControlCaptureFailed{false};
    DRW_DwgFramePublication m_dwgLtypeControlPublication;
    std::uint64_t m_dwgLtypeControlGeneration{0u};
    bool m_dwgLtypeControlPublicationSeen{false};
    bool m_dwgLtypeControlCaptureFailed{false};
    std::uint64_t m_dwgLtypeDependencySubsetGeneration{0u};
    std::uint32_t m_dwgLtypeDependencySubsetControl{0u};
    std::vector<DRW_LType> m_dwgLtypeDependencySubsetSources;
    DRW_DwgFramePublication m_dwgLayerControlPublication;
    std::optional<DRW_DwgAc1024LayerControlSource> m_ac1024NoExtensionLayerControlSource;
    bool m_ac1024NoExtensionLayerControlCaptureFailed{false};
    std::uint64_t m_dwgLayerControlGeneration{0u};
    bool m_dwgLayerControlPublicationSeen{false};
    bool m_dwgLayerControlCaptureFailed{false};
    std::uint32_t m_dxfLayerControlHandle{0u};
    std::uint32_t m_dxfLayerControlXDictHandle{0u};
    std::uint64_t m_dxfLayerControlGeneration{0u};
    bool m_dxfLayerControlSourceSeen{false};
    bool m_dxfLayerControlCaptureFailed{false};
    friend class DxIfaceStandardDwgCaptureTestAccess;
    friend class DxIfaceExtensionGraphTestAccess;
    // Immutable-by-API snapshots used to admit exact same-version DXF replay
    // of CELLSTYLEMAP. They are adapter provenance, not consumer-editable
    // drawing state. Snapshot storage shares the family resource ceilings
    // with the corresponding typed/raw retained carriers.
    friend class DxWholeSourceTestAccess;
    friend class DxIfaceStyleResourceTestAccess;
    friend class dx_iface;
    std::list<DRW_RawDxfObject> m_rawSectionRecordBaselines;
    std::list<DRW_CellStyleMap> m_cellStyleMapDxfBaselines;
    std::size_t m_cellStyleMapDxfBaselineRetainedRecords{0};
    std::size_t m_cellStyleMapDxfBaselineRetainedItems{0};
    std::size_t m_cellStyleMapDxfBaselineRetainedBytes{0};
    bool m_cellStyleMapDxfBaselineCaptureFailed{false};
    std::list<DRW_RawDxfObject> m_rawCellStyleMapDxfBaselines;
    // Immutable-by-API DXF point-cloud definition source bindings. Each row
    // joins the exact typed callback to its complete raw carrier and physical
    // OBJECTS scalar spans; it does not independently qualify the carrier's
    // field schema or authorize output.
    struct PointCloudDefinitionSourceInput {
        const void* container{nullptr};
        std::uint64_t generation{0u},containerId{0u};
        DRW_PointCloudDef typed;
        DRW_RawDxfObject raw;
        std::shared_ptr<const DRW_DxfObjectPhysicalSource> physical,physicalOwner;
        DRW_DxfObjectPhysicalSource::Status physicalStatus{
            DRW_DxfObjectPhysicalSource::Status::NotCaptured};
        bool physicalCarrierMatched{false};
        bool typedCallbackMatched{false};
    };
    std::vector<PointCloudDefinitionSourceInput> m_pointCloudDefinitionSources;
    std::size_t m_pointCloudDefinitionSourceRetainedBytes{0u};
    bool m_pointCloudDefinitionSourceCaptureFailed{false};
};

#endif // DX_DATA_H
