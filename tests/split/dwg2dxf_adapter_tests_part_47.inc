#include <cstdlib>
#include "dx_iface.h"
#include "intern/dxfreader.h"
#include "intern/dxfwriter.h"
#include "intern/dxflayout.h"
#include "intern/dwgbufferw.h"
#include "intern/proxygraphicdecoder.h"
#include "intern/dwgobjectframe.h"
#include "intern/dwg_fixed_handles.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgsortentsdiagnostic.h"
#include "intern/drw_textcodec.h"
#include "libdxfrw.h"
#include "libdwgr.h"
#include "../xrecord_test_helpers.h"
#include "../appid_test_helpers.h"
#include "../layer_test_helpers.h"
#include "../material_dwg_test_helpers.h"
#include "intern/dxfmaterial.h"
#include "dx_raster_output.h"
#include "dx_standard_output.h"
#include "dx_symbol_output.h"
#include "dx_ac1024_material_eed_wire.h"
#include "dx_ac1024_byblock_material_wire.h"
#include "dx_ac1024_aerial_tile_wire.h"
#include "dx_ac1024_aerial_fbxasset_wire.h"
#include "dx_ac1024_aerial_advmaterial_wire.h"
#include "../independent_dxf_scalar_walker.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <charconv>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>
namespace {
int dispatchAdapterCommandGroup3(int argc, char** argv) {
    if (argc == 2
        && std::string(argv[1]) == "--tablestyle-nested-raw-net") {
        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        return tableStyleNestedRawNetRoundTrip(false, nonce)
                && tableStyleNestedRawNetRoundTrip(true, nonce)
            ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--tablestyle-legacy-ordered-writer") {
        const auto nonce = static_cast<std::uint64_t>(
            std::chrono::steady_clock::now().time_since_epoch().count());
        return typedDwgTableStyleDxfRoundTrip(false, nonce)
            && typedDwgTableStyleDxfRoundTrip(true, nonce) ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--tablestyle-r24-typed-writer") {
        const auto nonce = static_cast<std::uint64_t>(
            std::chrono::steady_clock::now().time_since_epoch().count());
        const auto valueDomainRoundTrips = [&]() {
            constexpr std::array<int, 11> valueDataTypes{{
                0, 1, 2, 4, 8, 16, 32, 64, 128, 256, 512}};
            constexpr std::array<int, 4> valueUnitTypes{{1, 2, 4, 8}};
            for (const int valueDataType : valueDataTypes) {
                for (const bool binary : {false, true}) {
                    if (!typedDwgR24TableStyleDxfRoundTrip(
                            binary, nonce, false, 8, false,
                            valueDataType, 0))
                        return false;
                }
            }
            for (const int valueUnitType : valueUnitTypes) {
                for (const bool binary : {false, true}) {
                    if (!typedDwgR24TableStyleDxfRoundTrip(
                            binary, nonce, false, 8, false,
                            512, valueUnitType))
                        return false;
                }
            }
            return true;
        };
        return typedDwgR24TableStyleDxfRoundTrip(false, nonce)
                && typedDwgR24TableStyleDxfRoundTrip(
                    false, nonce, true)
                && typedDwgR24TableStyleDxfRoundTrip(
                    false, nonce, false, 0)
                && typedDwgR24TableStyleDxfRoundTrip(true, nonce)
                && typedDwgR24TableStyleDxfRoundTrip(true, nonce, true)
                && typedDwgR24TableStyleDxfRoundTrip(
                    true, nonce, false, 0)
                && typedDwgR24TableStyleDxfRoundTrip(
                    false, nonce, false, 8, true)
                && typedDwgR24TableStyleDxfRoundTrip(
                    true, nonce, false, 8, true)
                && valueDomainRoundTrips()
                && typedDwgR24TableStyleDxfRoundTrip(
                    false, nonce, false, 8, false, 512, 0,
                    false, false, false, false, false, false, false,
                    false, false, false, false, false, true)
                && typedDwgR24TableStyleDxfRoundTrip(
                    true, nonce, false, 8, false, 512, 0,
                    false, false, false, false, false, false, false,
                    false, false, false, false, false, true)
                && typedDwgR24TableStyleDxfRoundTrip(
                    false, nonce, false, 8, false, 512, 0, true)
                && typedDwgR24TableStyleDxfRoundTrip(
                    true, nonce, false, 8, false, 512, 0, true)
                && typedDwgR24TableStyleDxfRoundTrip(
                    false, nonce, false, 8, false, 512, 0, false, true)
                && typedDwgR24TableStyleDxfRoundTrip(
                    true, nonce, false, 8, false, 512, 0, false, true)
                && typedDwgR24TableStyleDxfRoundTrip(
                    false, nonce, false, 8, false, 512, 0,
                    false, false, true, false)
                && typedDwgR24TableStyleDxfRoundTrip(
                    true, nonce, false, 8, false, 512, 0,
                    false, false, true, false)
                && typedDwgR24TableStyleDxfRoundTrip(
                    false, nonce, false, 8, false, 512, 0,
                    false, false, false, true)
                && typedDwgR24TableStyleDxfRoundTrip(
                    true, nonce, false, 8, false, 512, 0,
                    false, false, false, true)
                && typedDwgR24TableStyleDxfRoundTrip(
                    false, nonce, false, 8, false, 512, 0,
                    false, false, false, false, false, true)
                && typedDwgR24TableStyleDxfRoundTrip(
                    true, nonce, false, 8, false, 512, 0,
                    false, false, false, false, false, true)
                && typedDwgR24TableStyleDxfRoundTrip(
                    false, nonce, false, 8, false, 512, 0,
                    false, false, false, false, false, false, true)
                && typedDwgR24TableStyleDxfRoundTrip(
                    true, nonce, false, 8, false, 512, 0,
                    false, false, false, false, false, false, true)
                && typedDwgR24TableStyleDxfRoundTrip(
                    false, nonce, false, 8, false, 512, 0,
                    false, false, false, false, false, false, false, true)
                && typedDwgR24TableStyleDxfRoundTrip(
                    true, nonce, false, 8, false, 512, 0,
                    false, false, false, false, false, false, false, true)
                && typedDwgR24TableStyleDxfRoundTrip(
                    false, nonce, false, 8, false, 512, 0,
                    false, false, false, false, false, false, false, false,
                    true)
                && typedDwgR24TableStyleDxfRoundTrip(
                    true, nonce, false, 8, false, 512, 0,
                    false, false, false, false, false, false, false, false,
                    true)
                && typedDwgR24TableStyleDxfRoundTrip(
                    false, nonce, false, 8, false, 512, 0,
                    false, false, false, false, false, false, false, false,
                    false, true)
                && typedDwgR24TableStyleDxfRoundTrip(
                    true, nonce, false, 8, false, 512, 0,
                    false, false, false, false, false, false, false, false,
                    false, true)
                && typedDwgR24TableStyleDxfRoundTrip(
                    false, nonce, false, 8, false, 512, 0,
                    false, false, false, false, false, false, false, false,
                    false, false, true)
                && typedDwgR24TableStyleDxfRoundTrip(
                    true, nonce, false, 8, false, 512, 0,
                    false, false, false, false, false, false, false, false,
                    false, false, true)
                && typedDwgR24TableStyleDxfRoundTrip(
                    false, nonce, false, 8, false, 512, 0,
                    false, false, false, false, false, false, false, false,
                    false, false, false, true)
                && typedDwgR24TableStyleDxfRoundTrip(
                    true, nonce, false, 8, false, 512, 0,
                    false, false, false, false, false, false, false, false,
                    false, false, false, true)
            ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--raster-dwg-source-profile-eed")
        return rasterDwgSourceProfileEed() ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--raster-class-history")
        return rasterDwgSourceProfileEed(true) ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--rooted-custom-imagedef")
        return rasterDwgSourceProfileEed(false, true) ? 0 : 1;
    if (argc == 2 && (std::string(argv[1]) == "--rooted-imagedef-entry-closure"
        || std::string(argv[1]) == "--probe-rooted-imagedef-entry-closure"))
        return rasterDwgSourceProfileEed(false, false, true) && rootedImageDictionaryUnselectedControls() ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--generated-root-common-closure")
        return generatedRootCommonReferenceClosure() ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--generated-dictionary-binary-chunks")
        return generatedDictionaryBinaryChunks() ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--generated-dictionary-chunk-faults")
        return generatedDictionaryBinaryChunks(true) ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--standard-dwg-binary-transport")
        return standardDwgBinaryTransport() ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--native-xrecord-binary-transport")
        return standardDwgBinaryTransport(StandardDwgProbe::BinaryApplication) ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--native-xrecord-binary-faults")
        return standardDwgBinaryTransport(StandardDwgProbe::BinaryApplicationFaults) ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--native-xrecord-coordinates")
        return standardDwgBinaryTransport(StandardDwgProbe::CoordinateApplication) ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--multiple-selected-xrecords")
        return multipleSelectedXrecords() ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--branched-xrecord-common")
        return multipleSelectedXrecords(false,true) ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--xrecord-owned-extension")
        return xrecordOwnedExtensionClosure() ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--xrecord-owned-defaultplot-source-probe")
        return xrecordOwnedExtensionClosure(false, true)
            && xrecordOwnedExtensionClosure(false, false, true) ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--xrecord-owned-extension-faults")
        return xrecordOwnedExtensionClosure(true) ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--branched-xrecord-common-faults")
        return multipleSelectedXrecords(true,true) ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--multiple-selected-xrecord-faults")
        return multipleSelectedXrecords(true) ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--native-xrecord-coordinate-faults")
        return standardDwgBinaryTransport(StandardDwgProbe::CoordinateApplicationFaults) ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--xrecord-application-chunk-controls")
        return xrecordApplicationChunkControls() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--xrecord-dwg-compatibility-codes")
        return xrecordDwgCompatibilityCodesOutput() ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--standard-dwg-profile-isolation")
        return standardDwgBinaryTransport(StandardDwgProbe::ProfileIsolation) ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--native-xrecord-application-scope")
        return standardDwgBinaryTransport(StandardDwgProbe::ApplicationScope) ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--native-xrecord-scope-faults")
        return standardDwgBinaryTransport(StandardDwgProbe::ApplicationFaults) ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--raster-xrecord-scope-framing")
        return rasterXrecordScopeFramingControls() ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--rooted-xrecord-string-widths")
        return rootedXrecordStringWidths() ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--rooted-xrecord-string-width-faults")
        return rootedXrecordStringWidths(true) ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--raster-token-width-controls")
        return rasterTokenWidthControls() ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--raster-observer-profiles")
        return rasterObserverProfiles() ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--raster-observer-profile-faults")
        return rasterObserverProfiles(true) ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--raster-profile-token-controls")
        return rasterProfileTokenControls() ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--raster-finite-real-controls")
        return rasterFiniteRealControls() ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--standard-output-framing-controls")
        return standardOutputFramingControls() ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--generated-dictionary-scalar-transport")
        return generatedDictionaryScalarTransport() ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--generated-dictionary-scalar-faults")
        return generatedDictionaryScalarTransport(true) ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--image-dictionary-imported-common")
        return rootedImageDictionaryUnselectedControls(true) ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--image-dictionary-legacy-two-layers")
        return rootedImageDictionaryUnselectedControls(true,true) ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--selected-raster-reactor-metadata")
        return rasterDxfLiteralControls() && selectedRasterReactorMetadata() ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--generated-image-dictionary-source-identity")
        return imageCommonHandleRoleControls() && imageReactorCaptureControls() && generatedImageDictionarySourceIdentity()
            && generatedImageDefinitionExtensions() ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--image-common-handle-role-controls")
        return imageCommonHandleRoleControls() ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--imagedef-common-hard-owner-import")
        return rasterDwgSourceProfileEed(false, false, false, true) ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--underlay-definition-graph")
        return underlayDefinitionGraphRoundTrip() ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--generated-dimassoc-graph")
        return generatedDimassocExtensionGraphNode() ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--group-adapter-roundtrip")
        return groupAdapterRoundTrip() ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--seqend-footer-table")
        return seqEndTableRoundTrip() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--table-fallback-runtime-type")
        return tableFallbackRuntimeTypeRoundTrip(false)
            && tableFallbackRuntimeTypeRoundTrip(true) ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--table-base-style-id-dxf-refusal")
        return tableBaseStyleIdDxfRefusal() ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--layer-control-source-session")
        return ac1024LayerControlAdapterSessionProof(argv[2]) ? 0 : 1;
    if (argc == 3 && std::string(argv[1]) == "--sortents-adapter")
        return sortEntsAdapter(argv[2]) ? 0 : 1;
    if (argc == 3 && std::string(argv[1]) == "--visual-style-import-evidence") {
        std::filesystem::create_directories(argv[2]);
        return visualStyleImportEvidence(argv[2]) ? 0 : 1;
    }
    if (argc == 3
        && std::string(argv[1]) == "--visual-style-physical-output-readback")
        return readbackPhysicalVisualStyleOutput(argv[2]) ? 0 : 1;
    if (argc == 4
        && std::string(argv[1]) == "--scale-physical-output-readback")
        return readbackPhysicalScaleOutput(argv[2], argv[3]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--xrecord-physical-output-readback")
        return physicalXRecordOutputReadback(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--sortents-physical-output-readback")
        return physicalSortEntsOutputReadback(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--sortents-owner-scope-qualification")
        return physicalSortEntsOwnerScopeQualification(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1])
            == "--sortents-empty-named-noop-physical-output-readback")
        return physicalEmptyNamedSortEntsNoopOutputReadback(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--dictionary-default-physical-output-readback")
        return physicalDictionaryDefaultOutputReadback(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--dictionary-default-physical-ac1018-output-readback")
        return physicalDictionaryDefaultOutputReadback(argv[2], true) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--dictionary-default-physical-ac1018-pulley-output-readback")
        return physicalDictionaryDefaultOutputReadback(argv[2], true, false, true) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--dictionary-default-ac1021-same-version-output-readback")
        return physicalDictionaryDefaultOutputReadback(argv[2], false, true) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--dictionaryvar-physical-output-readback")
        return physicalDictionaryVarOutputReadback(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--dictionaryvar-physical-ac1018-source-profile")
        return physicalAc1018DictionaryVarSourceProfile(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--dictionaryvar-physical-ac1018-output-readback")
        return physicalAc1018DictionaryVarOutputReadback(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--mline-style-physical-output-readback")
        return physicalMLineStyleOutputReadback(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--mline-style-ac1032-source-profile")
        return physicalAc1032MLineStyleHandleSourceProfile(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--assocnetwork-ac1032-candidate-profile")
        return physicalAc1032AssociativeNetworkCandidateProfile(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--assocnetwork-ac1027-candidate-profile")
        return physicalAc1027AssociativeNetworkCandidateProfile(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--assocnetwork-ac1032-graph-closure")
        return physicalAc1032AssociativeGraphClosure(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--assocnetwork-source-inventory")
        return physicalAssociativeNetworkInventory(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--viewport-physical-output-readback")
        return physicalViewportOutputReadback(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--layout-physical-output-readback")
        return physicalLayoutOutputReadback(argv[2]) ? 0 : 1;
    return kNoAdapterCommand;
}

int dispatchAdapterCommandGroup4(int argc, char** argv) {
    if (argc == 3
        && std::string(argv[1])
            == "--layout-ac1024-aerial-source-binding")
        return physicalAc1024AerialLayoutSourceBinding(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--layout-physical-ac1018-output-readback")
        return physicalAc1018LayoutOutputReadback(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--layerstates-empty-ac1024-output-readback")
        return physicalAc1024EmptyLayerStateRootOutputReadback(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--layerstates-empty-ac1021-source-admission")
        return physicalAc1021EmptyLayerStateRootAdmission(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--layerstates-empty-ac1021-output-readback")
        return physicalAc1021EmptyLayerStateProjection(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--layer-extension-empty-ac1021-output-readback")
        return physicalAc1021EmptyLayerExtensionOutputReadback(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--plotsettings-empty-ac1021-output-readback")
        return physicalAc1021PlotSettingsRootOutputReadback(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--group-empty-ac1021-output-readback")
        return physicalAc1021EmptyGroupDictionaryOutputReadback(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--generated-group-ac1021-reactor-closure")
        return generatedAc1021GroupReactorClosure(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--image-dict-empty-ac1021-output-readback")
        return physicalAc1021NodDictionaryGraphOutputReadback(
            argv[2], "ACAD_IMAGE_DICT", 0x2D1u, true) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--aec-property-set-defs-empty-ac1021-output-readback")
        return physicalAc1021NodDictionaryGraphOutputReadback(
            argv[2], "AEC_PROPERTY_SET_DEFS", 0x745u, false) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--ase-index-dictionary-ac1021-output-readback")
        return physicalAc1021NodDictionaryGraphOutputReadback(
            argv[2], "ASE_INDEX_DICTIONARY", 242632u, false,
            "ASEBlockHierarchyIndexRecord", 242633u, "DCO15") ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--ase-hierarchy-generated-ac1021-insert-targets")
        return generatedAc1021AseHierarchyEntityTargetRoundtrip() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--ase-hierarchy-generated-ac1021-empty-cache")
        return generatedAc1021EmptyAseHierarchyCacheRoundtrip() ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--ase-empty-cache-ac1021-output-readback")
        return physicalAc1021NodDictionaryGraphOutputReadback(
            argv[2], "ASE_INDEX_DICTIONARY", 0x1D6u, false,
            "ASEBlockHierarchyIndexRecord", 0x1D7u, "DCO15") ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--ac1021-cip-source-profile")
        return inspectAc1021NodXRecordSourceProfile(
            argv[2], "ACAD_CIP_PREVIOUS_PRODUCT_INFO", 534u) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--ac1021-cip-physical-output-readback")
        return physicalAc1021PreviousProductInfoOutputReadback(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--ac1021-recompose-data-source-profile")
        return inspectAc1021NodXRecordSourceProfile(
            argv[2], "ACDB_RECOMPOSE_DATA", 246776u) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--ac1021-acds-decompose-data-source-profile")
        return inspectAc1021AcDsDecomposeDataSourceProfile(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--ac1021-acds-decompose-data-physical-output-readback")
        return physicalAc1021AcDsDecomposeDataOutputReadback(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--ac1021-siberia-dictionary-physical-output-readback")
        return physicalAc1021SiberiaDictionaryOutputReadback(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--ac1021-recompose-data-physical-output-readback")
        return physicalAc1021RecomposeDataOutputReadback(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--layerstates-ac1021-wire-controls")
        return physicalAc1021LayerStateWireControls(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--layerstates-ac1024-dependency-views")
        return physicalAc1024LayerStatesDependencyViews(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--layerstates-ac1024-real-writer")
        return physicalAc1024LayerStatesRealWriter(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--layerstates-ac1024-full-selected-writer")
        return physicalAc1024LayerStatesFullSelectedWriter(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--layerstates-ac1024-material-selected-writer")
        return physicalAc1024LayerStatesFullSelectedWriter(argv[2], true) ? 0 : 1;
    if (argc == 3 && std::string(argv[1]) == "--layerstates-ac1024-empty-nod-writer")
        return physicalAc1024EmptyNodWriter(argv[2]) ? 0 : 1;
    if (argc == 3 && std::string(argv[1]) == "--layerstates-ac1024-mlinestyle-writer")
        return physicalAc1024EmptyNodWriter(argv[2], true) ? 0 : 1;
    if (argc == 3 && std::string(argv[1]) == "--ac1024-selected-dictionaryvar-writer")
        return physicalAc1024SelectedDictionaryVarWriter(argv[2]) ? 0 : 1;
    if (argc == 3 && std::string(argv[1]) == "--ac1024-selected-renderglobal-writer")
        return physicalAc1024SelectedRenderGlobalWriter(argv[2]) ? 0 : 1;
    if (argc == 3 && std::string(argv[1]) == "--ac1024-selected-three-render-writer")
        return physicalAc1024SelectedThreeRendersWriter(argv[2]) ? 0 : 1;
    if (argc == 3 && std::string(argv[1]) == "--ac1024-selected-mleaderstyle-writer")
        return physicalAc1024SelectedMLeaderStylesWriter(argv[2]) ? 0 : 1;
    if (argc == 3 && std::string(argv[1]) == "--ac1024-selected-visualstyle-writer")
        return physicalAc1024SelectedVisualStyleWriter(argv[2]) ? 0 : 1;
    if (argc == 3 && std::string(argv[1]) == "--ac1024-selected-bylayer-material-writer")
        return physicalAc1024SelectedByBlockMaterialWriter(argv[2], true) ? 0 : 1;
    if (argc == 3 && std::string(argv[1]) == "--ac1024-selected-byblock-material-writer")
        return physicalAc1024SelectedByBlockMaterialWriter(argv[2]) ? 0 : 1;
    if (argc == 3 && std::string(argv[1]) == "--ac1024-selected-global-material-eed-writer")
        return physicalAc1024SelectedGlobalMaterialEedWriter(argv[2]) ? 0 : 1;
    if (argc == 3 && std::string(argv[1]) == "--ac1024-selected-advmaterial-writer")
        return physicalAc1024SelectedAdvMaterialWriter(argv[2]) ? 0 : 1;
    if (argc == 3 && std::string(argv[1]) == "--ac1024-selected-five-advmaterial-writer")
        return physicalAc1024SelectedFiveAdvMaterialWriter(argv[2]) ? 0 : 1;
    if (argc == 3 && std::string(argv[1]) == "--ac1024-selected-six-fbxasset-writer")
        return physicalAc1024SelectedSixFbxAssetWriter(argv[2]) ? 0 : 1;
    if (argc == 3 && std::string(argv[1]) == "--ac1024-selected-36-tile-writer")
        return physicalAc1024SelectedThirtySixTileWriter(argv[2]) ? 0 : 1;
    if (argc == 3 && std::string(argv[1]) == "--ac1024-selected-diffuse-bump-writer")
        return physicalAc1024SelectedDiffuseBumpWriter(argv[2]) ? 0 : 1;
    if (argc == 3 && std::string(argv[1]) == "--ac1024-complete-material-branch-writer")
        return physicalAc1024CompleteMaterialBranchWriter(argv[2]) ? 0 : 1;
    if (argc == 3 && std::string(argv[1]) == "--ac1024-complete-material-root-writer")
        return physicalAc1024CompleteMaterialRootWriter(argv[2]) ? 0 : 1;
    if (argc == 3 && std::string(argv[1]) == "--ac1024-selected-tablestyle-writer")
        return physicalAc1024SelectedTableStyleWriter(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--layerstates-ac1024-source-graph-context")
        return physicalAc1024LayerStatesSourceGraphContext(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--layerstates-ac1024-source-admission")
        return physicalAc1024LayerStatesSourceAdmission(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--mechanical-ac1024-global-material-eed-wire")
        return physicalAc1024MechanicalGlobalMaterialEedWire(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--layerstates-ac1024-appid-context")
        return physicalAc1024LayerStatesAppIdContext(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--ac1024-material-appid-source-capture")
        return physicalAc1024MaterialAppIdSourceCapture(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--layerstates-ac1024-scale-class-context")
        return physicalAc1024LayerStatesScaleClassContext(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--layerstates-ac1024-fallback-refusal")
        return physicalAc1024LayerStatesFallbackRefusal(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--layerstates-xrecord-physical-source-admission")
        return physicalLayerStateXrecordSourceAdmission(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--layerstates-ac1021-view-xrecord-output-readback")
        return physicalAc1021LayerStateViewXrecordOutputReadback(argv[2])
            ? 0 : 1;
    if (argc == 4
        && std::string(argv[1]) == "--ctablestyle-ac1021-strict-closure")
        return physicalAc1021CurrentTableStyleStrict(argv[2], argv[3]) ? 0 : 1;
    if (argc == 4
        && std::string(argv[1]) == "--truetype-ac1021-strict-output-readback")
        return physicalAc1021TrueTypeStrictOutputReadback(argv[2], argv[3])
            ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--tablestyle-physical-ac1018-source-profile")
        return physicalTableStyleSourceProfile(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--tablestyle-physical-ac1018-output-refusal")
        return physicalAc1018TableStyleOutputRefusal(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--empty-textstyle-physical-ac1018-output-refusal")
        return physicalAc1018EmptyTextStyleOutputRefusal(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--tablestyle-physical-output-readback")
        return physicalTableStyleOutputReadback(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--material-physical-output-readback")
        return physicalMaterialOutputReadback(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--material-ac1021-physical-output-readback")
        return physicalMaterialOutputReadback(argv[2], DRW::AC1021) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--material-ac1027-physical-output-readback")
        return physicalMaterialOutputReadback(argv[2], DRW::AC1027) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--mleaderstyle-physical-output-readback")
        return physicalMLeaderStyleOutputReadback(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--mleaderstyle-ac1021-same-version-output")
        return physicalMLeaderStyleOutputReadback(
            argv[2], DRW::AC1021) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--mleaderstyle-ac1021-eed-source-profile")
        return physicalAc1021MLeaderStyleEedSourceProfile(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--assocvariable-physical-output-readback")
        return physicalAssociativeVariableOutputReadback(argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--assocdependency-physical-output-readback")
        return physicalAssociativeDimensionDependencyOutputReadback(
            argv[2]) ? 0 : 1;
    if (argc == 3
        && std::string(argv[1])
            == "--ac1024-civil-selected-assoc-output")
        return physicalAc1024CivilSelectedAssociativeNetworks(argv[2])
            ? 0 : 1;
    if (argc == 2
        && std::string(argv[1])
            == "--generated-selected-associative-networks-output")
        return generatedSelectedAssociativeNetworksOutput() ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--visual-style-ac1024-typed-writer")
        return typedAc1024VisualStyleWriterRoundTrip(argv[2]) ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--visual-style-ac1024-extension-profile")
        return ac1024VisualStyleExtensionProfileControls() ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--visual-style-ac1021-typed-writer")
        return typedAc1021VisualStyleWriterRoundTrip(argv[2]) ? 0 : 1;
    if (argc == 4
        && std::string(argv[1]) == "--visual-style-ac1021-physical-output")
        return physicalAc1021VisualStyleOutput(argv[2], argv[3]) ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--visual-style-raw-capture-limits")
        return visualStyleRawCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--dictionary-default-raw-capture-limits")
        return dictionaryDefaultRawCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--dictionary-default-typed-capture-limits")
        return dictionaryDefaultTypedCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--render-background-sun-raw-capture-limits")
        return renderBackgroundSunRawCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--field-carrier-raw-capture-limits")
        return fieldCarrierRawCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--sort-table-style-raw-capture-limits")
        return sortTableStyleRawCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--render-settings-typed-capture-limits")
        return renderSettingsTypedCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--sortents-typed-capture-limits")
        return sortEntsTypedCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--table-style-typed-capture-limits")
        return tableStyleTypedCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--cell-style-map-typed-capture-fail-closed")
        return cellStyleMapTypedCaptureFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--associative-source-handle-inventory")
        return associativeSourceHandleInventory() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--associative-source-handle-reservation")
        return associativeSourceHandleReservation() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1])
            == "--associative-dwg-root-network-value-dependency-export")
        return associativeDwgRootNetworkValueDependencyExport() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1])
            == "--associative-geometry-dependency-graph-export")
        return associativeDwgGeometryDependencyGraphExport() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1])
            == "--associative-dwg-nested-network-sortents-output")
        return associativeDwgNestedNetworkSortEntsOutput() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--table-content-style-reference-census")
        return tableContentStyleReferenceCensus() && tableContentStyleRemapFast() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--cell-style-map-dxf-writer")
        return cellStyleMapDxfWriter() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1])
            == "--modeldoc-view-style-typed-capture-limits")
        return modelDocViewStyleTypedCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--field-carrier-typed-capture-limits")
        return fieldCarrierTypedCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--mline-style-typed-capture-limits")
        return mLineStyleTypedCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--named-resource-typed-capture-limits")
        return namedResourceTypedCaptureLimitsFailClosed() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--named-resource-raw-capture-limits")
        return namedResourceRawCaptureLimitsFailClosed() ? 0 : 1;
    if ((argc == 3 || argc == 4)
        && std::string(argv[1]) == "--named-resource-import-evidence")
        return namedResourceImportEvidence(argv[2], argc == 4 ? argv[3] : "")
            ? 0 : 1;
    if (argc == 3
        && std::string(argv[1]) == "--mleaderstyle-writer-closure")
        return mLeaderStyleWriterClosureFocused(argv[2]) ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--mleaderstyle-boolean-source-domain")
        return mLeaderStyleBooleanSourceDomain() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--mleaderstyle-integer-source-domains")
        return mLeaderStyleIntegerSourceDomains() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--mleaderstyle-duplicate-singleton-fields")
        return mLeaderStyleDuplicateSingletonFields() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--mlinestyle-duplicate-singleton-fields")
        return mLineStyleDuplicateSingletonFields() ? 0 : 1;
    return kNoAdapterCommand;
}

} // namespace

int main(int argc, char** argv) {
    int result = dispatchAdapterCommandGroup1(argc, argv);
    if (result != kNoAdapterCommand)
        return result;
    result = dispatchAdapterCommandGroup2(argc, argv);
    if (result != kNoAdapterCommand)
        return result;
    result = dispatchAdapterCommandGroup3(argc, argv);
    if (result != kNoAdapterCommand)
        return result;
    result = dispatchAdapterCommandGroup4(argc, argv);
    if (result != kNoAdapterCommand)
        return result;

    if (argc != 3) {
        std::cerr << "usage: dwg2dxf_adapter_tests --generate|--verify <file>\n";
        return 2;
    }

    const std::string mode = argv[1];
    const std::string path = argv[2];
    if (mode == "--generate")
        return generate(path, false) ? 0 : 1;
    if (mode == "--generate-binary")
        return generate(path, true) ? 0 : 1;
    if (mode == "--generate-extension-cycle")
        return generateExtensionCycle(path, false) ? 0 : 1;
    if (mode == "--generate-extension-cycle-binary")
        return generateExtensionCycle(path, true) ? 0 : 1;
    if (mode == "--verify")
        return verify(path, false) ? 0 : 1;
    if (mode == "--verify-binary")
        return verify(path, true) ? 0 : 1;
    if (mode == "--generate-3dline")
        return generate3DLine(path, false) ? 0 : 1;
    if (mode == "--generate-3dline-binary")
        return generate3DLine(path, true) ? 0 : 1;
    if (mode == "--verify-3dline")
        return verify3DLine(path) ? 0 : 1;
    if (mode == "--generate-maintenance-header")
        return generateMaintenanceHeader(path, false) ? 0 : 1;
    if (mode == "--generate-maintenance-header-binary")
        return generateMaintenanceHeader(path, true) ? 0 : 1;
    if (mode == "--verify-maintenance-header")
        return verifyMaintenanceHeader(path) ? 0 : 1;
    if (mode == "--reject-maintenance-downgrade")
        return rejectMaintenanceDowngrade(path) ? 0 : 1;
    if (mode == "--reject-3dline-ac1014")
        return reject3DLineBeforeAC1015(path) ? 0 : 1;
    std::cerr << "unknown mode: " << mode << '\n';
    return 2;
}
