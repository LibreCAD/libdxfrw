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
template <typename Context>
bool modelDocViewStyleMissingSectionPositionsControls(Context& context) {
    const auto& directory = context.directory;
    const auto& drawing = context.drawing;
    const bool binary = context.binary;
    const auto& path = context.inputPath;
    const auto& output = context.outputPath;
    const auto& insertExpectedGroup = context.insertExpectedGroup;
    const auto& rawStyleCollectionMatches = context.rawStyleCollectionMatches;
        std::string missingSectionPositionsDrawing = drawing;
        if (!replaceModelDocFirst(missingSectionPositionsDrawing,
                "90\n4\n90\n5\n", "")) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("could not create the missing SectionViewStyle group-1 position control");
        }
        const std::filesystem::path missingSectionPositionsPath = directory
            / (binary ? "missing-section-style-positions-binary.dxf"
                      : "missing-section-style-positions-ascii.dxf");
        const std::filesystem::path insertedSectionPositionsPath = directory
            / (binary ? "inserted-section-style-positions-binary.dxf"
                      : "inserted-section-style-positions-ascii.dxf");
        bool missingSectionPositionsWritten = false;
        if (binary) {
            missingSectionPositionsWritten = writeBinaryDxfControl(
                missingSectionPositionsPath.string(),
                missingSectionPositionsDrawing);
        } else {
            std::ofstream missingSectionPositionsFile(
                missingSectionPositionsPath, std::ios::binary);
            missingSectionPositionsWritten = missingSectionPositionsFile
                && static_cast<bool>(missingSectionPositionsFile
                    << missingSectionPositionsDrawing);
        }
        dx_data missingSectionPositionsData;
        dx_iface missingSectionPositionsIface;
        const bool missingSectionPositionsImported =
            missingSectionPositionsWritten
            && missingSectionPositionsIface.fileImport(
                missingSectionPositionsPath.string(),
                &missingSectionPositionsData, false)
            && missingSectionPositionsData.sectionViewStyles.size() == 1u
            && missingSectionPositionsData.sectionViewStyles.front()
                .m_identifierPosition == 0
            && missingSectionPositionsData.sectionViewStyles.front()
                .m_arrowPosition == 0
            && missingSectionPositionsData.rawSectionViewStyles.size() == 1u;
        if (missingSectionPositionsImported)
            missingSectionPositionsData.sectionViewStyles.front()
                .m_arrowPosition = 3;
        auto expectedMissingSectionPositionRaw =
            missingSectionPositionsData.rawSectionViewStyles;
        const auto expectedMissingSectionPositionDetailRaw =
            missingSectionPositionsData.rawDetailViewStyles;
        const bool missingSectionPositionsRepresentable =
            missingSectionPositionsImported
            && missingSectionPositionsData.hasSingleSuccessfulModelDocViewStyleImport()
            && missingSectionPositionsData.hasClosedModelDocViewStyleResourceReferences()
            && insertExpectedGroup(expectedMissingSectionPositionRaw.front(),
                "AcDbSectionViewStyle", 1,
                DRW_Variant(90, static_cast<std::int32_t>(0)), "0")
            && insertExpectedGroup(expectedMissingSectionPositionRaw.front(),
                "AcDbSectionViewStyle", 1,
                DRW_Variant(90, static_cast<std::int32_t>(3)), "3");
        dx_data insertedSectionPositionsReadback;
        dx_iface insertedSectionPositionsReadbackIface;
        const bool missingSectionPositionsExported =
            missingSectionPositionsRepresentable
            && missingSectionPositionsIface.fileExport(
                insertedSectionPositionsPath.string(), DRW::AC1027, binary,
                &missingSectionPositionsData, true)
            && insertedSectionPositionsReadbackIface.fileImport(
                insertedSectionPositionsPath.string(),
                &insertedSectionPositionsReadback, false);
        const bool missingSectionPositionsReadbackMatches =
            missingSectionPositionsExported
            && insertedSectionPositionsReadback.sectionViewStyles.size() == 1u
            && insertedSectionPositionsReadback.sectionViewStyles.front()
                .m_identifierPosition == 0
            && insertedSectionPositionsReadback.sectionViewStyles.front()
                .m_arrowPosition == 3
            && insertedSectionPositionsReadback.hasSingleSuccessfulModelDocViewStyleImport()
            && insertedSectionPositionsReadback.hasClosedModelDocViewStyleResourceReferences()
            && rawStyleCollectionMatches(expectedMissingSectionPositionRaw,
                insertedSectionPositionsReadback.rawSectionViewStyles)
            && rawStyleCollectionMatches(expectedMissingSectionPositionDetailRaw,
                insertedSectionPositionsReadback.rawDetailViewStyles)
            && insertedSectionPositionsReadback.mBlock->ent.size() == 1u
            && dynamic_cast<const DRW_Point*>(
                insertedSectionPositionsReadback.mBlock->ent.front()) != nullptr;
        std::error_code missingSectionPositionsCleanupError;
        std::filesystem::remove(missingSectionPositionsPath,
                                missingSectionPositionsCleanupError);
        std::filesystem::remove(insertedSectionPositionsPath,
                                missingSectionPositionsCleanupError);
        if (!missingSectionPositionsReadbackMatches) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail(std::string("missing SectionViewStyle group-1 positions did not insert the default identifier slot before the edited arrow position in ")
                + (binary ? "Binary DXF" : "ASCII DXF"));
        }
    return true;
}

template <typename Context>
bool modelDocViewStyleMissingSectionHatchColorsControls(Context& context) {
    const auto& directory = context.directory;
    const auto& drawing = context.drawing;
    const bool binary = context.binary;
    const auto& path = context.inputPath;
    const auto& output = context.outputPath;
    const auto& insertExpectedGroup = context.insertExpectedGroup;
    const auto& rawStyleCollectionMatches = context.rawStyleCollectionMatches;
        std::string missingSectionHatchColorsDrawing = drawing;
        if (!replaceModelDocFirst(missingSectionHatchColorsDrawing,
                "71\n4\n62\n41\n62\n42\n300\nANSI31",
                "71\n4\n300\nANSI31")) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("could not create the missing SectionViewStyle group-4 color control");
        }
        const std::filesystem::path missingSectionHatchColorsPath = directory
            / (binary ? "missing-section-style-hatch-colors-binary.dxf"
                      : "missing-section-style-hatch-colors-ascii.dxf");
        const std::filesystem::path insertedSectionHatchColorsPath = directory
            / (binary ? "inserted-section-style-hatch-colors-binary.dxf"
                      : "inserted-section-style-hatch-colors-ascii.dxf");
        bool missingSectionHatchColorsWritten = false;
        if (binary) {
            missingSectionHatchColorsWritten = writeBinaryDxfControl(
                missingSectionHatchColorsPath.string(),
                missingSectionHatchColorsDrawing);
        } else {
            std::ofstream missingSectionHatchColorsFile(
                missingSectionHatchColorsPath, std::ios::binary);
            missingSectionHatchColorsWritten = missingSectionHatchColorsFile
                && static_cast<bool>(missingSectionHatchColorsFile
                    << missingSectionHatchColorsDrawing);
        }
        dx_data missingSectionHatchColorsData;
        dx_iface missingSectionHatchColorsIface;
        const bool missingSectionHatchColorsImported =
            missingSectionHatchColorsWritten
            && missingSectionHatchColorsIface.fileImport(
                missingSectionHatchColorsPath.string(),
                &missingSectionHatchColorsData, false)
            && missingSectionHatchColorsData.sectionViewStyles.size() == 1u
            && missingSectionHatchColorsData.sectionViewStyles.front()
                .m_hatchColor == 256
            && missingSectionHatchColorsData.sectionViewStyles.front()
                .m_hatchBackgroundColor == 257
            && missingSectionHatchColorsData.rawSectionViewStyles.size() == 1u;
        if (missingSectionHatchColorsImported) {
            missingSectionHatchColorsData.sectionViewStyles.front().m_hatchColor = 43;
            missingSectionHatchColorsData.sectionViewStyles.front()
                .m_hatchBackgroundColor = 44;
        }
        auto expectedMissingSectionHatchColorRaw =
            missingSectionHatchColorsData.rawSectionViewStyles;
        const auto expectedMissingSectionHatchColorDetailRaw =
            missingSectionHatchColorsData.rawDetailViewStyles;
        const bool missingSectionHatchColorsRepresentable =
            missingSectionHatchColorsImported
            && missingSectionHatchColorsData.hasSingleSuccessfulModelDocViewStyleImport()
            && missingSectionHatchColorsData.hasClosedModelDocViewStyleResourceReferences()
            && insertExpectedGroup(expectedMissingSectionHatchColorRaw.front(),
                "AcDbSectionViewStyle", 4,
                DRW_Variant(62, static_cast<std::int32_t>(43)), "43")
            && insertExpectedGroup(expectedMissingSectionHatchColorRaw.front(),
                "AcDbSectionViewStyle", 4,
                DRW_Variant(62, static_cast<std::int32_t>(44)), "44");
        dx_data insertedSectionHatchColorsReadback;
        dx_iface insertedSectionHatchColorsReadbackIface;
        const bool missingSectionHatchColorsExported =
            missingSectionHatchColorsRepresentable
            && missingSectionHatchColorsIface.fileExport(
                insertedSectionHatchColorsPath.string(), DRW::AC1027, binary,
                &missingSectionHatchColorsData, true)
            && insertedSectionHatchColorsReadbackIface.fileImport(
                insertedSectionHatchColorsPath.string(),
                &insertedSectionHatchColorsReadback, false);
        const bool missingSectionHatchColorsReadbackMatches =
            missingSectionHatchColorsExported
            && insertedSectionHatchColorsReadback.sectionViewStyles.size() == 1u
            && insertedSectionHatchColorsReadback.sectionViewStyles.front()
                .m_hatchColor == 43
            && insertedSectionHatchColorsReadback.sectionViewStyles.front()
                .m_hatchBackgroundColor == 44
            && insertedSectionHatchColorsReadback.hasSingleSuccessfulModelDocViewStyleImport()
            && insertedSectionHatchColorsReadback.hasClosedModelDocViewStyleResourceReferences()
            && rawStyleCollectionMatches(expectedMissingSectionHatchColorRaw,
                insertedSectionHatchColorsReadback.rawSectionViewStyles)
            && rawStyleCollectionMatches(expectedMissingSectionHatchColorDetailRaw,
                insertedSectionHatchColorsReadback.rawDetailViewStyles)
            && insertedSectionHatchColorsReadback.mBlock->ent.size() == 1u
            && dynamic_cast<const DRW_Point*>(
                insertedSectionHatchColorsReadback.mBlock->ent.front()) != nullptr;
        std::error_code missingSectionHatchColorsCleanupError;
        std::filesystem::remove(missingSectionHatchColorsPath,
                                missingSectionHatchColorsCleanupError);
        std::filesystem::remove(insertedSectionHatchColorsPath,
                                missingSectionHatchColorsCleanupError);
        if (!missingSectionHatchColorsReadbackMatches) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail(std::string("missing SectionViewStyle group-4 hatch colors did not insert both color slots in ")
                + (binary ? "Binary DXF" : "ASCII DXF"));
        }
    return true;
}

template <typename Context>
bool modelDocViewStyleMissingSectionFlagsControls(Context& context) {
    const auto& directory = context.directory;
    const auto& drawing = context.drawing;
    const bool binary = context.binary;
    const auto& path = context.inputPath;
    const auto& output = context.outputPath;
    const auto& insertExpectedGroup = context.insertExpectedGroup;
    const auto& rawStyleCollectionMatches = context.rawStyleCollectionMatches;
        std::string missingSectionFlagsDrawing = drawing;
        if (!replaceModelDocFirst(missingSectionFlagsDrawing,
                "290\n1\n290\n0\n90\n2\n",
                "90\n2\n")) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("could not create the missing SectionViewStyle group-4 Boolean control");
        }
        const std::filesystem::path missingSectionFlagsPath = directory
            / (binary ? "missing-section-style-flags-binary.dxf"
                      : "missing-section-style-flags-ascii.dxf");
        const std::filesystem::path insertedSectionFlagsPath = directory
            / (binary ? "inserted-section-style-flags-binary.dxf"
                      : "inserted-section-style-flags-ascii.dxf");
        bool missingSectionFlagsWritten = false;
        if (binary) {
            missingSectionFlagsWritten = writeBinaryDxfControl(
                missingSectionFlagsPath.string(), missingSectionFlagsDrawing);
        } else {
            std::ofstream missingSectionFlagsFile(
                missingSectionFlagsPath, std::ios::binary);
            missingSectionFlagsWritten = missingSectionFlagsFile
                && static_cast<bool>(missingSectionFlagsFile
                    << missingSectionFlagsDrawing);
        }
        dx_data missingSectionFlagsData;
        dx_iface missingSectionFlagsIface;
        const bool missingSectionFlagsImported = missingSectionFlagsWritten
            && missingSectionFlagsIface.fileImport(
                missingSectionFlagsPath.string(), &missingSectionFlagsData,
                false)
            && missingSectionFlagsData.sectionViewStyles.size() == 1u
            && !missingSectionFlagsData.sectionViewStyles.front().m_unknownB1
            && !missingSectionFlagsData.sectionViewStyles.front().m_unknownB2
            && missingSectionFlagsData.rawSectionViewStyles.size() == 1u;
        if (missingSectionFlagsImported)
            missingSectionFlagsData.sectionViewStyles.front().m_unknownB2 = true;
        auto expectedMissingSectionFlagsRaw =
            missingSectionFlagsData.rawSectionViewStyles;
        const auto expectedMissingSectionFlagsDetailRaw =
            missingSectionFlagsData.rawDetailViewStyles;
        const bool missingSectionFlagsRepresentable = missingSectionFlagsImported
            && missingSectionFlagsData.hasSingleSuccessfulModelDocViewStyleImport()
            && missingSectionFlagsData.hasClosedModelDocViewStyleResourceReferences()
            && insertExpectedGroup(expectedMissingSectionFlagsRaw.front(),
                "AcDbSectionViewStyle", 4,
                DRW_Variant(290, static_cast<std::int32_t>(0)), "0")
            && insertExpectedGroup(expectedMissingSectionFlagsRaw.front(),
                "AcDbSectionViewStyle", 4,
                DRW_Variant(290, static_cast<std::int32_t>(1)), "1");
        dx_data insertedSectionFlagsReadback;
        dx_iface insertedSectionFlagsReadbackIface;
        const bool missingSectionFlagsExported = missingSectionFlagsRepresentable
            && missingSectionFlagsIface.fileExport(
                insertedSectionFlagsPath.string(), DRW::AC1027, binary,
                &missingSectionFlagsData, true)
            && insertedSectionFlagsReadbackIface.fileImport(
                insertedSectionFlagsPath.string(),
                &insertedSectionFlagsReadback, false);
        const bool missingSectionFlagsReadbackMatches = missingSectionFlagsExported
            && insertedSectionFlagsReadback.sectionViewStyles.size() == 1u
            && !insertedSectionFlagsReadback.sectionViewStyles.front().m_unknownB1
            && insertedSectionFlagsReadback.sectionViewStyles.front().m_unknownB2
            && insertedSectionFlagsReadback.hasSingleSuccessfulModelDocViewStyleImport()
            && insertedSectionFlagsReadback.hasClosedModelDocViewStyleResourceReferences()
            && rawStyleCollectionMatches(expectedMissingSectionFlagsRaw,
                insertedSectionFlagsReadback.rawSectionViewStyles)
            && rawStyleCollectionMatches(expectedMissingSectionFlagsDetailRaw,
                insertedSectionFlagsReadback.rawDetailViewStyles)
            && insertedSectionFlagsReadback.mBlock->ent.size() == 1u
            && dynamic_cast<const DRW_Point*>(
                insertedSectionFlagsReadback.mBlock->ent.front()) != nullptr;
        std::error_code missingSectionFlagsCleanupError;
        std::filesystem::remove(missingSectionFlagsPath,
                                missingSectionFlagsCleanupError);
        std::filesystem::remove(insertedSectionFlagsPath,
                                missingSectionFlagsCleanupError);
        if (!missingSectionFlagsReadbackMatches) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail(std::string("missing SectionViewStyle group-4 Boolean values did not insert the default first occurrence before the edited second value in ")
                + (binary ? "Binary DXF" : "ASCII DXF"));
        }
    return true;
}

template <typename Context>
bool modelDocViewStyleMissingSectionHatchScaleControls(Context& context) {
    const auto& directory = context.directory;
    const auto& drawing = context.drawing;
    const bool binary = context.binary;
    const auto& path = context.inputPath;
    const auto& output = context.outputPath;
    const auto& rawStyleCollectionMatches = context.rawStyleCollectionMatches;
    const auto& applyExpectedHatchAngles = context.applyExpectedHatchAngles;
        std::string missingSectionHatchScaleDrawing = drawing;
        if (!replaceModelDocFirst(missingSectionHatchScaleDrawing,
                "40\n2.5\n90\n0\n290\n1\n290\n0\n90\n2\n40\n0.75\n40\n1.25\n",
                "90\n0\n290\n1\n290\n0\n90\n0\n")) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("could not create the missing zero-angle SectionViewStyle hatch-scale control");
        }
        const std::filesystem::path missingSectionHatchScalePath = directory
            / (binary ? "missing-section-style-hatch-scale-binary.dxf"
                      : "missing-section-style-hatch-scale-ascii.dxf");
        const std::filesystem::path insertedSectionHatchScalePath = directory
            / (binary ? "inserted-section-style-hatch-scale-binary.dxf"
                      : "inserted-section-style-hatch-scale-ascii.dxf");
        bool missingSectionHatchScaleWritten = false;
        if (binary) {
            missingSectionHatchScaleWritten = writeBinaryDxfControl(
                missingSectionHatchScalePath.string(),
                missingSectionHatchScaleDrawing);
        } else {
            std::ofstream missingSectionHatchScaleFile(
                missingSectionHatchScalePath, std::ios::binary);
            missingSectionHatchScaleWritten = missingSectionHatchScaleFile
                && static_cast<bool>(missingSectionHatchScaleFile
                    << missingSectionHatchScaleDrawing);
        }
        dx_data missingSectionHatchScaleData;
        dx_iface missingSectionHatchScaleIface;
        const bool missingSectionHatchScaleImported =
            missingSectionHatchScaleWritten
            && missingSectionHatchScaleIface.fileImport(
                missingSectionHatchScalePath.string(),
                &missingSectionHatchScaleData, false)
            && missingSectionHatchScaleData.sectionViewStyles.size() == 1u
            && missingSectionHatchScaleData.sectionViewStyles.front()
                .m_hatchScale == 1.0
            && missingSectionHatchScaleData.sectionViewStyles.front()
                .m_hatchAngles.empty()
            && missingSectionHatchScaleData.rawSectionViewStyles.size() == 1u;
        if (missingSectionHatchScaleImported)
            missingSectionHatchScaleData.sectionViewStyles.front().m_hatchScale = 3.5;
        auto expectedMissingSectionHatchScaleRaw =
            missingSectionHatchScaleData.rawSectionViewStyles;
        const auto expectedMissingSectionHatchScaleDetailRaw =
            missingSectionHatchScaleData.rawDetailViewStyles;
        const auto insertExpectedSectionHatchScale = [](
                DRW_RawDxfObject& object, double value,
                const std::string& lexeme) {
            std::string subclass;
            int currentGroup = -1;
            bool sawGroup4 = false;
            std::size_t insertAt = object.groups.size();
            for (std::size_t index = 0; index < object.groups.size(); ++index) {
                const DRW_Variant& group = object.groups[index];
                if (group.code() == 100
                    && group.type() == DRW_Variant::STRING
                    && group.c_str() != nullptr) {
                    if (!subclass.empty()
                        && subclass == "AcDbSectionViewStyle")
                        break;
                    subclass = group.c_str();
                    currentGroup = -1;
                    continue;
                }
                if (subclass != "AcDbSectionViewStyle")
                    continue;
                if (group.code() == 71) {
                    if (group.type() != DRW_Variant::INTEGER)
                        return false;
                    currentGroup = group.i_val();
                    sawGroup4 = sawGroup4 || currentGroup == 4;
                    continue;
                }
                if (currentGroup == 4
                    && (group.code() == 40 || group.code() == 90
                        || group.code() == 290)) {
                    insertAt = index;
                    break;
                }
            }
            if (!sawGroup4 || (object.hasRawValues
                && object.rawValues.size() != object.groups.size()))
                return false;
            const bool hasAsciiLexemes = object.hasRawValues
                && std::any_of(
                object.rawValues.begin(), object.rawValues.end(),
                [](const std::string& rawValue) { return !rawValue.empty(); });
            object.groups.insert(object.groups.begin()
                    + static_cast<std::ptrdiff_t>(insertAt),
                DRW_Variant(40, value));
            if (object.hasRawValues) {
                object.rawValues.insert(object.rawValues.begin()
                        + static_cast<std::ptrdiff_t>(insertAt),
                    hasAsciiLexemes ? lexeme : std::string());
                if (object.rawValues.size() != object.groups.size())
                    return false;
            }
            return true;
        };
        const bool missingSectionHatchScaleRepresentable =
            missingSectionHatchScaleImported
            && missingSectionHatchScaleData.hasSingleSuccessfulModelDocViewStyleImport()
            && missingSectionHatchScaleData.hasClosedModelDocViewStyleResourceReferences()
            && insertExpectedSectionHatchScale(
                expectedMissingSectionHatchScaleRaw.front(), 3.5, "3.5");
        dx_data insertedSectionHatchScaleReadback;
        dx_iface insertedSectionHatchScaleReadbackIface;
        const bool missingSectionHatchScaleExported =
            missingSectionHatchScaleRepresentable
            && missingSectionHatchScaleIface.fileExport(
                insertedSectionHatchScalePath.string(), DRW::AC1027, binary,
                &missingSectionHatchScaleData, true)
            && insertedSectionHatchScaleReadbackIface.fileImport(
                insertedSectionHatchScalePath.string(),
                &insertedSectionHatchScaleReadback, false);
        const bool missingSectionHatchScaleReadbackMatches =
            missingSectionHatchScaleExported
            && insertedSectionHatchScaleReadback.sectionViewStyles.size() == 1u
            && insertedSectionHatchScaleReadback.sectionViewStyles.front()
                .m_hatchScale == 3.5
            && insertedSectionHatchScaleReadback.sectionViewStyles.front()
                .m_hatchAngles.empty()
            && insertedSectionHatchScaleReadback.hasSingleSuccessfulModelDocViewStyleImport()
            && insertedSectionHatchScaleReadback.hasClosedModelDocViewStyleResourceReferences()
            && rawStyleCollectionMatches(expectedMissingSectionHatchScaleRaw,
                insertedSectionHatchScaleReadback.rawSectionViewStyles)
            && rawStyleCollectionMatches(expectedMissingSectionHatchScaleDetailRaw,
                insertedSectionHatchScaleReadback.rawDetailViewStyles)
            && insertedSectionHatchScaleReadback.mBlock->ent.size() == 1u
            && dynamic_cast<const DRW_Point*>(
                insertedSectionHatchScaleReadback.mBlock->ent.front()) != nullptr;
        const std::filesystem::path insertedSectionHatchScaleAnglePath = directory
            / (binary ? "inserted-section-style-hatch-scale-angle-binary.dxf"
                      : "inserted-section-style-hatch-scale-angle-ascii.dxf");
        auto expectedSectionHatchScaleAngleRaw =
            expectedMissingSectionHatchScaleRaw;
        const std::vector<double> oneSectionHatchAngle{0.5};
        missingSectionHatchScaleData.sectionViewStyles.front().m_hatchAngles =
            oneSectionHatchAngle;
        const bool missingScaleAngleRepresentable =
            missingSectionHatchScaleImported
            && applyExpectedHatchAngles(
                expectedSectionHatchScaleAngleRaw.front(),
                oneSectionHatchAngle);
        dx_data insertedSectionHatchScaleAngleReadback;
        dx_iface insertedSectionHatchScaleAngleReadbackIface;
        const bool missingScaleAngleExported = missingScaleAngleRepresentable
            && missingSectionHatchScaleIface.fileExport(
                insertedSectionHatchScaleAnglePath.string(), DRW::AC1027,
                binary, &missingSectionHatchScaleData, true)
            && insertedSectionHatchScaleAngleReadbackIface.fileImport(
                insertedSectionHatchScaleAnglePath.string(),
                &insertedSectionHatchScaleAngleReadback, false);
        const bool missingScaleAngleReadbackMatches = missingScaleAngleExported
            && insertedSectionHatchScaleAngleReadback.sectionViewStyles.size() == 1u
            && insertedSectionHatchScaleAngleReadback.sectionViewStyles.front()
                .m_hatchScale == 3.5
            && insertedSectionHatchScaleAngleReadback.sectionViewStyles.front()
                .m_hatchAngles == oneSectionHatchAngle
            && insertedSectionHatchScaleAngleReadback.hasSingleSuccessfulModelDocViewStyleImport()
            && insertedSectionHatchScaleAngleReadback.hasClosedModelDocViewStyleResourceReferences()
            && rawStyleCollectionMatches(expectedSectionHatchScaleAngleRaw,
                insertedSectionHatchScaleAngleReadback.rawSectionViewStyles)
            && rawStyleCollectionMatches(expectedMissingSectionHatchScaleDetailRaw,
                insertedSectionHatchScaleAngleReadback.rawDetailViewStyles)
            && insertedSectionHatchScaleAngleReadback.mBlock->ent.size() == 1u
            && dynamic_cast<const DRW_Point*>(
                insertedSectionHatchScaleAngleReadback.mBlock->ent.front()) != nullptr;
        std::error_code missingSectionHatchScaleCleanupError;
        std::filesystem::remove(missingSectionHatchScalePath,
                                missingSectionHatchScaleCleanupError);
        std::filesystem::remove(insertedSectionHatchScalePath,
                                missingSectionHatchScaleCleanupError);
        std::filesystem::remove(insertedSectionHatchScaleAnglePath,
                                missingSectionHatchScaleCleanupError);
        if (!missingSectionHatchScaleReadbackMatches
            || !missingScaleAngleReadbackMatches) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail(std::string("missing SectionViewStyle hatch scale/angle insertion failed (zero-angle=")
                + std::to_string(missingSectionHatchScaleReadbackMatches)
                + " appended-angle=" + std::to_string(missingScaleAngleReadbackMatches)
                + ") in " + (binary ? "Binary DXF" : "ASCII DXF"));
        }
    return true;
}

template <typename Context>
bool modelDocViewStyleMissingSectionHatchTransparencyControls(Context& context) {
    const auto& directory = context.directory;
    const auto& drawing = context.drawing;
    const bool binary = context.binary;
    const auto& path = context.inputPath;
    const auto& output = context.outputPath;
    const auto& insertExpectedGroup = context.insertExpectedGroup;
    const auto& rawStyleCollectionMatches = context.rawStyleCollectionMatches;
        std::string missingSectionHatchTransparencyDrawing = drawing;
        if (!replaceModelDocFirst(missingSectionHatchTransparencyDrawing,
                "40\n2.5\n90\n0\n290\n1\n290\n0\n90\n2\n40\n0.75\n40\n1.25\n",
                "40\n2.5\n290\n1\n290\n0\n")) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("could not create the missing zero-angle SectionViewStyle hatch-transparency control");
        }
        const std::filesystem::path missingSectionHatchTransparencyPath = directory
            / (binary ? "missing-section-style-hatch-transparency-binary.dxf"
                      : "missing-section-style-hatch-transparency-ascii.dxf");
        const std::filesystem::path insertedSectionHatchTransparencyPath = directory
            / (binary ? "inserted-section-style-hatch-transparency-binary.dxf"
                      : "inserted-section-style-hatch-transparency-ascii.dxf");
        bool missingSectionHatchTransparencyWritten = false;
        if (binary) {
            missingSectionHatchTransparencyWritten = writeBinaryDxfControl(
                missingSectionHatchTransparencyPath.string(),
                missingSectionHatchTransparencyDrawing);
        } else {
            std::ofstream missingSectionHatchTransparencyFile(
                missingSectionHatchTransparencyPath, std::ios::binary);
            missingSectionHatchTransparencyWritten =
                missingSectionHatchTransparencyFile
                && static_cast<bool>(missingSectionHatchTransparencyFile
                    << missingSectionHatchTransparencyDrawing);
        }
        dx_data missingSectionHatchTransparencyData;
        dx_iface missingSectionHatchTransparencyIface;
        const bool missingSectionHatchTransparencyImported =
            missingSectionHatchTransparencyWritten
            && missingSectionHatchTransparencyIface.fileImport(
                missingSectionHatchTransparencyPath.string(),
                &missingSectionHatchTransparencyData, false)
            && missingSectionHatchTransparencyData.sectionViewStyles.size() == 1u
            && missingSectionHatchTransparencyData.sectionViewStyles.front()
                .m_hatchTransparency == 0
            && missingSectionHatchTransparencyData.sectionViewStyles.front()
                .m_hatchAngles.empty()
            && missingSectionHatchTransparencyData.rawSectionViewStyles.size() == 1u;
        if (missingSectionHatchTransparencyImported)
            missingSectionHatchTransparencyData.sectionViewStyles.front()
                .m_hatchTransparency = 13;
        auto expectedMissingSectionHatchTransparencyRaw =
            missingSectionHatchTransparencyData.rawSectionViewStyles;
        const auto expectedMissingSectionHatchTransparencyDetailRaw =
            missingSectionHatchTransparencyData.rawDetailViewStyles;
        const bool missingSectionHatchTransparencyRepresentable =
            missingSectionHatchTransparencyImported
            && missingSectionHatchTransparencyData
                .hasSingleSuccessfulModelDocViewStyleImport()
            && missingSectionHatchTransparencyData
                .hasClosedModelDocViewStyleResourceReferences()
            && insertExpectedGroup(
                expectedMissingSectionHatchTransparencyRaw.front(),
                "AcDbSectionViewStyle", 4,
                DRW_Variant(90, static_cast<std::int32_t>(13)), "13");
        dx_data insertedSectionHatchTransparencyReadback;
        dx_iface insertedSectionHatchTransparencyReadbackIface;
        const bool missingSectionHatchTransparencyExported =
            missingSectionHatchTransparencyRepresentable
            && missingSectionHatchTransparencyIface.fileExport(
                insertedSectionHatchTransparencyPath.string(), DRW::AC1027,
                binary, &missingSectionHatchTransparencyData, true)
            && insertedSectionHatchTransparencyReadbackIface.fileImport(
                insertedSectionHatchTransparencyPath.string(),
                &insertedSectionHatchTransparencyReadback, false);
        const bool missingSectionHatchTransparencyReadbackMatches =
            missingSectionHatchTransparencyExported
            && insertedSectionHatchTransparencyReadback.sectionViewStyles.size() == 1u
            && insertedSectionHatchTransparencyReadback.sectionViewStyles.front()
                .m_hatchTransparency == 13
            && insertedSectionHatchTransparencyReadback.sectionViewStyles.front()
                .m_hatchAngles.empty()
            && insertedSectionHatchTransparencyReadback
                .hasSingleSuccessfulModelDocViewStyleImport()
            && insertedSectionHatchTransparencyReadback
                .hasClosedModelDocViewStyleResourceReferences()
            && rawStyleCollectionMatches(
                expectedMissingSectionHatchTransparencyRaw,
                insertedSectionHatchTransparencyReadback.rawSectionViewStyles)
            && rawStyleCollectionMatches(
                expectedMissingSectionHatchTransparencyDetailRaw,
                insertedSectionHatchTransparencyReadback.rawDetailViewStyles)
            && insertedSectionHatchTransparencyReadback.mBlock->ent.size() == 1u
            && dynamic_cast<const DRW_Point*>(
                insertedSectionHatchTransparencyReadback.mBlock->ent.front())
                != nullptr;
        std::error_code missingSectionHatchTransparencyCleanupError;
        std::filesystem::remove(missingSectionHatchTransparencyPath,
            missingSectionHatchTransparencyCleanupError);
        std::filesystem::remove(insertedSectionHatchTransparencyPath,
            missingSectionHatchTransparencyCleanupError);
        if (!missingSectionHatchTransparencyReadbackMatches) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail(std::string("missing SectionViewStyle group-4 hatch transparency did not insert before the Boolean/count fields in ")
                + (binary ? "Binary DXF" : "ASCII DXF"));
        }
    return true;
}

template <typename Context>
bool modelDocViewStyleMissingGroup1DoublesControls(Context& context) {
    const auto& directory = context.directory;
    const auto& drawing = context.drawing;
    const bool binary = context.binary;
    const auto& path = context.inputPath;
    const auto& output = context.outputPath;
    const auto& insertExpectedGroup = context.insertExpectedGroup;
    const auto& rawStyleCollectionMatches = context.rawStyleCollectionMatches;
        std::string missingGroup1DoublesDrawing = drawing;
        if (!replaceModelDocFirst(missingGroup1DoublesDrawing,
                "40\n1.25\n40\n0.5\n40\n0.25\n", "")) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("could not create the missing group-1 double control");
        }
        const std::filesystem::path missingDoublesPath = directory
            / (binary ? "missing-style-doubles-binary.dxf"
                      : "missing-style-doubles-ascii.dxf");
        const std::filesystem::path insertedDoublesPath = directory
            / (binary ? "inserted-style-doubles-binary.dxf"
                      : "inserted-style-doubles-ascii.dxf");
        bool missingDoublesWritten = false;
        if (binary) {
            missingDoublesWritten = writeBinaryDxfControl(
                missingDoublesPath.string(), missingGroup1DoublesDrawing);
        } else {
            std::ofstream missingDoublesFile(missingDoublesPath,
                                             std::ios::binary);
            missingDoublesWritten = missingDoublesFile
                && static_cast<bool>(missingDoublesFile
                    << missingGroup1DoublesDrawing);
        }
        dx_data missingDoublesData;
        dx_iface missingDoublesIface;
        const bool missingDoublesImported = missingDoublesWritten
            && missingDoublesIface.fileImport(
                missingDoublesPath.string(), &missingDoublesData, false)
            && missingDoublesData.detailViewStyles.size() == 2u
            && missingDoublesData.detailViewStyles.front().m_identifierHeight
                == 0.0
            && missingDoublesData.detailViewStyles.front().m_arrowSymbolSize
                == 0.0
            && missingDoublesData.detailViewStyles.front().m_identifierOffset
                == 0.0
            && missingDoublesData.rawDetailViewStyles.size() == 2u;
        if (missingDoublesImported)
            missingDoublesData.detailViewStyles.front().m_identifierOffset =
                0.75;
        auto expectedMissingDoubleDetailRaw =
            missingDoublesData.rawDetailViewStyles;
        const auto expectedMissingDoubleSectionRaw =
            missingDoublesData.rawSectionViewStyles;
        const bool missingDoublesRepresentable = missingDoublesImported
            && missingDoublesData.hasSingleSuccessfulModelDocViewStyleImport()
            && missingDoublesData.hasClosedModelDocViewStyleResourceReferences()
            && insertExpectedGroup(expectedMissingDoubleDetailRaw.front(),
                "AcDbDetailViewStyle", 1,
                DRW_Variant(40, 0.0), "0")
            && insertExpectedGroup(expectedMissingDoubleDetailRaw.front(),
                "AcDbDetailViewStyle", 1,
                DRW_Variant(40, 0.0), "0")
            && insertExpectedGroup(expectedMissingDoubleDetailRaw.front(),
                "AcDbDetailViewStyle", 1,
                DRW_Variant(40, 0.75), "0.75");
        dx_data insertedDoublesReadback;
        dx_iface insertedDoublesReadbackIface;
        const bool missingDoublesExported = missingDoublesRepresentable
            && missingDoublesIface.fileExport(
                insertedDoublesPath.string(), DRW::AC1027, binary,
                &missingDoublesData, true)
            && insertedDoublesReadbackIface.fileImport(
                insertedDoublesPath.string(), &insertedDoublesReadback, false);
        const bool missingDoublesReadbackMatches = missingDoublesExported
            && insertedDoublesReadback.detailViewStyles.size() == 2u
            && insertedDoublesReadback.detailViewStyles.front()
                .m_identifierHeight == 0.0
            && insertedDoublesReadback.detailViewStyles.front()
                .m_arrowSymbolSize == 0.0
            && insertedDoublesReadback.detailViewStyles.front()
                .m_identifierOffset == 0.75
            && insertedDoublesReadback.hasSingleSuccessfulModelDocViewStyleImport()
            && insertedDoublesReadback.hasClosedModelDocViewStyleResourceReferences()
            && rawStyleCollectionMatches(expectedMissingDoubleDetailRaw,
                insertedDoublesReadback.rawDetailViewStyles)
            && rawStyleCollectionMatches(expectedMissingDoubleSectionRaw,
                insertedDoublesReadback.rawSectionViewStyles)
            && insertedDoublesReadback.mBlock->ent.size() == 1u
            && dynamic_cast<const DRW_Point*>(
                insertedDoublesReadback.mBlock->ent.front()) != nullptr;
        std::error_code missingDoublesCleanupError;
        std::filesystem::remove(missingDoublesPath,
                                missingDoublesCleanupError);
        std::filesystem::remove(insertedDoublesPath,
                                missingDoublesCleanupError);
        if (!missingDoublesReadbackMatches) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail(std::string("missing group-1 doubles did not insert the default identifier/arrow slots before the edited offset in ")
                + (binary ? "Binary DXF" : "ASCII DXF"));
        }
    return true;
}

template <typename Context>
bool modelDocViewStyleMissingGroup4WeightsControls(Context& context) {
    const auto& directory = context.directory;
    const auto& drawing = context.drawing;
    const bool binary = context.binary;
    const auto& path = context.inputPath;
    const auto& output = context.outputPath;
    const auto& insertExpectedGroup = context.insertExpectedGroup;
    const auto& rawStyleCollectionMatches = context.rawStyleCollectionMatches;
        std::string missingGroup4WeightsDrawing = drawing;
        if (!replaceModelDocFirst(missingGroup4WeightsDrawing,
                "71\n4\n340\n201\n340\n201\n62\n15\n62\n16\n90\n25\n90\n50\n",
                "71\n4\n340\n201\n340\n201\n62\n15\n62\n16\n")) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("could not create the missing group-4 lineweight control");
        }
        const std::filesystem::path missingWeightsPath = directory
            / (binary ? "missing-style-weights-binary.dxf"
                      : "missing-style-weights-ascii.dxf");
        const std::filesystem::path insertedWeightsPath = directory
            / (binary ? "inserted-style-weights-binary.dxf"
                      : "inserted-style-weights-ascii.dxf");
        bool missingWeightsWritten = false;
        if (binary) {
            missingWeightsWritten = writeBinaryDxfControl(
                missingWeightsPath.string(), missingGroup4WeightsDrawing);
        } else {
            std::ofstream missingWeightsFile(missingWeightsPath,
                                             std::ios::binary);
            missingWeightsWritten = missingWeightsFile
                && static_cast<bool>(missingWeightsFile
                    << missingGroup4WeightsDrawing);
        }
        dx_data missingWeightsData;
        dx_iface missingWeightsIface;
        const bool missingWeightsImported = missingWeightsWritten
            && missingWeightsIface.fileImport(
                missingWeightsPath.string(), &missingWeightsData, false)
            && missingWeightsData.detailViewStyles.size() == 2u
            && missingWeightsData.detailViewStyles.front()
                .m_connectionLineWeight == 0
            && missingWeightsData.detailViewStyles.front()
                .m_borderLineWeight == 0
            && missingWeightsData.rawDetailViewStyles.size() == 2u;
        if (missingWeightsImported)
            missingWeightsData.detailViewStyles.front().m_borderLineWeight = 73;
        auto expectedMissingWeightDetailRaw =
            missingWeightsData.rawDetailViewStyles;
        const auto expectedMissingWeightSectionRaw =
            missingWeightsData.rawSectionViewStyles;
        const bool missingWeightsRepresentable = missingWeightsImported
            && missingWeightsData.hasSingleSuccessfulModelDocViewStyleImport()
            && missingWeightsData.hasClosedModelDocViewStyleResourceReferences()
            && insertExpectedGroup(expectedMissingWeightDetailRaw.front(),
                "AcDbDetailViewStyle", 4,
                DRW_Variant(90, static_cast<std::int32_t>(0)), "0")
            && insertExpectedGroup(expectedMissingWeightDetailRaw.front(),
                "AcDbDetailViewStyle", 4,
                DRW_Variant(90, static_cast<std::int32_t>(73)), "73");
        dx_data insertedWeightsReadback;
        dx_iface insertedWeightsReadbackIface;
        const bool missingWeightsExported = missingWeightsRepresentable
            && missingWeightsIface.fileExport(
                insertedWeightsPath.string(), DRW::AC1027, binary,
                &missingWeightsData, true)
            && insertedWeightsReadbackIface.fileImport(
                insertedWeightsPath.string(), &insertedWeightsReadback, false);
        const bool missingWeightsReadbackMatches = missingWeightsExported
            && insertedWeightsReadback.detailViewStyles.size() == 2u
            && insertedWeightsReadback.detailViewStyles.front()
                .m_connectionLineWeight == 0
            && insertedWeightsReadback.detailViewStyles.front()
                .m_borderLineWeight == 73
            && insertedWeightsReadback.hasSingleSuccessfulModelDocViewStyleImport()
            && insertedWeightsReadback.hasClosedModelDocViewStyleResourceReferences()
            && rawStyleCollectionMatches(expectedMissingWeightDetailRaw,
                insertedWeightsReadback.rawDetailViewStyles)
            && rawStyleCollectionMatches(expectedMissingWeightSectionRaw,
                insertedWeightsReadback.rawSectionViewStyles)
            && insertedWeightsReadback.mBlock->ent.size() == 1u
            && dynamic_cast<const DRW_Point*>(
                insertedWeightsReadback.mBlock->ent.front()) != nullptr;
        std::error_code missingWeightsCleanupError;
        std::filesystem::remove(missingWeightsPath,
                                missingWeightsCleanupError);
        std::filesystem::remove(insertedWeightsPath,
                                missingWeightsCleanupError);
        if (!missingWeightsReadbackMatches) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail(std::string("missing group-4 lineweights did not insert the default connection slot before the edited border weight in ")
                + (binary ? "Binary DXF" : "ASCII DXF"));
        }
    return true;
}

template <typename Context>
bool modelDocViewStyleMissingGroup4HandlesControls(Context& context) {
    const auto& directory = context.directory;
    const auto& drawing = context.drawing;
    const bool binary = context.binary;
    const auto& path = context.inputPath;
    const auto& output = context.outputPath;
    const auto& insertExpectedGroup = context.insertExpectedGroup;
    const auto& rawStyleCollectionMatches = context.rawStyleCollectionMatches;
        std::string missingGroup4HandlesDrawing = drawing;
        if (!replaceModelDocFirst(missingGroup4HandlesDrawing,
                "71\n4\n340\n201\n340\n201\n62\n15\n62\n16\n",
                "71\n4\n62\n15\n62\n16\n")) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("could not create the missing group-4 linetype control");
        }
        const std::filesystem::path missingLineTypesPath = directory
            / (binary ? "missing-style-linetypes-binary.dxf"
                      : "missing-style-linetypes-ascii.dxf");
        const std::filesystem::path insertedLineTypesPath = directory
            / (binary ? "inserted-style-linetypes-binary.dxf"
                      : "inserted-style-linetypes-ascii.dxf");
        bool missingLineTypesWritten = false;
        if (binary) {
            missingLineTypesWritten = writeBinaryDxfControl(
                missingLineTypesPath.string(), missingGroup4HandlesDrawing);
        } else {
            std::ofstream missingLineTypesFile(missingLineTypesPath,
                                               std::ios::binary);
            missingLineTypesWritten = missingLineTypesFile
                && static_cast<bool>(missingLineTypesFile
                    << missingGroup4HandlesDrawing);
        }
        dx_data missingLineTypesData;
        dx_iface missingLineTypesIface;
        const bool missingLineTypesImported = missingLineTypesWritten
            && missingLineTypesIface.fileImport(
                missingLineTypesPath.string(), &missingLineTypesData, false)
            && missingLineTypesData.detailViewStyles.size() == 2u
            && missingLineTypesData.detailViewStyles.front()
                .m_connectionLineTypeHandle == 0u
            && missingLineTypesData.detailViewStyles.front()
                .m_borderLineTypeHandle == 0u
            && missingLineTypesData.rawDetailViewStyles.size() == 2u;
        if (missingLineTypesImported)
            missingLineTypesData.detailViewStyles.front()
                .m_borderLineTypeHandle = 0x201u;
        auto expectedMissingLineTypeDetailRaw =
            missingLineTypesData.rawDetailViewStyles;
        const auto expectedMissingLineTypeSectionRaw =
            missingLineTypesData.rawSectionViewStyles;
        const bool missingLineTypesRepresentable = missingLineTypesImported
            && missingLineTypesData.hasSingleSuccessfulModelDocViewStyleImport()
            && missingLineTypesData.hasClosedModelDocViewStyleResourceReferences()
            && insertExpectedGroup(expectedMissingLineTypeDetailRaw.front(),
                "AcDbDetailViewStyle", 4,
                DRW_Variant(340, std::string("0")), "0")
            && insertExpectedGroup(expectedMissingLineTypeDetailRaw.front(),
                "AcDbDetailViewStyle", 4,
                DRW_Variant(340, std::string("201")), "201");
        dx_data insertedLineTypesReadback;
        dx_iface insertedLineTypesReadbackIface;
        const bool missingLineTypesExported = missingLineTypesRepresentable
            && missingLineTypesIface.fileExport(
                insertedLineTypesPath.string(), DRW::AC1027, binary,
                &missingLineTypesData, true)
            && insertedLineTypesReadbackIface.fileImport(
                insertedLineTypesPath.string(), &insertedLineTypesReadback,
                false);
        const auto emittedStyleLineType = std::find_if(
            insertedLineTypesReadback.lineTypes.begin(),
            insertedLineTypesReadback.lineTypes.end(),
            [](const DRW_LType& lineType) {
                return lineType.name == "VIEW_STYLE_LINE";
            });
        const bool missingLineTypesReadbackMatches = missingLineTypesExported
            && insertedLineTypesReadback.detailViewStyles.size() == 2u
            && insertedLineTypesReadback.detailViewStyles.front()
                .m_connectionLineTypeHandle == 0u
            && emittedStyleLineType != insertedLineTypesReadback.lineTypes.end()
            && insertedLineTypesReadback.detailViewStyles.front()
                .m_borderLineTypeHandle == emittedStyleLineType->handle
            && insertedLineTypesReadback.hasSingleSuccessfulModelDocViewStyleImport()
            && insertedLineTypesReadback.hasClosedModelDocViewStyleResourceReferences()
            && rawStyleCollectionMatches(expectedMissingLineTypeDetailRaw,
                insertedLineTypesReadback.rawDetailViewStyles)
            && rawStyleCollectionMatches(expectedMissingLineTypeSectionRaw,
                insertedLineTypesReadback.rawSectionViewStyles)
            && insertedLineTypesReadback.mBlock->ent.size() == 1u
            && dynamic_cast<const DRW_Point*>(
                insertedLineTypesReadback.mBlock->ent.front()) != nullptr;
        std::error_code missingLineTypesCleanupError;
        std::filesystem::remove(missingLineTypesPath,
                                missingLineTypesCleanupError);
        std::filesystem::remove(insertedLineTypesPath,
                                missingLineTypesCleanupError);
        if (!missingLineTypesReadbackMatches) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail(std::string("missing group-4 linetypes did not insert the default connection handle before the edited border handle in ")
                + (binary ? "Binary DXF" : "ASCII DXF")
                + ": written=" + std::to_string(missingLineTypesWritten)
                + " imported=" + std::to_string(missingLineTypesImported)
                + " representable=" + std::to_string(missingLineTypesRepresentable)
                + " exported=" + std::to_string(missingLineTypesExported)
                + " readback=" + std::to_string(missingLineTypesReadbackMatches)
                + " count=" + std::to_string(
                    insertedLineTypesReadback.detailViewStyles.size())
                + " connection=" + std::to_string(
                    insertedLineTypesReadback.detailViewStyles.empty() ? 0u
                    : insertedLineTypesReadback.detailViewStyles.front()
                        .m_connectionLineTypeHandle)
                + " border=" + std::to_string(
                    insertedLineTypesReadback.detailViewStyles.empty() ? 0u
                    : insertedLineTypesReadback.detailViewStyles.front()
                        .m_borderLineTypeHandle)
                + " closed=" + std::to_string(
                    insertedLineTypesReadback.hasClosedModelDocViewStyleResourceReferences())
                + " rawDetail=" + std::to_string(rawStyleCollectionMatches(
                    expectedMissingLineTypeDetailRaw,
                    insertedLineTypesReadback.rawDetailViewStyles))
                + " rawSection=" + std::to_string(rawStyleCollectionMatches(
                    expectedMissingLineTypeSectionRaw,
                    insertedLineTypesReadback.rawSectionViewStyles))
                + " entities=" + std::to_string(
                    insertedLineTypesReadback.mBlock == nullptr ? 0u
                    : insertedLineTypesReadback.mBlock->ent.size()));
        }
    return true;
}

template <typename Context>
bool modelDocViewStyleMissingGroup4ColorsControls(Context& context) {
    const auto& directory = context.directory;
    const auto& drawing = context.drawing;
    const bool binary = context.binary;
    const auto& path = context.inputPath;
    const auto& output = context.outputPath;
    const auto& insertExpectedGroup = context.insertExpectedGroup;
    const auto& rawStyleCollectionMatches = context.rawStyleCollectionMatches;
        std::string missingGroup4ColorsDrawing = drawing;
        if (!replaceModelDocFirst(missingGroup4ColorsDrawing,
                "71\n4\n340\n201\n340\n201\n62\n15\n62\n16\n",
                "71\n4\n340\n201\n340\n201\n")) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("could not create the missing group-4 color control");
        }
        const std::filesystem::path missingLineColorsPath = directory
            / (binary ? "missing-style-colors-binary.dxf"
                      : "missing-style-colors-ascii.dxf");
        const std::filesystem::path insertedLineColorsPath = directory
            / (binary ? "inserted-style-colors-binary.dxf"
                      : "inserted-style-colors-ascii.dxf");
        bool missingLineColorsWritten = false;
        if (binary) {
            missingLineColorsWritten = writeBinaryDxfControl(
                missingLineColorsPath.string(), missingGroup4ColorsDrawing);
        } else {
            std::ofstream missingLineColorsFile(missingLineColorsPath,
                                                std::ios::binary);
            missingLineColorsWritten = missingLineColorsFile
                && static_cast<bool>(missingLineColorsFile
                    << missingGroup4ColorsDrawing);
        }
        dx_data missingLineColorsData;
        dx_iface missingLineColorsIface;
        const bool missingLineColorsImported = missingLineColorsWritten
            && missingLineColorsIface.fileImport(
                missingLineColorsPath.string(), &missingLineColorsData, false)
            && missingLineColorsData.detailViewStyles.size() == 2u
            && missingLineColorsData.detailViewStyles.front()
                .m_connectionLineColor == 256
            && missingLineColorsData.detailViewStyles.front()
                .m_borderLineColor == 256
            && missingLineColorsData.rawDetailViewStyles.size() == 2u;
        if (missingLineColorsImported)
            missingLineColorsData.detailViewStyles.front().m_borderLineColor =
                77;
        auto expectedMissingLineColorDetailRaw =
            missingLineColorsData.rawDetailViewStyles;
        const auto expectedMissingLineColorSectionRaw =
            missingLineColorsData.rawSectionViewStyles;
        const bool missingLineColorsRepresentable = missingLineColorsImported
            && missingLineColorsData.hasSingleSuccessfulModelDocViewStyleImport()
            && missingLineColorsData.hasClosedModelDocViewStyleResourceReferences()
            && insertExpectedGroup(expectedMissingLineColorDetailRaw.front(),
                "AcDbDetailViewStyle", 4,
                DRW_Variant(62, static_cast<std::int32_t>(256)), "256")
            && insertExpectedGroup(expectedMissingLineColorDetailRaw.front(),
                "AcDbDetailViewStyle", 4,
                DRW_Variant(62, static_cast<std::int32_t>(77)), "77");
        dx_data insertedLineColorsReadback;
        dx_iface insertedLineColorsReadbackIface;
        const bool missingLineColorsExported = missingLineColorsRepresentable
            && missingLineColorsIface.fileExport(
                insertedLineColorsPath.string(), DRW::AC1027, binary,
                &missingLineColorsData, true)
            && insertedLineColorsReadbackIface.fileImport(
                insertedLineColorsPath.string(), &insertedLineColorsReadback,
                false);
        const bool missingLineColorsReadbackMatches = missingLineColorsExported
            && insertedLineColorsReadback.detailViewStyles.size() == 2u
            && insertedLineColorsReadback.detailViewStyles.front()
                .m_connectionLineColor == 256
            && insertedLineColorsReadback.detailViewStyles.front()
                .m_borderLineColor == 77
            && insertedLineColorsReadback.hasSingleSuccessfulModelDocViewStyleImport()
            && insertedLineColorsReadback.hasClosedModelDocViewStyleResourceReferences()
            && rawStyleCollectionMatches(expectedMissingLineColorDetailRaw,
                insertedLineColorsReadback.rawDetailViewStyles)
            && rawStyleCollectionMatches(expectedMissingLineColorSectionRaw,
                insertedLineColorsReadback.rawSectionViewStyles)
            && insertedLineColorsReadback.mBlock->ent.size() == 1u
            && dynamic_cast<const DRW_Point*>(
                insertedLineColorsReadback.mBlock->ent.front()) != nullptr;
        std::error_code missingLineColorsCleanupError;
        std::filesystem::remove(missingLineColorsPath,
                                missingLineColorsCleanupError);
        std::filesystem::remove(insertedLineColorsPath,
                                missingLineColorsCleanupError);
        if (!missingLineColorsReadbackMatches) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail(std::string("missing group-4 colors did not insert the default connection color before the edited border color in ")
                + (binary ? "Binary DXF" : "ASCII DXF"));
        }
    return true;
}

template <typename Context>
bool modelDocViewStyleMissingDetailHeaderFieldsControls(Context& context) {
    const auto& directory = context.directory;
    const auto& drawing = context.drawing;
    const bool binary = context.binary;
    const auto& path = context.inputPath;
    const auto& output = context.outputPath;
    const auto& rawStyleCollectionMatches = context.rawStyleCollectionMatches;
    const auto& insertExpectedViewStyleHeaderGroup =
        context.insertExpectedViewStyleHeaderGroup;
        std::string missingDetailHeaderFieldsDrawing = drawing;
        if (!replaceModelDocFirst(missingDetailHeaderFieldsDrawing,
                "100\nAcDbDetailViewStyle\n70\n3\n90\n1073741833\n71\n1\n",
                "100\nAcDbDetailViewStyle\n71\n1\n")) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("could not create the missing DetailViewStyle class-header control");
        }
        const std::filesystem::path missingDetailHeaderPath = directory
            / (binary ? "missing-detail-header-binary.dxf"
                      : "missing-detail-header-ascii.dxf");
        const std::filesystem::path insertedDetailHeaderPath = directory
            / (binary ? "inserted-detail-header-binary.dxf"
                      : "inserted-detail-header-ascii.dxf");
        bool missingDetailHeaderWritten = false;
        if (binary) {
            missingDetailHeaderWritten = writeBinaryDxfControl(
                missingDetailHeaderPath.string(),
                missingDetailHeaderFieldsDrawing);
        } else {
            std::ofstream missingDetailHeaderFile(missingDetailHeaderPath,
                                                  std::ios::binary);
            missingDetailHeaderWritten = missingDetailHeaderFile
                && static_cast<bool>(missingDetailHeaderFile
                    << missingDetailHeaderFieldsDrawing);
        }
        dx_data missingDetailHeaderData;
        dx_iface missingDetailHeaderIface;
        const bool missingDetailHeaderImported = missingDetailHeaderWritten
            && missingDetailHeaderIface.fileImport(
                missingDetailHeaderPath.string(), &missingDetailHeaderData,
                false)
            && missingDetailHeaderData.detailViewStyles.size() == 2u
            && missingDetailHeaderData.detailViewStyles.front().m_classVersion
                == 0u
            && missingDetailHeaderData.detailViewStyles.front().m_flags == 0u
            && missingDetailHeaderData.rawDetailViewStyles.size() == 2u;
        constexpr std::uint32_t editedDetailFlags = 0xA0000001u;
        if (missingDetailHeaderImported) {
            missingDetailHeaderData.detailViewStyles.front().m_classVersion = 8u;
            missingDetailHeaderData.detailViewStyles.front().m_flags =
                editedDetailFlags;
        }
        auto expectedMissingDetailHeaderRaw =
            missingDetailHeaderData.rawDetailViewStyles;
        const auto expectedMissingDetailHeaderSectionRaw =
            missingDetailHeaderData.rawSectionViewStyles;
        const bool missingDetailHeaderRepresentable =
            missingDetailHeaderImported
            && missingDetailHeaderData.hasSingleSuccessfulModelDocViewStyleImport()
            && missingDetailHeaderData.hasClosedModelDocViewStyleResourceReferences()
            && insertExpectedViewStyleHeaderGroup(
                expectedMissingDetailHeaderRaw.front(),
                "AcDbDetailViewStyle",
                DRW_Variant(70, static_cast<std::int32_t>(8)), "8")
            && insertExpectedViewStyleHeaderGroup(
                expectedMissingDetailHeaderRaw.front(),
                "AcDbDetailViewStyle",
                DRW_Variant(90, static_cast<std::int32_t>(-1610612735)),
                "-1610612735");
        dx_data insertedDetailHeaderReadback;
        dx_iface insertedDetailHeaderReadbackIface;
        const bool missingDetailHeaderExported =
            missingDetailHeaderRepresentable
            && missingDetailHeaderIface.fileExport(
                insertedDetailHeaderPath.string(), DRW::AC1027, binary,
                &missingDetailHeaderData, true)
            && insertedDetailHeaderReadbackIface.fileImport(
                insertedDetailHeaderPath.string(),
                &insertedDetailHeaderReadback, false);
        const bool missingDetailHeaderReadbackMatches =
            missingDetailHeaderExported
            && insertedDetailHeaderReadback.detailViewStyles.size() == 2u
            && insertedDetailHeaderReadback.detailViewStyles.front()
                .m_classVersion == 8u
            && insertedDetailHeaderReadback.detailViewStyles.front().m_flags
                == editedDetailFlags
            && insertedDetailHeaderReadback.hasSingleSuccessfulModelDocViewStyleImport()
            && insertedDetailHeaderReadback.hasClosedModelDocViewStyleResourceReferences()
            && rawStyleCollectionMatches(expectedMissingDetailHeaderRaw,
                insertedDetailHeaderReadback.rawDetailViewStyles)
            && rawStyleCollectionMatches(expectedMissingDetailHeaderSectionRaw,
                insertedDetailHeaderReadback.rawSectionViewStyles)
            && insertedDetailHeaderReadback.mBlock->ent.size() == 1u
            && dynamic_cast<const DRW_Point*>(
                insertedDetailHeaderReadback.mBlock->ent.front()) != nullptr;
        std::error_code missingDetailHeaderCleanupError;
        std::filesystem::remove(missingDetailHeaderPath,
                                missingDetailHeaderCleanupError);
        std::filesystem::remove(insertedDetailHeaderPath,
                                missingDetailHeaderCleanupError);
        if (!missingDetailHeaderReadbackMatches) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail(std::string("missing DetailViewStyle class-version/flags did not insert in header order in ")
                + (binary ? "Binary DXF" : "ASCII DXF"));
        }
        missingDetailHeaderData.detailViewStyles.front().m_classVersion =
            std::numeric_limits<std::uint16_t>::max();
        const std::string detailHeaderSentinel =
            "preserve-unrepresentable-detail-style-header";
        {
            std::ofstream previous(insertedDetailHeaderPath,
                                   std::ios::binary);
            if (!previous) {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
                std::filesystem::remove(output, ignored);
                return fail("could not create the DetailViewStyle header refusal sentinel");
            }
            previous << detailHeaderSentinel;
        }
        const bool oversizedDetailClassVersionRejected =
            !missingDetailHeaderIface.fileExport(
                insertedDetailHeaderPath.string(), DRW::AC1027, binary,
                &missingDetailHeaderData, true);
        std::ifstream detailHeaderSentinelInput(insertedDetailHeaderPath,
                                                std::ios::binary);
        const std::string preservedDetailHeaderSentinel(
            (std::istreambuf_iterator<char>(detailHeaderSentinelInput)),
            std::istreambuf_iterator<char>());
        std::filesystem::remove(insertedDetailHeaderPath,
                                missingDetailHeaderCleanupError);
        if (!oversizedDetailClassVersionRejected
            || preservedDetailHeaderSentinel != detailHeaderSentinel) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("DetailViewStyle class-version overflow was emitted or replaced the existing destination");
        }
        const auto detailHeaderRawBeforeUnknownPrefix =
            missingDetailHeaderData.rawDetailViewStyles;
        DRW_RawDxfObject& unknownDetailPrefixCarrier =
            missingDetailHeaderData.rawDetailViewStyles.front();
        std::size_t unknownDetailPrefixInsertAt =
            unknownDetailPrefixCarrier.groups.size();
        bool foundDetailHeaderSubclass = false;
        for (std::size_t index = 0;
             index < unknownDetailPrefixCarrier.groups.size(); ++index) {
            const DRW_Variant& group =
                unknownDetailPrefixCarrier.groups[index];
            if (group.code() == 100
                && group.type() == DRW_Variant::STRING
                && group.c_str() != nullptr) {
                if (foundDetailHeaderSubclass)
                    break;
                foundDetailHeaderSubclass =
                    std::string(group.c_str()) == "AcDbDetailViewStyle";
                continue;
            }
            if (foundDetailHeaderSubclass && group.code() == 71) {
                unknownDetailPrefixInsertAt = index;
                break;
            }
        }
        const bool unknownDetailPrefixAscii =
            unknownDetailPrefixCarrier.hasRawValues
            && std::any_of(unknownDetailPrefixCarrier.rawValues.begin(),
                unknownDetailPrefixCarrier.rawValues.end(),
                [](const UTF8STRING& value) { return !value.empty(); });
        const bool unknownDetailPrefixLocated =
            foundDetailHeaderSubclass
            && unknownDetailPrefixInsertAt
                < unknownDetailPrefixCarrier.groups.size()
            && (!unknownDetailPrefixCarrier.hasRawValues
                || unknownDetailPrefixCarrier.rawValues.size()
                    == unknownDetailPrefixCarrier.groups.size());
        if (unknownDetailPrefixLocated) {
            unknownDetailPrefixCarrier.groups.insert(
                unknownDetailPrefixCarrier.groups.begin()
                    + static_cast<std::ptrdiff_t>(
                        unknownDetailPrefixInsertAt),
                DRW_Variant(999, static_cast<std::int32_t>(1)));
            if (unknownDetailPrefixCarrier.hasRawValues) {
                unknownDetailPrefixCarrier.rawValues.insert(
                    unknownDetailPrefixCarrier.rawValues.begin()
                        + static_cast<std::ptrdiff_t>(
                            unknownDetailPrefixInsertAt),
                    unknownDetailPrefixAscii ? UTF8STRING("1")
                                             : UTF8STRING());
            }
        }
        missingDetailHeaderData.detailViewStyles.front().m_classVersion = 8u;
        const std::string unknownDetailPrefixSentinel =
            "preserve-unknown-detail-style-header-prefix";
        {
            std::ofstream previous(insertedDetailHeaderPath,
                                   std::ios::binary);
            if (!previous) {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
                std::filesystem::remove(output, ignored);
                return fail("could not create the unknown DetailViewStyle header-prefix sentinel");
            }
            previous << unknownDetailPrefixSentinel;
        }
        const bool unknownDetailHeaderPrefixRejected =
            unknownDetailPrefixLocated
            && !missingDetailHeaderIface.fileExport(
                insertedDetailHeaderPath.string(), DRW::AC1027, binary,
                &missingDetailHeaderData, true);
        std::ifstream unknownDetailPrefixSentinelInput(
            insertedDetailHeaderPath, std::ios::binary);
        const std::string preservedUnknownDetailPrefixSentinel(
            (std::istreambuf_iterator<char>(unknownDetailPrefixSentinelInput)),
            std::istreambuf_iterator<char>());
        missingDetailHeaderData.rawDetailViewStyles =
            detailHeaderRawBeforeUnknownPrefix;
        std::filesystem::remove(insertedDetailHeaderPath,
                                missingDetailHeaderCleanupError);
        if (!unknownDetailHeaderPrefixRejected
            || preservedUnknownDetailPrefixSentinel
                != unknownDetailPrefixSentinel) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("DetailViewStyle header insertion guessed around an unknown prefix or replaced the existing destination");
        }
    return true;
}

template <typename Context>
bool modelDocViewStyleMissingGroup3DoublesControls(Context& context) {
    const auto& directory = context.directory;
    const auto& drawing = context.drawing;
    const bool binary = context.binary;
    const auto& path = context.inputPath;
    const auto& output = context.outputPath;
    const auto& insertExpectedGroup = context.insertExpectedGroup;
    const auto& rawStyleCollectionMatches = context.rawStyleCollectionMatches;
        std::string missingGroup3DoublesDrawing = drawing;
        if (!replaceModelDocFirst(missingGroup3DoublesDrawing,
                "40\n0.75\n40\n0.125\n", "")) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("could not create the missing group-3 label-double control");
        }
        const std::filesystem::path missingLabelDoublesPath = directory
            / (binary ? "missing-label-doubles-binary.dxf"
                      : "missing-label-doubles-ascii.dxf");
        const std::filesystem::path insertedLabelDoublesPath = directory
            / (binary ? "inserted-label-doubles-binary.dxf"
                      : "inserted-label-doubles-ascii.dxf");
        bool missingLabelDoublesWritten = false;
        if (binary) {
            missingLabelDoublesWritten = writeBinaryDxfControl(
                missingLabelDoublesPath.string(), missingGroup3DoublesDrawing);
        } else {
            std::ofstream missingLabelDoublesFile(missingLabelDoublesPath,
                                                  std::ios::binary);
            missingLabelDoublesWritten = missingLabelDoublesFile
                && static_cast<bool>(missingLabelDoublesFile
                    << missingGroup3DoublesDrawing);
        }
        dx_data missingLabelDoublesData;
        dx_iface missingLabelDoublesIface;
        const bool missingLabelDoublesImported = missingLabelDoublesWritten
            && missingLabelDoublesIface.fileImport(
                missingLabelDoublesPath.string(), &missingLabelDoublesData,
                false)
            && missingLabelDoublesData.detailViewStyles.size() == 2u
            && missingLabelDoublesData.detailViewStyles.front()
                .m_viewLabelTextHeight == 0.0
            && missingLabelDoublesData.detailViewStyles.front()
                .m_viewLabelOffset == 0.0
            && missingLabelDoublesData.rawDetailViewStyles.size() == 2u;
        if (missingLabelDoublesImported)
            missingLabelDoublesData.detailViewStyles.front().m_viewLabelOffset =
                0.5;
        auto expectedMissingLabelDoubleDetailRaw =
            missingLabelDoublesData.rawDetailViewStyles;
        const auto expectedMissingLabelDoubleSectionRaw =
            missingLabelDoublesData.rawSectionViewStyles;
        const bool missingLabelDoublesRepresentable =
            missingLabelDoublesImported
            && missingLabelDoublesData.hasSingleSuccessfulModelDocViewStyleImport()
            && missingLabelDoublesData.hasClosedModelDocViewStyleResourceReferences()
            && insertExpectedGroup(expectedMissingLabelDoubleDetailRaw.front(),
                "AcDbDetailViewStyle", 3,
                DRW_Variant(40, 0.0), "0")
            && insertExpectedGroup(expectedMissingLabelDoubleDetailRaw.front(),
                "AcDbDetailViewStyle", 3,
                DRW_Variant(40, 0.5), "0.5");
        dx_data insertedLabelDoublesReadback;
        dx_iface insertedLabelDoublesReadbackIface;
        const bool missingLabelDoublesExported =
            missingLabelDoublesRepresentable
            && missingLabelDoublesIface.fileExport(
                insertedLabelDoublesPath.string(), DRW::AC1027, binary,
                &missingLabelDoublesData, true)
            && insertedLabelDoublesReadbackIface.fileImport(
                insertedLabelDoublesPath.string(),
                &insertedLabelDoublesReadback, false);
        const bool missingLabelDoublesReadbackMatches =
            missingLabelDoublesExported
            && insertedLabelDoublesReadback.detailViewStyles.size() == 2u
            && insertedLabelDoublesReadback.detailViewStyles.front()
                .m_viewLabelTextHeight == 0.0
            && insertedLabelDoublesReadback.detailViewStyles.front()
                .m_viewLabelOffset == 0.5
            && insertedLabelDoublesReadback.hasSingleSuccessfulModelDocViewStyleImport()
            && insertedLabelDoublesReadback.hasClosedModelDocViewStyleResourceReferences()
            && rawStyleCollectionMatches(expectedMissingLabelDoubleDetailRaw,
                insertedLabelDoublesReadback.rawDetailViewStyles)
            && rawStyleCollectionMatches(expectedMissingLabelDoubleSectionRaw,
                insertedLabelDoublesReadback.rawSectionViewStyles);
        std::error_code missingLabelDoublesCleanupError;
        std::filesystem::remove(missingLabelDoublesPath,
                                missingLabelDoublesCleanupError);
        std::filesystem::remove(insertedLabelDoublesPath,
                                missingLabelDoublesCleanupError);
        if (!missingLabelDoublesReadbackMatches) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail(std::string("missing group-3 label measurements did not insert the default text-height slot before the edited offset in ")
                + (binary ? "Binary DXF" : "ASCII DXF"));
        }
    return true;
}

template <typename Context>
bool modelDocViewStyleMissingGroup3LongsControls(Context& context) {
    const auto& directory = context.directory;
    const auto& drawing = context.drawing;
    const bool binary = context.binary;
    const auto& path = context.inputPath;
    const auto& output = context.outputPath;
    const auto& insertExpectedGroup = context.insertExpectedGroup;
    const auto& rawStyleCollectionMatches = context.rawStyleCollectionMatches;
        std::string missingGroup3LongsDrawing = drawing;
        if (!replaceModelDocFirst(missingGroup3LongsDrawing,
                "71\n3\n340\n202\n62\n14\n40\n0.75\n40\n0.125\n"
                "90\n2\n90\n1\n300\nLABEL_PATTERN\n",
                "71\n3\n340\n202\n62\n14\n40\n0.75\n40\n0.125\n"
                "300\nLABEL_PATTERN\n")) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("could not create the missing group-3 label-long control");
        }
        const std::filesystem::path missingLabelLongsPath = directory
            / (binary ? "missing-label-longs-binary.dxf"
                      : "missing-label-longs-ascii.dxf");
        const std::filesystem::path insertedLabelLongsPath = directory
            / (binary ? "inserted-label-longs-binary.dxf"
                      : "inserted-label-longs-ascii.dxf");
        bool missingLabelLongsWritten = false;
        if (binary) {
            missingLabelLongsWritten = writeBinaryDxfControl(
                missingLabelLongsPath.string(), missingGroup3LongsDrawing);
        } else {
            std::ofstream missingLabelLongsFile(missingLabelLongsPath,
                                                std::ios::binary);
            missingLabelLongsWritten = missingLabelLongsFile
                && static_cast<bool>(missingLabelLongsFile
                    << missingGroup3LongsDrawing);
        }
        dx_data missingLabelLongsData;
        dx_iface missingLabelLongsIface;
        const bool missingLabelLongsImported = missingLabelLongsWritten
            && missingLabelLongsIface.fileImport(
                missingLabelLongsPath.string(), &missingLabelLongsData, false)
            && missingLabelLongsData.detailViewStyles.size() == 2u
            && missingLabelLongsData.detailViewStyles.front()
                .m_viewLabelAttachment == 0u
            && missingLabelLongsData.detailViewStyles.front()
                .m_viewLabelAlignment == 0u
            && missingLabelLongsData.rawDetailViewStyles.size() == 2u;
        if (missingLabelLongsImported)
            missingLabelLongsData.detailViewStyles.front().m_viewLabelAlignment =
                7u;
        auto expectedMissingLabelLongDetailRaw =
            missingLabelLongsData.rawDetailViewStyles;
        const auto expectedMissingLabelLongSectionRaw =
            missingLabelLongsData.rawSectionViewStyles;
        const bool missingLabelLongsRepresentable = missingLabelLongsImported
            && missingLabelLongsData.hasSingleSuccessfulModelDocViewStyleImport()
            && missingLabelLongsData.hasClosedModelDocViewStyleResourceReferences()
            && insertExpectedGroup(expectedMissingLabelLongDetailRaw.front(),
                "AcDbDetailViewStyle", 3,
                DRW_Variant(90, static_cast<std::int32_t>(0)), "0")
            && insertExpectedGroup(expectedMissingLabelLongDetailRaw.front(),
                "AcDbDetailViewStyle", 3,
                DRW_Variant(90, static_cast<std::int32_t>(7)), "7");
        dx_data insertedLabelLongsReadback;
        dx_iface insertedLabelLongsReadbackIface;
        const bool missingLabelLongsExported = missingLabelLongsRepresentable
            && missingLabelLongsIface.fileExport(
                insertedLabelLongsPath.string(), DRW::AC1027, binary,
                &missingLabelLongsData, true)
            && insertedLabelLongsReadbackIface.fileImport(
                insertedLabelLongsPath.string(), &insertedLabelLongsReadback,
                false);
        const bool missingLabelLongsReadbackMatches = missingLabelLongsExported
            && insertedLabelLongsReadback.detailViewStyles.size() == 2u
            && insertedLabelLongsReadback.detailViewStyles.front()
                .m_viewLabelAttachment == 0u
            && insertedLabelLongsReadback.detailViewStyles.front()
                .m_viewLabelAlignment == 7u
            && insertedLabelLongsReadback.hasSingleSuccessfulModelDocViewStyleImport()
            && insertedLabelLongsReadback.hasClosedModelDocViewStyleResourceReferences()
            && rawStyleCollectionMatches(expectedMissingLabelLongDetailRaw,
                insertedLabelLongsReadback.rawDetailViewStyles)
            && rawStyleCollectionMatches(expectedMissingLabelLongSectionRaw,
                insertedLabelLongsReadback.rawSectionViewStyles);
        std::error_code missingLabelLongsCleanupError;
        std::filesystem::remove(missingLabelLongsPath,
                                missingLabelLongsCleanupError);
        std::filesystem::remove(insertedLabelLongsPath,
                                missingLabelLongsCleanupError);
        if (!missingLabelLongsReadbackMatches) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail(std::string("missing group-3 label attachment/alignment did not preserve the default attachment slot before the edited alignment in ")
                + (binary ? "Binary DXF" : "ASCII DXF"));
        }
    return true;
}

bool insertExpectedGroup(DRW_RawDxfObject& object,
                const std::string& subclassName, int styleGroup,
                const DRW_Variant& value, const std::string& lexeme) {
            std::size_t classBegin = object.groups.size();
            std::size_t classEnd = object.groups.size();
            for (std::size_t index = 0; index < object.groups.size(); ++index) {
                const DRW_Variant& group = object.groups[index];
                if (group.code() != 100 || group.type() != DRW_Variant::STRING)
                    continue;
                if (classBegin != object.groups.size()) {
                    classEnd = index;
                    break;
                }
                if (group.c_str() == subclassName)
                    classBegin = index + 1u;
            }
            if (classBegin == object.groups.size())
                return false;
            std::size_t lastMarker = object.groups.size();
            std::size_t nextHigher = classEnd;
            for (std::size_t index = classBegin; index < classEnd; ++index) {
                if (object.groups[index].code() != 71
                    || object.groups[index].type() != DRW_Variant::INTEGER)
                    continue;
                const int current = object.groups[index].i_val();
                if (current == styleGroup)
                    lastMarker = index;
                else if (current > styleGroup && nextHigher == classEnd)
                    nextHigher = index;
            }
            std::size_t insertAt = nextHigher;
            std::vector<DRW_Variant> inserted;
            std::vector<std::string> rawValues;
            const bool ascii = object.hasRawValues
                && std::any_of(object.rawValues.begin(), object.rawValues.end(),
                    [](const std::string& text) { return !text.empty(); });
            if (lastMarker != object.groups.size()) {
                insertAt = classEnd;
                for (std::size_t index = lastMarker + 1u; index < classEnd;
                     ++index) {
                    const int code = object.groups[index].code();
                    if (subclassName == "AcDbSectionViewStyle"
                        && styleGroup == 4 && value.code() == 90
                        && (code == 71 || code == 290 || code == 90)) {
                        insertAt = index;
                        break;
                    }
                    if (code == 71) {
                        insertAt = index;
                        break;
                    }
                }
                inserted.push_back(value);
                if (object.hasRawValues)
                    rawValues.emplace_back(ascii ? lexeme : std::string());
            } else {
                inserted.emplace_back(71, static_cast<std::int32_t>(styleGroup));
                inserted.push_back(value);
                if (object.hasRawValues) {
                    rawValues.emplace_back(ascii
                        ? std::to_string(styleGroup) : std::string());
                    rawValues.emplace_back(ascii ? lexeme : std::string());
                }
            }
            object.groups.insert(object.groups.begin()
                    + static_cast<std::ptrdiff_t>(insertAt),
                inserted.begin(), inserted.end());
            if (object.hasRawValues) {
                object.rawValues.insert(object.rawValues.begin()
                        + static_cast<std::ptrdiff_t>(insertAt),
                    rawValues.begin(), rawValues.end());
                if (object.rawValues.size() != object.groups.size())
                    return false;
            }
            return true;
        }

bool applyExpectedHatchAngles(
                DRW_RawDxfObject& object,
                const std::vector<double>& desiredAngles) {
            if (desiredAngles.size()
                    > DRW_SectionViewStyle::kMaxHatchAngles
                || (object.hasRawValues
                    && object.rawValues.size() != object.groups.size()))
                return false;
            std::string subclass;
            int currentGroup = -1;
            std::size_t doubleOccurrence = 0;
            std::size_t longOccurrence = 0;
            std::size_t totalIndex = object.groups.size();
            std::size_t group4MarkerCount = 0u;
            std::size_t insertTotalAt = object.groups.size();
            std::int64_t sourceTotal = -1;
            bool sawHatchTransparency = false;
            std::vector<std::size_t> angleIndices;
            for (std::size_t index = 0; index < object.groups.size(); ++index) {
                const DRW_Variant& group = object.groups[index];
                if (group.code() == 100
                    && group.type() == DRW_Variant::STRING
                    && group.c_str() != nullptr) {
                    subclass = group.c_str();
                    currentGroup = -1;
                    continue;
                }
                if (subclass != "AcDbSectionViewStyle")
                    continue;
                if (group.code() == 71) {
                    if (group.type() != DRW_Variant::INTEGER)
                        return false;
                    currentGroup = group.i_val();
                    doubleOccurrence = longOccurrence = 0;
                    if (currentGroup == 4) {
                        ++group4MarkerCount;
                        insertTotalAt = index + 1u;
                    }
                    continue;
                }
                if (currentGroup != 4)
                    continue;
                if (group.code() == 40) {
                    if (group.type() != DRW_Variant::DOUBLE)
                        return false;
                    if (doubleOccurrence++ != 0u)
                        angleIndices.push_back(index);
                    insertTotalAt = index + 1u;
                } else if (group.code() == 90) {
                    if (group.type() != DRW_Variant::INTEGER)
                        return false;
                    const std::size_t occurrence = longOccurrence++;
                    if (occurrence == 0u) {
                        sawHatchTransparency = true;
                    } else if (occurrence == 1u) {
                        if (totalIndex != object.groups.size())
                            return false;
                        totalIndex = index;
                        sourceTotal = group.i_val();
                    }
                    insertTotalAt = index + 1u;
                } else if (group.code() == 62 || group.code() == 290
                    || group.code() == 300) {
                    insertTotalAt = index + 1u;
                }
            }
            if (totalIndex == object.groups.size()) {
                if (desiredAngles.empty() && angleIndices.empty())
                    return true;
                if (desiredAngles.empty() || !angleIndices.empty()
                    || group4MarkerCount != 1u
                    || insertTotalAt > object.groups.size()
                    || object.groups.size()
                        >= DRW::kMaxDxfApplicationGroupPairs
                    || (object.hasRawValues
                        && object.rawValues.size() != object.groups.size()))
                    return false;
                const bool hasAsciiLexemes = object.hasRawValues
                    && std::any_of(object.rawValues.begin(),
                        object.rawValues.end(),
                        [](const std::string& value) {
                            return !value.empty();
                        });
                object.groups.insert(object.groups.begin()
                        + static_cast<std::ptrdiff_t>(insertTotalAt),
                    DRW_Variant(90,
                        static_cast<std::int32_t>(desiredAngles.size())));
                if (object.hasRawValues) {
                    object.rawValues.insert(object.rawValues.begin()
                            + static_cast<std::ptrdiff_t>(insertTotalAt),
                        hasAsciiLexemes
                            ? std::to_string(desiredAngles.size())
                            : std::string());
                    if (object.rawValues.size() != object.groups.size())
                        return false;
                }
                totalIndex = insertTotalAt;
                sourceTotal = 0;
            }
            if (!sawHatchTransparency && !desiredAngles.empty()) {
                std::size_t transparencyInsertAt = object.groups.size();
                std::string subclass;
                int styleGroup = -1;
                for (std::size_t index = 0; index < object.groups.size();
                     ++index) {
                    const DRW_Variant& group = object.groups[index];
                    if (group.code() == 100
                        && group.type() == DRW_Variant::STRING
                        && group.c_str() != nullptr) {
                        subclass = group.c_str();
                        styleGroup = -1;
                        continue;
                    }
                    if (subclass != "AcDbSectionViewStyle")
                        continue;
                    if (group.code() == 71) {
                        if (group.type() != DRW_Variant::INTEGER)
                            return false;
                        styleGroup = group.i_val();
                        if (styleGroup == 4)
                            transparencyInsertAt = index + 1u;
                        continue;
                    }
                    if (styleGroup == 4
                        && (group.code() == 90 || group.code() == 290)) {
                        transparencyInsertAt = index;
                        break;
                    }
                }
                if (transparencyInsertAt > object.groups.size()
                    || object.groups.size()
                        >= DRW::kMaxDxfApplicationGroupPairs
                    || (object.hasRawValues
                        && object.rawValues.size() != object.groups.size()))
                    return false;
                const bool hasAsciiLexemes = object.hasRawValues
                    && std::any_of(object.rawValues.begin(),
                        object.rawValues.end(),
                        [](const std::string& value) {
                            return !value.empty();
                        });
                object.groups.insert(object.groups.begin()
                        + static_cast<std::ptrdiff_t>(transparencyInsertAt),
                    DRW_Variant(90, std::int32_t{0}));
                if (object.hasRawValues) {
                    object.rawValues.insert(object.rawValues.begin()
                            + static_cast<std::ptrdiff_t>(transparencyInsertAt),
                        hasAsciiLexemes ? std::string("0") : std::string());
                    if (object.rawValues.size() != object.groups.size())
                        return false;
                }
                if (transparencyInsertAt <= totalIndex)
                    ++totalIndex;
            }
            if (sourceTotal < 0
                || sourceTotal != static_cast<std::int64_t>(angleIndices.size()))
                return false;
            const bool hasAsciiLexemes = object.hasRawValues
                && std::any_of(object.rawValues.begin(), object.rawValues.end(),
                    [](const std::string& value) { return !value.empty(); });
            object.groups[totalIndex] = DRW_Variant(90,
                static_cast<std::int32_t>(desiredAngles.size()));
            if (object.hasRawValues && !object.rawValues[totalIndex].empty())
                object.rawValues[totalIndex] =
                    std::to_string(desiredAngles.size());
            const std::size_t sourceCount = angleIndices.size();
            const std::size_t retainedCount =
                std::min(sourceCount, desiredAngles.size());
            const auto doubleLexeme = [](double value, std::string& result) {
                if (!std::isfinite(value))
                    return false;
                std::array<char, 64> text{};
                const auto encoded = std::to_chars(
                    text.data(), text.data() + text.size(), value,
                    std::chars_format::general,
                    std::numeric_limits<double>::max_digits10);
                if (encoded.ec != std::errc{})
                    return false;
                result.assign(text.data(),
                    static_cast<std::size_t>(encoded.ptr - text.data()));
                return true;
            };
            for (std::size_t index = 0; index < retainedCount; ++index) {
                std::string lexeme;
                if (!doubleLexeme(desiredAngles[index], lexeme))
                    return false;
                object.groups[angleIndices[index]] =
                    DRW_Variant(40, desiredAngles[index]);
                if (object.hasRawValues && !object.rawValues[angleIndices[index]].empty())
                    object.rawValues[angleIndices[index]] = lexeme;
            }
            if (desiredAngles.size() < sourceCount) {
                for (std::size_t index = sourceCount;
                     index > desiredAngles.size(); --index) {
                    const std::size_t eraseAt = angleIndices[index - 1u];
                    object.groups.erase(object.groups.begin()
                        + static_cast<std::ptrdiff_t>(eraseAt));
                    if (object.hasRawValues)
                        object.rawValues.erase(object.rawValues.begin()
                            + static_cast<std::ptrdiff_t>(eraseAt));
                }
            } else if (desiredAngles.size() > sourceCount) {
                std::size_t insertAt = sourceCount == 0u
                    ? totalIndex + 1u : angleIndices.back() + 1u;
                for (std::size_t index = sourceCount;
                     index < desiredAngles.size(); ++index) {
                    std::string lexeme;
                    if (!doubleLexeme(desiredAngles[index], lexeme))
                        return false;
                    object.groups.insert(object.groups.begin()
                            + static_cast<std::ptrdiff_t>(insertAt),
                        DRW_Variant(40, desiredAngles[index]));
                    if (object.hasRawValues) {
                        object.rawValues.insert(object.rawValues.begin()
                                + static_cast<std::ptrdiff_t>(insertAt),
                            hasAsciiLexemes ? lexeme : std::string());
                    }
                    ++insertAt;
                }
            }
            return !object.hasRawValues
                || object.rawValues.size() == object.groups.size();
        }

bool insertExpectedViewStyleHeaderGroup(
                DRW_RawDxfObject& object, const char* subclassName,
                const DRW_Variant& value,
                const std::string& lexeme) {
            if ((value.code() != 70 && value.code() != 90)
                || subclassName == nullptr)
                return false;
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
                if (std::string(group.c_str()) == subclassName)
                    classBegin = index + 1u;
            }
            if (classBegin == object.groups.size())
                return false;
            std::size_t headerEnd = classEnd;
            for (std::size_t index = classBegin; index < classEnd; ++index) {
                if (object.groups[index].code() != 71)
                    continue;
                headerEnd = index;
                break;
            }
            const int requestedOrder = value.code() == 70 ? 0 : 1;
            std::size_t insertAt = headerEnd;
            for (std::size_t index = classBegin; index < headerEnd; ++index) {
                const int code = object.groups[index].code();
                if (code == 70 || code == 90) {
                    const int currentOrder = code == 70 ? 0 : 1;
                    if (currentOrder == requestedOrder)
                        return false;
                    if (currentOrder > requestedOrder) {
                        insertAt = index;
                        break;
                    }
                    continue;
                }
                return false;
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
        }

struct ModelDocViewStyleExpectedRaw {
    std::vector<DRW_RawDxfObject> detail;
    std::vector<DRW_RawDxfObject> section;
};

using ModelDocViewStyleRawCollection = decltype(
    std::declval<dx_data&>().rawDetailViewStyles);
using ModelDocViewStyleRawMatcher = std::function<bool(
    const ModelDocViewStyleRawCollection&,
    const ModelDocViewStyleRawCollection&)>;
}
