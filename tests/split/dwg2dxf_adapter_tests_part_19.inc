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
bool runModelDocViewStyleTypedWriterControls(
        const std::filesystem::path& directory, const std::string& drawing,
        bool binary, const std::filesystem::path& path,
        const std::filesystem::path& output, dx_data& data, dx_iface& iface,
        const ModelDocViewStyleRawMatcher& rawStyleCollectionMatches) {
        // Reuse the generated callback graph but change its import envelope
        // to the typed-only DWG route. This is a writer-route control, not a
        // DWG reader/producer qualification.
        data.sourceFormat = dx_source_format::DWG;
        data.dwgReadOutcome.attempted = true;
        data.dwgReadOutcome.operationSucceeded = true;
        data.dwgReadOutcome.sourceVersion = data.sourceVersion;
        data.modelDocViewStyleImport.sourceFormat = dx_source_format::DWG;
        data.modelDocViewStyleImport.nameAssociationsResolved = true;
        data.modelDocViewStyleImport.dictionaryRange = {
            0u, data.dictionaries.size()};
        data.modelDocViewStyleImport.rawDetailRange = {0u, 0u};
        data.modelDocViewStyleImport.rawSectionRange = {0u, 0u};
        data.modelDocViewStyleImport.rawCallbacks = 0u;
        data.modelDocViewStyleImport.rawGroupCount = 0u;
        data.modelDocViewStyleImport.retainedBytes = 0u;
        data.modelDocViewStyleImport.resourceLimitExceeded = false;
        data.modelDocViewStyleImport.captureFailed = false;
        data.rawDetailViewStyles.clear();
        data.rawSectionViewStyles.clear();
        dx_data typedDwgReadback;
        dx_iface typedDwgReadbackIface;
        const std::filesystem::path typedDwgOutput = directory
            / (binary ? "typed-dwg-view-styles-binary.dxf"
                      : "typed-dwg-view-styles-ascii.dxf");
        const auto detailTypedValuesMatch = [](
                const DRW_DetailViewStyle& source,
                const DRW_DetailViewStyle& emitted) {
            const auto dxfColor = [](const DRW_DwgCmcColorMetadata& color,
                                     int scalar) {
                return color.present && color.method == 0xC8u
                    ? 257 : scalar;
            };
            return source.m_modelDoc.m_modelDocClassVersion
                    == emitted.m_modelDoc.m_modelDocClassVersion
                && source.m_modelDoc.m_description
                    == emitted.m_modelDoc.m_description
                && source.m_modelDoc.m_modifiedForRecompute
                    == emitted.m_modelDoc.m_modifiedForRecompute
                && source.m_modelDoc.m_displayName
                    == emitted.m_modelDoc.m_displayName
                && source.m_modelDoc.m_viewStyleFlags
                    == emitted.m_modelDoc.m_viewStyleFlags
                && source.m_classVersion == emitted.m_classVersion
                && source.m_flags == emitted.m_flags
                && dxfColor(source.m_colorCmc[0], source.m_identifierColor)
                    == emitted.m_identifierColor
                && source.m_identifierHeight == emitted.m_identifierHeight
                && source.m_identifierExcludeCharacters
                    == emitted.m_identifierExcludeCharacters
                && source.m_identifierOffset == emitted.m_identifierOffset
                && source.m_identifierPlacement == emitted.m_identifierPlacement
                && dxfColor(source.m_colorCmc[1], source.m_arrowSymbolColor)
                    == emitted.m_arrowSymbolColor
                && source.m_arrowSymbolSize == emitted.m_arrowSymbolSize
                && source.m_boundaryLineWeight == emitted.m_boundaryLineWeight
                && dxfColor(source.m_colorCmc[2], source.m_boundaryLineColor)
                    == emitted.m_boundaryLineColor
                && dxfColor(source.m_colorCmc[3], source.m_viewLabelTextColor)
                    == emitted.m_viewLabelTextColor
                && source.m_viewLabelTextHeight == emitted.m_viewLabelTextHeight
                && source.m_viewLabelAttachment == emitted.m_viewLabelAttachment
                && source.m_viewLabelOffset == emitted.m_viewLabelOffset
                && source.m_viewLabelAlignment == emitted.m_viewLabelAlignment
                && source.m_viewLabelPattern == emitted.m_viewLabelPattern
                && source.m_connectionLineWeight == emitted.m_connectionLineWeight
                && dxfColor(source.m_colorCmc[4], source.m_connectionLineColor)
                    == emitted.m_connectionLineColor
                && source.m_borderLineWeight == emitted.m_borderLineWeight
                && dxfColor(source.m_colorCmc[5], source.m_borderLineColor)
                    == emitted.m_borderLineColor
                && source.m_modelEdge == emitted.m_modelEdge;
        };
        const auto sectionTypedValuesMatch = [](
                const DRW_SectionViewStyle& source,
                const DRW_SectionViewStyle& emitted) {
            const auto dxfColor = [](const DRW_DwgCmcColorMetadata& color,
                                     int scalar) {
                return color.present && color.method == 0xC8u
                    ? 257 : scalar;
            };
            return source.m_modelDoc.m_modelDocClassVersion
                    == emitted.m_modelDoc.m_modelDocClassVersion
                && source.m_modelDoc.m_description
                    == emitted.m_modelDoc.m_description
                && source.m_modelDoc.m_modifiedForRecompute
                    == emitted.m_modelDoc.m_modifiedForRecompute
                && source.m_modelDoc.m_displayName
                    == emitted.m_modelDoc.m_displayName
                && source.m_modelDoc.m_viewStyleFlags
                    == emitted.m_modelDoc.m_viewStyleFlags
                && source.m_classVersion == emitted.m_classVersion
                && source.m_flags == emitted.m_flags
                && dxfColor(source.m_colorCmc[0], source.m_identifierColor)
                    == emitted.m_identifierColor
                && source.m_identifierHeight == emitted.m_identifierHeight
                && source.m_identifierExcludeCharacters
                    == emitted.m_identifierExcludeCharacters
                && source.m_identifierPosition == emitted.m_identifierPosition
                && source.m_identifierOffset == emitted.m_identifierOffset
                && dxfColor(source.m_colorCmc[1], source.m_arrowSymbolColor)
                    == emitted.m_arrowSymbolColor
                && source.m_arrowSymbolSize == emitted.m_arrowSymbolSize
                && source.m_arrowPosition == emitted.m_arrowPosition
                && source.m_arrowSymbolExtensionLength
                    == emitted.m_arrowSymbolExtensionLength
                && source.m_planeLineWeight == emitted.m_planeLineWeight
                && dxfColor(source.m_colorCmc[2], source.m_planeLineColor)
                    == emitted.m_planeLineColor
                && source.m_bendLineWeight == emitted.m_bendLineWeight
                && dxfColor(source.m_colorCmc[3], source.m_bendLineColor)
                    == emitted.m_bendLineColor
                && source.m_bendLineLength == emitted.m_bendLineLength
                && source.m_endLineOvershoot == emitted.m_endLineOvershoot
                && source.m_endLineLength == emitted.m_endLineLength
                && dxfColor(source.m_colorCmc[4], source.m_viewLabelTextColor)
                    == emitted.m_viewLabelTextColor
                && source.m_viewLabelTextHeight == emitted.m_viewLabelTextHeight
                && source.m_viewLabelAttachment == emitted.m_viewLabelAttachment
                && source.m_viewLabelOffset == emitted.m_viewLabelOffset
                && source.m_viewLabelAlignment == emitted.m_viewLabelAlignment
                && source.m_viewLabelPattern == emitted.m_viewLabelPattern
                && dxfColor(source.m_colorCmc[5], source.m_hatchColor)
                    == emitted.m_hatchColor
                && dxfColor(source.m_colorCmc[6], source.m_hatchBackgroundColor)
                    == emitted.m_hatchBackgroundColor
                && source.m_hatchPattern == emitted.m_hatchPattern
                && source.m_hatchScale == emitted.m_hatchScale
                && source.m_hatchTransparency == emitted.m_hatchTransparency
                && source.m_unknownB1 == emitted.m_unknownB1
                && source.m_unknownB2 == emitted.m_unknownB2
                && source.m_hatchAngles == emitted.m_hatchAngles;
        };
        const auto typedDwgResourceReferencesMatch = [](
                const dx_data& imported) {
            const auto textStyleName = [&imported](std::uint32_t handle) {
                const auto found = std::find_if(
                    imported.textStyles.begin(), imported.textStyles.end(),
                    [handle](const DRW_Textstyle& value) {
                        return value.handle == handle;
                    });
                return found == imported.textStyles.end()
                    ? std::string() : found->name;
            };
            const auto lineTypeName = [&imported](std::uint32_t handle) {
                const auto found = std::find_if(
                    imported.lineTypes.begin(), imported.lineTypes.end(),
                    [handle](const DRW_LType& value) {
                        return value.handle == handle;
                    });
                return found == imported.lineTypes.end()
                    ? std::string() : found->name;
            };
            const auto blockRecordName = [&imported](std::uint32_t handle) {
                const auto found = std::find_if(
                    imported.blockRecords.begin(), imported.blockRecords.end(),
                    [handle](const DRW_Block_Record& value) {
                        return value.handle == handle;
                    });
                return found == imported.blockRecords.end()
                    ? std::string() : found->name;
            };
            const auto textReferenceMatches = [&textStyleName](
                    std::uint32_t handle, const char* expected) {
                return handle == 0u || textStyleName(handle) == expected;
            };
            const auto lineTypeReferenceMatches = [&lineTypeName](
                    std::uint32_t handle, const char* expected) {
                return handle == 0u || lineTypeName(handle) == expected;
            };
            const auto blockReferenceMatches = [&blockRecordName](
                    std::uint32_t handle, const char* expected) {
                return handle == 0u || blockRecordName(handle) == expected;
            };
            if (imported.detailViewStyles.empty()
                || imported.sectionViewStyles.empty())
                return false;
            const DRW_DetailViewStyle& detail =
                imported.detailViewStyles.front();
            const DRW_SectionViewStyle& section =
                imported.sectionViewStyles.front();
            return textReferenceMatches(detail.m_identifierStyleHandle,
                                        "VIEW_STYLE_TEXT")
                && textReferenceMatches(detail.m_viewLabelTextStyleHandle,
                                        "VIEW_STYLE_TEXT")
                && blockReferenceMatches(detail.m_arrowSymbolHandle,
                                         "VIEW_STYLE_ARROW")
                && lineTypeReferenceMatches(detail.m_boundaryLineTypeHandle,
                                            "VIEW_STYLE_LINE")
                && lineTypeReferenceMatches(detail.m_connectionLineTypeHandle,
                                            "VIEW_STYLE_LINE")
                && lineTypeReferenceMatches(detail.m_borderLineTypeHandle,
                                            "VIEW_STYLE_LINE")
                && textReferenceMatches(section.m_identifierStyleHandle,
                                        "VIEW_STYLE_TEXT")
                && textReferenceMatches(section.m_viewLabelTextStyleHandle,
                                        "VIEW_STYLE_TEXT")
                && blockReferenceMatches(section.m_arrowStartSymbolHandle,
                                         "VIEW_STYLE_ARROW")
                && blockReferenceMatches(section.m_arrowEndSymbolHandle,
                                         "VIEW_STYLE_ARROW")
                && lineTypeReferenceMatches(section.m_planeLineTypeHandle,
                                            "VIEW_STYLE_LINE")
                && lineTypeReferenceMatches(section.m_bendLineTypeHandle,
                                            "VIEW_STYLE_LINE");
        };
        const bool typedDwgExported =
            data.hasSingleSuccessfulModelDocViewStyleImport()
            && data.hasClosedModelDocViewStyleResourceReferences()
            && iface.fileExport(typedDwgOutput.string(), DRW::AC1027, binary,
                                &data, true)
            && typedDwgReadbackIface.fileImport(
                typedDwgOutput.string(), &typedDwgReadback, false);
        const auto completeViewStyleGrammar = [](const DRW_RawDxfObject& raw,
                                                  const char* subclass,
                                                  std::vector<int> expected) {
            bool inSubclass = false;
            std::vector<int> actual;
            for (const auto& group : raw.groups) {
                if (group.code() == 100 && group.c_str() != nullptr) {
                    if (inSubclass) break;
                    inSubclass = std::string(group.c_str()) == subclass;
                } else if (inSubclass) {
                    actual.push_back(group.code());
                }
            }
            return inSubclass && actual == expected;
        };
        const std::vector<int> detailGrammar{
            70, 71, 90, 71, 340, 62, 40, 340, 62, 40, 300, 40, 280,
            71, 340, 90, 62, 71, 340, 62, 40, 90, 40, 90, 300,
            71, 340, 90, 62, 340, 90, 62, 280};
        std::vector<int> sectionGrammar{
            70, 71, 90, 71, 340, 62, 40, 340, 340, 62, 40, 300, 40, 90, 40, 90,
            71, 340, 90, 62, 340, 90, 62, 40, 40, 40,
            71, 340, 62, 40, 90, 40, 90, 300, 71, 62, 62, 300, 40, 90, 290, 290, 90};
        sectionGrammar.insert(sectionGrammar.end(),
            data.sectionViewStyles.front().m_hatchAngles.size(), 40);
        const bool typedDwgReadbackMatches = typedDwgExported
            && typedDwgReadback.detailViewStyles.size() == 2u
            && typedDwgReadback.sectionViewStyles.size() == 1u
            && typedDwgReadback.detailViewStyles.front().name
                == "Detail Primary"
            && typedDwgReadback.detailViewStyles.back().name
                == "Detail Secondary"
            && typedDwgReadback.sectionViewStyles.front().name
                == "Section Standard"
            && typedDwgReadback.detailViewStyles.front().m_modelDoc
                .m_modelDocClassVersion
                == data.detailViewStyles.front().m_modelDoc
                    .m_modelDocClassVersion
            && typedDwgReadback.detailViewStyles.front().m_modelDoc
                .m_description
                == data.detailViewStyles.front().m_modelDoc.m_description
            && typedDwgReadback.detailViewStyles.front().m_modelDoc
                .m_modifiedForRecompute
                == data.detailViewStyles.front().m_modelDoc
                    .m_modifiedForRecompute
            && typedDwgReadback.detailViewStyles.front().m_modelDoc
                .m_displayName
                == data.detailViewStyles.front().m_modelDoc.m_displayName
            && typedDwgReadback.detailViewStyles.front().m_modelDoc
                .m_viewStyleFlags
                == data.detailViewStyles.front().m_modelDoc.m_viewStyleFlags
            && typedDwgReadback.detailViewStyles.front().m_flags
                == data.detailViewStyles.front().m_flags
            && typedDwgReadback.detailViewStyles.front().m_identifierHeight
                == data.detailViewStyles.front().m_identifierHeight
            && typedDwgReadback.detailViewStyles.front().m_arrowSymbolHandle
                != 0u
            && typedDwgReadback.detailViewStyles.front().m_viewLabelPattern
                == data.detailViewStyles.front().m_viewLabelPattern
            && typedDwgReadback.detailViewStyles.front().m_connectionLineWeight
                == data.detailViewStyles.front().m_connectionLineWeight
            && typedDwgReadback.detailViewStyles.front().m_modelEdge
                == data.detailViewStyles.front().m_modelEdge
            && typedDwgReadback.sectionViewStyles.front().m_modelDoc
                .m_description
                == data.sectionViewStyles.front().m_modelDoc.m_description
            && typedDwgReadback.sectionViewStyles.front().m_modelDoc
                .m_displayName
                == data.sectionViewStyles.front().m_modelDoc.m_displayName
            && typedDwgReadback.sectionViewStyles.front().m_modelDoc
                .m_viewStyleFlags
                == data.sectionViewStyles.front().m_modelDoc.m_viewStyleFlags
            && typedDwgReadback.sectionViewStyles.front().m_flags
                == data.sectionViewStyles.front().m_flags
            && typedDwgReadback.sectionViewStyles.front().m_identifierPosition
                == data.sectionViewStyles.front().m_identifierPosition
            && typedDwgReadback.sectionViewStyles.front().m_bendLineLength
                == data.sectionViewStyles.front().m_bendLineLength
            && typedDwgReadback.sectionViewStyles.front().m_hatchPattern
                == data.sectionViewStyles.front().m_hatchPattern
            && typedDwgReadback.sectionViewStyles.front().m_hatchTransparency
                == data.sectionViewStyles.front().m_hatchTransparency
            && typedDwgReadback.sectionViewStyles.front().m_unknownB1
                == data.sectionViewStyles.front().m_unknownB1
            && typedDwgReadback.sectionViewStyles.front().m_unknownB2
                == data.sectionViewStyles.front().m_unknownB2
            && typedDwgReadback.sectionViewStyles.front().m_hatchAngles
                == data.sectionViewStyles.front().m_hatchAngles
            && typedDwgReadback.hasClosedModelDocViewStyleResourceReferences()
            && typedDwgResourceReferencesMatch(typedDwgReadback)
            && typedDwgReadback.rawDetailViewStyles.size() == 2u
            && typedDwgReadback.rawSectionViewStyles.size() == 1u
            && std::all_of(typedDwgReadback.rawDetailViewStyles.begin(),
                typedDwgReadback.rawDetailViewStyles.end(), [&](const auto& raw) {
                    return raw.name == "ACDBDETAILVIEWSTYLE"
                        && completeViewStyleGrammar(raw, "AcDbDetailViewStyle", detailGrammar);
                })
            && std::all_of(typedDwgReadback.rawSectionViewStyles.begin(),
                typedDwgReadback.rawSectionViewStyles.end(), [&](const auto& raw) {
                    return raw.name == "ACDBSECTIONVIEWSTYLE"
                        && completeViewStyleGrammar(raw, "AcDbSectionViewStyle", sectionGrammar);
                })
            && std::count_if(typedDwgReadback.dxfClasses.begin(),
                typedDwgReadback.dxfClasses.end(), [](const DRW_Class& cls) {
                    return cls.recName == "ACDBDETAILVIEWSTYLE"
                        && cls.className == "AcDbDetailViewStyle" && cls.instanceCount == 2;
                }) == 1
            && std::count_if(typedDwgReadback.dxfClasses.begin(),
                typedDwgReadback.dxfClasses.end(), [](const DRW_Class& cls) {
                    return cls.recName == "ACDBSECTIONVIEWSTYLE"
                        && cls.className == "AcDbSectionViewStyle" && cls.instanceCount == 1;
                }) == 1
            && detailTypedValuesMatch(data.detailViewStyles.front(),
                typedDwgReadback.detailViewStyles.front())
            && detailTypedValuesMatch(data.detailViewStyles.back(),
                typedDwgReadback.detailViewStyles.back())
            && sectionTypedValuesMatch(data.sectionViewStyles.front(),
                typedDwgReadback.sectionViewStyles.front())
            && typedDwgReadback.mBlock->ent.size() == 1u
            && dynamic_cast<const DRW_Point*>(
                typedDwgReadback.mBlock->ent.front()) != nullptr;
        std::error_code typedDwgCleanupError;
        std::filesystem::remove(typedDwgOutput, typedDwgCleanupError);
        if (!typedDwgReadbackMatches) {
            std::cerr << "typed DWG diagnostics exported=" << typedDwgExported
                      << " detail=" << typedDwgReadback.detailViewStyles.size()
                      << " section=" << typedDwgReadback.sectionViewStyles.size()
                      << " closed=" << typedDwgReadback.hasClosedModelDocViewStyleResourceReferences()
                      << " refs=" << typedDwgResourceReferencesMatch(typedDwgReadback)
                      << " raw=" << typedDwgReadback.rawDetailViewStyles.size()
                      << '/' << typedDwgReadback.rawSectionViewStyles.size()
                      << " detailFields=" << (!typedDwgReadback.detailViewStyles.empty()
                          && detailTypedValuesMatch(data.detailViewStyles.front(),
                              typedDwgReadback.detailViewStyles.front()))
                      << " sectionFields=" << (!typedDwgReadback.sectionViewStyles.empty()
                          && sectionTypedValuesMatch(data.sectionViewStyles.front(),
                              typedDwgReadback.sectionViewStyles.front()))
                      << '\n';
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail(std::string("typed-only DWG ModelDocViewStyle serialization failed for ")
                + (binary ? "Binary DXF" : "ASCII DXF"));
        }
        const std::string typedDwgSentinel = "preserve-typed-dwg-style";
        {
            std::ofstream previous(typedDwgOutput, std::ios::binary);
            if (!previous)
                return fail("could not create typed DWG version refusal sentinel");
            previous << typedDwgSentinel;
        }
        const bool typedDwgCrossVersionRejected = !iface.fileExport(
            typedDwgOutput.string(), DRW::AC1024, binary, &data, true);
        std::ifstream typedDwgVersionSentinelInput(
            typedDwgOutput, std::ios::binary);
        const std::string preservedTypedDwgVersionSentinel(
            (std::istreambuf_iterator<char>(typedDwgVersionSentinelInput)),
            std::istreambuf_iterator<char>());
        std::filesystem::remove(typedDwgOutput, typedDwgCleanupError);
        if (!typedDwgCrossVersionRejected
            || preservedTypedDwgVersionSentinel != typedDwgSentinel) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("typed-only DWG ModelDocViewStyle path allowed cross-version export or replaced the existing destination");
        }
        DRW_Class conflictingViewClass;
        if (!dxfRW::dxfClassForRecordName("DETAILVIEWSTYLE", conflictingViewClass))
            return fail("could not create conflicting view-style CLASS control");
        conflictingViewClass.instanceCount = 2;
        data.dxfClasses.push_back(conflictingViewClass);
        {
            std::ofstream previous(typedDwgOutput, std::ios::binary | std::ios::trunc);
            previous << typedDwgSentinel;
        }
        const bool conflictingClassRejected = !iface.fileExport(
            typedDwgOutput.string(), DRW::AC1027, binary, &data, true);
        data.dxfClasses.pop_back();
        std::ifstream classSentinelInput(typedDwgOutput, std::ios::binary);
        const std::string classSentinel(
            (std::istreambuf_iterator<char>(classSentinelInput)),
            std::istreambuf_iterator<char>());
        if (!conflictingClassRejected || classSentinel != typedDwgSentinel
            || !iface.fileExport(typedDwgOutput.string(), DRW::AC1027, binary, &data, true))
            return fail("view-style CLASS conflict did not refuse and retry atomically");
        std::filesystem::remove(typedDwgOutput, typedDwgCleanupError);
        DRW_DetailViewStyle& firstDwgStyle = data.detailViewStyles.front();
        const std::uint32_t savedDwgStyleOwner = firstDwgStyle.parentHandle;
        firstDwgStyle.parentHandle = 0x10Bu;
        {
            std::ofstream previous(typedDwgOutput, std::ios::binary);
            if (!previous)
                return fail("could not create typed DWG graph refusal sentinel");
            previous << typedDwgSentinel;
        }
        std::ostringstream typedDwgGraphDiagnostic;
        std::streambuf* typedDwgGraphPreviousError =
            std::cerr.rdbuf(typedDwgGraphDiagnostic.rdbuf());
        const bool wrongDwgOwnerExported = iface.fileExport(
            typedDwgOutput.string(), DRW::AC1027, binary, &data, true);
        std::cerr.rdbuf(typedDwgGraphPreviousError);
        firstDwgStyle.parentHandle = savedDwgStyleOwner;
        std::ifstream typedDwgGraphSentinelInput(
            typedDwgOutput, std::ios::binary);
        const std::string preservedTypedDwgGraphSentinel(
            (std::istreambuf_iterator<char>(typedDwgGraphSentinelInput)),
            std::istreambuf_iterator<char>());
        std::filesystem::remove(typedDwgOutput, typedDwgCleanupError);
        if (wrongDwgOwnerExported
            || typedDwgGraphDiagnostic.str().find(
                "dictionary entry target does not name its containing dictionary as owner")
                == std::string::npos
            || preservedTypedDwgGraphSentinel != typedDwgSentinel) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("typed-only DWG ModelDocViewStyle graph accepted a wrong dictionary owner or replaced the existing destination: exported="
                + std::to_string(wrongDwgOwnerExported)
                + " diagnostic=" + typedDwgGraphDiagnostic.str()
                + " preserved=" + preservedTypedDwgGraphSentinel);
        }
        firstDwgStyle.xDictHandle = 0x2FFu;
        {
            std::ofstream previous(typedDwgOutput, std::ios::binary);
            if (!previous)
                return fail("could not create typed DWG style refusal sentinel");
            previous << typedDwgSentinel;
        }
        const bool unrepresentedBaseRejected = !iface.fileExport(
            typedDwgOutput.string(), DRW::AC1027, binary, &data, true);
        firstDwgStyle.xDictHandle = 0u;
        std::ifstream typedDwgSentinelInput(typedDwgOutput, std::ios::binary);
        const std::string preservedTypedDwgSentinel(
            (std::istreambuf_iterator<char>(typedDwgSentinelInput)),
            std::istreambuf_iterator<char>());
        std::filesystem::remove(typedDwgOutput, typedDwgCleanupError);
        if (!unrepresentedBaseRejected
            || preservedTypedDwgSentinel != typedDwgSentinel) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("typed-only DWG style serializer did not fail closed on an unrepresented extension dictionary");
        }

        dx_data missingIdentifierExcludeData;
        dx_iface missingIdentifierExcludeSourceReader;
        if (!missingIdentifierExcludeSourceReader.fileImport(
                path.string(), &missingIdentifierExcludeData, false)
            || missingIdentifierExcludeData.sectionViewStyles.size() != 1u) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("could not reload the generated SectionViewStyle source for the missing-string control");
        }
        auto expectedMissingIdentifierExcludeRaw =
            missingIdentifierExcludeData.rawSectionViewStyles;
        const auto expectedMissingIdentifierExcludeDetailRaw =
            missingIdentifierExcludeData.rawDetailViewStyles;
        const auto removeViewStyleString = [](
                DRW_RawDxfObject& object, const char* subclassName,
                int styleGroup) {
            std::string subclass;
            int currentStyleGroup = -1;
            std::size_t removed = 0;
            for (std::size_t index = 0; index < object.groups.size();) {
                const DRW_Variant& group = object.groups[index];
                if (group.code() == 100
                    && group.type() == DRW_Variant::STRING
                    && group.c_str() != nullptr) {
                    subclass = group.c_str();
                    currentStyleGroup = -1;
                    ++index;
                    continue;
                }
                if (subclass == "AcDbSectionViewStyle"
                    && group.code() == 71
                    && group.type() == DRW_Variant::INTEGER) {
                    currentStyleGroup = group.i_val();
                    ++index;
                    continue;
                }
                if (subclass == subclassName
                    && currentStyleGroup == styleGroup
                    && group.code() == 300) {
                    if (object.hasRawValues
                        && object.rawValues.size() != object.groups.size())
                        return std::numeric_limits<std::size_t>::max();
                    object.groups.erase(object.groups.begin()
                        + static_cast<std::ptrdiff_t>(index));
                    if (object.hasRawValues)
                        object.rawValues.erase(object.rawValues.begin()
                            + static_cast<std::ptrdiff_t>(index));
                    ++removed;
                    continue;
                }
                ++index;
            }
            return removed;
        };
        const std::size_t missingIdentifierExcludeRemoved =
            missingIdentifierExcludeData.rawSectionViewStyles.size() == 1u
                ? removeViewStyleString(
                    missingIdentifierExcludeData.rawSectionViewStyles.front(),
                    "AcDbSectionViewStyle",
                    1)
                : 0u;
        const std::size_t expectedIdentifierExcludeRemoved =
            expectedMissingIdentifierExcludeRaw.size() == 1u
                ? removeViewStyleString(
                    expectedMissingIdentifierExcludeRaw.front(),
                    "AcDbSectionViewStyle", 1)
                : 0u;
        const std::size_t missingViewLabelPatternRemoved =
            missingIdentifierExcludeData.rawSectionViewStyles.size() == 1u
                ? removeViewStyleString(
                    missingIdentifierExcludeData.rawSectionViewStyles.front(),
                    "AcDbSectionViewStyle",
                    3)
                : 0u;
        const std::size_t expectedViewLabelPatternRemoved =
            expectedMissingIdentifierExcludeRaw.size() == 1u
                ? removeViewStyleString(
                    expectedMissingIdentifierExcludeRaw.front(),
                    "AcDbSectionViewStyle", 3)
                : 0u;
        const std::size_t missingHatchPatternRemoved =
            missingIdentifierExcludeData.rawSectionViewStyles.size() == 1u
                ? removeViewStyleString(
                    missingIdentifierExcludeData.rawSectionViewStyles.front(),
                    "AcDbSectionViewStyle",
                    4)
                : 0u;
        const std::size_t expectedHatchPatternRemoved =
            expectedMissingIdentifierExcludeRaw.size() == 1u
                ? removeViewStyleString(
                    expectedMissingIdentifierExcludeRaw.front(),
                    "AcDbSectionViewStyle", 4)
                : 0u;
        if (missingIdentifierExcludeRemoved != 1u
            || expectedIdentifierExcludeRemoved != 1u
            || missingViewLabelPatternRemoved != 1u
            || expectedViewLabelPatternRemoved != 1u
            || missingHatchPatternRemoved != 1u
            || expectedHatchPatternRemoved != 1u) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("could not construct the missing SectionViewStyle identifier-exclusion string control: removed="
                + std::to_string(missingIdentifierExcludeRemoved) + "/"
                + std::to_string(expectedIdentifierExcludeRemoved));
        }
        const UTF8STRING editedIdentifierExclude = "EDITED_EXCLUDE_CHARS";
        const UTF8STRING editedViewLabelPattern = "EDITED_SECTION_LABEL";
        const UTF8STRING editedHatchPattern = "EDITED_ANSI_PATTERN";
        missingIdentifierExcludeData.sectionViewStyles.front()
            .m_identifierExcludeCharacters = editedIdentifierExclude;
        missingIdentifierExcludeData.sectionViewStyles.front()
            .m_viewLabelPattern = editedViewLabelPattern;
        missingIdentifierExcludeData.sectionViewStyles.front()
            .m_hatchPattern = editedHatchPattern;
        if (!insertExpectedGroup(
                expectedMissingIdentifierExcludeRaw.front(),
                "AcDbSectionViewStyle", 1,
                DRW_Variant(300, editedIdentifierExclude),
                editedIdentifierExclude)
            || !insertExpectedGroup(
                expectedMissingIdentifierExcludeRaw.front(),
                "AcDbSectionViewStyle", 3,
                DRW_Variant(300, editedViewLabelPattern),
                editedViewLabelPattern)
            || !insertExpectedGroup(
                expectedMissingIdentifierExcludeRaw.front(),
                "AcDbSectionViewStyle", 4,
                DRW_Variant(300, editedHatchPattern),
                editedHatchPattern)) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("could not build expected missing identifier-exclusion insertion");
        }
        const std::filesystem::path missingIdentifierExcludeOutput = directory
            / (binary ? "missing-section-identifier-exclude-output-binary.dxf"
                      : "missing-section-identifier-exclude-output-ascii.dxf");
        dx_data missingIdentifierExcludeReadback;
        dx_iface missingIdentifierExcludeReadbackIface;
        const bool missingIdentifierExcludeExported = iface.fileExport(
            missingIdentifierExcludeOutput.string(), DRW::AC1027, binary,
            &missingIdentifierExcludeData, true);
        const bool missingIdentifierExcludeRead =
            missingIdentifierExcludeExported
            && missingIdentifierExcludeReadbackIface.fileImport(
                missingIdentifierExcludeOutput.string(),
                &missingIdentifierExcludeReadback, false);
        const bool missingIdentifierExcludeRoundTrip =
            missingIdentifierExcludeRead
            && missingIdentifierExcludeReadback.sectionViewStyles.size() == 1u
            && missingIdentifierExcludeReadback.sectionViewStyles.front()
                .m_identifierExcludeCharacters == editedIdentifierExclude
            && missingIdentifierExcludeReadback.sectionViewStyles.front()
                .m_viewLabelPattern == editedViewLabelPattern
            && missingIdentifierExcludeReadback.sectionViewStyles.front()
                .m_hatchPattern == editedHatchPattern
            && missingIdentifierExcludeReadback
                .hasSingleSuccessfulModelDocViewStyleImport()
            && missingIdentifierExcludeReadback
                .hasClosedModelDocViewStyleResourceReferences()
            && rawStyleCollectionMatches(
                expectedMissingIdentifierExcludeRaw,
                missingIdentifierExcludeReadback.rawSectionViewStyles)
            && rawStyleCollectionMatches(
                expectedMissingIdentifierExcludeDetailRaw,
                missingIdentifierExcludeReadback.rawDetailViewStyles)
            && missingIdentifierExcludeReadback.mBlock->ent.size() == 1u
            && dynamic_cast<const DRW_Point*>(
                missingIdentifierExcludeReadback.mBlock->ent.front()) != nullptr;
        std::error_code missingIdentifierExcludeCleanupError;
        std::filesystem::remove(missingIdentifierExcludeOutput,
                                missingIdentifierExcludeCleanupError);
        if (!missingIdentifierExcludeRoundTrip) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail(std::string("missing SectionViewStyle identifier-exclusion insertion failed in ")
                + (binary ? "Binary DXF" : "ASCII DXF"));
        }
        std::string missingSectionHeaderDrawing = drawing;
        if (!replaceModelDocFirst(missingSectionHeaderDrawing,
                "100\nAcDbSectionViewStyle\n70\n5\n90\n1073741837\n71\n1\n",
                "100\nAcDbSectionViewStyle\n71\n1\n")) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("could not create the missing SectionViewStyle class-header control");
        }
        const std::filesystem::path missingSectionHeaderPath = directory
            / (binary ? "missing-section-header-binary.dxf"
                      : "missing-section-header-ascii.dxf");
        const std::filesystem::path insertedSectionHeaderPath = directory
            / (binary ? "inserted-section-header-binary.dxf"
                      : "inserted-section-header-ascii.dxf");
        bool missingSectionHeaderWritten = false;
        if (binary) {
            missingSectionHeaderWritten = writeBinaryDxfControl(
                missingSectionHeaderPath.string(), missingSectionHeaderDrawing);
        } else {
            std::ofstream missingSectionHeaderFile(
                missingSectionHeaderPath, std::ios::binary);
            missingSectionHeaderWritten = missingSectionHeaderFile
                && static_cast<bool>(missingSectionHeaderFile
                    << missingSectionHeaderDrawing);
        }
        dx_data missingSectionHeaderData;
        dx_iface missingSectionHeaderIface;
        const bool missingSectionHeaderImported = missingSectionHeaderWritten
            && missingSectionHeaderIface.fileImport(
                missingSectionHeaderPath.string(), &missingSectionHeaderData,
                false)
            && missingSectionHeaderData.sectionViewStyles.size() == 1u
            && missingSectionHeaderData.sectionViewStyles.front().m_classVersion
                == 0u
            && missingSectionHeaderData.sectionViewStyles.front().m_flags == 0u
            && missingSectionHeaderData.rawSectionViewStyles.size() == 1u;
        constexpr std::uint32_t editedSectionFlags = 0x80000005u;
        if (missingSectionHeaderImported) {
            missingSectionHeaderData.sectionViewStyles.front().m_classVersion =
                7u;
            missingSectionHeaderData.sectionViewStyles.front().m_flags =
                editedSectionFlags;
        }
        auto expectedMissingSectionHeaderRaw =
            missingSectionHeaderData.rawSectionViewStyles;
        const auto expectedMissingSectionHeaderDetailRaw =
            missingSectionHeaderData.rawDetailViewStyles;
        const bool missingSectionHeaderRepresentable =
            missingSectionHeaderImported
            && missingSectionHeaderData.hasSingleSuccessfulModelDocViewStyleImport()
            && missingSectionHeaderData.hasClosedModelDocViewStyleResourceReferences()
            && insertExpectedViewStyleHeaderGroup(
                expectedMissingSectionHeaderRaw.front(),
                "AcDbSectionViewStyle",
                DRW_Variant(70, static_cast<std::int32_t>(7)), "7")
            && insertExpectedViewStyleHeaderGroup(
                expectedMissingSectionHeaderRaw.front(),
                "AcDbSectionViewStyle",
                DRW_Variant(90, static_cast<std::int32_t>(-2147483643)),
                "-2147483643");
        dx_data insertedSectionHeaderReadback;
        dx_iface insertedSectionHeaderReadbackIface;
        const bool missingSectionHeaderExported =
            missingSectionHeaderRepresentable
            && missingSectionHeaderIface.fileExport(
                insertedSectionHeaderPath.string(), DRW::AC1027, binary,
                &missingSectionHeaderData, true)
            && insertedSectionHeaderReadbackIface.fileImport(
                insertedSectionHeaderPath.string(),
                &insertedSectionHeaderReadback, false);
        const bool missingSectionHeaderReadbackMatches =
            missingSectionHeaderExported
            && insertedSectionHeaderReadback.sectionViewStyles.size() == 1u
            && insertedSectionHeaderReadback.sectionViewStyles.front()
                .m_classVersion == 7u
            && insertedSectionHeaderReadback.sectionViewStyles.front().m_flags
                == editedSectionFlags
            && insertedSectionHeaderReadback
                .hasSingleSuccessfulModelDocViewStyleImport()
            && insertedSectionHeaderReadback
                .hasClosedModelDocViewStyleResourceReferences()
            && rawStyleCollectionMatches(expectedMissingSectionHeaderRaw,
                insertedSectionHeaderReadback.rawSectionViewStyles)
            && rawStyleCollectionMatches(expectedMissingSectionHeaderDetailRaw,
                insertedSectionHeaderReadback.rawDetailViewStyles)
            && insertedSectionHeaderReadback.mBlock->ent.size() == 1u
            && dynamic_cast<const DRW_Point*>(
                insertedSectionHeaderReadback.mBlock->ent.front()) != nullptr;
        std::error_code missingSectionHeaderCleanupError;
        std::filesystem::remove(missingSectionHeaderPath,
                                missingSectionHeaderCleanupError);
        std::filesystem::remove(insertedSectionHeaderPath,
                                missingSectionHeaderCleanupError);
        if (!missingSectionHeaderReadbackMatches) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail(std::string("missing SectionViewStyle class-version/flags did not insert in header order in ")
                + (binary ? "Binary DXF" : "ASCII DXF"));
        }
        const auto sectionHeaderRawBeforeUnknownPrefix =
            missingSectionHeaderData.rawSectionViewStyles;
        DRW_RawDxfObject& unknownPrefixCarrier =
            missingSectionHeaderData.rawSectionViewStyles.front();
        std::size_t unknownPrefixInsertAt = unknownPrefixCarrier.groups.size();
        bool foundSectionHeaderSubclass = false;
        for (std::size_t index = 0;
             index < unknownPrefixCarrier.groups.size(); ++index) {
            const DRW_Variant& group = unknownPrefixCarrier.groups[index];
            if (group.code() == 100
                && group.type() == DRW_Variant::STRING
                && group.c_str() != nullptr) {
                if (foundSectionHeaderSubclass)
                    break;
                foundSectionHeaderSubclass =
                    std::string(group.c_str()) == "AcDbSectionViewStyle";
                continue;
            }
            if (foundSectionHeaderSubclass && group.code() == 71) {
                unknownPrefixInsertAt = index;
                break;
            }
        }
        const bool unknownPrefixAscii = unknownPrefixCarrier.hasRawValues
            && std::any_of(unknownPrefixCarrier.rawValues.begin(),
                unknownPrefixCarrier.rawValues.end(),
                [](const UTF8STRING& value) { return !value.empty(); });
        const bool unknownPrefixLocated = foundSectionHeaderSubclass
            && unknownPrefixInsertAt < unknownPrefixCarrier.groups.size()
            && (!unknownPrefixCarrier.hasRawValues
                || unknownPrefixCarrier.rawValues.size()
                    == unknownPrefixCarrier.groups.size());
        if (unknownPrefixLocated) {
            unknownPrefixCarrier.groups.insert(
                unknownPrefixCarrier.groups.begin()
                    + static_cast<std::ptrdiff_t>(unknownPrefixInsertAt),
                DRW_Variant(999, static_cast<std::int32_t>(1)));
            if (unknownPrefixCarrier.hasRawValues) {
                unknownPrefixCarrier.rawValues.insert(
                    unknownPrefixCarrier.rawValues.begin()
                        + static_cast<std::ptrdiff_t>(unknownPrefixInsertAt),
                    unknownPrefixAscii ? UTF8STRING("1") : UTF8STRING());
            }
        }
        missingSectionHeaderData.sectionViewStyles.front().m_classVersion = 8u;
        const std::string unknownPrefixSentinel =
            "preserve-unknown-section-style-header-prefix";
        {
            std::ofstream previous(insertedSectionHeaderPath, std::ios::binary);
            if (!previous) {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
                std::filesystem::remove(output, ignored);
                return fail("could not create the unknown SectionViewStyle header-prefix sentinel");
            }
            previous << unknownPrefixSentinel;
        }
        const bool unknownSectionHeaderPrefixRejected =
            unknownPrefixLocated
            && !missingSectionHeaderIface.fileExport(
                insertedSectionHeaderPath.string(), DRW::AC1027, binary,
                &missingSectionHeaderData, true);
        std::ifstream unknownPrefixSentinelInput(
            insertedSectionHeaderPath, std::ios::binary);
        const std::string preservedUnknownPrefixSentinel(
            (std::istreambuf_iterator<char>(unknownPrefixSentinelInput)),
            std::istreambuf_iterator<char>());
        missingSectionHeaderData.rawSectionViewStyles =
            sectionHeaderRawBeforeUnknownPrefix;
        std::filesystem::remove(insertedSectionHeaderPath,
                                missingSectionHeaderCleanupError);
        if (!unknownSectionHeaderPrefixRejected
            || preservedUnknownPrefixSentinel != unknownPrefixSentinel) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("SectionViewStyle header insertion guessed around an unknown prefix or replaced the existing destination");
        }
        missingSectionHeaderData.sectionViewStyles.front().m_classVersion =
            std::numeric_limits<std::uint16_t>::max();
        const std::string sectionHeaderSentinel =
            "preserve-unrepresentable-section-style-header";
        {
            std::ofstream previous(insertedSectionHeaderPath, std::ios::binary);
            if (!previous) {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
                std::filesystem::remove(output, ignored);
                return fail("could not create the SectionViewStyle header refusal sentinel");
            }
            previous << sectionHeaderSentinel;
        }
        const bool oversizedSectionClassVersionRejected =
            !missingSectionHeaderIface.fileExport(
                insertedSectionHeaderPath.string(), DRW::AC1027, binary,
                &missingSectionHeaderData, true);
        std::ifstream sectionHeaderSentinelInput(
            insertedSectionHeaderPath, std::ios::binary);
        const std::string preservedSectionHeaderSentinel(
            (std::istreambuf_iterator<char>(sectionHeaderSentinelInput)),
            std::istreambuf_iterator<char>());
        std::filesystem::remove(insertedSectionHeaderPath,
                                missingSectionHeaderCleanupError);
        if (!oversizedSectionClassVersionRejected
            || preservedSectionHeaderSentinel != sectionHeaderSentinel) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("SectionViewStyle class-version overflow was emitted or replaced the existing destination");
        }
    return true;
}

bool retainModelDocViewStyleCallbacks() {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::filesystem::path directory =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-model-doc-view-style-" + std::to_string(nonce));
    std::filesystem::create_directories(directory);
    const std::string drawing =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n"
        "0\nENDSEC\n0\nSECTION\n2\nTABLES\n"
        "0\nTABLE\n2\nLTYPE\n5\n5\n330\n0\n100\nAcDbSymbolTable\n"
        "70\n1\n0\nLTYPE\n5\n201\n330\n5\n"
        "100\nAcDbSymbolTableRecord\n100\nAcDbLinetypeTableRecord\n"
        "2\nVIEW_STYLE_LINE\n70\n0\n3\n\n72\n65\n73\n0\n40\n0.0\n"
        "0\nENDTAB\n"
        "0\nTABLE\n2\nSTYLE\n5\n3\n330\n0\n100\nAcDbSymbolTable\n"
        "70\n1\n0\nSTYLE\n5\n202\n330\n3\n"
        "100\nAcDbSymbolTableRecord\n100\nAcDbTextStyleTableRecord\n"
        "2\nVIEW_STYLE_TEXT\n70\n0\n40\n0.0\n41\n1.0\n50\n0.0\n"
        "71\n0\n42\n1.0\n3\ntxt\n4\n\n0\nENDTAB\n"
        "0\nTABLE\n2\nBLOCK_RECORD\n5\n1\n330\n0\n"
        "100\nAcDbSymbolTable\n70\n1\n0\nBLOCK_RECORD\n5\n203\n330\n1\n"
        "100\nAcDbSymbolTableRecord\n100\nAcDbBlockTableRecord\n"
        "2\nVIEW_STYLE_ARROW\n70\n0\n280\n1\n281\n0\n"
        "0\nENDTAB\n0\nENDSEC\n0\nSECTION\n2\nOBJECTS\n"
        "0\nDICTIONARY\n5\nC\n330\n0\n100\nAcDbDictionary\n"
        "280\n1\n281\n1\n3\nACAD_DETAILVIEWSTYLE\n350\n10A\n"
        "3\nACAD_SECTIONVIEWSTYLE\n350\n10B\n"
        "3\nCUSTOM_ROOT_METADATA\n350\n10C\n"
        "0\nDICTIONARY\n5\n10A\n330\nC\n100\nAcDbDictionary\n"
        "280\n0\n281\n1\n3\nDetail Primary\n350\n105\n"
        "3\nDetail Secondary\n350\n107\n"
        "3\nCUSTOM_CHILD_METADATA\n350\n10D\n"
        "0\nDICTIONARY\n5\n10B\n330\nC\n100\nAcDbDictionary\n"
        "280\n0\n281\n1\n3\nSection Standard\n350\n106\n"
        "0\nDICTIONARY\n5\n10C\n330\nC\n100\nAcDbDictionary\n"
        "280\n0\n281\n1\n"
        "0\nDICTIONARY\n5\n10D\n330\n10A\n100\nAcDbDictionary\n"
        "280\n0\n281\n1\n"
        "0\nDETAILVIEWSTYLE\n5\n105\n330\n10A\n"
        "100\nAcDbModelDocViewStyle\n70\n2\n3\nDOC_DESCRIPTION\n"
        "290\n1\n300\nDOC_DISPLAY_NAME\n90\n7\n"
        "100\nAcDbDetailViewStyle\n70\n3\n90\n1073741833\n"
        "71\n1\n340\n202\n340\n203\n62\n11\n62\n12\n"
        "40\n1.25\n40\n0.5\n40\n0.25\n300\nEXCLUDE_CHARS\n280\n2\n"
        "71\n2\n340\n201\n62\n13\n90\n25\n"
        "71\n3\n340\n202\n62\n14\n40\n0.75\n40\n0.125\n"
        "90\n2\n90\n1\n300\nLABEL_PATTERN\n"
        "71\n4\n340\n201\n340\n201\n62\n15\n62\n16\n"
        "90\n25\n90\n50\n280\n3\n301\nOPAQUE_STYLE_SENTINEL\n"
        "0\nDETAILVIEWSTYLE\n5\n107\n330\n10A\n"
        "100\nAcDbModelDocViewStyle\n"
        "100\nAcDbDetailViewStyle\n70\n3\n90\n536870917\n"
        "71\n1\n340\n202\n340\n203\n40\n1.25\n300\nEXCLUDE_CHARS_2\n"
        "71\n2\n"
        "71\n4\n340\n201\n340\n201\n"
        "0\nSECTIONVIEWSTYLE\n5\n106\n330\n10B\n"
        "100\nAcDbModelDocViewStyle\n70\n4\n3\nSECTION_DESCRIPTION\n"
        "290\n0\n300\nSECTION_DISPLAY_NAME\n90\n11\n"
        "100\nAcDbSectionViewStyle\n70\n5\n90\n1073741837\n"
        "71\n1\n340\n202\n340\n203\n340\n203\n62\n21\n62\n22\n"
        "40\n0.8\n40\n0.6\n40\n0.4\n40\n0.2\n"
        "300\nI, O, Q, S\n90\n4\n90\n5\n"
        "71\n2\n340\n201\n340\n201\n62\n31\n62\n32\n"
        "40\n0.75\n40\n0.25\n40\n0.5\n90\n25\n90\n50\n"
        "71\n3\n40\n1.5\n40\n0.3\n"
        "90\n2\n90\n1\n300\nSECTION_LABEL\n"
        "71\n4\n62\n41\n62\n42\n300\nANSI31\n40\n2.5\n"
        "90\n0\n290\n1\n290\n0\n90\n2\n40\n0.75\n40\n1.25\n"
        "0\nENDSEC\n0\nSECTION\n2\nENTITIES\n"
        "0\nPOINT\n5\n109\n100\nAcDbEntity\n8\n0\n"
        "100\nAcDbPoint\n10\n3.0\n20\n4.0\n30\n5.0\n"
        "0\nENDSEC\n0\nSECTION\n2\nBLOCKS\n"
        "0\nBLOCK\n5\n204\n330\n203\n100\nAcDbEntity\n8\n0\n"
        "100\nAcDbBlockBegin\n2\nVIEW_STYLE_ARROW\n70\n0\n"
        "10\n0.0\n20\n0.0\n30\n0.0\n3\nVIEW_STYLE_ARROW\n1\n\n"
        "0\nENDBLK\n5\n205\n330\n203\n100\nAcDbEntity\n8\n0\n"
        "100\nAcDbBlockEnd\n0\nENDSEC\n0\nEOF\n";

    for (const bool binary : {false, true}) {
        const std::filesystem::path path = directory
            / (binary ? "view-styles.dxf" : "view-styles-ascii.dxf");
        const std::filesystem::path output = directory
            / (binary ? "rejected-view-styles.dxf"
                      : "rejected-view-styles-ascii.dxf");
        const std::string sentinel =
            "preserve unsupported ModelDocViewStyle destination\n";
        if (binary) {
            if (!writeBinaryDxfControl(path.string(), drawing))
                return fail("could not generate Binary DXF model-document styles");
        } else {
            std::ofstream output(path, std::ios::binary);
            if (!output || !(output << drawing))
                return fail("could not write ASCII DXF model-document styles");
        }

        dx_data data;
        dx_iface iface;
        if (!iface.fileImport(path.string(), &data, false)) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            return fail("generated model-document style DXF import failed");
        }
        if (!runModelDocViewStyleAdmissionControls(
                directory, binary, drawing, path, output, sentinel, data, iface))
            return false;
        ModelDocViewStyleExpectedRaw expectedRaw;
        if (!buildModelDocViewStyleExpectedRaw(data, path, output, expectedRaw))
            return false;
        if (!verifyModelDocViewStyleRawOutput(
                directory, drawing, binary, path, output, sentinel, data, iface,
                expectedRaw))
            return false;
        std::error_code ignored;
        std::filesystem::remove(path, ignored);
    }
    std::error_code ignored;
    std::filesystem::remove(directory, ignored);
    return true;
}

bool verifyUnrootedMLeaderSourceControls(const std::filesystem::path& directory) {
    const std::string drawing =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nENTITIES\n"
        "0\nMULTILEADER\n5\nD702\n100\nAcDbEntity\n8\n0\n"
        "100\nAcDbMLeader\n300\nCONTEXT_DATA{\n40\n1.0\n"
        "10\n0.0\n20\n0.0\n30\n0.0\n290\n0\n296\n0\n"
        "302\nLEADER{\n290\n1\n291\n1\n10\n2.0\n20\n3.0\n"
        "30\n4.0\n11\n0.0\n21\n1.0\n31\n0.0\n90\n7\n40\n2.0\n"
        "304\nLEADER_LINE{\n10\n1.0\n20\n2.0\n30\n3.0\n90\n0\n"
        "91\n0\n93\n0\n170\n1\n92\n0\n171\n0\n40\n0.0\n"
        "305\n}\n303\n}\n301\n}\n90\n0\n170\n1\n"
        "0\nPOINT\n5\nD703\n100\nAcDbEntity\n8\n0\n100\nAcDbPoint\n"
        "10\n8.0\n20\n9.0\n30\n10.0\n"
        "0\nENDSEC\n0\nEOF\n";
    std::vector<std::pair<std::string, std::string>> unknownNestedDrawings;
    for (const auto& marker : {
             std::pair<std::string, std::string>{"context", "300\nCONTEXT_DATA{\n"},
             {"root", "302\nLEADER{\n"},
             {"leader-line", "304\nLEADER_LINE{\n"}}) {
        std::string malformedDrawing = drawing;
        const std::size_t markerOffset = malformedDrawing.find(marker.second);
        if (markerOffset == std::string::npos)
            return fail("generated MLEADER source lacks a nested marker");
        malformedDrawing.insert(markerOffset + marker.second.size(), "62\n7\n");
        unknownNestedDrawings.emplace_back(marker.first,
                                            std::move(malformedDrawing));
    }
    const std::string sentinel = "existing MLEADER destination must survive\n";
    for (const bool binary : {false, true}) {
        const std::string suffix = binary ? "binary" : "ascii";
        const std::filesystem::path source = directory / (suffix + ".dxf");
        const std::filesystem::path output =
            directory / ("rejected-" + suffix + ".dxf");
        if (binary) {
            if (!writeBinaryDxfControl(source.string(), drawing))
                return false;
        } else {
            std::ofstream sourceFile(source, std::ios::binary);
            if (!sourceFile)
                return fail("could not create generated MLEADER DXF source");
            sourceFile << drawing;
        }

        for (const auto& malformed : unknownNestedDrawings) {
            const std::filesystem::path malformedSource = directory
                / ("unknown-" + malformed.first + "-" + suffix + ".dxf");
            if (binary) {
                if (!writeBinaryDxfControl(malformedSource.string(),
                                           malformed.second))
                    return false;
            } else {
                std::ofstream malformedFile(malformedSource, std::ios::binary);
                if (!malformedFile)
                    return fail("could not create unknown-context MLEADER control");
                malformedFile << malformed.second;
            }
            dx_data malformedData;
            dx_iface malformedReader;
            if (malformedReader.fileImport(malformedSource.string(),
                                           &malformedData, false))
                return fail("unknown nested MLEADER " + malformed.first
                    + " code was accepted");
            if (!malformedData.mBlock->ent.empty())
                return fail("rejected MLEADER or following POINT was published");
            std::error_code ignored;
            std::filesystem::remove(malformedSource, ignored);
        }

        dx_data data;
        dx_iface iface;
        if (!iface.fileImport(source.string(), &data, false))
            return fail("could not parse generated MLEADER source");
        if (data.mBlock->ent.size() != 2u)
            return fail("generated MLEADER or following POINT was not retained");
        const auto* retained =
            dynamic_cast<const DRW_MLeader*>(data.mBlock->ent.front());
        if (retained == nullptr || retained->handle != 0xD702u
            || retained->context.roots.size() != 1u
            || retained->context.roots.front().leaderIndex != 7
            || retained->context.roots.front().leaderLines.size() != 1u
            || retained->context.roots.front().leaderLines.front().points.size() != 1u
            || retained->context.roots.front().leaderLines.front().points.front().z != 3.0)
            return fail("parsed MLEADER callback did not retain an owned context copy");
        const auto* following =
            dynamic_cast<const DRW_Point*>(data.mBlock->ent.back());
        if (following == nullptr || following->basePoint.x != 8.0
            || following->basePoint.y != 9.0 || following->basePoint.z != 10.0)
            return fail("MLEADER context parsing consumed the following entity");

        {
            std::ofstream previous(output, std::ios::binary);
            if (!previous)
                return fail("could not create MLEADER refusal sentinel destination");
            previous << sentinel;
        }
        std::ostringstream diagnostic;
        std::streambuf* previousError = std::cerr.rdbuf(diagnostic.rdbuf());
        const bool exported =
            iface.fileExport(output.string(), DRW::AC1027, false, &data, true);
        std::cerr.rdbuf(previousError);

        std::ifstream preservedInput(output, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(preservedInput)),
            std::istreambuf_iterator<char>());
        if (exported)
            return fail("unrooted MLEADER export unexpectedly succeeded");
        if (diagnostic.str().find("MLEADER")
            == std::string::npos)
            return fail("MLEADER did not reach its fail-closed preflight gate");
        if (preserved != sentinel)
            return fail("MLEADER refusal replaced the existing destination");
        std::error_code ignored;
        std::filesystem::remove(source, ignored);
        std::filesystem::remove(output, ignored);
    }

    return true;
}

using MLeaderMutator = std::pair<const char*,
    std::function<void(DRW_MLeader&)>>;

std::vector<MLeaderMutator> invalidMLeaderReferenceControls() {
    std::vector<MLeaderMutator> invalidReferences{
        {"style", [](DRW_MLeader& entity) {
             entity.styleHandle.ref = 0x30u;
         }},
        {"entity linetype", [](DRW_MLeader& entity) {
             entity.leaderLineTypeHandle.ref = 0x1Fu;
         }},
        {"entity arrowhead", [](DRW_MLeader& entity) {
             entity.arrowHeadHandle.ref = 0x31u;
         }},
        {"entity text style", [](DRW_MLeader& entity) {
             entity.styleTextStyleHandle.ref = 0x30u;
         }},
        {"entity block", [](DRW_MLeader& entity) {
             entity.styleBlockHandle.ref = 0x31u;
         }},
        {"text style", [](DRW_MLeader& entity) {
             entity.context.textStyleHandle.ref = 0x30u;
         }},
        {"absent context block", [](DRW_MLeader& entity) {
             entity.context.blockTableRecordHandle.ref = 0x1Fu;
         }},
        {"line arrow", [](DRW_MLeader& entity) {
             entity.context.roots.front().leaderLines.front()
                 .arrowHandle.ref = 0x31u;
         }},
        {"line type", [](DRW_MLeader& entity) {
             entity.context.roots.front().leaderLines.front()
                 .lineTypeHandle.ref = 0x1Fu;
         }},
        {"dangling style", [](DRW_MLeader& entity) {
             entity.styleHandle.ref = 0x55u;
         }},
        {"wrong owner", [](DRW_MLeader& entity) {
             entity.parentHandle = 0x1Eu;
         }}};
    return invalidReferences;
}

template<class FindMLeader>
bool verifyInvalidMLeaderReferences(const std::filesystem::path& directory,
        const std::filesystem::path& validGraphSource, const std::string& suffix,
        const std::string& sentinel, bool binary,
        const std::vector<MLeaderMutator>& invalidReferences,
        const FindMLeader& findMLeader) {
    for (const MLeaderMutator& invalid : invalidReferences) {
        dx_data invalidGraph;
        dx_iface invalidReader;
        if (!invalidReader.fileImport(validGraphSource.string(),
                                      &invalidGraph, false))
            return fail(std::string("could not reload rooted MLEADER ")
                + invalid.first + " control");
        DRW_MLeader* invalidMLeader = findMLeader(invalidGraph);
        if (invalidMLeader == nullptr)
            return fail("reloaded MLEADER graph lost its typed entity");
        invalid.second(*invalidMLeader);
        const std::filesystem::path invalidOutput = directory
            / (std::string("invalid-") + invalid.first + "-" + suffix
               + ".dxf");
        { std::ofstream previous(invalidOutput); previous << sentinel; }
        std::ostringstream invalidDiagnostic;
        std::streambuf* previousError = std::cerr.rdbuf(
            invalidDiagnostic.rdbuf());
        dx_iface invalidWriter;
        const bool invalidExported = invalidWriter.fileExport(
            invalidOutput.string(), DRW::AC1027, binary,
            &invalidGraph, true);
        std::cerr.rdbuf(previousError);
        if (invalidExported
            || invalidDiagnostic.str().find(
                "MLEADER entity owner/reference graph closure")
                == std::string::npos)
            return fail(std::string("invalid MLEADER ") + invalid.first
                + " edge escaped typed graph preflight");
        std::ifstream invalidInput(invalidOutput, std::ios::binary);
        const std::string invalidBytes(
            (std::istreambuf_iterator<char>(invalidInput)),
            std::istreambuf_iterator<char>());
        if (invalidBytes != sentinel)
            return fail(std::string("invalid MLEADER ") + invalid.first
                + " edge replaced destination");
        std::error_code ignored;
        std::filesystem::remove(invalidOutput, ignored);
    }
    return true;
}

bool qualifyMLeaderAdapterSerializer() {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::filesystem::path directory =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-mleader-guard-" + std::to_string(nonce));
    std::filesystem::create_directories(directory);
    if (!verifyUnrootedMLeaderSourceControls(directory)) return false;

    const auto invalidReferences = invalidMLeaderReferenceControls();
    for (const bool binary : {false, true}) {
        const std::string suffix = binary ? "binary" : "ascii";
        const std::filesystem::path validGraphSource = directory
            / ("valid-graph-" + suffix + ".dxf");
        if (!generateRootMLeaderStyleControl(
                validGraphSource, binary, true, 0, true))
            return false;
        dx_data validGraph;
        dx_iface validReader;
        if (!validReader.fileImport(validGraphSource.string(), &validGraph,
                                    false))
            return fail("could not parse generated rooted MLEADER graph");
        const auto findMLeader = [](dx_data& data) -> DRW_MLeader* {
            for (DRW_Entity* entity : data.mBlock->ent) {
                if (entity != nullptr && entity->eType == DRW::MLEADER)
                    return dynamic_cast<DRW_MLeader*>(entity);
            }
            return nullptr;
        };
        DRW_MLeader* validMLeader = findMLeader(validGraph);
        if (validMLeader == nullptr || validMLeader->styleHandle.ref != 0x1Cu
            || validMLeader->context.textStyleHandle.ref != 0x31u
            || validGraph.mLeaderStyles.size() != 1u)
            return fail("generated rooted MLEADER graph did not import expected references");

        // Bypass only the document-wide adapter preflight so this focused
        // generated control can isolate the entity serializer and parser.
        // The dxfRW writer still runs the actual table/entity write callbacks.
        dx_data proxyGraph;
        dx_iface proxyGraphReader;
        if (!proxyGraphReader.fileImport(validGraphSource.string(),
                                         &proxyGraph, false))
            return fail("could not reload generated MLEADER proxy control");
        DRW_MLeader* proxyMLeader = findMLeader(proxyGraph);
        if (proxyMLeader == nullptr)
            return fail("generated MLEADER proxy control lost its typed entity");
        std::string sourceProxy(8u, '\0');
        const auto appendProxyU32 = [&sourceProxy](std::uint32_t value) {
            for (unsigned shift = 0u; shift < 32u; shift += 8u)
                sourceProxy.push_back(static_cast<char>(
                    (value >> shift) & 0xffu));
        };
        const auto appendProxyChunk = [&sourceProxy, &appendProxyU32](
                std::uint32_t opcode, const std::string& payload) {
            appendProxyU32(static_cast<std::uint32_t>(payload.size() + 8u));
            appendProxyU32(opcode);
            sourceProxy.append(payload);
        };
        std::string sourceLayerIndex;
        for (unsigned shift = 0u; shift < 32u; shift += 8u)
            sourceLayerIndex.push_back(static_cast<char>(
                (51u >> shift) & 0xffu));
        appendProxyChunk(16u, sourceLayerIndex);
        std::string proxyCircle;
        const auto appendProxyDouble = [&proxyCircle](double value) {
            std::array<unsigned char, sizeof(value)> raw{};
            std::memcpy(raw.data(), &value, sizeof(value));
            for (unsigned char byte : raw)
                proxyCircle.push_back(static_cast<char>(byte));
        };
        appendProxyDouble(1.0); appendProxyDouble(2.0);
        appendProxyDouble(3.0); appendProxyDouble(4.0);
        appendProxyDouble(0.0); appendProxyDouble(0.0);
        appendProxyDouble(1.0);
        appendProxyChunk(2u, proxyCircle);
        proxyMLeader->proxyGraphics = sourceProxy;
        proxyMLeader->numProxyGraph = static_cast<int>(sourceProxy.size());
        proxyMLeader->styleTextColor = 37;
        if (!DrwMLeaderProxyTestAccess::markParsedAc1021(*proxyMLeader))
            return fail("could not mark generated parsed-DWG MLEADER provenance");
        proxyGraph.sourceFormat = dx_source_format::DWG;
        proxyGraph.sourceVersion = DRW::AC1021;
        proxyGraph.dwgProxyResourceOrderCaptured = true;
        proxyGraph.dwgProxyLayerNameOrder.assign(52u, "UNUSED_SOURCE_LAYER");
        proxyGraph.dwgProxyLayerNameOrder[51] = "PROXY_TARGET";
        DRW_Layer proxyLayer;
        proxyLayer.name = "PROXY_TARGET";
        proxyGraph.layers.push_back(proxyLayer);
        std::vector<std::string> targetLayerOrder;
        bool hasLayerZero = false;
        for (const DRW_Layer& layer : proxyGraph.layers) {
            targetLayerOrder.push_back(layer.name);
            hasLayerZero = hasLayerZero || layer.name == "0";
        }
        if (!hasLayerZero)
            targetLayerOrder.emplace_back("0");
        const auto targetLayer = std::find(targetLayerOrder.begin(),
                                           targetLayerOrder.end(),
                                           "PROXY_TARGET");
        if (targetLayer == targetLayerOrder.end()
            || targetLayer - targetLayerOrder.begin() == 51)
            return fail("generated MLEADER proxy control has no changed target layer slot");
        std::string expectedProxy;
        std::size_t expectedLayerRefs = 0u;
        std::size_t expectedLinetypeRefs = 0u;
        if (!DRW_ProxyGraphicDecoder::remapResourceIndices(
                sourceProxy, proxyGraph.dwgProxyLayerNameOrder,
                targetLayerOrder, {}, {}, expectedProxy,
                expectedLayerRefs, expectedLinetypeRefs)
            || expectedLayerRefs != 1u || expectedLinetypeRefs != 0u)
            return fail("generated MLEADER proxy resource index did not remap");
        const std::filesystem::path proxyOutput = directory
            / ("proxy-remap-" + suffix + ".dxf");
        dxfRW proxyDxfWriter(proxyOutput.string().c_str());
        dx_iface proxyWriter;
        DxIfaceExtensionGraphTestAccess::attachDxfWriter(
            proxyWriter, proxyGraph, proxyDxfWriter);
        const std::string proxySentinel =
            "existing MLEADER proxy output survives\n";
        {
            std::ofstream previous(proxyOutput, std::ios::binary);
            if (!previous)
                return fail("could not seed MLEADER proxy refusal destination");
            previous << proxySentinel;
        }
        proxyGraph.dwgProxyLayerNameOrder[51].clear();
        if (proxyDxfWriter.write(&proxyWriter, DRW::AC1021, binary))
            return fail("MLEADER proxy with an unresolved source layer was emitted");
        std::ifstream refusedProxyInput(proxyOutput, std::ios::binary);
        const std::string refusedProxyBytes(
            (std::istreambuf_iterator<char>(refusedProxyInput)),
            std::istreambuf_iterator<char>());
        if (refusedProxyBytes != proxySentinel)
            return fail("unresolved MLEADER proxy remap replaced the destination");
        proxyGraph.dwgProxyLayerNameOrder[51] = "PROXY_TARGET";
        if (!proxyDxfWriter.write(&proxyWriter, DRW::AC1021, binary))
            return fail("corrected MLEADER proxy failed same-writer retry");
        dx_data proxyReadback;
        dx_iface proxyReadbackReader;
        if (!proxyReadbackReader.fileImport(proxyOutput.string(),
                                            &proxyReadback, false))
            return fail("generated MLEADER proxy dxfRW output did not read back");
        DRW_MLeader* proxyRoundtrip = findMLeader(proxyReadback);
        if (proxyRoundtrip == nullptr
            || proxyRoundtrip->numProxyGraph
                != static_cast<int>(expectedProxy.size())
            || proxyRoundtrip->proxyGraphics != expectedProxy
            || proxyRoundtrip->styleTextColor != 37)
            return fail("MLEADER proxy count/cache or class-specific group 92 changed on readback");

        const std::string sentinel = "existing rooted MLEADER output survives\n";
        const std::filesystem::path emittedOutput = directory
            / ("emitted-" + suffix + ".dxf");
        {
            std::ofstream previous(emittedOutput, std::ios::binary);
            if (!previous)
                return fail("could not create rooted MLEADER refusal sentinel");
            previous << sentinel;
        }
        std::ostringstream supportedDiagnostic;
        std::streambuf* previousError = std::cerr.rdbuf(
            supportedDiagnostic.rdbuf());
        dx_iface validWriter;
        const bool exported = validWriter.fileExport(
            emittedOutput.string(), DRW::AC1027, binary, &validGraph, true);
        std::cerr.rdbuf(previousError);
        std::ifstream preservedInput(emittedOutput, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(preservedInput)),
            std::istreambuf_iterator<char>());
        if (!exported)
            return fail("rooted MLEADER adapter export failed: "
                        + supportedDiagnostic.str());
        if (preserved == sentinel
            || preserved.find("MULTILEADER") == std::string::npos)
            return fail("rooted MLEADER output was not published");

        dx_data roundtrip;
        dx_iface roundtripReader;
        if (!roundtripReader.fileImport(emittedOutput.string(), &roundtrip,
                                        false))
            return fail("rooted MLEADER ASCII/Binary output did not read back");
        DRW_MLeader* roundtripMLeader = findMLeader(roundtrip);
        const auto hasUniqueHandle = [](const auto& records,
                                        std::uint32_t handle) {
            return std::count_if(records.begin(), records.end(),
                [handle](const auto& record) {
                    return record.handle == handle;
                }) == 1;
        };
        if (roundtripMLeader == nullptr
            || roundtrip.mLeaderStyles.size() != 1u
            || roundtripMLeader->styleHandle.ref
                != roundtrip.mLeaderStyles.front().handle
            || !hasUniqueHandle(roundtrip.lineTypes,
                                roundtripMLeader->leaderLineTypeHandle.ref)
            || !hasUniqueHandle(roundtrip.blockRecords,
                                roundtripMLeader->arrowHeadHandle.ref)
            || !hasUniqueHandle(roundtrip.textStyles,
                                roundtripMLeader->styleTextStyleHandle.ref)
            || roundtripMLeader->context.textStyleHandle.ref == 0u
            || !hasUniqueHandle(roundtrip.textStyles,
                                roundtripMLeader->context.textStyleHandle.ref)
            || roundtripMLeader->context.roots.size() != 1u
            || roundtripMLeader->context.roots.front().leaderLines.size() != 1u
            || !hasUniqueHandle(roundtrip.lineTypes,
                roundtripMLeader->context.roots.front().leaderLines.front()
                    .lineTypeHandle.ref)
            || !hasUniqueHandle(roundtrip.blockRecords,
                roundtripMLeader->context.roots.front().leaderLines.front()
                    .arrowHandle.ref)
            || roundtripMLeader->parentHandle
                != DRW::DxfModelSpaceBlockRecordHandle
            || roundtripMLeader->context.textLabel != "generated MLEADER text"
            || roundtripMLeader->context.textLocation.x != 1.0
            || roundtripMLeader->context.textLocation.y != 2.0
            || roundtripMLeader->context.roots.front().connectionPoint.x != 3.0
            || roundtripMLeader->context.roots.front().connectionPoint.y != 4.0
            || roundtripMLeader->context.roots.front().leaderLines.front()
                   .points.size() != 1u
            || roundtripMLeader->context.roots.front().leaderLines.front()
                   .points.front().x != 2.0
            || roundtripMLeader->context.roots.front().leaderLines.front()
                   .points.front().y != 3.0)
            return fail("rooted MLEADER fields or style reference changed on readback");
        if (validMLeader->handle != 0x40u
            || validMLeader->parentHandle != 0x1Fu
            || validMLeader->styleHandle.ref != 0x1Cu
            || validMLeader->leaderLineTypeHandle.ref != 0x30u
            || validMLeader->arrowHeadHandle.ref != 0x1Fu
            || validMLeader->styleTextStyleHandle.ref != 0x31u
            || validMLeader->styleBlockHandle.ref != 0x1Eu
            || validMLeader->context.textStyleHandle.ref != 0x31u
            || validMLeader->context.roots.front().leaderLines.front()
                   .lineTypeHandle.ref != 0x30u
            || validMLeader->context.roots.front().leaderLines.front()
                   .arrowHandle.ref != 0x1Fu
            || validMLeader->context.textColorRgb != -1)
            return fail("successful MLEADER export changed the caller's model");

        // An unsupported DWG CMC extension must roll back the staged output.
        // Correcting the borrowed model and retrying the same adapter proves
        // that neither destination publication nor writer state leaked.
        {
            std::ofstream previous(emittedOutput, std::ios::binary);
            if (!previous)
                return fail("could not seed MLEADER failure sentinel");
            previous << sentinel;
        }
        validMLeader->context.textColorRgb = 0x123456;
        std::ostringstream unsupportedDiagnostic;
        std::streambuf* failurePreviousError = std::cerr.rdbuf(
            unsupportedDiagnostic.rdbuf());
        const bool unsupportedExported = validWriter.fileExport(
            emittedOutput.string(), DRW::AC1027, binary, &validGraph, true);
        std::cerr.rdbuf(failurePreviousError);
        std::ifstream failureInput(emittedOutput, std::ios::binary);
        const std::string failureBytes(
            (std::istreambuf_iterator<char>(failureInput)),
            std::istreambuf_iterator<char>());
        if (unsupportedExported || failureBytes != sentinel
            || unsupportedDiagnostic.str().find(
                "unrepresentable-mleader-dxf-cmc-color")
                == std::string::npos)
            return fail("unrepresentable MLEADER CMC did not fail atomically");
        validMLeader->context.textColorRgb = -1;
        if (!validWriter.fileExport(emittedOutput.string(), DRW::AC1027,
                                    binary, &validGraph, true))
            return fail("corrected MLEADER failed same-adapter retry");
        if (validMLeader->handle != 0x40u
            || validMLeader->parentHandle != 0x1Fu
            || validMLeader->styleHandle.ref != 0x1Cu
            || validMLeader->leaderLineTypeHandle.ref != 0x30u
            || validMLeader->arrowHeadHandle.ref != 0x1Fu
            || validMLeader->styleTextStyleHandle.ref != 0x31u
            || validMLeader->styleBlockHandle.ref != 0x1Eu
            || validMLeader->context.textStyleHandle.ref != 0x31u
            || validMLeader->context.roots.front().leaderLines.front()
                   .lineTypeHandle.ref != 0x30u
            || validMLeader->context.roots.front().leaderLines.front()
                   .arrowHandle.ref != 0x1Fu
            || validMLeader->context.textColorRgb != -1)
            return fail("MLEADER retry changed the caller's model");
        dx_data retried;
        dx_iface retryReader;
        if (!retryReader.fileImport(emittedOutput.string(), &retried, false)
            || findMLeader(retried) == nullptr)
            return fail("corrected MLEADER retry did not read back");

        const std::filesystem::path blockSource = directory
            / ("block-context-" + suffix + ".dxf");
        const std::filesystem::path blockOutput = directory
            / ("block-context-output-" + suffix + ".dxf");
        if (!generateRootMLeaderStyleControl(
                blockSource, binary, true, 0, true, false, 0.0, 0.0,
                false, 0, false, false, false, false, false, false, false,
                false, 0, 0, 0, true))
            return fail("could not generate rooted MLEADER block-content profile");
        dx_data blockGraph;
        dx_iface blockReader;
        if (!blockReader.fileImport(blockSource.string(), &blockGraph, false))
            return fail("could not parse rooted MLEADER block-content profile");
        DRW_MLeader* blockMLeader = findMLeader(blockGraph);
        if (blockMLeader == nullptr || blockMLeader->context.hasTextContents
            || !blockMLeader->context.hasContentsBlock
            || blockMLeader->context.blockTableRecordHandle.ref != 0x21u
            || blockMLeader->context.textStyleHandle.ref != 0u)
            return fail("generated MLEADER block-content source was not typed correctly");
        dx_iface blockWriter;
        if (!blockWriter.fileExport(blockOutput.string(), DRW::AC1027,
                                    binary, &blockGraph, true))
            return fail("rooted MLEADER block-content export failed");
        if (blockMLeader->handle != 0x40u
            || blockMLeader->parentHandle != 0x1Fu
            || blockMLeader->styleHandle.ref != 0x1Cu
            || blockMLeader->context.blockTableRecordHandle.ref != 0x21u
            || blockMLeader->context.blockScale.x != 1.5
            || blockMLeader->context.blockTransform.size() != 16u)
            return fail("MLEADER block-content export changed the caller's model");
        dx_data blockRoundtrip;
        dx_iface blockRoundtripReader;
        if (!blockRoundtripReader.fileImport(blockOutput.string(),
                                             &blockRoundtrip, false))
            return fail("rooted MLEADER block-content output did not read back");
        DRW_MLeader* blockRoundtripMLeader = findMLeader(blockRoundtrip);
        if (blockRoundtripMLeader == nullptr
            || blockRoundtrip.mLeaderStyles.size() != 1u
            || blockRoundtripMLeader->styleHandle.ref
                != blockRoundtrip.mLeaderStyles.front().handle
            || blockRoundtripMLeader->context.hasTextContents
            || !blockRoundtripMLeader->context.hasContentsBlock
            || blockRoundtripMLeader->context.textStyleHandle.ref != 0u
            || !hasUniqueHandle(blockRoundtrip.blockRecords,
                blockRoundtripMLeader->context.blockTableRecordHandle.ref)
            || blockRoundtripMLeader->context.blockNormal.z != -1.0
            || blockRoundtripMLeader->context.blockLocation.x != 8.25
            || blockRoundtripMLeader->context.blockLocation.y != -9.5
            || blockRoundtripMLeader->context.blockLocation.z != 10.75
            || blockRoundtripMLeader->context.blockScale.x != 1.5
            || blockRoundtripMLeader->context.blockScale.y != 2.5
            || blockRoundtripMLeader->context.blockScale.z != 3.5
            || blockRoundtripMLeader->context.blockRotation != 0.75
            || blockRoundtripMLeader->context.blockTransform.size() != 16u)
            return fail("MLEADER block-content fields or target role changed on readback");
        const auto blockDefinition = std::find_if(
            blockRoundtrip.blocks.begin(), blockRoundtrip.blocks.end(),
            [](const dx_ifaceBlock* block) {
                return block != nullptr
                    && block->name == "MLEADER_ALT_ARROW";
            });
        if (blockDefinition == blockRoundtrip.blocks.end()
            || (*blockDefinition)->parentHandle
                != blockRoundtripMLeader->context.blockTableRecordHandle.ref
            || std::count_if((*blockDefinition)->ent.begin(),
                             (*blockDefinition)->ent.end(),
                [](const DRW_Entity* entity) {
                    return entity != nullptr && entity->eType == DRW::LINE;
                }) != 1)
            return fail("MLEADER content BLOCK_RECORD graph did not read back with its LINE");
        for (std::size_t index = 0;
             index < blockRoundtripMLeader->context.blockTransform.size();
             ++index) {
            if (blockRoundtripMLeader->context.blockTransform[index]
                != static_cast<double>(index + 1u))
                return fail("MLEADER block transform changed on readback");
        }

        if (!verifyInvalidMLeaderReferences(directory, validGraphSource, suffix,
                sentinel, binary, invalidReferences, findMLeader)) return false;
        std::error_code ignored;
        std::filesystem::remove(validGraphSource, ignored);
        std::filesystem::remove(emittedOutput, ignored);
    }
    std::error_code ignored;
    std::filesystem::remove(directory, ignored);
    return true;
}

bool physicalMLeaderProxyCacheRoundtrip(const std::filesystem::path& source) {
    dx_data physical;
    dx_iface physicalReader;
    if (!physicalReader.fileImport(source.string(), &physical, false)
        || physical.sourceFormat != dx_source_format::DWG
        || physical.sourceVersion != DRW::AC1021
        || !physical.dwgProxyResourceOrderCaptured
        || physical.dwgProxyResourceOrderCaptureFailed)
        return fail("physical MLEADER proxy source/resource-order import failed");

    std::vector<const DRW_MLeader*> physicalMLeaders;
    const auto collect = [&physicalMLeaders](const dx_ifaceBlock* block) {
        if (block == nullptr)
            return;
        for (const DRW_Entity* entity : block->ent) {
            const auto* mleader = dynamic_cast<const DRW_MLeader*>(entity);
            if (mleader != nullptr && entity->eType == DRW::MLEADER
                && !mleader->proxyGraphics.empty())
                physicalMLeaders.push_back(mleader);
        }
    };
    collect(physical.mBlock);
    for (const dx_ifaceBlock* block : physical.blocks)
        collect(block);
    if (physicalMLeaders.empty())
        return fail("physical AC1021 source has no MLEADER proxy caches");

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::filesystem::path directory =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-physical-mleader-proxy-"
           + std::to_string(nonce));
    std::filesystem::create_directories(directory);

    std::vector<std::string> targetLayerNames;
    std::set<std::string> seenLayerNames;
    for (const DRW_Layer& layer : physical.layers) {
        if (!layer.name.empty() && seenLayerNames.insert(layer.name).second)
            targetLayerNames.push_back(layer.name);
    }
    if (seenLayerNames.insert("0").second)
        targetLayerNames.emplace_back("0");
    for (const bool binary : {false, true}) {
        const std::string suffix = binary ? "binary" : "ascii";
        const std::filesystem::path sourcePath = directory
            / ("wrapper-source-" + suffix + ".dxf");
        if (!generateRootMLeaderStyleControl(
                sourcePath, binary, true, 0, true))
            return fail("could not generate physical-cache MLEADER wrapper");

        std::size_t completed = 0u;
        for (std::size_t index = 0; index < physicalMLeaders.size(); ++index) {
            dx_data wrapper;
            dx_iface wrapperReader;
            if (!wrapperReader.fileImport(sourcePath.string(), &wrapper, false))
                return fail("could not parse generated physical-cache wrapper");
            DRW_MLeader* outputEntity = nullptr;
            for (DRW_Entity* entity : wrapper.mBlock->ent) {
                if (entity != nullptr && entity->eType == DRW::MLEADER) {
                    outputEntity = dynamic_cast<DRW_MLeader*>(entity);
                    break;
                }
            }
            const DRW_MLeader& inputEntity = *physicalMLeaders[index];
            if (outputEntity == nullptr
                || inputEntity.numProxyGraph <= 0
                || inputEntity.proxyGraphics.size()
                    != static_cast<std::size_t>(inputEntity.numProxyGraph))
                return fail("physical MLEADER proxy cache has invalid byte count");

            outputEntity->proxyGraphics = inputEntity.proxyGraphics;
            outputEntity->numProxyGraph = inputEntity.numProxyGraph;
            outputEntity->styleTextColor = 37;
            if (!DrwMLeaderProxyTestAccess::markParsedAc1021(*outputEntity))
                return fail("could not bind physical MLEADER cache provenance");
            wrapper.sourceFormat = dx_source_format::DWG;
            wrapper.sourceVersion = DRW::AC1021;
            wrapper.dwgProxyResourceOrderCaptured = true;
            wrapper.dwgProxyLayerNameOrder = physical.dwgProxyLayerNameOrder;
            wrapper.dwgProxyLinetypeNameOrder =
                physical.dwgProxyLinetypeNameOrder;
            wrapper.layers.clear();
            for (const std::string& name : targetLayerNames) {
                DRW_Layer layer;
                layer.name = name;
                wrapper.layers.push_back(layer);
            }

            std::string expectedCache;
            std::size_t layerReferences = 0u;
            std::size_t linetypeReferences = 0u;
            if (!DRW_ProxyGraphicDecoder::remapResourceIndices(
                    inputEntity.proxyGraphics,
                    wrapper.dwgProxyLayerNameOrder, targetLayerNames,
                    wrapper.dwgProxyLinetypeNameOrder, {}, expectedCache,
                    layerReferences, linetypeReferences)
                || layerReferences == 0u)
                return fail("physical MLEADER proxy resource mapping failed");

            const std::filesystem::path outputPath = directory
                / ("cache-" + std::to_string(index) + "-" + suffix + ".dxf");
            dxfRW writer(outputPath.string().c_str());
            dx_iface output;
            DxIfaceExtensionGraphTestAccess::attachDxfWriter(
                output, wrapper, writer);
            if (!writer.write(&output, DRW::AC1021, binary))
                return fail("physical MLEADER proxy dxfRW write failed at cache "
                    + std::to_string(index) + " " + suffix);

            dx_data readback;
            dx_iface readbackReader;
            if (!readbackReader.fileImport(outputPath.string(), &readback,
                                           false))
                return fail("physical MLEADER proxy output did not read back");
            DRW_MLeader* readbackEntity = nullptr;
            for (DRW_Entity* entity : readback.mBlock->ent) {
                if (entity != nullptr && entity->eType == DRW::MLEADER) {
                    readbackEntity = dynamic_cast<DRW_MLeader*>(entity);
                    break;
                }
            }
            if (readbackEntity == nullptr
                || readbackEntity->proxyGraphics != expectedCache
                || readbackEntity->numProxyGraph
                    != static_cast<int>(expectedCache.size())
                || readbackEntity->styleTextColor != 37)
                return fail("physical proxy bytes/count or class group 92 changed on readback");
            ++completed;
        }
        std::cout << "physical MLEADER proxy " << suffix << " readback="
                  << completed << '/' << physicalMLeaders.size() << '\n';
    }
    std::error_code ignored;
    std::filesystem::remove_all(directory, ignored);
    return true;
}

bool qualifyArcAlignedTextD2tOutputGuard() {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::filesystem::path directory =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-arcalignedtext-d2t-"
           + std::to_string(nonce));
    std::filesystem::create_directories(directory);

    using D2TField = UTF8STRING DRW_ArcAlignedText::*;
    const std::array<D2TField, 6> fields{{
        &DRW_ArcAlignedText::m_xScale,
        &DRW_ArcAlignedText::m_textSize,
        &DRW_ArcAlignedText::m_charSpacing,
        &DRW_ArcAlignedText::m_offsetFromArc,
        &DRW_ArcAlignedText::m_rightOffset,
        &DRW_ArcAlignedText::m_leftOffset}};
    const std::array<UTF8STRING, 6> values{{
        "1.125", "2.25", "1.375", "-0.125", "0.25", "-0.375"}};
    const auto makeSource = [&]() {
        auto data = std::make_unique<dx_data>();
        auto* text = new DRW_ArcAlignedText();
        text->handle = 0xA700u;
        text->parentHandle = DRW::DxfModelSpaceBlockRecordHandle;
        text->style = "Standard";
        text->text = "D2T output guard";
        text->m_center = DRW_Coord(12.0, -4.0, 0.0);
        text->m_radius = 8.0;
        text->m_startAngle = 0.25;
        text->m_endAngle = 2.5;
        text->height = 2.25;
        text->widthscale = 1.125;
        for (std::size_t index = 0; index < fields.size(); ++index)
            text->*fields[index] = values[index];
        data->mBlock->ent.push_back(text);
        return std::pair<std::unique_ptr<dx_data>, DRW_ArcAlignedText*>{
            std::move(data), text};
    };
    const auto findArcText = [](dx_data& data) -> DRW_ArcAlignedText* {
        if (data.mBlock == nullptr)
            return nullptr;
        for (DRW_Entity* entity : data.mBlock->ent) {
            if (auto* text = dynamic_cast<DRW_ArcAlignedText*>(entity))
                return text;
        }
        return nullptr;
    };
    const auto hasValues = [&fields, &values](
            const DRW_ArcAlignedText* text) {
        if (text == nullptr)
            return false;
        for (std::size_t index = 0; index < fields.size(); ++index) {
            if (text->*fields[index] != values[index])
                return false;
        }
        return true;
    };
    const auto readWholeFile = [](const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(input)),
                           std::istreambuf_iterator<char>());
    };
    const std::string sentinel =
        "existing ARCALIGNEDTEXT destination survives\n";

    for (const bool binary : {false, true}) {
        const std::string suffix = binary ? "binary" : "ascii";

        // Empty D2T fields retain the existing compatibility projection.
        const std::filesystem::path defaultOutput = directory
            / ("defaults-" + suffix + ".dxf");
        auto defaultSource = makeSource();
        for (const D2TField field : fields)
            defaultSource.second->*field = "";
        dx_iface defaultWriter;
        if (!defaultWriter.fileExport(defaultOutput.string(), DRW::AC1027,
                                      binary, defaultSource.first.get(), true))
            return fail("empty ARCALIGNEDTEXT D2T defaults did not export");
        dx_data defaultReadback;
        dx_iface defaultReader;
        if (!defaultReader.fileImport(defaultOutput.string(), &defaultReadback,
                                      false))
            return fail("defaulted ARCALIGNEDTEXT output did not read back");
        DRW_ArcAlignedText* defaultText = findArcText(defaultReadback);
        if (defaultText == nullptr || defaultText->m_xScale != "1.125"
            || defaultText->m_textSize != "2.25"
            || defaultText->m_charSpacing != "1"
            || defaultText->m_offsetFromArc != "0"
            || defaultText->m_rightOffset != "0"
            || defaultText->m_leftOffset != "0")
            return fail("empty ARCALIGNEDTEXT D2T fields changed their defaults");

        for (std::size_t fieldIndex = 0; fieldIndex < fields.size();
             ++fieldIndex) {
            for (const std::string invalid : {
                     "not-a-number", "nan", "2.25trailing"}) {
                const std::filesystem::path output = directory
                    / ("retry-" + suffix + "-" + std::to_string(fieldIndex)
                       + (invalid == "nan" ? "-nonfinite.dxf"
                          : invalid == "not-a-number" ? "-malformed.dxf"
                                                       : "-trailing.dxf"));
                {
                    std::ofstream previous(output, std::ios::binary);
                    if (!previous)
                        return fail("could not seed ARCALIGNEDTEXT destination");
                    previous << sentinel;
                }

                auto source = makeSource();
                source.second->*fields[fieldIndex] = invalid;
                const std::uint32_t sourceHandle = source.second->handle;
                const std::uint32_t sourceOwner = source.second->parentHandle;
                dx_iface writer;
                const bool refused = !writer.fileExport(
                    output.string(), DRW::AC1027, binary, source.first.get(),
                    true);
                if (!refused || readWholeFile(output) != sentinel
                    || (source.second->*fields[fieldIndex]) != invalid
                    || source.second->handle != sourceHandle
                    || source.second->parentHandle != sourceOwner)
                    return fail("malformed/nonfinite ARCALIGNEDTEXT D2T did not refuse atomically");

                source.second->*fields[fieldIndex] = values[fieldIndex];
                if (!writer.fileExport(output.string(), DRW::AC1027, binary,
                                       source.first.get(), true))
                    return fail("corrected ARCALIGNEDTEXT D2T failed same-adapter retry");
                dx_data readback;
                dx_iface reader;
                if (!reader.fileImport(output.string(), &readback, false)
                    || !hasValues(findArcText(readback)))
                    return fail("corrected ARCALIGNEDTEXT output lost D2T values on readback");
                if (source.second->handle != sourceHandle
                    || source.second->parentHandle != sourceOwner
                    || !hasValues(source.second))
                    return fail("ARCALIGNEDTEXT output or retry mutated caller model");
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
        }
        std::error_code ignored;
        std::filesystem::remove(defaultOutput, ignored);
    }
    std::error_code ignored;
    std::filesystem::remove(directory, ignored);
    return true;
}

bool writeBinaryDxfControl(const std::string& path,
                           const std::string& asciiDrawing,
                           const std::string& version) {
    std::ofstream output(path, std::ios::binary);
    if (!output)
        return fail("could not create generated binary DXF control");
    output.write("AutoCAD Binary DXF\r\n\x1A\0", 22);
    dxfWriterBinary writer(&output);
    writer.setVersion(version, true);
    std::istringstream input(asciiDrawing);
    std::string codeLine;
    std::string valueLine;
    while (std::getline(input, codeLine) && std::getline(input, valueLine)) {
        const int code = std::stoi(codeLine);
        if (code <= 9 || (code >= 100 && code <= 109)
            || (code >= 300 && code <= 369)
            || (code >= 390 && code <= 399)
            || (code >= 410 && code <= 419)
            || (code >= 430 && code <= 439)
            || (code >= 470 && code <= 481) || code == 999) {
            writer.writeString(code, valueLine);
        } else if ((code >= 10 && code <= 59)
                   || (code >= 110 && code <= 149)
                   || (code >= 210 && code <= 239)
                   || (code >= 460 && code <= 469)) {
            writer.writeDouble(code, std::stod(valueLine));
        } else if (code >= 290 && code <= 299) {
            writer.writeBool(code, std::stoi(valueLine) != 0);
        } else if ((code >= 60 && code <= 79)
                   || (code >= 170 && code <= 179)
                   || (code >= 270 && code <= 289)
                   || (code >= 370 && code <= 389)
                   || (code >= 400 && code <= 409)) {
            writer.writeInt16(code, std::stoi(valueLine));
        } else {
            writer.writeInt32(code, std::stoi(valueLine));
        }
    }
    output.flush();
    return input.eof() && !writer.hasWriteError() && output.good();
}

bool verifyRetainedTable(const dx_data& data) {
    if (data.tables.size() != 1u)
        return fail("concrete adapter did not retain the typed ACAD_TABLE callback");
    const DRW_Table& retained = data.tables.front();
    const auto& cells = retained.m_content.m_rows;
    if (retained.handle != 0x100u || retained.eType != DRW::TABLE
        || retained.m_tableStyleHandle != 0x200u
        || retained.m_ownerBlockRecordHandle != 0x1Fu
        || retained.m_dataVersion != 0 || retained.m_flowDirection != 1
        || retained.m_horizontalCellMargin != 0.5
        || retained.m_verticalCellMargin != 0.75
        || !retained.m_titleSuppressed || !retained.m_headerSuppressed
        || retained.m_tableOverrideFlags != 3u
        || retained.m_borderColorOverrideFlags != 4u
        || retained.m_borderLineweightOverrideFlags != 5u
        || retained.m_borderVisibilityOverrideFlags != 6u
        || !retained.m_hasSemanticContent || retained.m_semanticContentComplete
        || cells.size() != 3u || retained.m_content.m_columns.size() != 2u
        || cells[2].m_cells.size() != 2u)
        return fail("retained ACAD_TABLE lost table-level fields or its incomplete-content disposition: version="
            + std::to_string(retained.m_dataVersion) + " owner="
            + std::to_string(retained.m_ownerBlockRecordHandle) + " flow="
            + std::to_string(retained.m_flowDirection) + " margins="
            + std::to_string(retained.m_horizontalCellMargin) + ","
            + std::to_string(retained.m_verticalCellMargin) + " suppress="
            + std::to_string(retained.m_titleSuppressed) + ","
            + std::to_string(retained.m_headerSuppressed) + " flags="
            + std::to_string(retained.m_tableOverrideFlags) + ","
            + std::to_string(retained.m_borderColorOverrideFlags) + ","
            + std::to_string(retained.m_borderLineweightOverrideFlags) + ","
            + std::to_string(retained.m_borderVisibilityOverrideFlags) + " semantic="
            + std::to_string(retained.m_hasSemanticContent) + ","
            + std::to_string(retained.m_semanticContentComplete) + " rows="
            + std::to_string(cells.size()) + " columns="
            + std::to_string(retained.m_content.m_columns.size()));

    const DRW_TableCell& merged = cells[0].m_cells[0];
    const std::string legacyText(250, 'A');
    if (cells[0].m_height != 1.0 || cells[1].m_height != 2.0
        || cells[2].m_height != 3.0
        || retained.m_content.m_columns[0].m_width != 4.0
        || retained.m_content.m_columns[1].m_width != 5.0
        || merged.m_type != 1 || merged.m_edgeFlags != 5
        || !merged.m_isMerged || !merged.m_autoFit
        || merged.m_mergedWidth != 2 || merged.m_mergedHeight != 2
        || merged.m_overrideFlags != 7u || merged.m_virtualEdgeFlags != 3
        || merged.m_rotation != 0.25 || merged.m_textStyleName != "CellStyle"
        || merged.m_textHeight != 2.5 || merged.m_textAlignment != 3
        || merged.m_textColorRgb != 22 || merged.m_fillColorRgb != 33
        || !merged.m_backgroundEnabled || merged.m_borders[0].m_colorRgb != 69
        || merged.m_borders[0].m_lineWeight != 2
        || !merged.m_borders[0].m_visible
        || merged.m_contents.size() != 1u
        || merged.m_contents.front().m_text != legacyText + "B"
        || retained.m_content.m_mergedRanges.size() != 1u
        || retained.m_content.m_mergedRanges.front().m_topRow != 0
        || retained.m_content.m_mergedRanges.front().m_leftColumn != 0
        || retained.m_content.m_mergedRanges.front().m_bottomRow != 1
        || retained.m_content.m_mergedRanges.front().m_rightColumn != 1)
        return fail("retained ACAD_TABLE lost merged-cell or legacy text semantics");

    const DRW_TableCell& block = cells[0].m_cells[1];
    const DRW_TableCell& field = cells[1].m_cells[0];
    const DRW_TableCell& empty = cells[1].m_cells[1];
    const DRW_TableCell& modern = cells[2].m_cells[0];
    const DRW_TableCell& finalCell = cells[2].m_cells[1];
    if (block.m_type != 2 || block.m_blockHandle != 0x301u
        || block.m_blockScale != 1.5 || block.m_attributes.size() != 1u
        || block.m_attributes.front().m_attdefHandle != 0x302u
        || block.m_attributes.front().m_index != 0
        || block.m_attributes.front().m_contentIndex != 0u
        || block.m_attributes.front().m_text != "BLOCK_ATTR"
        || field.m_contents.size() != 2u
        || field.m_contents[0].m_type != 2
        || field.m_contents[0].m_handle != 0x303u
        || field.m_contents[1].m_text != "FIELD_VALUE"
        || retained.m_content.m_fieldHandles.size() != 1u
        || retained.m_content.m_fieldHandles.front() != 0x303u
        || empty.m_contents.size() != 1u || !empty.m_contents.front().m_text.empty()
        || modern.m_contents.size() != 1u
        || modern.m_contents.front().m_text != std::string(250, 'C') + "D"
        || finalCell.m_contents.size() != 1u
        || finalCell.m_contents.front().m_text != "R2C1")
        return fail("retained ACAD_TABLE lost block, FIELD, empty or chunked text data");

    if (data.mBlock == nullptr || data.mBlock->ent.size() != 3u)
        return fail("ACAD_TABLE/INSERT/ATTRIB census changed entity count");
    auto entity = data.mBlock->ent.cbegin();
    const auto* fallback = dynamic_cast<const DRW_Insert*>(*entity++);
    const auto* ordinaryInsert = dynamic_cast<const DRW_Insert*>(*entity++);
    const auto* suffix = dynamic_cast<const DRW_Line*>(*entity);
    if (fallback == nullptr || fallback->eType != DRW::INSERT
        || fallback->handle != retained.handle || fallback->name != "*T1"
        || fallback->basePoint.x != 0.0 || ordinaryInsert == nullptr
        || ordinaryInsert->eType != DRW::INSERT
        || ordinaryInsert->handle != 0x102u
        || ordinaryInsert->parentHandle != 0x1Fu
        || ordinaryInsert->name != "LOCAL_ORDINARY_BLOCK"
        || ordinaryInsert->attlist.size() != 1u
        || ordinaryInsert->attlist.front() == nullptr
        || ordinaryInsert->attlist.front()->handle != 0x103u
        || ordinaryInsert->attlist.front()->tag != "LOCAL_ORDINARY_TAG"
        || ordinaryInsert->attlist.front()->text != "LOCAL_ORDINARY_VALUE"
        || suffix == nullptr || suffix->handle != 0x105u
        || suffix->basePoint.x != 1.0 || suffix->secPoint.y != 4.0)
        return fail("ACAD_TABLE and ordinary INSERT/ATTRIB identities or following LINE changed");
    const std::size_t insertCount = static_cast<std::size_t>(std::count_if(
        data.mBlock->ent.cbegin(), data.mBlock->ent.cend(),
        [](const DRW_Entity* value) {
            return value != nullptr && value->eType == DRW::INSERT;
        }));
    if (insertCount != 2u || data.tables.size() != 1u
        || data.tables.front().eType != DRW::TABLE
        || data.tables.front().handle == ordinaryInsert->handle)
        return fail("ACAD_TABLE was conflated with an ordinary INSERT");

    DRW_Table edited = retained;
    edited.m_content.m_rows[2].m_cells[1].m_contents.front().m_text = "mutated";
    if (retained.m_content.m_rows[2].m_cells[1].m_contents.front().m_text != "R2C1")
        return fail("retained ACAD_TABLE snapshot aliases mutable source state");
    return true;
}

DRW_Table makeTextTableControl() {
    DRW_Table table;
    table.handle = 0x500u;
    table.parentHandle = 0x1Fu;
    table.name = "*T500";
    table.basePoint = DRW_Coord(4.0, 5.0, 0.0);
    table.m_horizontalDirection = DRW_Coord(1.0, 0.0, 0.0);
    table.m_hasSemanticContent = true;
    table.m_semanticContentComplete = true;
    table.m_content.m_columns = {DRW_TableColumn{"", 3.0},
                                 DRW_TableColumn{"", 4.0}};
    table.m_content.m_rows.resize(2u);
    table.m_content.m_rows[0].m_height = 1.0;
    table.m_content.m_rows[1].m_height = 2.0;
    const auto cell = [](const std::string& text) {
        DRW_TableCell value;
        value.m_type = 1;
        DRW_TableCellContent content;
        content.m_type = 1;
        content.m_text = text;
        value.m_contents.push_back(content);
        return value;
    };
    table.m_content.m_rows[0].m_cells = {
        cell(std::string(250, 'T') + "X"), cell("")};
    table.m_content.m_rows[1].m_cells = {cell("R2C1"), cell("R2C2")};
    // One-by-one spans are explicit for ordinary and covered cells in the
    // generated merge profile; the anchor below replaces these with 2-by-2.
    for (DRW_TableRow& row : table.m_content.m_rows) {
        for (DRW_TableCell& value : row.m_cells) {
            value.m_mergedWidth = 1;
            value.m_mergedHeight = 1;
        }
    }
    DRW_TableCell& merged = table.m_content.m_rows[0].m_cells[0];
    merged.m_isMerged = true;
    merged.m_mergedWidth = 2;
    merged.m_mergedHeight = 2;
    table.m_content.m_mergedRanges.push_back({0, 0, 1, 1});
    return table;
}
}
