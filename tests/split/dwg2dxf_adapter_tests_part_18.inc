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
bool runModelDocViewStyleAdmissionControls(
        const std::filesystem::path& directory, bool binary,
        const std::string& drawing, const std::filesystem::path& path,
        const std::filesystem::path& output, const std::string& sentinel,
        dx_data& data, dx_iface& iface) {
        const auto verifyCmcProjectionRefusal = [&] (
                bool sectionStyle, std::size_t slot,
                const std::string& label) {
            DRW_DwgCmcColorMetadata* metadata = nullptr;
            int* scalar = nullptr;
            if (sectionStyle) {
                if (data.sectionViewStyles.empty() || slot >= 7u)
                    return false;
                DRW_SectionViewStyle& style = data.sectionViewStyles.front();
                metadata = &style.m_colorCmc[slot];
                switch (slot) {
                case 0: scalar = &style.m_identifierColor; break;
                case 1: scalar = &style.m_arrowSymbolColor; break;
                case 2: scalar = &style.m_planeLineColor; break;
                case 3: scalar = &style.m_bendLineColor; break;
                case 4: scalar = &style.m_viewLabelTextColor; break;
                case 5: scalar = &style.m_hatchColor; break;
                case 6: scalar = &style.m_hatchBackgroundColor; break;
                default: return false;
                }
            } else {
                if (data.detailViewStyles.empty() || slot >= 6u)
                    return false;
                DRW_DetailViewStyle& style = data.detailViewStyles.front();
                metadata = &style.m_colorCmc[slot];
                switch (slot) {
                case 0: scalar = &style.m_identifierColor; break;
                case 1: scalar = &style.m_arrowSymbolColor; break;
                case 2: scalar = &style.m_boundaryLineColor; break;
                case 3: scalar = &style.m_viewLabelTextColor; break;
                case 4: scalar = &style.m_connectionLineColor; break;
                case 5: scalar = &style.m_borderLineColor; break;
                default: return false;
                }
            }
            if (metadata == nullptr || scalar == nullptr)
                return false;
            const DRW_DwgCmcColorMetadata savedMetadata = *metadata;
            const int savedScalar = *scalar;
            metadata->present = true;
            metadata->method = 0xC2u;
            metadata->flags = 0u;
            metadata->rawIndex = 0u;
            metadata->rgb24 = 0x123456;
            metadata->hasRgb = true;
            metadata->colorName.clear();
            metadata->bookName.clear();
            *scalar = 256;

            const std::filesystem::path refusalOutput = directory
                / ("cmc-loss-" + label + "-"
                   + (binary ? "binary.dxf" : "ascii.dxf"));
            const std::string refusalSentinel =
                "preserve unprojectable view-style CMC destination\n";
            {
                std::ofstream previous(refusalOutput, std::ios::binary);
                if (!previous || !(previous << refusalSentinel)) {
                    *metadata = savedMetadata;
                    *scalar = savedScalar;
                    return false;
                }
            }
            dx_iface refusalWriter;
            const bool exported = refusalWriter.fileExport(
                refusalOutput.string(), DRW::AC1027, binary, &data, true);
            std::ifstream previousInput(refusalOutput, std::ios::binary);
            const std::string preserved{
                std::istreambuf_iterator<char>(previousInput),
                std::istreambuf_iterator<char>()};
            std::error_code ignored;
            std::filesystem::remove(refusalOutput, ignored);
            *metadata = savedMetadata;
            *scalar = savedScalar;
            return !exported && preserved == refusalSentinel;
        };
        bool cmcLossRefused = true;
        for (std::size_t slot = 0; slot < 6u; ++slot) {
            cmcLossRefused = cmcLossRefused
                && verifyCmcProjectionRefusal(false, slot,
                    "detail-" + std::to_string(slot));
        }
        for (std::size_t slot = 0; slot < 7u; ++slot) {
            cmcLossRefused = cmcLossRefused
                && verifyCmcProjectionRefusal(true, slot,
                    "section-" + std::to_string(slot));
        }
        if (!cmcLossRefused) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            return fail("DetailViewStyle/SectionViewStyle CMC loss guard did not refuse atomically for every color field");
        }
        DRW_DetailViewStyle& scalarProjectionStyle =
            data.detailViewStyles.front();
        DRW_DwgCmcColorMetadata& scalarProjectionMetadata =
            scalarProjectionStyle.m_colorCmc[0];
        const DRW_DwgCmcColorMetadata savedProjectionMetadata =
            scalarProjectionMetadata;
        const int savedProjectionColor =
            scalarProjectionStyle.m_identifierColor;
        bool scalarMethodsAccepted = true;
        const std::array<std::pair<std::uint8_t, int>, 3> scalarMethods{{
            {0xC0u, 256}, {0xC1u, 0}, {0xC3u, 42}}};
        for (std::size_t index = 0; index < scalarMethods.size(); ++index) {
            scalarProjectionMetadata = {};
            scalarProjectionMetadata.present = true;
            scalarProjectionMetadata.method = scalarMethods[index].first;
            scalarProjectionStyle.m_identifierColor =
                scalarMethods[index].second;
            const std::filesystem::path scalarOutput = directory
                / ("cmc-scalar-" + std::to_string(index) + "-"
                   + (binary ? "binary.dxf" : "ascii.dxf"));
            dx_iface scalarWriter;
            dx_iface scalarReadbackIface;
            dx_data scalarReadback;
            scalarMethodsAccepted = scalarMethodsAccepted
                && scalarWriter.fileExport(scalarOutput.string(),
                    DRW::AC1027, binary, &data, true)
                && scalarReadbackIface.fileImport(scalarOutput.string(),
                    &scalarReadback, false)
                && !scalarReadback.detailViewStyles.empty()
                && scalarReadback.detailViewStyles.front().m_identifierColor
                    == scalarMethods[index].second;
            std::error_code ignored;
            std::filesystem::remove(scalarOutput, ignored);
        }
        scalarProjectionMetadata = savedProjectionMetadata;
        scalarProjectionStyle.m_identifierColor = savedProjectionColor;
        if (!scalarMethodsAccepted) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            return fail("faithful C0/C1/C3 DetailViewStyle scalar projections were rejected or changed");
        }
        if (!namedObjectRootCardinalityAndRetry(directory, path,
                "ACAD_DETAILVIEWSTYLE", "detailviewstyle", DRW::AC1027,
                binary)
            || !namedObjectRootCardinalityAndRetry(directory, path,
                "ACAD_SECTIONVIEWSTYLE", "sectionviewstyle", DRW::AC1027,
                binary)) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            return fail("ModelDocViewStyle NOD root ambiguity controls failed");
        }
        const auto rejectHatchAngleCount = [&](const std::string& countText,
                                               const std::string& suffix) {
            std::string malformedDrawing = drawing;
            const std::string validCount = "90\n2\n40\n0.75\n40\n1.25\n";
            const std::size_t countOffset = malformedDrawing.rfind(validCount);
            if (countOffset == std::string::npos)
                return false;
            const std::string replacement = countText.empty()
                ? "40\n0.75\n40\n1.25\n"
                : "90\n" + countText + "\n40\n0.75\n40\n1.25\n";
            malformedDrawing.replace(countOffset, validCount.size(), replacement);
            const std::filesystem::path malformedPath = directory
                / (std::string("invalid-hatch-angle-count-") + suffix
                   + (binary ? "-binary.dxf" : "-ascii.dxf"));
            if (binary) {
                if (!writeBinaryDxfControl(malformedPath.string(),
                                           malformedDrawing))
                    return false;
            } else {
                std::ofstream malformedFile(malformedPath,
                                            std::ios::binary);
                if (!malformedFile || !(malformedFile << malformedDrawing))
                    return false;
            }
            dx_data malformedData;
            dx_iface malformedIface;
            const bool imported = malformedIface.fileImport(
                malformedPath.string(), &malformedData, false);
            std::error_code ignored;
            std::filesystem::remove(malformedPath, ignored);
            return !imported && malformedData.sectionViewStyles.empty();
        };
        const bool countMismatchRejected =
            rejectHatchAngleCount("1", "mismatch");
        const bool negativeCountRejected =
            rejectHatchAngleCount("-1", "negative");
        const bool overLimitCountRejected =
            rejectHatchAngleCount("100001", "over-limit");
        const bool missingCountRejected =
            rejectHatchAngleCount("", "missing");
        if (!countMismatchRejected || !negativeCountRejected
            || !overLimitCountRejected || !missingCountRejected) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            return fail("SectionViewStyle hatch-angle count refusal matrix failed: mismatch="
                + std::to_string(countMismatchRejected) + " negative="
                + std::to_string(negativeCountRejected) + " over-limit="
                + std::to_string(overLimitCountRejected) + " missing="
                + std::to_string(missingCountRejected));
        }
        const auto makeDwgNameJoinData = [&data](dx_data& target) {
            target.importGeneration = 1u;
            target.sourceFormat = dx_source_format::DWG;
            target.sourceVersion = DRW::AC1027;
            target.dwgReadOutcome.attempted = true;
            target.dwgReadOutcome.operationSucceeded = true;
            target.dwgReadOutcome.sourceVersion = DRW::AC1027;
            target.associativeDxfImport.generation = 1u;
            target.associativeDxfImport.namedObjectDictionaryCallbackSeen = true;
            target.namedObjectDictionary = data.namedObjectDictionary;
            target.hasNamedObjectDictionary = true;
            target.modelDocViewStyleImport.generation = 1u;
            target.modelDocViewStyleImport.sourceFormat = dx_source_format::DWG;
            target.modelDocViewStyleImport.sourceVersion = DRW::AC1027;
            target.modelDocViewStyleImport.detailRange = {0u, 2u};
            target.modelDocViewStyleImport.sectionRange = {0u, 1u};
            target.modelDocViewStyleImport.dictionaryRange =
                {0u, data.dictionaries.size()};
            target.dictionaries = data.dictionaries;
            for (const DRW_DetailViewStyle& source : data.detailViewStyles) {
                DRW_DetailViewStyle style = source;
                style.name.clear();
                target.detailViewStyles.push_back(std::move(style));
            }
            for (const DRW_SectionViewStyle& source : data.sectionViewStyles) {
                DRW_SectionViewStyle style = source;
                style.name.clear();
                target.sectionViewStyles.push_back(std::move(style));
            }
        };
        dx_data joinedDwgNames;
        makeDwgNameJoinData(joinedDwgNames);
        const bool dwgNamesJoined =
            joinedDwgNames.resolveDwgModelDocViewStyleNames()
            && joinedDwgNames.detailViewStyles.front().name
                == "Detail Primary"
            && joinedDwgNames.detailViewStyles.back().name
                == "Detail Secondary"
            && joinedDwgNames.sectionViewStyles.front().name
                == "Section Standard"
            && joinedDwgNames.modelDocViewStyleImport
                .nameAssociationsResolved;
        const std::size_t joinedNameRetainedBytes =
            joinedDwgNames.modelDocViewStyleTypedRetainedBytes;
        const bool repeatedNameJoinStable = dwgNamesJoined
            && joinedDwgNames.resolveDwgModelDocViewStyleNames()
            && joinedDwgNames.modelDocViewStyleTypedRetainedBytes
                == joinedNameRetainedBytes;
        dx_data wrongOwnerDwgNames;
        makeDwgNameJoinData(wrongOwnerDwgNames);
        const auto wrongOwnerDictionary = std::find_if(
            wrongOwnerDwgNames.dictionaries.begin(),
            wrongOwnerDwgNames.dictionaries.end(),
            [](const DRW_Dictionary& dictionary) {
                return dictionary.handle == 0x10Au;
            });
        if (wrongOwnerDictionary == wrongOwnerDwgNames.dictionaries.end())
            return fail("DWG ModelDocViewStyle name-join child dictionary was not retained");
        wrongOwnerDictionary->parentHandle = 0x2FFu;
        const bool wrongOwnerNamesRejected =
            !wrongOwnerDwgNames.resolveDwgModelDocViewStyleNames()
            && wrongOwnerDwgNames.detailViewStyles.front().name.empty()
            && wrongOwnerDwgNames.detailViewStyles.back().name.empty()
            && wrongOwnerDwgNames.sectionViewStyles.front().name.empty();
        dx_data duplicateTargetDwgNames;
        makeDwgNameJoinData(duplicateTargetDwgNames);
        const auto duplicateTargetDictionary = std::find_if(
            duplicateTargetDwgNames.dictionaries.begin(),
            duplicateTargetDwgNames.dictionaries.end(),
            [](const DRW_Dictionary& dictionary) {
                return dictionary.handle == 0x10Au;
            });
        if (duplicateTargetDictionary
                == duplicateTargetDwgNames.dictionaries.end())
            return fail("DWG ModelDocViewStyle duplicate-name control lacks its child dictionary");
        duplicateTargetDictionary->m_entries.push_back(
            {"Detail Alias", 0x105u});
        const bool duplicateTargetNamesRejected =
            !duplicateTargetDwgNames.resolveDwgModelDocViewStyleNames()
            && duplicateTargetDwgNames.detailViewStyles.front().name.empty()
            && duplicateTargetDwgNames.detailViewStyles.back().name.empty()
            && duplicateTargetDwgNames.sectionViewStyles.front().name.empty();
        dx_data exhaustedNameBudget;
        makeDwgNameJoinData(exhaustedNameBudget);
        exhaustedNameBudget.modelDocViewStyleTypedRetainedBytes =
            std::numeric_limits<std::size_t>::max();
        const bool exhaustedNameBudgetRejected =
            !exhaustedNameBudget.resolveDwgModelDocViewStyleNames()
            && exhaustedNameBudget.detailViewStyles.front().name.empty()
            && exhaustedNameBudget.detailViewStyles.back().name.empty()
            && exhaustedNameBudget.sectionViewStyles.front().name.empty();
        if (!dwgNamesJoined || !repeatedNameJoinStable
            || !wrongOwnerNamesRejected
            || !duplicateTargetNamesRejected
            || !exhaustedNameBudgetRejected) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            return fail("DWG ModelDocViewStyle dictionary-derived name join did not resolve order-independently and fail closed: valid="
                + std::to_string(dwgNamesJoined) + " repeated="
                + std::to_string(repeatedNameJoinStable) + " wrong-owner="
                + std::to_string(wrongOwnerNamesRejected)
                + " duplicate-target="
                + std::to_string(duplicateTargetNamesRejected)
                + " exhausted-budget="
                + std::to_string(exhaustedNameBudgetRejected));
        }
        const bool typedMatches = data.detailViewStyles.size() == 2u
            && data.detailViewStyles.front().handle == 0x105u
            && data.detailViewStyles.front().parentHandle == 0x10Au
            && data.detailViewStyles.front().name == "Detail Primary"
            && data.detailViewStyles.front().m_flags == 0x40000009u
            && data.detailViewStyles.front().m_classVersion == 3u
            && data.detailViewStyles.front().m_modelDoc.m_modelDocClassVersion == 2u
            && data.detailViewStyles.front().m_modelDoc.m_description
                == "DOC_DESCRIPTION"
            && data.detailViewStyles.front().m_modelDoc.m_modifiedForRecompute
            && data.detailViewStyles.front().m_modelDoc.m_displayName
                == "DOC_DISPLAY_NAME"
            && data.detailViewStyles.front().m_modelDoc.m_viewStyleFlags == 7u
            && data.detailViewStyles.front().m_identifierHeight == 1.25
            && data.detailViewStyles.front().m_identifierStyleHandle == 0x202u
            && data.detailViewStyles.front().m_identifierColor == 11
            && data.detailViewStyles.front().m_identifierOffset == 0.25
            && data.detailViewStyles.front().m_identifierPlacement == 2u
            && data.detailViewStyles.front().m_arrowSymbolHandle == 0x203u
            && data.detailViewStyles.front().m_arrowSymbolColor == 12
            && data.detailViewStyles.front().m_arrowSymbolSize == 0.5
            && data.detailViewStyles.front().m_boundaryLineTypeHandle == 0x201u
            && data.detailViewStyles.front().m_boundaryLineWeight == 25
            && data.detailViewStyles.front().m_boundaryLineColor == 13
            && data.detailViewStyles.front().m_viewLabelTextStyleHandle == 0x202u
            && data.detailViewStyles.front().m_viewLabelTextColor == 14
            && data.detailViewStyles.front().m_viewLabelTextHeight == 0.75
            && data.detailViewStyles.front().m_viewLabelAttachment == 2u
            && data.detailViewStyles.front().m_viewLabelOffset == 0.125
            && data.detailViewStyles.front().m_viewLabelAlignment == 1u
            && data.detailViewStyles.front().m_viewLabelPattern == "LABEL_PATTERN"
            && data.detailViewStyles.front().m_connectionLineTypeHandle == 0x201u
            && data.detailViewStyles.front().m_connectionLineWeight == 25
            && data.detailViewStyles.front().m_connectionLineColor == 15
            && data.detailViewStyles.front().m_borderLineTypeHandle == 0x201u
            && data.detailViewStyles.front().m_borderLineWeight == 50
            && data.detailViewStyles.front().m_borderLineColor == 16
            && data.detailViewStyles.front().m_modelEdge == 3u
            && data.detailViewStyles.front().m_identifierExcludeCharacters
                == "EXCLUDE_CHARS"
            && data.detailViewStyles.back().handle == 0x107u
            && data.detailViewStyles.back().parentHandle == 0x10Au
            && data.detailViewStyles.back().name == "Detail Secondary"
            && data.detailViewStyles.back().m_flags == 0x20000005u
            && data.detailViewStyles.back().m_boundaryLineTypeHandle == 0u
            && data.detailViewStyles.back().m_viewLabelTextStyleHandle == 0u
            && data.detailViewStyles.back().m_viewLabelTextColor == 256
            && data.detailViewStyles.back().m_identifierPlacement == 0u
            && data.detailViewStyles.back().m_modelEdge == 0u
            && data.detailViewStyles.back().m_modelDoc.m_modelDocClassVersion == 0u
            && data.detailViewStyles.back().m_modelDoc.m_description
                .empty()
            && !data.detailViewStyles.back().m_modelDoc.m_modifiedForRecompute
            && data.detailViewStyles.back().m_modelDoc.m_displayName.empty()
            && data.detailViewStyles.back().m_modelDoc.m_viewStyleFlags == 0u
            && data.detailViewStyles.back().m_identifierExcludeCharacters
                == "EXCLUDE_CHARS_2"
            && data.sectionViewStyles.size() == 1u
            && data.sectionViewStyles.front().handle == 0x106u
            && data.sectionViewStyles.front().parentHandle == 0x10Bu
            && data.sectionViewStyles.front().name == "Section Standard"
            && data.sectionViewStyles.front().m_flags == 0x4000000Du
            && data.sectionViewStyles.front().m_classVersion == 5u
            && data.sectionViewStyles.front().m_modelDoc.m_modelDocClassVersion == 4u
            && data.sectionViewStyles.front().m_modelDoc.m_description
                == "SECTION_DESCRIPTION"
            && !data.sectionViewStyles.front().m_modelDoc.m_modifiedForRecompute
            && data.sectionViewStyles.front().m_modelDoc.m_displayName
                == "SECTION_DISPLAY_NAME"
            && data.sectionViewStyles.front().m_modelDoc.m_viewStyleFlags == 11u
            && data.sectionViewStyles.front().m_hatchScale == 2.5
            && data.sectionViewStyles.front().m_identifierStyleHandle == 0x202u
            && data.sectionViewStyles.front().m_identifierColor == 21
            && data.sectionViewStyles.front().m_identifierHeight == 0.8
            && data.sectionViewStyles.front().m_identifierExcludeCharacters
                == "I, O, Q, S"
            && data.sectionViewStyles.front().m_identifierPosition == 4
            && data.sectionViewStyles.front().m_identifierOffset == 0.2
            && data.sectionViewStyles.front().m_arrowStartSymbolHandle == 0x203u
            && data.sectionViewStyles.front().m_arrowEndSymbolHandle == 0x203u
            && data.sectionViewStyles.front().m_arrowSymbolColor == 22
            && data.sectionViewStyles.front().m_arrowSymbolSize == 0.6
            && data.sectionViewStyles.front().m_arrowSymbolExtensionLength == 0.4
            && data.sectionViewStyles.front().m_arrowPosition == 5
            && data.sectionViewStyles.front().m_planeLineTypeHandle == 0x201u
            && data.sectionViewStyles.front().m_planeLineWeight == 25
            && data.sectionViewStyles.front().m_planeLineColor == 31
            && data.sectionViewStyles.front().m_bendLineTypeHandle == 0x201u
            && data.sectionViewStyles.front().m_bendLineWeight == 50
            && data.sectionViewStyles.front().m_bendLineColor == 32
            && data.sectionViewStyles.front().m_bendLineLength == 0.75
            && data.sectionViewStyles.front().m_endLineOvershoot == 0.25
            && data.sectionViewStyles.front().m_endLineLength == 0.5
            && data.sectionViewStyles.front().m_viewLabelTextStyleHandle == 0u
            && data.sectionViewStyles.front().m_viewLabelTextColor == 256
            && data.sectionViewStyles.front().m_viewLabelTextHeight == 1.5
            && data.sectionViewStyles.front().m_viewLabelAttachment == 2u
            && data.sectionViewStyles.front().m_viewLabelOffset == 0.3
            && data.sectionViewStyles.front().m_viewLabelAlignment == 1u
            && data.sectionViewStyles.front().m_viewLabelPattern == "SECTION_LABEL"
            && data.sectionViewStyles.front().m_hatchColor == 41
            && data.sectionViewStyles.front().m_hatchBackgroundColor == 42
            && data.sectionViewStyles.front().m_hatchPattern == "ANSI31"
            && data.sectionViewStyles.front().m_hatchTransparency == 0
            && data.sectionViewStyles.front().m_hatchAngles.size() == 2u
            && data.sectionViewStyles.front().m_hatchAngles[0] == 0.75
            && data.sectionViewStyles.front().m_hatchAngles[1] == 1.25
            && data.sectionViewStyles.front().m_unknownB1
            && !data.sectionViewStyles.front().m_unknownB2;
        const bool rawMatches = data.rawDetailViewStyles.size() == 2u
            && data.rawDetailViewStyles.front().name == "DETAILVIEWSTYLE"
            && data.rawDetailViewStyles.front().handle == 0x105u
            && data.rawDetailViewStyles.front().parentHandle == 0x10Au
            && data.rawDetailViewStyles.front().m_version == DRW::AC1027
            && data.rawDetailViewStyles.back().handle == 0x107u
            && data.rawDetailViewStyles.back().parentHandle == 0x10Au
            && data.rawSectionViewStyles.size() == 1u
            && data.rawSectionViewStyles.front().name == "SECTIONVIEWSTYLE"
            && data.rawSectionViewStyles.front().handle == 0x106u
            && data.rawSectionViewStyles.front().parentHandle == 0x10Bu
            && data.rawSectionViewStyles.front().m_version == DRW::AC1027
            && data.rawDetailViewStyles.front().groups.size() > 10u
            && data.rawSectionViewStyles.front().groups.size() > 10u;
        const bool followingPoint = data.mBlock->ent.size() == 1u
            && dynamic_cast<const DRW_Point*>(data.mBlock->ent.front()) != nullptr
            && dynamic_cast<const DRW_Point*>(data.mBlock->ent.front())
                ->basePoint.x == 3.0
            && dynamic_cast<const DRW_Point*>(data.mBlock->ent.front())
                ->basePoint.y == 4.0;
        if (!typedMatches && data.detailViewStyles.size() == 2u
            && data.sectionViewStyles.size() == 1u) {
            const DRW_DetailViewStyle& d = data.detailViewStyles.front();
            const DRW_SectionViewStyle& s = data.sectionViewStyles.front();
            std::cerr << "Detail probe: " << d.m_classVersion << ' '
                << d.m_modelDoc.m_modelDocClassVersion << ' '
                << d.m_modelDoc.m_modifiedForRecompute << ' '
                << d.m_modelDoc.m_viewStyleFlags << ' ' << d.m_identifierColor
                << ' ' << d.m_identifierHeight << ' ' << d.m_identifierOffset
                << ' ' << static_cast<int>(d.m_identifierPlacement) << ' '
                << d.m_arrowSymbolColor << ' ' << d.m_arrowSymbolSize << ' '
                << d.m_boundaryLineWeight << ' ' << d.m_boundaryLineColor << ' '
                << d.m_viewLabelTextColor << ' ' << d.m_viewLabelTextHeight << ' '
                << d.m_viewLabelAttachment << ' ' << d.m_viewLabelOffset << ' '
                << d.m_viewLabelAlignment << ' ' << d.m_viewLabelPattern << ' '
                << d.m_connectionLineWeight << ' ' << d.m_connectionLineColor << ' '
                << d.m_borderLineWeight << ' ' << d.m_borderLineColor << ' '
                << static_cast<int>(d.m_modelEdge) << '\n';
            std::cerr << "Section probe: " << s.m_classVersion << ' '
                << s.m_modelDoc.m_modelDocClassVersion << ' '
                << s.m_modelDoc.m_modifiedForRecompute << ' '
                << s.m_modelDoc.m_viewStyleFlags << ' ' << s.m_identifierColor
                << ' ' << s.m_identifierHeight << ' ' << s.m_identifierPosition
                << ' ' << s.m_identifierOffset << ' ' << s.m_arrowSymbolColor
                << ' ' << s.m_arrowSymbolSize << ' '
                << s.m_arrowSymbolExtensionLength << ' ' << s.m_arrowPosition
                << ' ' << s.m_planeLineWeight << ' ' << s.m_planeLineColor << ' '
                << s.m_bendLineWeight << ' ' << s.m_bendLineColor << ' '
                << s.m_bendLineLength << ' ' << s.m_endLineOvershoot << ' '
                << s.m_endLineLength << ' ' << s.m_viewLabelTextColor << ' '
                << s.m_viewLabelTextHeight << ' ' << s.m_viewLabelAttachment << ' '
                << s.m_viewLabelOffset << ' ' << s.m_viewLabelAlignment << ' '
                << s.m_viewLabelPattern << ' ' << s.m_hatchColor << ' '
                << s.m_hatchBackgroundColor << ' ' << s.m_hatchScale << ' '
                << s.m_hatchTransparency << ' ' << s.m_hatchAngles.size() << '\n';
        }
        if (!typedMatches || !rawMatches || !followingPoint
            || !data.hasSingleSuccessfulModelDocViewStyleImport()
            || !data.hasClosedModelDocViewStyleResourceReferences()) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            return fail(std::string("typed/raw model-document style capture failed for ")
                + (binary ? "Binary DXF" : "ASCII DXF"));
        }
        const std::uint32_t savedOwner =
            data.rawDetailViewStyles.front().parentHandle;
        data.rawDetailViewStyles.front().parentHandle = savedOwner + 1u;
        const bool ownerMismatchRejected =
            !data.hasSingleSuccessfulModelDocViewStyleImport();
        data.rawDetailViewStyles.front().parentHandle = savedOwner;
        const DRW_RawDxfObject savedSectionRaw =
            data.rawSectionViewStyles.front();
        data.rawSectionViewStyles.pop_back();
        const bool missingCarrierRejected =
            !data.hasSingleSuccessfulModelDocViewStyleImport();
        data.rawSectionViewStyles.push_back(savedSectionRaw);
        if (!ownerMismatchRejected || !missingCarrierRejected
            || !data.hasSingleSuccessfulModelDocViewStyleImport()
            || !data.hasClosedModelDocViewStyleResourceReferences()) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            return fail("model-document style receipt admitted mismatched or missing raw data");
        }

        const std::uint32_t savedIdentifierStyle =
            data.detailViewStyles.front().m_identifierStyleHandle;
        data.detailViewStyles.front().m_identifierStyleHandle = 0x201u;
        const bool wrongKindRejected =
            !data.hasClosedModelDocViewStyleResourceReferences();
        data.detailViewStyles.front().m_identifierStyleHandle =
            savedIdentifierStyle;
        const std::uint32_t savedArrow =
            data.detailViewStyles.front().m_arrowSymbolHandle;
        data.detailViewStyles.front().m_arrowSymbolHandle = 0x2FFu;
        const bool missingTargetRejected =
            !data.hasClosedModelDocViewStyleResourceReferences();
        {
            std::ofstream previous(output, std::ios::binary);
            if (!previous)
                return fail("could not create invalid ModelDocViewStyle sentinel");
            previous << sentinel;
        }
        std::ostringstream invalidReferenceDiagnostic;
        std::streambuf* previousError =
            std::cerr.rdbuf(invalidReferenceDiagnostic.rdbuf());
        const bool invalidReferenceExported = iface.fileExport(
            output.string(), DRW::AC1027, false, &data, true);
        std::cerr.rdbuf(previousError);
        std::ifstream invalidPreservedInput(output, std::ios::binary);
        const std::string invalidPreserved(
            (std::istreambuf_iterator<char>(invalidPreservedInput)),
            std::istreambuf_iterator<char>());
        if (invalidReferenceExported
            || invalidReferenceDiagnostic.str().find(
                   "ModelDocViewStyle resource-reference closure")
                == std::string::npos
            || invalidPreserved != sentinel) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("unclosed ModelDocViewStyle reference reached publication");
        }
        std::error_code removeInvalidOutputError;
        std::filesystem::remove(output, removeInvalidOutputError);
        data.detailViewStyles.front().m_arrowSymbolHandle = savedArrow;
        const DRW_LType savedLineType = data.lineTypes.front();
        data.lineTypes.push_back(savedLineType);
        const bool duplicateTargetRejected =
            !data.hasClosedModelDocViewStyleResourceReferences();
        data.lineTypes.pop_back();
        if (!wrongKindRejected || !missingTargetRejected
            || !duplicateTargetRejected
            || !data.hasClosedModelDocViewStyleResourceReferences()) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            return fail("ModelDocViewStyle resource closure admitted a missing, wrong-kind, or duplicate target");
        }
        std::string lastGraphRefusalDiagnostic;
        const auto refuseWithoutPublication = [&] (
                const std::string& expectedDiagnostic) {
            {
                std::ofstream previous(output, std::ios::binary);
                if (!previous)
                    return false;
                previous << sentinel;
            }
            std::ostringstream diagnostic;
            std::streambuf* previousError =
                std::cerr.rdbuf(diagnostic.rdbuf());
            const bool exported = iface.fileExport(
                output.string(), DRW::AC1027, binary, &data, true);
            std::cerr.rdbuf(previousError);
            lastGraphRefusalDiagnostic = diagnostic.str();
            std::ifstream preservedInput(output, std::ios::binary);
            const std::string preserved(
                (std::istreambuf_iterator<char>(preservedInput)),
                std::istreambuf_iterator<char>());
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
            return !exported
                && diagnostic.str().find(expectedDiagnostic)
                    != std::string::npos
                && preserved == sentinel;
        };
        auto detailRootEntry = std::find_if(
            data.namedObjectDictionary.m_entries.begin(),
            data.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_DETAILVIEWSTYLE";
            });
        if (detailRootEntry == data.namedObjectDictionary.m_entries.end())
            return fail("generated ModelDocViewStyle root dictionary key is missing");
        const std::uint32_t savedDetailRootHandle = detailRootEntry->m_handle;
        detailRootEntry->m_handle = data.detailViewStyles.front().handle;
        const bool directStyleRootRejected = refuseWithoutPublication(
            "extension-object graph validation");
        detailRootEntry->m_handle = savedDetailRootHandle;
        detailRootEntry->m_handle = 0x2FFu;
        const bool missingStyleDictionaryRejected = refuseWithoutPublication(
            "extension-object graph validation");
        detailRootEntry->m_handle = savedDetailRootHandle;
        auto sourceDetailDictionaryIt = std::find_if(
            data.dictionaries.begin(), data.dictionaries.end(),
            [](const DRW_Dictionary& dictionary) {
                return dictionary.handle == 0x10Au;
            });
        if (sourceDetailDictionaryIt == data.dictionaries.end())
            return fail("generated DETAILVIEWSTYLE DICTIONARY was not retained");
        const std::uint32_t savedDetailDictionaryOwner =
            sourceDetailDictionaryIt->parentHandle;
        sourceDetailDictionaryIt->parentHandle = 0x2FFu;
        const bool wrongStyleDictionaryOwnerRejected =
            refuseWithoutPublication("extension-object graph validation");
        sourceDetailDictionaryIt->parentHandle = savedDetailDictionaryOwner;
        const std::vector<DRW_Dictionary::Entry> savedDetailEntries =
            sourceDetailDictionaryIt->m_entries;
        sourceDetailDictionaryIt->m_entries.erase(
            std::remove_if(sourceDetailDictionaryIt->m_entries.begin(),
                           sourceDetailDictionaryIt->m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "Detail Secondary";
                }),
            sourceDetailDictionaryIt->m_entries.end());
        const bool missingNamedStyleRejected = refuseWithoutPublication(
            "ModelDocViewStyle records are not fully reachable from the NOD");
        sourceDetailDictionaryIt->m_entries = savedDetailEntries;
        sourceDetailDictionaryIt->m_entries.push_back(
            {"Detail Duplicate", data.detailViewStyles.front().handle});
        const bool duplicateNamedStyleRejected = refuseWithoutPublication(
            "DICTIONARY contains a duplicate style target");
        sourceDetailDictionaryIt->m_entries = savedDetailEntries;
        const std::uint32_t savedWrongFamilyOwner =
            data.sectionViewStyles.front().parentHandle;
        DRW_RawDxfObject& rawSectionStyle =
            data.rawSectionViewStyles.front();
        const std::uint32_t savedRawWrongFamilyOwner =
            rawSectionStyle.parentHandle;
        const auto rawSectionOwnerGroup = std::find_if(
            rawSectionStyle.groups.begin(), rawSectionStyle.groups.end(),
            [](const DRW_Variant& group) { return group.code() == 330; });
        if (rawSectionOwnerGroup == rawSectionStyle.groups.end())
            return fail("generated raw SECTIONVIEWSTYLE has no owner group");
        const std::size_t rawSectionOwnerIndex = static_cast<std::size_t>(
            std::distance(rawSectionStyle.groups.begin(),
                          rawSectionOwnerGroup));
        const DRW_Variant savedRawWrongFamilyOwnerGroup =
            *rawSectionOwnerGroup;
        if (rawSectionStyle.hasRawValues
            && rawSectionStyle.rawValues.size()
                != rawSectionStyle.groups.size())
            return fail("generated raw SECTIONVIEWSTYLE identity values are misaligned");
        const std::string savedRawWrongFamilyOwnerValue =
            rawSectionStyle.hasRawValues
                ? rawSectionStyle.rawValues[rawSectionOwnerIndex]
                : std::string{};
        data.sectionViewStyles.front().parentHandle =
            sourceDetailDictionaryIt->handle;
        rawSectionStyle.parentHandle = sourceDetailDictionaryIt->handle;
        *rawSectionOwnerGroup = DRW_Variant(330, std::string("10A"));
        if (rawSectionStyle.hasRawValues)
            rawSectionStyle.rawValues[rawSectionOwnerIndex] = "10A";
        sourceDetailDictionaryIt->m_entries.push_back(
            {"Wrong Family", data.sectionViewStyles.front().handle});
        const bool wrongFamilyStyleRejected = refuseWithoutPublication(
            "dictionary entry target does not name its containing dictionary as owner");
        const std::string wrongFamilyDiagnostic = lastGraphRefusalDiagnostic;
        data.sectionViewStyles.front().parentHandle = savedWrongFamilyOwner;
        rawSectionStyle.parentHandle = savedRawWrongFamilyOwner;
        *rawSectionOwnerGroup = savedRawWrongFamilyOwnerGroup;
        if (rawSectionStyle.hasRawValues)
            rawSectionStyle.rawValues[rawSectionOwnerIndex] =
                savedRawWrongFamilyOwnerValue;
        sourceDetailDictionaryIt->m_entries = savedDetailEntries;
        const std::uint32_t savedPrimaryDetailOwner =
            data.detailViewStyles.front().parentHandle;
        data.detailViewStyles.front().parentHandle = 0x10Bu;
        const bool wrongStyleOwnerRejected = refuseWithoutPublication(
            "ModelDocViewStyle source generation");
        data.detailViewStyles.front().parentHandle = savedPrimaryDetailOwner;
        if (!directStyleRootRejected || !missingStyleDictionaryRejected
            || !wrongStyleDictionaryOwnerRejected
            || !missingNamedStyleRejected || !duplicateNamedStyleRejected
            || !wrongFamilyStyleRejected || !wrongStyleOwnerRejected
            || !data.hasSingleSuccessfulModelDocViewStyleImport()
            || !data.hasClosedModelDocViewStyleResourceReferences()) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("ModelDocViewStyle graph preflight admitted a malformed dictionary hierarchy: direct="
                + std::to_string(directStyleRootRejected)
                + " missing-dict="
                + std::to_string(missingStyleDictionaryRejected)
                + " wrong-dict-owner="
                + std::to_string(wrongStyleDictionaryOwnerRejected)
                + " missing-child="
                + std::to_string(missingNamedStyleRejected)
                + " duplicate-child="
                + std::to_string(duplicateNamedStyleRejected)
                + " wrong-family="
                + std::to_string(wrongFamilyStyleRejected)
                + " wrong-family-diagnostic=" + wrongFamilyDiagnostic
                + " wrong-style-owner="
                + std::to_string(wrongStyleOwnerRejected)
                + " last-diagnostic=" + lastGraphRefusalDiagnostic);
        }
        {
            std::ofstream previous(output, std::ios::binary);
            if (!previous)
                return fail("could not create cross-version refusal sentinel");
            previous << sentinel;
        }
        std::ostringstream crossVersionDiagnostic;
        std::streambuf* crossVersionPreviousError =
            std::cerr.rdbuf(crossVersionDiagnostic.rdbuf());
        const bool crossVersionExported = iface.fileExport(
            output.string(), DRW::AC1024, false, &data, true);
        std::cerr.rdbuf(crossVersionPreviousError);
        std::ifstream preservedInput(output, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(preservedInput)),
            std::istreambuf_iterator<char>());
        if (crossVersionExported
            || crossVersionDiagnostic.str().find("exact DXF source version")
                == std::string::npos
            || preserved != sentinel) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("cross-version ModelDocViewStyle replay was not refused safely");
        }
        std::error_code removeOutputError;
        std::filesystem::remove(output, removeOutputError);

    return true;
}

bool buildModelDocViewStyleExpectedRaw(
        dx_data& data, const std::filesystem::path& path,
        const std::filesystem::path& output,
        ModelDocViewStyleExpectedRaw& expected) {
        const auto replaceExpectedString = [](DRW_RawDxfObject& object,
                int code, const std::string& before,
                const std::string& after) {
            std::size_t matches = 0;
            for (std::size_t index = 0; index < object.groups.size(); ++index) {
                DRW_Variant& group = object.groups[index];
                if (group.code() != code || group.type() != DRW_Variant::STRING
                    || group.c_str() == nullptr || group.c_str() != before)
                    continue;
                group = DRW_Variant(code, after);
                if (object.hasRawValues && !object.rawValues[index].empty())
                    object.rawValues[index] = after;
                ++matches;
            }
            return matches == 1u;
        };
        const auto replaceExpectedDouble = [](DRW_RawDxfObject& object,
                int code, double before, double after) {
            std::array<char, 64> text{};
            const auto encoded = std::to_chars(
                text.data(), text.data() + text.size(), after,
                std::chars_format::general,
                std::numeric_limits<double>::max_digits10);
            if (encoded.ec != std::errc{})
                return false;
            const std::string lexeme(
                text.data(), static_cast<std::size_t>(encoded.ptr - text.data()));
            std::size_t matches = 0;
            for (std::size_t index = 0; index < object.groups.size(); ++index) {
                DRW_Variant& group = object.groups[index];
                if (group.code() != code || group.type() != DRW_Variant::DOUBLE
                    || group.d_val() != before)
                    continue;
                group = DRW_Variant(code, after);
                if (object.hasRawValues && !object.rawValues[index].empty())
                    object.rawValues[index] = lexeme;
                ++matches;
            }
            return matches == 1u;
        };
        const auto insertExpectedModelDocGroup = [](
                DRW_RawDxfObject& object, const DRW_Variant& value,
                const std::string& lexeme) {
            const auto fieldOrder = [](int code) {
                switch (code) {
                case 70: return 0;
                case 3: return 1;
                case 290: return 2;
                case 300: return 3;
                case 90: return 4;
                default: return -1;
                }
            };
            std::size_t classBegin = object.groups.size();
            std::size_t classEnd = object.groups.size();
            for (std::size_t index = 0; index < object.groups.size(); ++index) {
                const DRW_Variant& group = object.groups[index];
                if (group.code() != 100
                    || group.type() != DRW_Variant::STRING)
                    continue;
                if (classBegin != object.groups.size()) {
                    classEnd = index;
                    break;
                }
                if (std::string(group.c_str()) == "AcDbModelDocViewStyle")
                    classBegin = index + 1u;
            }
            if (classBegin == object.groups.size())
                return false;
            const int requestedOrder = fieldOrder(value.code());
            if (requestedOrder < 0)
                return false;
            std::size_t insertAt = classEnd;
            for (std::size_t index = classBegin; index < classEnd; ++index) {
                const int currentOrder = fieldOrder(object.groups[index].code());
                if (currentOrder == requestedOrder)
                    return false;
                if (currentOrder > requestedOrder) {
                    insertAt = index;
                    break;
                }
            }
            const bool ascii = object.hasRawValues
                && std::any_of(object.rawValues.begin(), object.rawValues.end(),
                    [](const std::string& text) { return !text.empty(); });
            object.groups.insert(object.groups.begin()
                    + static_cast<std::ptrdiff_t>(insertAt), value);
            if (object.hasRawValues) {
                object.rawValues.insert(object.rawValues.begin()
                        + static_cast<std::ptrdiff_t>(insertAt),
                    ascii ? lexeme : std::string());
                if (object.rawValues.size() != object.groups.size())
                    return false;
            }
            return true;
        };
        auto expectedDetailRaw = data.rawDetailViewStyles;
        auto expectedSectionRaw = data.rawSectionViewStyles;
        const auto removeSectionModelDocViewStyleFields = [](
                DRW_RawDxfObject& object) {
            if (object.hasRawValues
                && object.rawValues.size() != object.groups.size())
                return false;
            std::array<std::size_t, 5> fieldCounts{};
            std::string subclass;
            for (std::size_t index = 0; index < object.groups.size();) {
                const DRW_Variant& group = object.groups[index];
                if (group.code() == 100
                    && group.type() == DRW_Variant::STRING
                    && group.c_str() != nullptr) {
                    subclass = group.c_str();
                    ++index;
                    continue;
                }
                std::size_t field = fieldCounts.size();
                if (subclass == "AcDbModelDocViewStyle") {
                    switch (group.code()) {
                    case 70: field = 0u; break;
                    case 3: field = 1u; break;
                    case 290: field = 2u; break;
                    case 300: field = 3u; break;
                    case 90: field = 4u; break;
                    default: break;
                    }
                }
                if (field == fieldCounts.size()) {
                    ++index;
                    continue;
                }
                ++fieldCounts[field];
                object.groups.erase(object.groups.begin()
                    + static_cast<std::ptrdiff_t>(index));
                if (object.hasRawValues)
                    object.rawValues.erase(object.rawValues.begin()
                        + static_cast<std::ptrdiff_t>(index));
            }
            return std::all_of(fieldCounts.begin(), fieldCounts.end(),
                    [](std::size_t count) { return count == 1u; })
                && (!object.hasRawValues
                    || object.rawValues.size() == object.groups.size());
        };
        if (!removeSectionModelDocViewStyleFields(
                expectedSectionRaw.front())
            || !removeSectionModelDocViewStyleFields(
                data.rawSectionViewStyles.front())) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            return fail("could not construct the missing SectionViewStyle ModelDocViewStyle fields");
        }
        const auto removeSectionGroup2Colors = [](DRW_RawDxfObject& object) {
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
                if (subclass == "AcDbSectionViewStyle"
                    && currentStyleGroup == 2 && group.code() == 62) {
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
        if (removeSectionGroup2Colors(expectedSectionRaw.front()) != 2u
            || removeSectionGroup2Colors(data.rawSectionViewStyles.front()) != 2u) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            return fail("could not construct the missing SectionViewStyle group-2 colors");
        }
        const auto removeSectionGroup2LineWeights = [](
                DRW_RawDxfObject& object) {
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
                if (subclass == "AcDbSectionViewStyle"
                    && currentStyleGroup == 2 && group.code() == 90) {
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
        if (removeSectionGroup2LineWeights(expectedSectionRaw.front()) != 2u
            || removeSectionGroup2LineWeights(
                data.rawSectionViewStyles.front()) != 2u) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            return fail("could not construct the missing SectionViewStyle group-2 line weights");
        }
        const auto removeSectionGroup2LineTypes = [](
                DRW_RawDxfObject& object) {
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
                if (subclass == "AcDbSectionViewStyle"
                    && currentStyleGroup == 2 && group.code() == 340) {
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
        if (removeSectionGroup2LineTypes(expectedSectionRaw.front()) != 2u
            || removeSectionGroup2LineTypes(
                data.rawSectionViewStyles.front()) != 2u) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            return fail("could not construct the missing SectionViewStyle group-2 linetype references");
        }
        const auto removeSectionGroup2LineMeasurements = [](
                DRW_RawDxfObject& object) {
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
                if (subclass == "AcDbSectionViewStyle"
                    && currentStyleGroup == 2 && group.code() == 40) {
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
        if (removeSectionGroup2LineMeasurements(
                expectedSectionRaw.front()) != 3u
            || removeSectionGroup2LineMeasurements(
                data.rawSectionViewStyles.front()) != 3u) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            return fail("could not construct the missing SectionViewStyle group-2 line measurements");
        }
        const auto removeSectionGroup3LabelMeasurements = [](
                DRW_RawDxfObject& object) {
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
                if (subclass == "AcDbSectionViewStyle"
                    && currentStyleGroup == 3 && group.code() == 40) {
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
        if (removeSectionGroup3LabelMeasurements(
                expectedSectionRaw.front()) != 2u
            || removeSectionGroup3LabelMeasurements(
                data.rawSectionViewStyles.front()) != 2u) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            return fail("could not construct the missing SectionViewStyle group-3 label measurements");
        }
        const auto removeSectionGroup3LabelModes = [](
                DRW_RawDxfObject& object) {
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
                if (subclass == "AcDbSectionViewStyle"
                    && currentStyleGroup == 3 && group.code() == 90) {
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
        if (removeSectionGroup3LabelModes(expectedSectionRaw.front()) != 2u
            || removeSectionGroup3LabelModes(
                data.rawSectionViewStyles.front()) != 2u) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            return fail("could not construct the missing SectionViewStyle group-3 label modes");
        }
        data.detailViewStyles.front().m_modelDoc.m_description =
            "DOC_DESCRIPTION_EDITED";
        data.detailViewStyles.front().m_identifierHeight = 1.75;
        data.detailViewStyles.front().m_viewLabelPattern =
            "LABEL_PATTERN_EDITED";
        data.detailViewStyles.back().m_modelDoc.m_description =
            "DOC_DESCRIPTION_2_EDITED";
        data.detailViewStyles.back().m_modelDoc.m_modelDocClassVersion = 5u;
        data.detailViewStyles.back().m_modelDoc.m_modifiedForRecompute = true;
        data.detailViewStyles.back().m_modelDoc.m_displayName =
            "DOC_DISPLAY_NAME_2_EDITED";
        data.detailViewStyles.back().m_modelDoc.m_viewStyleFlags =
            0xF000000Du;
        data.detailViewStyles.back().m_viewLabelPattern =
            "SECONDARY_LABEL_PATTERN";
        data.detailViewStyles.back().m_boundaryLineTypeHandle = 0x201u;
        data.detailViewStyles.back().m_viewLabelTextStyleHandle = 0x202u;
        data.detailViewStyles.back().m_viewLabelTextColor = 17;
        data.detailViewStyles.back().m_identifierPlacement = 3u;
        data.detailViewStyles.back().m_modelEdge = 4u;
        data.detailViewStyles.back().m_boundaryLineColor = 42;
        data.detailViewStyles.back().m_boundaryLineWeight = 37;
        data.sectionViewStyles.front().m_hatchScale = 3.0;
        data.sectionViewStyles.front().m_hatchPattern = "ANSI32";
        data.sectionViewStyles.front().m_hatchAngles[1] = 2.0;
        data.sectionViewStyles.front().m_modelDoc.m_modelDocClassVersion = 6u;
        data.sectionViewStyles.front().m_modelDoc.m_description =
            "SECTION_DESCRIPTION_EDITED";
        data.sectionViewStyles.front().m_modelDoc.m_modifiedForRecompute = true;
        data.sectionViewStyles.front().m_modelDoc.m_displayName =
            "SECTION_DISPLAY_NAME_EDITED";
        data.sectionViewStyles.front().m_modelDoc.m_viewStyleFlags = 13u;
        data.sectionViewStyles.front().m_viewLabelTextStyleHandle = 0x202u;
        data.sectionViewStyles.front().m_viewLabelTextColor = 34;
        data.sectionViewStyles.front().m_planeLineColor = 51;
        data.sectionViewStyles.front().m_bendLineColor = 52;
        // Bend linetype is the second group-2 handle. Keep the plane handle
        // null so the serializer must emit the null-reference placeholder.
        data.sectionViewStyles.front().m_planeLineTypeHandle = 0u;
        data.sectionViewStyles.front().m_bendLineTypeHandle = 0x201u;
        // The bend weight is the second group-2 long. Keep the plane value at
        // its default so the serializer must emit its ordinal placeholder.
        data.sectionViewStyles.front().m_planeLineWeight = 0;
        data.sectionViewStyles.front().m_bendLineWeight = 45;
        // End-line length is the third group-2 double. Default the first two
        // values so both preceding ordinal placeholders are required.
        data.sectionViewStyles.front().m_bendLineLength = 0.0;
        data.sectionViewStyles.front().m_endLineOvershoot = 0.0;
        data.sectionViewStyles.front().m_endLineLength = 0.75;
        // The label offset is the second group-3 double. Keep the text height
        // at its default so the serializer must emit its ordinal placeholder.
        data.sectionViewStyles.front().m_viewLabelTextHeight = 0.0;
        data.sectionViewStyles.front().m_viewLabelOffset = 0.55;
        // Alignment is the second group-3 long; retain an attachment
        // placeholder to preserve that ordinal.
        data.sectionViewStyles.front().m_viewLabelAttachment = 0u;
        data.sectionViewStyles.front().m_viewLabelAlignment = 3u;
        if (!replaceExpectedString(expectedDetailRaw.front(), 3,
                                   "DOC_DESCRIPTION",
                                   "DOC_DESCRIPTION_EDITED")
            || !insertExpectedModelDocGroup(expectedDetailRaw.back(),
                DRW_Variant(3, "DOC_DESCRIPTION_2_EDITED"),
                "DOC_DESCRIPTION_2_EDITED")
            || !insertExpectedModelDocGroup(expectedDetailRaw.back(),
                DRW_Variant(70, static_cast<std::int32_t>(5)), "5")
            || !insertExpectedModelDocGroup(expectedDetailRaw.back(),
                DRW_Variant(290, static_cast<std::int32_t>(1)), "1")
            || !insertExpectedModelDocGroup(expectedDetailRaw.back(),
                DRW_Variant(300, "DOC_DISPLAY_NAME_2_EDITED"),
                "DOC_DISPLAY_NAME_2_EDITED")
            || !insertExpectedModelDocGroup(expectedDetailRaw.back(),
                DRW_Variant(90, static_cast<std::int32_t>(-268435443)),
                "-268435443")
            || !replaceExpectedDouble(expectedDetailRaw.front(), 40,
                                      1.25, 1.75)
            || !replaceExpectedString(expectedDetailRaw.front(), 300,
                                      "LABEL_PATTERN",
                                      "LABEL_PATTERN_EDITED")
            || !insertExpectedModelDocGroup(expectedSectionRaw.front(),
                DRW_Variant(70, static_cast<std::int32_t>(6)), "6")
            || !insertExpectedModelDocGroup(expectedSectionRaw.front(),
                DRW_Variant(3, "SECTION_DESCRIPTION_EDITED"),
                "SECTION_DESCRIPTION_EDITED")
            || !insertExpectedModelDocGroup(expectedSectionRaw.front(),
                DRW_Variant(290, static_cast<std::int32_t>(1)), "1")
            || !insertExpectedModelDocGroup(expectedSectionRaw.front(),
                DRW_Variant(300, "SECTION_DISPLAY_NAME_EDITED"),
                "SECTION_DISPLAY_NAME_EDITED")
            || !insertExpectedModelDocGroup(expectedSectionRaw.front(),
                DRW_Variant(90, static_cast<std::int32_t>(13)), "13")
            || !replaceExpectedDouble(expectedSectionRaw.front(), 40,
                                      2.5, 3.0)
            || !replaceExpectedString(expectedSectionRaw.front(), 300,
                                      "ANSI31", "ANSI32")
            || !replaceExpectedDouble(expectedSectionRaw.front(), 40,
                                      1.25, 2.0)
            || !insertExpectedGroup(expectedSectionRaw.front(),
                "AcDbSectionViewStyle", 2,
                DRW_Variant(340, UTF8STRING("0")), "0")
            || !insertExpectedGroup(expectedSectionRaw.front(),
                "AcDbSectionViewStyle", 2,
                DRW_Variant(340, UTF8STRING("201")), "201")
            || !insertExpectedGroup(expectedSectionRaw.front(),
                "AcDbSectionViewStyle", 3,
                DRW_Variant(340, UTF8STRING("202")), "202")
            || !insertExpectedGroup(expectedSectionRaw.front(),
                "AcDbSectionViewStyle", 3,
                DRW_Variant(62, static_cast<std::int32_t>(34)), "34")
            || !insertExpectedGroup(expectedSectionRaw.front(),
                "AcDbSectionViewStyle", 3,
                DRW_Variant(40, 0.0), "0")
            || !insertExpectedGroup(expectedSectionRaw.front(),
                "AcDbSectionViewStyle", 3,
                DRW_Variant(40, 0.55), "0.55000000000000004")
            || !insertExpectedGroup(expectedSectionRaw.front(),
                "AcDbSectionViewStyle", 3,
                DRW_Variant(90, static_cast<std::int32_t>(0)), "0")
            || !insertExpectedGroup(expectedSectionRaw.front(),
                "AcDbSectionViewStyle", 3,
                DRW_Variant(90, static_cast<std::int32_t>(3)), "3")
            || !insertExpectedGroup(expectedSectionRaw.front(),
                "AcDbSectionViewStyle", 2,
                DRW_Variant(62, static_cast<std::int32_t>(51)), "51")
            || !insertExpectedGroup(expectedSectionRaw.front(),
                "AcDbSectionViewStyle", 2,
                DRW_Variant(62, static_cast<std::int32_t>(52)), "52")
            || !insertExpectedGroup(expectedSectionRaw.front(),
                "AcDbSectionViewStyle", 2,
                DRW_Variant(90, static_cast<std::int32_t>(0)), "0")
            || !insertExpectedGroup(expectedSectionRaw.front(),
                "AcDbSectionViewStyle", 2,
                DRW_Variant(90, static_cast<std::int32_t>(45)), "45")
            || !insertExpectedGroup(expectedSectionRaw.front(),
                "AcDbSectionViewStyle", 2,
                DRW_Variant(40, 0.0), "0")
            || !insertExpectedGroup(expectedSectionRaw.front(),
                "AcDbSectionViewStyle", 2,
                DRW_Variant(40, 0.0), "0")
            || !insertExpectedGroup(expectedSectionRaw.front(),
                "AcDbSectionViewStyle", 2,
                DRW_Variant(40, 0.75), "0.75")) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("could not build the expected typed ModelDocViewStyle overlays");
        }
        if (!insertExpectedGroup(expectedDetailRaw.back(),
                "AcDbDetailViewStyle", 3,
                DRW_Variant(300, "SECONDARY_LABEL_PATTERN"),
                "SECONDARY_LABEL_PATTERN")
            || !insertExpectedGroup(expectedDetailRaw.back(),
                "AcDbDetailViewStyle", 3,
                DRW_Variant(340, UTF8STRING("202")), "202")
            || !insertExpectedGroup(expectedDetailRaw.back(),
                "AcDbDetailViewStyle", 3,
                DRW_Variant(62, static_cast<std::int32_t>(17)), "17")
            || !insertExpectedGroup(expectedDetailRaw.back(),
                "AcDbDetailViewStyle", 1,
                DRW_Variant(280, static_cast<std::int32_t>(3)), "3")
            || !insertExpectedGroup(expectedDetailRaw.back(),
                "AcDbDetailViewStyle", 4,
                DRW_Variant(280, static_cast<std::int32_t>(4)), "4")
            || !insertExpectedGroup(expectedDetailRaw.back(),
                "AcDbDetailViewStyle", 2,
                DRW_Variant(62, static_cast<std::int32_t>(42)), "42")
            || !insertExpectedGroup(expectedDetailRaw.back(),
                "AcDbDetailViewStyle", 2,
                DRW_Variant(90, static_cast<std::int32_t>(37)), "37")
            || !insertExpectedGroup(expectedDetailRaw.back(),
                "AcDbDetailViewStyle", 2,
                DRW_Variant(340, UTF8STRING("201")), "201")) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("could not build the expected inserted view-style group");
        }
        expected.detail.assign(expectedDetailRaw.begin(), expectedDetailRaw.end());
        expected.section.assign(expectedSectionRaw.begin(), expectedSectionRaw.end());
        return true;

}

bool runModelDocViewStyleTypedWriterControls(
        const std::filesystem::path& directory, const std::string& drawing,
        bool binary, const std::filesystem::path& path,
        const std::filesystem::path& output, dx_data& data, dx_iface& iface,
        const ModelDocViewStyleRawMatcher& rawStyleCollectionMatches);

bool verifyModelDocViewStyleRawOutput(
        const std::filesystem::path& directory, const std::string& drawing,
        bool binary, const std::filesystem::path& path,
        const std::filesystem::path& output, const std::string& sentinel,
        dx_data& data, dx_iface& iface,
        const ModelDocViewStyleExpectedRaw& expected) {
    const auto& expectedDetailRaw = expected.detail;
    const auto& expectedSectionRaw = expected.section;
        {
            std::ofstream previous(output, std::ios::binary);
            if (!previous)
                return fail("could not create unrepresentable-style sentinel");
            previous << sentinel;
        }
        data.sectionViewStyles.front().m_hatchAngles.push_back(
            std::numeric_limits<double>::quiet_NaN());
        std::ostringstream unrepresentableDiagnostic;
        std::streambuf* unrepresentablePreviousError =
            std::cerr.rdbuf(unrepresentableDiagnostic.rdbuf());
        const bool unrepresentableExported = iface.fileExport(
            output.string(), DRW::AC1027, binary, &data, true);
        std::cerr.rdbuf(unrepresentablePreviousError);
        data.sectionViewStyles.front().m_hatchAngles.pop_back();
        std::ifstream unrepresentablePreservedInput(output, std::ios::binary);
        const std::string unrepresentablePreserved(
            (std::istreambuf_iterator<char>(unrepresentablePreservedInput)),
            std::istreambuf_iterator<char>());
        if (unrepresentableExported || unrepresentablePreserved != sentinel) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("non-finite hatch-angle edits were published");
        }
        std::error_code removeUnrepresentableOutputError;
        std::filesystem::remove(output, removeUnrepresentableOutputError);
        std::ostringstream diagnostic;
        std::streambuf* validOutputPreviousError =
            std::cerr.rdbuf(diagnostic.rdbuf());
        const bool exported = iface.fileExport(
            output.string(), DRW::AC1027, binary, &data, true);
        std::cerr.rdbuf(validOutputPreviousError);
        if (!exported) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("same-version rooted ModelDocViewStyle raw replay failed: "
                + diagnostic.str());
        }
        dx_data readback;
        dx_iface readbackIface;
        if (!readbackIface.fileImport(output.string(), &readback, false)
            || readback.detailViewStyles.size() != 2u
            || readback.sectionViewStyles.size() != 1u
            || !readback.hasSingleSuccessfulModelDocViewStyleImport()
            || !readback.hasClosedModelDocViewStyleResourceReferences()) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("same-version ModelDocViewStyle output did not re-import as a closed graph");
        }
        const auto readLineType = std::find_if(
            readback.lineTypes.begin(), readback.lineTypes.end(),
            [](const DRW_LType& lineType) {
                return lineType.name == "VIEW_STYLE_LINE";
            });
        const auto readTextStyle = std::find_if(
            readback.textStyles.begin(), readback.textStyles.end(),
            [](const DRW_Textstyle& textStyle) {
                return textStyle.name == "VIEW_STYLE_TEXT";
            });
        const auto readArrow = std::find_if(
            readback.blockRecords.begin(), readback.blockRecords.end(),
            [](const DRW_Block_Record& record) {
                return record.name == "VIEW_STYLE_ARROW";
            });
        const auto hasRootEntry = [&readback](const char* key,
                                               std::uint32_t handle) {
            return std::count_if(
                readback.namedObjectDictionary.m_entries.begin(),
                readback.namedObjectDictionary.m_entries.end(),
                [key, handle](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == key && entry.m_handle == handle;
                }) == 1;
        };
        const auto rootHandle = [&readback](const char* key) {
            const auto entry = std::find_if(
                readback.namedObjectDictionary.m_entries.begin(),
                readback.namedObjectDictionary.m_entries.end(),
                [key](const DRW_Dictionary::Entry& candidate) {
                    return candidate.m_name == key;
                });
            return entry == readback.namedObjectDictionary.m_entries.end()
                ? 0u : entry->m_handle;
        };
        const auto findDictionary = [&readback](std::uint32_t handle) {
            return std::find_if(readback.dictionaries.begin(),
                                readback.dictionaries.end(),
                [handle](const DRW_Dictionary& dictionary) {
                    return dictionary.handle == handle;
                });
        };
        const auto detailDictionaryIt =
            findDictionary(rootHandle("ACAD_DETAILVIEWSTYLE"));
        const auto sectionDictionaryIt =
            findDictionary(rootHandle("ACAD_SECTIONVIEWSTYLE"));
        const auto customRootDictionaryIt =
            findDictionary(rootHandle("CUSTOM_ROOT_METADATA"));
        const DRW_Dictionary* detailDictionary =
            detailDictionaryIt == readback.dictionaries.end()
                ? nullptr : &*detailDictionaryIt;
        const DRW_Dictionary* sectionDictionary =
            sectionDictionaryIt == readback.dictionaries.end()
                ? nullptr : &*sectionDictionaryIt;
        const DRW_Dictionary* customRootDictionary =
            customRootDictionaryIt == readback.dictionaries.end()
                ? nullptr : &*customRootDictionaryIt;
        const auto childHandle = [](const DRW_Dictionary* dictionary,
                                    const char* key) {
            if (dictionary == nullptr)
                return 0u;
            const auto entry = std::find_if(
                dictionary->m_entries.begin(), dictionary->m_entries.end(),
                [key](const DRW_Dictionary::Entry& candidate) {
                    return candidate.m_name == key;
                });
            return entry == dictionary->m_entries.end()
                ? 0u : entry->m_handle;
        };
        const std::uint32_t primaryDetailHandle =
            childHandle(detailDictionary, "Detail Primary");
        const std::uint32_t secondaryDetailHandle =
            childHandle(detailDictionary, "Detail Secondary");
        const std::uint32_t sectionStyleHandle =
            childHandle(sectionDictionary, "Section Standard");
        const auto findDetailStyle = [&readback](std::uint32_t handle) {
            return std::find_if(readback.detailViewStyles.begin(),
                                readback.detailViewStyles.end(),
                [handle](const DRW_DetailViewStyle& style) {
                    return style.handle == handle;
                });
        };
        const auto primaryDetailIt = findDetailStyle(primaryDetailHandle);
        const auto secondaryDetailIt = findDetailStyle(secondaryDetailHandle);
        const auto sectionStyleIt = std::find_if(
            readback.sectionViewStyles.begin(), readback.sectionViewStyles.end(),
            [sectionStyleHandle](const DRW_SectionViewStyle& style) {
                return style.handle == sectionStyleHandle;
            });
        const DRW_DetailViewStyle* detailReadback =
            primaryDetailIt == readback.detailViewStyles.end()
                ? nullptr : &*primaryDetailIt;
        const DRW_DetailViewStyle* secondaryDetailReadback =
            secondaryDetailIt == readback.detailViewStyles.end()
                ? nullptr : &*secondaryDetailIt;
        const DRW_SectionViewStyle* sectionReadback =
            sectionStyleIt == readback.sectionViewStyles.end()
                ? nullptr : &*sectionStyleIt;
        const auto nestedMetadataHandle =
            childHandle(detailDictionary, "CUSTOM_CHILD_METADATA");
        const auto nestedMetadataIt = findDictionary(nestedMetadataHandle);
        const DRW_Dictionary* nestedMetadata =
            nestedMetadataIt == readback.dictionaries.end()
                ? nullptr : &*nestedMetadataIt;
        if (detailDictionary == nullptr || sectionDictionary == nullptr
            || customRootDictionary == nullptr || nestedMetadata == nullptr
            || detailReadback == nullptr || secondaryDetailReadback == nullptr
            || sectionReadback == nullptr) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("ModelDocViewStyle graph lacked nodes for its OBJECTS order check");
        }
        std::vector<std::pair<std::string, std::string>> objectRecordOrder;
        if (!readDxfObjectsRecordOrder(output, binary, objectRecordOrder)
            || objectRecordOrder.empty()
            || objectRecordOrder.front().first != "DICTIONARY"
            || objectRecordOrder.front().second
                != std::to_string(readback.namedObjectDictionary.handle)) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("ModelDocViewStyle output did not emit the actual NOD first");
        }
        const auto objectRecordIndex = [&objectRecordOrder](
                const char* recordName, std::uint32_t handle) {
            const std::string expectedHandle = std::to_string(handle);
            const auto found = std::find_if(objectRecordOrder.begin(),
                objectRecordOrder.end(), [&recordName, &expectedHandle](
                        const auto& record) {
                    return record.first == recordName
                        && record.second == expectedHandle;
                });
            return found == objectRecordOrder.end()
                ? objectRecordOrder.size()
                : static_cast<std::size_t>(std::distance(
                    objectRecordOrder.begin(), found));
        };
        const std::size_t namedObjectsIndex = objectRecordIndex(
            "DICTIONARY", readback.namedObjectDictionary.handle);
        const std::size_t detailDictionaryIndex = objectRecordIndex(
            "DICTIONARY", detailDictionary->handle);
        const std::size_t sectionDictionaryIndex = objectRecordIndex(
            "DICTIONARY", sectionDictionary->handle);
        const std::size_t customRootDictionaryIndex = objectRecordIndex(
            "DICTIONARY", customRootDictionary->handle);
        const std::size_t nestedMetadataIndex = objectRecordIndex(
            "DICTIONARY", nestedMetadata->handle);
        const std::size_t primaryDetailIndex = objectRecordIndex(
            "DETAILVIEWSTYLE", detailReadback->handle);
        const std::size_t secondaryDetailIndex = objectRecordIndex(
            "DETAILVIEWSTYLE", secondaryDetailReadback->handle);
        const std::size_t sectionStyleIndex = objectRecordIndex(
            "SECTIONVIEWSTYLE", sectionReadback->handle);
        const auto precedes = [&objectRecordOrder](std::size_t ownerIndex,
                                                    std::size_t childIndex) {
            return ownerIndex < objectRecordOrder.size()
                && childIndex < objectRecordOrder.size()
                && ownerIndex < childIndex;
        };
        if (namedObjectsIndex != 0u
            || !precedes(namedObjectsIndex, detailDictionaryIndex)
            || !precedes(namedObjectsIndex, sectionDictionaryIndex)
            || !precedes(namedObjectsIndex, customRootDictionaryIndex)
            || !precedes(detailDictionaryIndex, primaryDetailIndex)
            || !precedes(detailDictionaryIndex, secondaryDetailIndex)
            || !precedes(detailDictionaryIndex, nestedMetadataIndex)
            || !precedes(sectionDictionaryIndex, sectionStyleIndex)) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("ModelDocViewStyle OBJECTS owners were not emitted before their owned records");
        }
        std::string rootEntrySummary;
        for (const DRW_Dictionary::Entry& entry :
             readback.namedObjectDictionary.m_entries) {
            rootEntrySummary += entry.m_name + "="
                + std::to_string(entry.m_handle) + ";";
        }
        if (readLineType == readback.lineTypes.end()
            || readTextStyle == readback.textStyles.end()
            || readArrow == readback.blockRecords.end()
            || detailDictionary == nullptr || sectionDictionary == nullptr
            || customRootDictionary == nullptr || nestedMetadata == nullptr
            || detailDictionary->parentHandle
                != readback.namedObjectDictionary.handle
            || sectionDictionary->parentHandle
                != readback.namedObjectDictionary.handle
            || customRootDictionary->parentHandle
                != readback.namedObjectDictionary.handle
            || nestedMetadata->parentHandle != detailDictionary->handle
            || !customRootDictionary->m_entries.empty()
            || !nestedMetadata->m_entries.empty()
            || detailReadback == nullptr || secondaryDetailReadback == nullptr
            || sectionReadback == nullptr
            || detailReadback->parentHandle != detailDictionary->handle
            || secondaryDetailReadback->parentHandle != detailDictionary->handle
            || sectionReadback->parentHandle != sectionDictionary->handle
            || detailReadback->name != "Detail Primary"
            || secondaryDetailReadback->name != "Detail Secondary"
            || sectionReadback->name != "Section Standard"
            || detailReadback->m_flags != 0x40000009u
            || secondaryDetailReadback->m_flags != 0x20000005u
            || sectionReadback->m_flags != 0x4000000Du
            || !sectionReadback->m_unknownB1
            || sectionReadback->m_unknownB2
            || detailReadback->m_identifierStyleHandle != readTextStyle->handle
            || detailReadback->m_arrowSymbolHandle != readArrow->handle
            || detailReadback->m_boundaryLineTypeHandle != readLineType->handle
            || detailReadback->m_classVersion != 3u
            || detailReadback->m_modelDoc.m_modelDocClassVersion != 2u
            || detailReadback->m_modelDoc.m_description
                != "DOC_DESCRIPTION_EDITED"
            || !detailReadback->m_modelDoc.m_modifiedForRecompute
            || detailReadback->m_modelDoc.m_viewStyleFlags != 7u
            || detailReadback->m_identifierColor != 11
            || detailReadback->m_identifierHeight != 1.75
            || detailReadback->m_identifierOffset != 0.25
            || detailReadback->m_identifierPlacement != 2u
            || detailReadback->m_identifierExcludeCharacters != "EXCLUDE_CHARS"
            || detailReadback->m_arrowSymbolColor != 12
            || detailReadback->m_arrowSymbolSize != 0.5
            || detailReadback->m_viewLabelTextStyleHandle != readTextStyle->handle
            || detailReadback->m_viewLabelTextColor != 14
            || detailReadback->m_viewLabelTextHeight != 0.75
            || detailReadback->m_viewLabelAttachment != 2u
            || detailReadback->m_viewLabelOffset != 0.125
            || detailReadback->m_viewLabelAlignment != 1u
            || detailReadback->m_viewLabelPattern != "LABEL_PATTERN_EDITED"
            || detailReadback->m_connectionLineTypeHandle != readLineType->handle
            || detailReadback->m_boundaryLineWeight != 25
            || detailReadback->m_boundaryLineColor != 13
            || detailReadback->m_connectionLineWeight != 25
            || detailReadback->m_connectionLineColor != 15
            || detailReadback->m_borderLineTypeHandle != readLineType->handle
            || detailReadback->m_borderLineWeight != 50
            || detailReadback->m_borderLineColor != 16
            || detailReadback->m_modelEdge != 3u
            || secondaryDetailReadback->m_modelDoc.m_description
                != "DOC_DESCRIPTION_2_EDITED"
            || secondaryDetailReadback->m_modelDoc.m_modelDocClassVersion != 5u
            || !secondaryDetailReadback->m_modelDoc.m_modifiedForRecompute
            || secondaryDetailReadback->m_modelDoc.m_displayName
                != "DOC_DISPLAY_NAME_2_EDITED"
            || secondaryDetailReadback->m_modelDoc.m_viewStyleFlags
                != 0xF000000Du
            || secondaryDetailReadback->m_identifierExcludeCharacters
                != "EXCLUDE_CHARS_2"
            || secondaryDetailReadback->m_viewLabelPattern
                != "SECONDARY_LABEL_PATTERN"
            || secondaryDetailReadback->m_viewLabelTextStyleHandle
                != readTextStyle->handle
            || secondaryDetailReadback->m_viewLabelTextColor != 17
            || secondaryDetailReadback->m_boundaryLineTypeHandle
                != readLineType->handle
            || secondaryDetailReadback->m_identifierPlacement != 3u
            || secondaryDetailReadback->m_modelEdge != 4u
            || secondaryDetailReadback->m_boundaryLineColor != 42
            || secondaryDetailReadback->m_boundaryLineWeight != 37
            || sectionReadback->m_identifierStyleHandle != readTextStyle->handle
            || sectionReadback->m_classVersion != 5u
            || sectionReadback->m_modelDoc.m_modelDocClassVersion != 6u
            || sectionReadback->m_modelDoc.m_description
                != "SECTION_DESCRIPTION_EDITED"
            || !sectionReadback->m_modelDoc.m_modifiedForRecompute
            || sectionReadback->m_modelDoc.m_displayName
                != "SECTION_DISPLAY_NAME_EDITED"
            || sectionReadback->m_modelDoc.m_viewStyleFlags != 13u
            || sectionReadback->m_identifierColor != 21
            || sectionReadback->m_identifierHeight != 0.8
            || sectionReadback->m_identifierExcludeCharacters != "I, O, Q, S"
            || sectionReadback->m_identifierPosition != 4
            || sectionReadback->m_identifierOffset != 0.2
            || sectionReadback->m_arrowStartSymbolHandle != readArrow->handle
            || sectionReadback->m_arrowEndSymbolHandle != readArrow->handle
            || sectionReadback->m_arrowSymbolColor != 22
            || sectionReadback->m_arrowSymbolSize != 0.6
            || sectionReadback->m_arrowSymbolExtensionLength != 0.4
            || sectionReadback->m_arrowPosition != 5
            || sectionReadback->m_planeLineTypeHandle != 0u
            || sectionReadback->m_bendLineTypeHandle != readLineType->handle
            || sectionReadback->m_planeLineWeight != 0
            || sectionReadback->m_planeLineColor != 51
            || sectionReadback->m_bendLineWeight != 45
            || sectionReadback->m_bendLineColor != 52
            || sectionReadback->m_bendLineLength != 0.0
            || sectionReadback->m_endLineOvershoot != 0.0
            || sectionReadback->m_endLineLength != 0.75
            || sectionReadback->m_viewLabelTextStyleHandle != readTextStyle->handle
            || sectionReadback->m_viewLabelTextColor != 34
            || sectionReadback->m_viewLabelTextHeight != 0.0
            || sectionReadback->m_viewLabelAttachment != 0u
            || sectionReadback->m_viewLabelOffset != 0.55
            || sectionReadback->m_viewLabelAlignment != 3u
            || sectionReadback->m_viewLabelPattern != "SECTION_LABEL"
            || sectionReadback->m_hatchColor != 41
            || sectionReadback->m_hatchBackgroundColor != 42
            || sectionReadback->m_hatchPattern != "ANSI32"
            || sectionReadback->m_hatchScale != 3.0
            || sectionReadback->m_hatchTransparency != 0
            || sectionReadback->m_hatchAngles
                != std::vector<double>{0.75, 2.0}
            || !hasRootEntry("ACAD_DETAILVIEWSTYLE", detailDictionary->handle)
            || !hasRootEntry("ACAD_SECTIONVIEWSTYLE", sectionDictionary->handle)
            || !hasRootEntry("CUSTOM_ROOT_METADATA",
                             customRootDictionary->handle)
            || hasRootEntry("ACAD_DETAILVIEWSTYLE", detailReadback->handle)
            || hasRootEntry("ACAD_SECTIONVIEWSTYLE", sectionReadback->handle)) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            const auto targetHandle = [](const auto& target, const auto& end) {
                return target == end ? 0u : target->handle;
            };
            return fail("ModelDocViewStyle replay lost a rooted reference or remapped target: root="
                + rootEntrySummary + " ltype="
                + std::to_string(targetHandle(readLineType,
                                              readback.lineTypes.end()))
                + " text="
                + std::to_string(targetHandle(readTextStyle,
                                              readback.textStyles.end()))
                + " block="
                + std::to_string(targetHandle(readArrow,
                                              readback.blockRecords.end()))
                + " detail=" + std::to_string(
                    detailReadback == nullptr ? 0u : detailReadback->handle)
                + " section=" + std::to_string(
                    sectionReadback == nullptr ? 0u : sectionReadback->handle));
        }
        std::map<std::uint32_t, std::uint32_t> normalizedHandles;
        const auto bindHandle = [&normalizedHandles](
                std::uint32_t source, std::uint32_t emitted) {
            if (source == 0 || emitted == 0)
                return false;
            const auto inserted = normalizedHandles.emplace(source, emitted);
            return inserted.second || inserted.first->second == emitted;
        };
        const bool handlesBound =
            bindHandle(0x10Au, detailDictionary->handle)
            && bindHandle(0x10Bu, sectionDictionary->handle)
            && bindHandle(0x10Cu, customRootDictionary->handle)
            && bindHandle(0x10Du, nestedMetadata->handle)
            && bindHandle(0x105u, detailReadback->handle)
            && bindHandle(0x107u, secondaryDetailReadback->handle)
            && bindHandle(0x106u, sectionReadback->handle)
            && bindHandle(0x201u, readLineType->handle)
            && bindHandle(0x202u, readTextStyle->handle)
            && bindHandle(0x203u, readArrow->handle);
        const auto normalizeHandle = [&normalizedHandles](
                std::uint32_t source, std::uint32_t& emitted) {
            if (source == 0) {
                emitted = 0;
                return true;
            }
            const auto found = normalizedHandles.find(source);
            if (found == normalizedHandles.end())
                return false;
            emitted = found->second;
            return true;
        };
        const auto isHandleGroup = [](int code) {
            return code == 5 || code == 105
                || (code >= 320 && code <= 369)
                || (code >= 390 && code <= 399)
                || code == 480 || code == 481 || code == 1005;
        };
        const auto parseHandleText = [](const std::string& text,
                                        std::uint32_t& handle) {
            if (text.empty())
                return false;
            std::uint64_t parsedHandle = 0;
            const char* begin = text.data();
            const char* end = begin + text.size();
            const auto parsed = std::from_chars(begin, end, parsedHandle, 16);
            if (parsed.ec != std::errc{} || parsed.ptr != end
                || parsedHandle > std::numeric_limits<std::uint32_t>::max())
                return false;
            handle = static_cast<std::uint32_t>(parsedHandle);
            return true;
        };
        const auto variantHandle = [&parseHandleText](
                const DRW_Variant& value, std::uint32_t& handle) {
            if (value.type() == DRW_Variant::STRING)
                return parseHandleText(value.c_str(), handle);
            if (value.type() == DRW_Variant::INTEGER) {
                if (value.i_val() < 0)
                    return false;
                handle = static_cast<std::uint32_t>(value.i_val());
                return true;
            }
            if (value.type() == DRW_Variant::INTEGER64) {
                if (value.i64_val() < 0
                    || static_cast<std::uint64_t>(value.i64_val())
                        > std::numeric_limits<std::uint32_t>::max())
                    return false;
                handle = static_cast<std::uint32_t>(value.i64_val());
                return true;
            }
            return false;
        };
        const auto sameVariant = [](const DRW_Variant& lhs,
                                    const DRW_Variant& rhs) {
            if (lhs.type() != rhs.type())
                return false;
            switch (lhs.type()) {
            case DRW_Variant::STRING:
                return std::string(lhs.c_str()) == rhs.c_str();
            case DRW_Variant::INTEGER:
                return lhs.i_val() == rhs.i_val();
            case DRW_Variant::INTEGER64:
                return lhs.i64_val() == rhs.i64_val();
            case DRW_Variant::DOUBLE:
                return lhs.d_val() == rhs.d_val();
            case DRW_Variant::COORD: {
                const DRW_Coord* left = lhs.coord();
                const DRW_Coord* right = rhs.coord();
                return left != nullptr && right != nullptr
                    && left->x == right->x && left->y == right->y
                    && left->z == right->z;
            }
            case DRW_Variant::BINARY:
                return lhs.binary() != nullptr && rhs.binary() != nullptr
                    && *lhs.binary() == *rhs.binary();
            case DRW_Variant::INVALID:
                return false;
            }
            return false;
        };
        const auto sameRawStyleGroups = [&] (
                const DRW_RawDxfObject& source,
                const DRW_RawDxfObject& emitted) {
            std::uint32_t expectedHandle = 0;
            std::uint32_t expectedOwner = 0;
            if (source.name != emitted.name
                || source.m_version != emitted.m_version
                || source.groups.size() != emitted.groups.size()
                || source.hasRawValues != emitted.hasRawValues
                || !normalizeHandle(source.handle, expectedHandle)
                || expectedHandle != emitted.handle
                || !normalizeHandle(source.parentHandle, expectedOwner)
                || expectedOwner != emitted.parentHandle
                || (source.hasRawValues
                    && (source.rawValues.size() != source.groups.size()
                        || emitted.rawValues.size() != emitted.groups.size())))
                return false;
            for (std::size_t index = 0; index < source.groups.size(); ++index) {
                const DRW_Variant& left = source.groups[index];
                const DRW_Variant& right = emitted.groups[index];
                if (left.code() != right.code()
                    || left.type() != right.type())
                    return false;
                if (isHandleGroup(left.code())) {
                    std::uint32_t sourceReference = 0;
                    std::uint32_t emittedReference = 0;
                    std::uint32_t expectedReference = 0;
                    if (!variantHandle(left, sourceReference)
                        || !variantHandle(right, emittedReference)
                        || !normalizeHandle(sourceReference,
                                            expectedReference)
                        || expectedReference != emittedReference)
                        return false;
                } else if (!sameVariant(left, right)) {
                    return false;
                }
                if (source.hasRawValues) {
                    const std::string& leftRaw = source.rawValues[index];
                    const std::string& rightRaw = emitted.rawValues[index];
                    if (!isHandleGroup(left.code())) {
                        if (leftRaw != rightRaw)
                            return false;
                    } else if (leftRaw.empty() || rightRaw.empty()) {
                        if (leftRaw != rightRaw)
                            return false;
                    } else {
                        std::uint32_t sourceReference = 0;
                        std::uint32_t emittedReference = 0;
                        std::uint32_t expectedReference = 0;
                        if (!parseHandleText(leftRaw, sourceReference)
                            || !parseHandleText(rightRaw, emittedReference)
                            || !normalizeHandle(sourceReference,
                                                expectedReference)
                            || expectedReference != emittedReference)
                            return false;
                    }
                }
            }
            return true;
        };
        const auto rawStyleCollectionMatches = [&] (
                const auto& source, const auto& emitted) {
            if (source.size() != emitted.size())
                return false;
            for (const DRW_RawDxfObject& sourceStyle : source) {
                std::uint32_t expectedHandle = 0;
                if (!normalizeHandle(sourceStyle.handle, expectedHandle))
                    return false;
                const auto emittedStyle = std::find_if(
                    emitted.begin(), emitted.end(),
                    [expectedHandle](const DRW_RawDxfObject& candidate) {
                        return candidate.handle == expectedHandle;
                    });
                if (emittedStyle == emitted.end()
                    || std::count_if(emitted.begin(), emitted.end(),
                        [expectedHandle](const DRW_RawDxfObject& candidate) {
                            return candidate.handle == expectedHandle;
                        }) != 1
                    || !sameRawStyleGroups(sourceStyle, *emittedStyle))
                    return false;
            }
            return true;
        };
        const auto runHatchAngleCardinalityControl = [&](std::size_t desiredCount,
                const std::string& suffix) {
            const std::vector<double> originalAngles =
                data.sectionViewStyles.front().m_hatchAngles;
            if (desiredCount > DRW_SectionViewStyle::kMaxHatchAngles)
                return false;
            std::vector<double> desiredAngles = originalAngles;
            while (desiredAngles.size() < desiredCount)
                desiredAngles.push_back(4.0);
            desiredAngles.resize(desiredCount);

            auto expectedAnglesRaw = expectedSectionRaw;
            if (expectedAnglesRaw.size() != 1u
                || !applyExpectedHatchAngles(expectedAnglesRaw.front(),
                                             desiredAngles))
                return false;
            data.sectionViewStyles.front().m_hatchAngles = desiredAngles;
            const std::filesystem::path cardinalityOutput = directory
                / ("hatch-angle-" + suffix + "-output"
                    + (binary ? "-binary.dxf" : "-ascii.dxf"));
            dx_data cardinalityReadback;
            dx_iface cardinalityReadbackIface;
            const bool cardinalityExported = iface.fileExport(
                cardinalityOutput.string(), DRW::AC1027, binary, &data, true)
                && cardinalityReadbackIface.fileImport(
                    cardinalityOutput.string(), &cardinalityReadback, false);
            const bool cardinalityMatches = cardinalityExported
                && cardinalityReadback.sectionViewStyles.size() == 1u
                && cardinalityReadback.sectionViewStyles.front().m_hatchAngles
                    == desiredAngles
                && cardinalityReadback.hasSingleSuccessfulModelDocViewStyleImport()
                && cardinalityReadback.hasClosedModelDocViewStyleResourceReferences()
                && rawStyleCollectionMatches(expectedAnglesRaw,
                    cardinalityReadback.rawSectionViewStyles)
                && rawStyleCollectionMatches(expectedDetailRaw,
                    cardinalityReadback.rawDetailViewStyles)
                && cardinalityReadback.mBlock->ent.size() == 1u
                && dynamic_cast<const DRW_Point*>(
                    cardinalityReadback.mBlock->ent.front()) != nullptr;
            std::error_code cleanupError;
            std::filesystem::remove(cardinalityOutput, cleanupError);
            data.sectionViewStyles.front().m_hatchAngles = originalAngles;
            return cardinalityMatches;
        };
        const bool hatchAngleGrowthPassed =
            runHatchAngleCardinalityControl(3u, "grow");
        const bool hatchAngleShrinkPassed =
            runHatchAngleCardinalityControl(1u, "shrink");
        const bool hatchAngleEmptyPassed =
            runHatchAngleCardinalityControl(0u, "empty");
        if (!hatchAngleGrowthPassed || !hatchAngleShrinkPassed
            || !hatchAngleEmptyPassed) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail(std::string("SectionViewStyle hatch-angle cardinality roundtrip failed: growth=")
                + std::to_string(hatchAngleGrowthPassed) + " shrink="
                + std::to_string(hatchAngleShrinkPassed) + " empty="
                + std::to_string(hatchAngleEmptyPassed) + " in "
                + (binary ? "Binary DXF" : "ASCII DXF"));
        }
        const auto controlContext = makeModelDocViewStyleControlContext(
            directory, drawing, binary, path, output, replaceModelDocFirst,
            insertExpectedGroup, normalizeHandle, rawStyleCollectionMatches,
            applyExpectedHatchAngles, insertExpectedViewStyleHeaderGroup);
        if (!modelDocViewStyleSparseHandleControls(controlContext))
            return false;
        if (!modelDocViewStyleMissingSectionHandlesControls(controlContext))
            return false;
        if (!modelDocViewStyleMissingGroup1ColorsControls(controlContext))
            return false;
        if (!modelDocViewStyleMissingSectionGroup1ColorsControls(controlContext))
            return false;
        if (!modelDocViewStyleMissingSectionGroup1DoublesControls(controlContext))
            return false;
        if (!modelDocViewStyleMissingSectionPositionsControls(controlContext))
            return false;
        if (!modelDocViewStyleMissingSectionHatchColorsControls(controlContext))
            return false;
        if (!modelDocViewStyleMissingSectionFlagsControls(controlContext))
            return false;
        if (!modelDocViewStyleMissingSectionHatchScaleControls(controlContext))
            return false;
        if (!modelDocViewStyleMissingSectionHatchTransparencyControls(controlContext))
            return false;
        if (!modelDocViewStyleMissingGroup1DoublesControls(controlContext))
            return false;
        if (!modelDocViewStyleMissingGroup4WeightsControls(controlContext))
            return false;
        if (!modelDocViewStyleMissingGroup4HandlesControls(controlContext))
            return false;
        if (!modelDocViewStyleMissingGroup4ColorsControls(controlContext))
            return false;
        if (!modelDocViewStyleMissingDetailHeaderFieldsControls(controlContext))
            return false;
        if (!modelDocViewStyleMissingGroup3DoublesControls(controlContext))
            return false;
        if (!modelDocViewStyleMissingGroup3LongsControls(controlContext))
            return false;

        const auto dictionaryEntriesMatch = [&data, &normalizeHandle](
                std::uint32_t sourceHandle,
                const DRW_Dictionary* emittedDictionary) {
            const auto sourceDictionary = std::find_if(
                data.dictionaries.begin(), data.dictionaries.end(),
                [sourceHandle](const DRW_Dictionary& dictionary) {
                    return dictionary.handle == sourceHandle;
                });
            if (sourceDictionary == data.dictionaries.end()
                || emittedDictionary == nullptr
                || sourceDictionary->m_entries.size()
                    != emittedDictionary->m_entries.size())
                return false;
            for (std::size_t index = 0;
                 index < sourceDictionary->m_entries.size(); ++index) {
                const DRW_Dictionary::Entry& sourceEntry =
                    sourceDictionary->m_entries[index];
                const DRW_Dictionary::Entry& emittedEntry =
                    emittedDictionary->m_entries[index];
                std::uint32_t expectedHandle = 0;
                if (sourceEntry.m_name != emittedEntry.m_name
                    || !normalizeHandle(sourceEntry.m_handle, expectedHandle)
                    || expectedHandle != emittedEntry.m_handle)
                    return false;
            }
            return true;
        };
        if (!handlesBound
            || !dictionaryEntriesMatch(0x10Au, detailDictionary)
            || !dictionaryEntriesMatch(0x10Bu, sectionDictionary)
            || !dictionaryEntriesMatch(0x10Cu, customRootDictionary)
            || !dictionaryEntriesMatch(0x10Du, nestedMetadata)
            || !rawStyleCollectionMatches(expectedDetailRaw,
                                          readback.rawDetailViewStyles)
            || !rawStyleCollectionMatches(expectedSectionRaw,
                                          readback.rawSectionViewStyles)) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("ModelDocViewStyle output changed dictionary names or the ordered raw group stream");
        }
        const std::string reordered = reorderModelDocStylesBeforeDictionaries(drawing);
        if (reordered.empty()
            || !runModelDocViewStyleNameGraphControl(directory, binary,
                "styles-before-dictionaries", reordered, "Detail Primary",
                "Detail Secondary", "Section Standard", true)) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("view-style names did not resolve when styles preceded their dictionaries or survive readback");
        }

        std::string renamed = drawing;
        if (!replaceModelDocFirst(renamed, "3\nDetail Primary\n350\n105\n",
                          "3\nDetail Primary Renamed\n350\n105\n")
            || !runModelDocViewStyleNameGraphControl(directory, binary,
                "renamed-child-key", renamed, "Detail Primary Renamed",
                "Detail Secondary", "Section Standard", false)) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("typed view-style name did not follow a renamed dictionary entry key");
        }

        std::string lowercaseRoot = drawing;
        if (!replaceModelDocFirst(lowercaseRoot,
                          "3\nACAD_DETAILVIEWSTYLE\n350\n10A\n",
                          "3\nacad_detailviewstyle\n350\n10A\n")
            || !runModelDocViewStyleNameGraphControl(directory, binary,
                "case-insensitive-root-key", lowercaseRoot,
                "Detail Primary", "Detail Secondary", "Section Standard",
                false)) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("fixed ASCII view-style root key comparison was not case-insensitive");
        }

        std::string missingRootKey = drawing;
        if (!replaceModelDocFirst(missingRootKey,
                          "3\nACAD_DETAILVIEWSTYLE\n350\n10A\n", "")
            || !runModelDocViewStyleNameGraphControl(directory, binary,
                "missing-root-key", missingRootKey, "", "",
                "Section Standard", false)) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("missing view-style root key produced a guessed typed name");
        }

        std::string duplicateRootKey = drawing;
        if (!replaceModelDocFirst(duplicateRootKey,
                          "3\nACAD_DETAILVIEWSTYLE\n350\n10A\n",
                          "3\nACAD_DETAILVIEWSTYLE\n350\n10A\n"
                          "3\nacad_detailviewstyle\n350\n10A\n")
            || !runModelDocViewStyleNameGraphControl(directory, binary,
                "duplicate-root-key", duplicateRootKey, "", "",
                "Section Standard", false)) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("duplicate case-insensitive view-style root key was not treated as ambiguous");
        }

        std::string missingChildEntry = drawing;
        if (!replaceModelDocFirst(missingChildEntry,
                          "3\nDetail Secondary\n350\n107\n", "")
            || !runModelDocViewStyleNameGraphControl(directory, binary,
                "missing-child-entry", missingChildEntry, "Detail Primary",
                "", "Section Standard", false)) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("missing view-style child entry produced a guessed typed name");
        }

        std::string duplicateTarget = drawing;
        if (!replaceModelDocFirst(duplicateTarget,
                          "3\nDetail Primary\n350\n105\n",
                          "3\nDetail Primary\n350\n105\n"
                          "3\nDetail Alias\n350\n105\n")
            || !runModelDocViewStyleNameGraphControl(directory, binary,
                "duplicate-style-target", duplicateTarget, "",
                "Detail Secondary", "Section Standard", false)) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("multiple child keys for one style handle were not treated as ambiguous");
        }

        std::string duplicateName = drawing;
        if (!replaceModelDocFirst(duplicateName,
                          "3\nDetail Primary\n350\n105\n",
                          "3\nDetail Primary\n350\n105\n"
                          "3\ndetail primary\n350\n107\n")
            || !runModelDocViewStyleNameGraphControl(directory, binary,
                "duplicate-case-insensitive-child-key", duplicateName,
                "", "", "Section Standard", false)) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("case-insensitive duplicate child keys were not treated as ambiguous");
        }

        std::string wrongChildOwner = drawing;
        if (!replaceModelDocFirst(wrongChildOwner,
                          "0\nDICTIONARY\n5\n10A\n330\nC\n",
                          "0\nDICTIONARY\n5\n10A\n330\n2FF\n")
            || !runModelDocViewStyleNameGraphControl(directory, binary,
                "wrong-child-owner", wrongChildOwner, "", "",
                "Section Standard", false)) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("wrong-owned style dictionary produced typed names");
        }

        std::string missingChildDictionary = drawing;
        const std::size_t detailDictionaryStart = missingChildDictionary.find(
            "0\nDICTIONARY\n5\n10A\n");
        const std::size_t sectionDictionaryStart =
            missingChildDictionary.find(
                "0\nDICTIONARY\n5\n10B\n", detailDictionaryStart);
        if (detailDictionaryStart == std::string::npos
            || sectionDictionaryStart == std::string::npos) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("generated child dictionaries could not be isolated for the missing-dictionary control");
        }
        missingChildDictionary.erase(
            detailDictionaryStart,
            sectionDictionaryStart - detailDictionaryStart);
        if (!runModelDocViewStyleNameGraphControl(directory, binary,
                "missing-child-dictionary", missingChildDictionary, "", "",
                "Section Standard", false)) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("missing child dictionary did not flush pending names as unresolved at OBJECTS end");
        }

        std::string sharedChildDictionary = drawing;
        if (!replaceModelDocFirst(sharedChildDictionary,
                          "3\nACAD_SECTIONVIEWSTYLE\n350\n10B\n",
                          "3\nACAD_SECTIONVIEWSTYLE\n350\n10A\n")
            || !runModelDocViewStyleNameGraphControl(directory, binary,
                "shared-child-dictionary", sharedChildDictionary, "", "",
                "", false)) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("one child dictionary referenced by both style families was not rejected as ambiguous");
        }
        return runModelDocViewStyleTypedWriterControls(directory, drawing,
            binary, path, output, data, iface, rawStyleCollectionMatches);
}
}
