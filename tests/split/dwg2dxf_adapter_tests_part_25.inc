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
bool spatialFilterCallbackCaptureAndLossGate() {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::filesystem::path directory =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-spatial-filter-capture-" + std::to_string(nonce));
    std::filesystem::create_directories(directory);

    // Non-identity affine controls in documented 4x3 wire order. The
    // test-local point mapping below validates these inputs and exact replay;
    // it is not a native clipping/rendering oracle.
    const std::array<std::array<double, 12>, 2> insertToWcsMatrices{{
        {{1.7320508075688774, -1.4999999999999998, 0.0, 1.0,
          0.9999999999999999, 2.598076211353316, 0.0, 2.0,
          0.0, 0.0, 1.0, 0.0}},
        {{3.8637033051562732, 0.12940952255126037, 0.0, 7.0,
          -1.035276180410083, 0.48296291314453416, 0.0, 8.0,
          0.0, 0.0, 2.0, 9.0}}
    }};
    const std::array<std::array<double, 12>, 2> inverseInsertMatrices{{
        {{0.43301270189221935, 0.24999999999999997, 0.0,
          -0.9330127018922193, -0.16666666666666666,
          0.2886751345948129, 0.0, -0.4106836025229592,
          0.0, 0.0, 1.0, 0.0}},
        {{0.24148145657226708, -0.06470476127563018, 0.0,
          -1.172732105800828, 0.5176380902050415,
          1.9318516525781366, 0.0, -19.078279852060383,
          0.0, 0.0, 0.5, -4.5}}
    }};
    const std::array<std::array<double, 12>, 2> clipBoundaryMatrices{{
        {{0.0, -2.0, 0.0, 5.0, 3.0, 0.0, 0.0, -4.0,
          0.0, 0.0, 1.0, 2.0}},
        {{0.0, 4.0, 0.0, -2.0, -0.5, 0.0, 0.0, 6.0,
          0.0, 0.0, 2.0, 3.0}}
    }};
    const auto matrixMatches = [](const std::vector<double>& actual,
                                  const std::array<double, 12>& expected) {
        if (actual.size() != expected.size())
            return false;
        for (std::size_t i = 0; i < expected.size(); ++i) {
            if (std::fabs(actual[i] - expected[i]) > 1e-12)
                return false;
        }
        return true;
    };
    const auto transformPoint = [](
            const std::vector<double>& matrix,
            const std::array<double, 3>& point) {
        if (matrix.size() != 12u)
            return std::array<double, 3>{{
                std::numeric_limits<double>::quiet_NaN(),
                std::numeric_limits<double>::quiet_NaN(),
                std::numeric_limits<double>::quiet_NaN()}};
        return std::array<double, 3>{{
            matrix[0] * point[0] + matrix[1] * point[1]
                + matrix[2] * point[2] + matrix[3],
            matrix[4] * point[0] + matrix[5] * point[1]
                + matrix[6] * point[2] + matrix[7],
            matrix[8] * point[0] + matrix[9] * point[1]
                + matrix[10] * point[2] + matrix[11]}};
    };
    const auto mappedPointMatches = [&transformPoint](
            const std::vector<double>& matrix,
            const std::array<double, 3>& input,
            const std::array<double, 3>& expected) {
        const auto actual = transformPoint(matrix, input);
        for (std::size_t i = 0; i < expected.size(); ++i) {
            if (std::fabs(actual[i] - expected[i]) > 1e-10)
                return false;
        }
        return true;
    };
    const std::vector<double> firstInsertToWcs(
        insertToWcsMatrices[0].begin(), insertToWcsMatrices[0].end());
    const std::vector<double> secondInsertToWcs(
        insertToWcsMatrices[1].begin(), insertToWcsMatrices[1].end());
    const std::array<double, 3> firstBlockProbe{{2.25, -3.5, 4.0}};
    const std::array<double, 3> secondBlockProbe{{-1.25, 2.5, 3.0}};
    const auto firstWcsProbe = transformPoint(firstInsertToWcs, firstBlockProbe);
    const auto secondWcsProbe = transformPoint(
        secondInsertToWcs, secondBlockProbe);
    const std::array<double, 3> clipProbe{{2.0, 1.0, 0.0}};
    const std::array<double, 3> firstClipProbe{{3.0, 2.0, 2.0}};
    const std::array<double, 3> secondClipProbe{{2.0, 5.0, 3.0}};
    const auto makeDrawing = [&](bool polygonBoundary, bool bothClipPlanes,
                                 bool reverseObjectRecords,
                                 int invalidFlagCode) {
        std::ostringstream drawing;
        drawing << "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n"
                << "9\n$XCLIPFRAME\n280\n"
                << (bothClipPlanes ? 0 : 1) << '\n'
                << "0\nENDSEC\n0\nSECTION\n2\nTABLES\n"
                << "0\nTABLE\n2\nBLOCK_RECORD\n5\n1\n330\n0\n"
                << "100\nAcDbSymbolTable\n70\n1\n"
                << "0\nBLOCK_RECORD\n5\n20\n330\n1\n"
                << "100\nAcDbSymbolTableRecord\n100\nAcDbBlockTableRecord\n"
                << "2\nB\n70\n0\n280\n1\n281\n0\n"
                << "0\nENDTAB\n0\nENDSEC\n"
                << "0\nSECTION\n2\nBLOCKS\n"
                << "0\nBLOCK\n5\n21\n330\n20\n100\nAcDbEntity\n8\n0\n"
                << "100\nAcDbBlockBegin\n2\nB\n70\n0\n10\n0\n20\n0\n30\n0\n"
                << "3\nB\n1\n\n"
                << "0\nLINE\n5\n23\n330\n20\n100\nAcDbEntity\n8\n0\n"
                << "100\nAcDbLine\n10\n1.5\n20\n2.5\n30\n0\n"
                << "11\n2.5\n21\n3.5\n31\n0\n"
                << "0\nLINE\n5\n24\n330\n20\n100\nAcDbEntity\n8\n0\n"
                << "100\nAcDbLine\n10\n5\n20\n5\n30\n0\n"
                << "11\n6\n21\n6\n31\n0\n"
                << "0\nENDBLK\n5\n22\n330\n20\n100\nAcDbEntity\n8\n0\n"
                << "100\nAcDbBlockEnd\n0\nENDSEC\n"
                << "0\nSECTION\n2\nENTITIES\n";
        const std::array<const char*, 2> insertHandles{"30", "31"};
        const std::array<const char*, 2> extensionHandles{"40", "41"};
        for (std::size_t index = 0; index < insertHandles.size(); ++index) {
            drawing << "0\nINSERT\n5\n" << insertHandles[index]
                    << "\n100\nAcDbEntity\n8\n0\n360\n"
                    << extensionHandles[index]
                    << "\n100\nAcDbBlockReference\n2\nB\n";
            if (index == 0u) {
                drawing << "10\n1\n20\n2\n30\n0\n"
                        << "41\n2\n42\n3\n43\n1\n50\n30\n";
            } else {
                drawing << "10\n7\n20\n8\n30\n9\n"
                        << "41\n4\n42\n0.5\n43\n2\n50\n-15\n";
            }
        }
        drawing << "0\nENDSEC\n0\nSECTION\n2\nOBJECTS\n";
        std::vector<std::string> objectRecords;
        objectRecords.emplace_back(
            "0\nDICTIONARY\n5\nC\n330\n0\n100\nAcDbDictionary\n"
            "280\n1\n281\n1\n");
        const std::array<const char*, 2> filterDictionaryHandles{"50", "51"};
        const std::array<const char*, 2> filterHandles{"10", "11"};
        const std::array<std::vector<std::pair<double, double>>, 2> paths =
            polygonBoundary
                ? std::array<std::vector<std::pair<double, double>>, 2>{{
                    {{1.0, 2.0}, {5.0, 2.0}, {5.0, 3.0},
                     {3.0, 3.0}, {3.0, 5.0}},
                    {{11.0, 12.0}, {15.0, 12.0}, {15.0, 13.0},
                     {13.0, 13.0}, {13.0, 15.0}}
                }}
                : std::array<std::vector<std::pair<double, double>>, 2>{{
                    {{1.0, 2.0}, {3.0, 4.0}},
                    {{11.0, 12.0}, {13.0, 14.0}}
                }};
        for (std::size_t index = 0; index < insertHandles.size(); ++index) {
            std::ostringstream extension;
            extension << "0\nDICTIONARY\n5\n" << extensionHandles[index]
                      << "\n330\n" << insertHandles[index]
                      << "\n100\nAcDbDictionary\n280\n1\n281\n1\n"
                      << "3\nACAD_FILTER\n350\n"
                      << filterDictionaryHandles[index] << '\n';
            objectRecords.push_back(extension.str());

            std::ostringstream filterDictionary;
            filterDictionary << "0\nDICTIONARY\n5\n"
                             << filterDictionaryHandles[index]
                             << "\n330\n" << extensionHandles[index]
                             << "\n100\nAcDbDictionary\n280\n1\n281\n1\n"
                             << "3\nSPATIAL\n350\n"
                             << filterHandles[index] << '\n';
            objectRecords.push_back(filterDictionary.str());

            const bool clipFront = index == 0u;
            const bool clipBack = index == 1u;
            const bool useBothPlanes = bothClipPlanes && index == 0u;
            std::ostringstream filter;
            filter << std::setprecision(
                std::numeric_limits<double>::max_digits10);
            filter << "0\nSPATIAL_FILTER\n5\n" << filterHandles[index]
                   << "\n330\n" << filterDictionaryHandles[index];
            if (index == 0u)
                filter << "\n102\n{ACAD_XDICTIONARY\n360\n60\n102\n}";
            filter << "\n100\nAcDbFilter\n100\nAcDbSpatialFilter\n"
                   << "70\n" << paths[index].size() << '\n';
            for (const auto& point : paths[index])
                filter << "10\n" << point.first << "\n20\n"
                       << point.second << '\n';
            if (polygonBoundary && index == 0u) {
                filter << "210\n0.6\n220\n0\n230\n0.8\n"
                       << "11\n9.5\n21\n-8.25\n31\n2.75\n";
            } else if (polygonBoundary) {
                filter << "210\n0\n220\n-0.6\n230\n0.8\n"
                       << "11\n-4.25\n21\n6.75\n31\n-3.5\n";
            } else if (index == 0u) {
                filter << "210\n0\n220\n0\n230\n1\n"
                       << "11\n5\n21\n6\n31\n7\n";
            } else {
                filter << "210\n0\n220\n0\n230\n1\n"
                       << "11\n5\n21\n6\n31\n7\n";
            }
            filter << "71\n"
                   << (invalidFlagCode == 71 ? 2 : (index == 0u ? 1 : 0))
                   << "\n72\n"
                   << (invalidFlagCode == 72
                           ? 2 : (clipFront || useBothPlanes ? 1 : 0))
                   << '\n';
            if (clipFront || useBothPlanes)
                filter << "40\n" << (useBothPlanes ? -1.25 : -7.25) << '\n';
            filter << "73\n"
                   << (invalidFlagCode == 73
                           ? 2 : (clipBack || useBothPlanes ? 1 : 0))
                   << '\n';
            if (clipBack || useBothPlanes)
                filter << "41\n" << (useBothPlanes ? 12.5 : 8.5) << '\n';
            for (const double value : inverseInsertMatrices[index])
                filter << "40\n" << value << '\n';
            for (const double value : clipBoundaryMatrices[index])
                filter << "40\n" << value << '\n';
            objectRecords.push_back(filter.str());
        }
        objectRecords.emplace_back(
            "0\nDICTIONARY\n5\n60\n330\n10\n"
            "100\nAcDbDictionary\n280\n1\n281\n1\n"
            "3\nACAD_XREC_ROUNDTRIP\n350\n61\n");
        objectRecords.emplace_back(
            "0\nXRECORD\n5\n61\n330\n60\n"
            "100\nAcDbXrecord\n280\n1\n"
            "1\nopaque-inversion-metadata\n90\n42\n");
        if (reverseObjectRecords)
            std::reverse(objectRecords.begin(), objectRecords.end());
        for (const std::string& record : objectRecords)
            drawing << record;
        drawing << "0\nENDSEC\n0\nEOF\n";
        return drawing.str();
    };

    const std::string sentinel =
        "existing spatial-filter destination must survive\n";
    const auto insertTransformsMatch = [](const dx_data& data) {
        if (data.mBlock == nullptr)
            return false;
        std::vector<const DRW_Insert*> inserts;
        for (const DRW_Entity* entity : data.mBlock->ent) {
            const auto* insert = dynamic_cast<const DRW_Insert*>(entity);
            if (insert != nullptr)
                inserts.push_back(insert);
        }
        if (inserts.size() != 2u)
            return false;
        std::sort(inserts.begin(), inserts.end(),
                  [](const DRW_Insert* left, const DRW_Insert* right) {
                      return left->basePoint.x < right->basePoint.x;
                  });
        const DRW_Insert& first = *inserts[0];
        const DRW_Insert& second = *inserts[1];
        return first.name == "B" && first.basePoint.x == 1.0
            && first.basePoint.y == 2.0 && first.basePoint.z == 0.0
            && first.xDictHandle == 0x40u
            && first.xscale == 2.0 && first.yscale == 3.0
            && first.zscale == 1.0
            && std::fabs(first.angle - 0.5235987755982988) < 1e-12
            && second.name == "B" && second.basePoint.x == 7.0
            && second.basePoint.y == 8.0 && second.basePoint.z == 9.0
            && second.xDictHandle == 0x41u
            && second.xscale == 4.0 && second.yscale == 0.5
            && second.zscale == 2.0
            && std::fabs(second.angle + 0.2617993877991494) < 1e-12;
    };
    for (const bool binary : {false, true}) {
      for (const bool polygonBoundary : {false, true}) {
       for (const bool bothClipPlanes : {false, true}) {
        for (const bool reverseObjectRecords : {false, true}) {
        const std::string suffix = (binary ? "binary" : "ascii")
            + std::string(polygonBoundary ? "-polygon" : "-rectangle")
            + (bothClipPlanes ? "-both-planes" : "-separate-planes")
            + (reverseObjectRecords ? "-reversed" : "-ordered");
        const std::filesystem::path source = directory / (suffix + ".dxf");
        if (binary) {
            if (!writeBinaryDxfControl(source.string(),
                                       makeDrawing(polygonBoundary,
                                                   bothClipPlanes,
                                                   reverseObjectRecords, 0),
                                       "AC1027")) {
                std::error_code ignored;
                std::filesystem::remove_all(directory, ignored);
                return fail("could not write generated Binary DXF SPATIAL_FILTER input");
            }
        } else {
            std::ofstream output(source, std::ios::binary);
            if (!output) {
                std::error_code ignored;
                std::filesystem::remove_all(directory, ignored);
                return fail("could not create generated ASCII DXF SPATIAL_FILTER input");
            }
            output << makeDrawing(polygonBoundary, bothClipPlanes,
                                  reverseObjectRecords, 0);
        }

        dx_data imported;
        dx_iface reader;
        if (!reader.fileImport(source.string(), &imported, false)) {
            std::error_code ignored;
            std::filesystem::remove_all(directory, ignored);
            return fail("generated SPATIAL_FILTER DXF did not import: "
                        + suffix);
        }
        const dx_spatialFilterImportReceipt& receipt =
            imported.spatialFilterImport;
        const auto importedFirstFilter = std::find_if(
            imported.spatialFilters.begin(), imported.spatialFilters.end(),
            [](const DRW_SpatialFilter& filter) {
                return filter.handle == 0x10u;
            });
        const auto importedSecondFilter = std::find_if(
            imported.spatialFilters.begin(), imported.spatialFilters.end(),
            [](const DRW_SpatialFilter& filter) {
                return filter.handle == 0x11u;
            });
        const auto importedFirstRaw = std::find_if(
            imported.rawSpatialFilterObjects.begin(),
            imported.rawSpatialFilterObjects.end(),
            [](const DRW_RawDxfObject& object) {
                return object.handle == 0x10u;
            });
        const auto importedSecondRaw = std::find_if(
            imported.rawSpatialFilterObjects.begin(),
            imported.rawSpatialFilterObjects.end(),
            [](const DRW_RawDxfObject& object) {
                return object.handle == 0x11u;
            });
        const auto code40Count = [](const DRW_RawDxfObject& object) {
            return static_cast<std::size_t>(std::count_if(
                object.groups.begin(), object.groups.end(),
                [](const DRW_Variant& value) { return value.code() == 40; }));
        };
        const auto dictionaryByHandle = [&imported](std::uint32_t handle) {
            return std::find_if(
                imported.dictionaries.begin(), imported.dictionaries.end(),
                [handle](const DRW_Dictionary& dictionary) {
                    return dictionary.handle == handle;
                });
        };
        const auto hasDictionaryEntry = [](
                const DRW_Dictionary& dictionary, const char* name,
                std::uint32_t handle) {
            return std::any_of(
                dictionary.m_entries.begin(), dictionary.m_entries.end(),
                [name, handle](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == name && entry.m_handle == handle;
                });
        };
        const auto filterExtension0 = dictionaryByHandle(0x40u);
        const auto filterDictionary0 = dictionaryByHandle(0x50u);
        const auto filterExtension1 = dictionaryByHandle(0x41u);
        const auto filterDictionary1 = dictionaryByHandle(0x51u);
        const auto xDictionary = dictionaryByHandle(0x60u);
        if (!receipt.successful || !receipt.captureComplete
            || receipt.generation != imported.importGeneration
            || receipt.sourceFormat != dx_source_format::DXF
            || receipt.sourceVersion != DRW::AC1027
            || !insertTransformsMatch(imported)
            || receipt.typedCallbacks != 2u || receipt.rawCallbacks != 2u
            || receipt.typedRange.begin != 0u || receipt.typedRange.end != 2u
            || receipt.rawRange.begin != 0u || receipt.rawRange.end != 2u
            || receipt.rawGroupCount
                != imported.rawSpatialFilterObjects[0].groups.size()
                    + imported.rawSpatialFilterObjects[1].groups.size()
            || receipt.retainedBytes == 0u
            || imported.dictionaries.size() < 5u
            || imported.spatialFilters.size() != 2u
            || imported.xRecords.size() != 1u
            || importedFirstFilter == imported.spatialFilters.end()
            || importedSecondFilter == imported.spatialFilters.end()
            || !matrixMatches(importedFirstFilter->m_inverseInsertTransform,
                              inverseInsertMatrices[0])
            || !matrixMatches(importedFirstFilter->m_insertTransform,
                              clipBoundaryMatrices[0])
            || !matrixMatches(importedSecondFilter->m_inverseInsertTransform,
                              inverseInsertMatrices[1])
            || !matrixMatches(importedSecondFilter->m_insertTransform,
                              clipBoundaryMatrices[1])
            || !mappedPointMatches(
                importedFirstFilter->m_inverseInsertTransform,
                firstWcsProbe, firstBlockProbe)
            || !mappedPointMatches(
                importedSecondFilter->m_inverseInsertTransform,
                secondWcsProbe, secondBlockProbe)
            || !mappedPointMatches(
                importedFirstFilter->m_insertTransform,
                clipProbe, firstClipProbe)
            || !mappedPointMatches(
                importedSecondFilter->m_insertTransform,
                clipProbe, secondClipProbe)
            || importedFirstRaw == imported.rawSpatialFilterObjects.end()
            || importedSecondRaw == imported.rawSpatialFilterObjects.end()
            || filterExtension0 == imported.dictionaries.end()
            || filterDictionary0 == imported.dictionaries.end()
            || filterExtension1 == imported.dictionaries.end()
            || filterDictionary1 == imported.dictionaries.end()
            || xDictionary == imported.dictionaries.end()
            || filterExtension0->parentHandle != 0x30u
            || !hasDictionaryEntry(*filterExtension0, "ACAD_FILTER", 0x50u)
            || filterDictionary0->parentHandle != 0x40u
            || !hasDictionaryEntry(*filterDictionary0, "SPATIAL", 0x10u)
            || filterExtension1->parentHandle != 0x31u
            || !hasDictionaryEntry(*filterExtension1, "ACAD_FILTER", 0x51u)
            || filterDictionary1->parentHandle != 0x41u
            || !hasDictionaryEntry(*filterDictionary1, "SPATIAL", 0x11u)
            || xDictionary->parentHandle != 0x10u
            || !hasDictionaryEntry(*xDictionary, "ACAD_XREC_ROUNDTRIP",
                                   0x61u)
            || importedFirstFilter->xDictHandle != 0x60u
            || !importedFirstFilter->m_clipFrontPlane
            || importedFirstFilter->m_frontDistance
                != (bothClipPlanes ? -1.25 : -7.25)
            || importedFirstFilter->m_clipBackPlane
                != bothClipPlanes
            || importedFirstFilter->m_backDistance
                != (bothClipPlanes ? 12.5 : 0.0)
            || importedFirstFilter->m_boundaryPoints.size()
                != (polygonBoundary ? 5u : 2u)
            || imported.rawSpatialFilterObjects.size() != 2u
            || code40Count(*importedFirstRaw) != 25u
            || code40Count(*importedSecondRaw) != 24u
            || importedFirstFilter->parentHandle != 0x50u
            || importedFirstRaw->name
                != "SPATIAL_FILTER"
            || importedFirstRaw->parentHandle != 0x50u) {
            std::error_code ignored;
            std::filesystem::remove_all(directory, ignored);
            return fail("SPATIAL_FILTER typed/raw capture receipt mismatch: profile="
                + suffix + " dictionaries="
                + std::to_string(imported.dictionaries.size())
                + " xrecords=" + std::to_string(imported.xRecords.size())
                + " filter-xdict="
                + std::to_string(importedFirstFilter
                    == imported.spatialFilters.end()
                        ? 0u : importedFirstFilter->xDictHandle)
                + " appdata="
                + std::to_string(importedFirstFilter
                    == imported.spatialFilters.end()
                        ? 0u : importedFirstFilter->appData.size())
                + " typed=" + std::to_string(receipt.typedCallbacks)
                + " raw=" + std::to_string(receipt.rawCallbacks)
                + " groups=" + std::to_string(receipt.rawGroupCount));
        }

        const std::filesystem::path destination =
            directory / ("existing-" + suffix + ".dxf");
        {
            std::ofstream output(destination, std::ios::binary);
            if (!output) {
                std::error_code ignored;
                std::filesystem::remove_all(directory, ignored);
                return fail("could not seed existing SPATIAL_FILTER destination");
            }
            output << sentinel;
        }
        dx_iface writer;
        const auto seedDestination = [&]() {
            std::ofstream output(destination, std::ios::binary);
            if (!output)
                return false;
            output << sentinel;
            return output.good();
        };
        const auto destinationIsSentinel = [&]() {
            std::ifstream input(destination, std::ios::binary);
            const std::string actual(
                (std::istreambuf_iterator<char>(input)),
                std::istreambuf_iterator<char>());
            return actual == sentinel;
        };
        const bool exerciseMutationGates = !binary && !polygonBoundary
            && !bothClipPlanes && !reverseObjectRecords;
        if (exerciseMutationGates) {
            const auto rejectWithoutReplacing = [&](DRW::Version target,
                                                    const char* expectedFailure) {
                return seedDestination()
                    && !writer.fileExport(destination.string(), target, binary,
                                          &imported, false, true)
                    && !imported.spatialFilterImport.ownerGraphComplete
                    && imported.spatialFilterImport.ownerGraphFailure
                        == expectedFailure
                    && destinationIsSentinel();
            };
            if (!rejectWithoutReplacing(
                    DRW::AC1024, "spatial-filter-target-version-mismatch")) {
                std::error_code ignored;
                std::filesystem::remove_all(directory, ignored);
                return fail("cross-version SPATIAL_FILTER replay was not refused transactionally");
            }

            auto childDictionary = std::find_if(
                imported.dictionaries.begin(), imported.dictionaries.end(),
                [](const DRW_Dictionary& value) {
                    return value.handle == 0x51u;
                });
            const auto malformedFilterDictionary = dictionaryByHandle(0x50u);
            if (childDictionary == imported.dictionaries.end()
                || childDictionary->m_entries.empty()
                || malformedFilterDictionary == imported.dictionaries.end()
                || malformedFilterDictionary->m_entries.empty()) {
                std::error_code ignored;
                std::filesystem::remove_all(directory, ignored);
                return fail("generated SPATIAL_FILTER graph control was incomplete");
            }

            childDictionary->m_entries.front().m_handle = 0xDEADu;
            if (!rejectWithoutReplacing(
                    DRW::AC1027,
                    "spatial-filter-target-missing-or-wrong-kind")) {
                std::error_code ignored;
                std::filesystem::remove_all(directory, ignored);
                return fail("dangling SPATIAL_FILTER dictionary edge escaped preflight");
            }
            childDictionary->m_entries.front().m_handle = 0x61u;
            if (!rejectWithoutReplacing(
                    DRW::AC1027,
                    "spatial-filter-target-missing-or-wrong-kind")) {
                std::error_code ignored;
                std::filesystem::remove_all(directory, ignored);
                return fail("wrong-kind SPATIAL_FILTER dictionary edge escaped preflight");
            }
            childDictionary->m_entries.front().m_handle = 0x11u;

            childDictionary->m_entries.front().m_handle = 0x10u;
            if (!rejectWithoutReplacing(
                    DRW::AC1027, "spatial-filter-owner-mismatch")) {
                std::error_code ignored;
                std::filesystem::remove_all(directory, ignored);
                return fail("cross-owned SPATIAL_FILTER target escaped preflight");
            }
            childDictionary->m_entries.front().m_handle = 0x11u;

            childDictionary->m_entries.push_back(
                childDictionary->m_entries.front());
            if (!rejectWithoutReplacing(
                    DRW::AC1027,
                    "spatial-filter-dictionary-key-ambiguous")) {
                std::error_code ignored;
                std::filesystem::remove_all(directory, ignored);
                return fail("duplicate SPATIAL_FILTER dictionary key escaped preflight");
            }
            childDictionary->m_entries.pop_back();

            malformedFilterDictionary->m_entries.front().m_handle = 0x40u;
            if (!rejectWithoutReplacing(
                    DRW::AC1027,
                    "spatial-filter-target-missing-or-wrong-kind")) {
                std::error_code ignored;
                std::filesystem::remove_all(directory, ignored);
                return fail("cyclic SPATIAL_FILTER dictionary graph escaped preflight");
            }
            malformedFilterDictionary->m_entries.front().m_handle = 0x10u;

            const std::uint32_t originalSecondFilterHandle =
                imported.spatialFilters[1].handle;
            imported.spatialFilters[1].handle =
                imported.spatialFilters[0].handle;
            if (!rejectWithoutReplacing(
                    DRW::AC1027,
                    "spatial-filter-handle-or-owner-ambiguous")) {
                std::error_code ignored;
                std::filesystem::remove_all(directory, ignored);
                return fail("duplicate SPATIAL_FILTER handle escaped preflight");
            }
            imported.spatialFilters[1].handle = originalSecondFilterHandle;

            const std::size_t originalTypedRangeEnd =
                imported.spatialFilterImport.typedRange.end;
            imported.spatialFilterImport.typedRange.end -= 1u;
            if (!rejectWithoutReplacing(
                    DRW::AC1027,
                    "spatial-filter-current-import-range-unproven")) {
                std::error_code ignored;
                std::filesystem::remove_all(directory, ignored);
                return fail("SPATIAL_FILTER callback count mismatch escaped preflight");
            }
            imported.spatialFilterImport.typedRange.end = originalTypedRangeEnd;

            auto& inverseTransform =
                imported.spatialFilters[0].m_inverseInsertTransform;
            const double finalInverseValue = inverseTransform.back();
            inverseTransform.pop_back();
            if (!rejectWithoutReplacing(
                    DRW::AC1027, "spatial-filter-typed-fields-invalid")) {
                std::error_code ignored;
                std::filesystem::remove_all(directory, ignored);
                return fail("partial SPATIAL_FILTER matrix escaped preflight");
            }
            inverseTransform.push_back(finalInverseValue);
        }

        if (!writer.fileExport(destination.string(), DRW::AC1027, binary,
                               &imported, false, true)
            || !imported.spatialFilterImport.ownerGraphComplete
            || !imported.spatialFilterImport.ownerGraphFailure.empty()) {
            std::error_code ignored;
            std::filesystem::remove_all(directory, ignored);
            return fail("corrected SPATIAL_FILTER graph could not be retried on the same adapter");
        }
        if (destinationIsSentinel()) {
            std::error_code ignored;
            std::filesystem::remove_all(directory, ignored);
            return fail("successful SPATIAL_FILTER retry did not replace the destination");
        }
        dx_data roundTrip;
        dx_iface roundTripReader;
        const bool roundTripImported = roundTripReader.fileImport(
            destination.string(), &roundTrip, false);
        const auto firstFilter = std::find_if(
            roundTrip.spatialFilters.begin(), roundTrip.spatialFilters.end(),
            [](const DRW_SpatialFilter& filter) {
                return !filter.m_boundaryPoints.empty()
                    && filter.m_boundaryPoints[0].x == 1.0;
            });
        const auto secondFilter = std::find_if(
            roundTrip.spatialFilters.begin(), roundTrip.spatialFilters.end(),
            [](const DRW_SpatialFilter& filter) {
                return !filter.m_boundaryPoints.empty()
                    && filter.m_boundaryPoints[0].x == 11.0;
            });
        const std::array<std::vector<std::pair<double, double>>, 2>
            expectedRectangles{{
                {{1.0, 2.0}, {3.0, 4.0}},
                {{11.0, 12.0}, {13.0, 14.0}}
            }};
        const std::array<std::vector<std::pair<double, double>>, 2>
            expectedPolygons{{
                {{1.0, 2.0}, {5.0, 2.0}, {5.0, 3.0},
                 {3.0, 3.0}, {3.0, 5.0}},
                {{11.0, 12.0}, {15.0, 12.0}, {15.0, 13.0},
                 {13.0, 13.0}, {13.0, 15.0}}
            }};
        const auto& expectedBoundaries =
            polygonBoundary ? expectedPolygons : expectedRectangles;
        const auto boundaryMatches = [](
                const DRW_SpatialFilter& filter,
                const std::vector<std::pair<double, double>>& expected) {
            if (filter.m_boundaryPoints.size() != expected.size())
                return false;
            for (std::size_t i = 0; i < expected.size(); ++i) {
                const DRW_Coord& actual = filter.m_boundaryPoints[i];
                if (actual.x != expected[i].first
                    || actual.y != expected[i].second || actual.z != 0.0)
                    return false;
            }
            return true;
        };
        const auto coordMatches = [](const DRW_Coord& actual,
                                     double x, double y, double z) {
            return actual.x == x && actual.y == y && actual.z == z;
        };
        const auto clipFrameEntry =
            roundTrip.headerC.vars.find("$XCLIPFRAME");
        const bool hasClipFrame = clipFrameEntry != roundTrip.headerC.vars.end()
            && clipFrameEntry->second != nullptr
            && clipFrameEntry->second->type() == DRW_Variant::INTEGER;
        const int clipFrame = hasClipFrame
            ? clipFrameEntry->second->content.i : -1;
        std::vector<std::pair<std::string, std::string>> objectRecordOrder;
        bool objectHandlesUnique = readDxfObjectsRecordOrder(
            destination, binary, objectRecordOrder)
            && !objectRecordOrder.empty()
            && objectRecordOrder.front().first == "DICTIONARY"
            && objectRecordOrder.front().second
                == std::to_string(roundTrip.namedObjectDictionary.handle)
            && roundTrip.namedObjectDictionary.parentHandle == 0u;
        std::set<std::string> emittedObjectHandles;
        if (objectHandlesUnique) {
            for (const auto& record : objectRecordOrder) {
                if (record.second.empty()
                    || !emittedObjectHandles.insert(record.second).second) {
                    objectHandlesUnique = false;
                    break;
                }
            }
        }
        if (!roundTripImported || roundTrip.spatialFilters.size() != 2u
            || !objectHandlesUnique
            || !insertTransformsMatch(roundTrip)
            || firstFilter == roundTrip.spatialFilters.end()
            || secondFilter == roundTrip.spatialFilters.end()
            || firstFilter->handle == 0x10u
            || firstFilter->parentHandle != 0x50u
            || !boundaryMatches(*firstFilter, expectedBoundaries[0])
            || !coordMatches(firstFilter->m_normal,
                polygonBoundary ? 0.6 : 0.0, 0.0,
                polygonBoundary ? 0.8 : 1.0)
            || !coordMatches(firstFilter->m_origin,
                polygonBoundary ? 9.5 : 5.0,
                polygonBoundary ? -8.25 : 6.0,
                polygonBoundary ? 2.75 : 7.0)
            || !firstFilter->m_displayBoundary
            || !matrixMatches(firstFilter->m_inverseInsertTransform,
                              inverseInsertMatrices[0])
            || !matrixMatches(firstFilter->m_insertTransform,
                              clipBoundaryMatrices[0])
            || !mappedPointMatches(
                firstFilter->m_inverseInsertTransform,
                firstWcsProbe, firstBlockProbe)
            || !mappedPointMatches(
                firstFilter->m_insertTransform,
                clipProbe, firstClipProbe)
            || !firstFilter->m_clipFrontPlane
            || firstFilter->m_frontDistance
                != (bothClipPlanes ? -1.25 : -7.25)
            || firstFilter->m_clipBackPlane != bothClipPlanes
            || firstFilter->m_backDistance
                != (bothClipPlanes ? 12.5 : 0.0)
            || firstFilter->xDictHandle != 0x60u
            || secondFilter->handle != 0x11u
            || secondFilter->parentHandle != 0x51u
            || !boundaryMatches(*secondFilter, expectedBoundaries[1])
            || !coordMatches(secondFilter->m_normal,
                0.0, polygonBoundary ? -0.6 : 0.0,
                polygonBoundary ? 0.8 : 1.0)
            || !coordMatches(secondFilter->m_origin,
                polygonBoundary ? -4.25 : 5.0,
                polygonBoundary ? 6.75 : 6.0,
                polygonBoundary ? -3.5 : 7.0)
            || secondFilter->m_displayBoundary
            || !matrixMatches(secondFilter->m_inverseInsertTransform,
                              inverseInsertMatrices[1])
            || !matrixMatches(secondFilter->m_insertTransform,
                              clipBoundaryMatrices[1])
            || !mappedPointMatches(
                secondFilter->m_inverseInsertTransform,
                secondWcsProbe, secondBlockProbe)
            || !mappedPointMatches(
                secondFilter->m_insertTransform,
                clipProbe, secondClipProbe)
            || secondFilter->m_clipFrontPlane
            || !secondFilter->m_clipBackPlane
            || secondFilter->m_backDistance != 8.5
            || !hasClipFrame
            || clipFrame != (bothClipPlanes ? 0 : 1)
            || roundTrip.dictionaries.size() < 5u
            || roundTrip.xRecords.size() != 1u
            || roundTrip.xRecords.front().parentHandle != 0x60u
            || roundTrip.xRecords.front().m_values.size() != 2u
            || roundTrip.xRecords.front().m_values[0].code() != 1
            || roundTrip.xRecords.front().m_values[0].type()
                != DRW_Variant::STRING
            || roundTrip.xRecords.front().m_values[0].c_str() == nullptr
            || std::string(roundTrip.xRecords.front().m_values[0].c_str())
                != "opaque-inversion-metadata"
            || roundTrip.xRecords.front().m_values[1].code() != 90
            || roundTrip.xRecords.front().m_values[1].type()
                != DRW_Variant::INTEGER
            || roundTrip.xRecords.front().m_values[1].i_val() != 42) {
            std::error_code ignored;
            std::filesystem::remove_all(directory, ignored);
            return fail("ASCII/Binary SPATIAL_FILTER output reimport mismatch: read="
                + std::to_string(roundTripImported)
                + " filters=" + std::to_string(roundTrip.spatialFilters.size())
                + " dictionaries=" + std::to_string(roundTrip.dictionaries.size()));
        }
       }
      }
      }
    }

    for (const int invalidFlagCode : {71, 72, 73}) {
        const std::filesystem::path invalidPath = directory
            / ("invalid-flag-" + std::to_string(invalidFlagCode) + ".dxf");
        {
            std::ofstream output(invalidPath, std::ios::binary);
            if (!output) {
                std::error_code ignored;
                std::filesystem::remove_all(directory, ignored);
                return fail("could not create invalid SPATIAL_FILTER flag control");
            }
            output << makeDrawing(false, false, false, invalidFlagCode);
        }
        dx_data invalidData;
        dx_iface invalidReader;
        if (invalidReader.fileImport(invalidPath.string(), &invalidData, false)
            || !invalidData.dxfReadOutcome.attempted
            || invalidData.dxfReadOutcome.operationSucceeded
            || invalidData.dxfReadOutcome.error != DRW::BAD_CODE_PARSED) {
            std::error_code ignored;
            std::filesystem::remove_all(directory, ignored);
            return fail("non-Boolean SPATIAL_FILTER flag was not rejected: "
                        + std::to_string(invalidFlagCode));
        }
    }

    std::error_code ignored;
    std::filesystem::remove_all(directory, ignored);
    return true;
}

bool retainNamedObjectCallbacks() {
    if (!spatialFilterCallbackCaptureAndLossGate())
        return false;
    struct RawSeed {
        const char* name;
        std::uint32_t handle;
        const char* handleText;
        std::uint32_t owner;
        const char* ownerText;
    };
    const auto makeDrawing = [](bool includeDefault, bool duplicateDefault,
                                bool includeFollowingRecord) {
        std::string drawing =
            "0\nSECTION\n2\nOBJECTS\n"
            "0\nDICTIONARY\n5\nC\n330\n0\n100\nAcDbDictionary\n"
            "280\n1\n281\n1\n"
            "3\nACAD_PLOTSTYLENAME\n350\n10\n"
            "3\nACAD_SCALELIST\n350\n20\n"
            "3\nAcDbVariableDictionary\n350\n21\n"
            "3\nACAD_MLINESTYLE\n350\n22\n"
            "3\nACAD_MLEADERSTYLE\n350\n23\n"
            "3\nACAD_TABLESTYLE\n350\n24\n"
            "3\nACAD_DETAILVIEWSTYLE\n350\n25\n"
            "3\nACAD_SECTIONVIEWSTYLE\n350\n26\n"
            "3\nTEST_WDFLT\n350\n27\n"
            "0\nDICTIONARY\n5\n10\n330\nC\n100\nAcDbDictionary\n"
            "280\n1\n281\n1\n"
            "0\nDICTIONARY\n5\n20\n330\nC\n100\nAcDbDictionary\n"
            "280\n1\n281\n1\n3\n1:1\n350\n107\n"
            "0\nDICTIONARY\n5\n21\n330\nC\n100\nAcDbDictionary\n"
            "280\n1\n281\n1\n3\nFIELDEVAL\n350\n12\n"
            "0\nDICTIONARY\n5\n22\n330\nC\n100\nAcDbDictionary\n"
            "280\n1\n281\n1\n3\nSTANDARD\n350\n102\n"
            "0\nDICTIONARY\n5\n23\n330\nC\n100\nAcDbDictionary\n"
            "280\n1\n281\n1\n3\nSTANDARD\n350\n103\n"
            "0\nDICTIONARY\n5\n24\n330\nC\n100\nAcDbDictionary\n"
            "280\n1\n281\n1\n3\nSTANDARD\n350\n104\n"
            "0\nDICTIONARY\n5\n25\n330\nC\n100\nAcDbDictionary\n"
            "280\n1\n281\n1\n3\nDETAIL\n350\n105\n"
            "0\nDICTIONARY\n5\n26\n330\nC\n100\nAcDbDictionary\n"
            "280\n1\n281\n1\n3\nSECTION\n350\n106\n"
            "0\nDICTIONARY\n5\n27\n330\nC\n100\nAcDbDictionary\n"
            "280\n1\n281\n1\n3\nDEFAULT\n350\n40\n"
            "0\nDICTIONARYWDFLT\n5\n40\n330\n27\n"
            "100\nAcDbDictionary\n280\n1\n281\n1\n";
        if (includeDefault)
            drawing += "340\n41\n";
        if (duplicateDefault)
            drawing += "340\n42\n";
        drawing += "3\nDEFAULT\n350\n41\n"
                   "0\nACDBPLACEHOLDER\n5\n41\n330\n40\n";
        if (includeFollowingRecord) {
            drawing +=
                "0\nDICTIONARYVAR\n5\n12\n330\n21\n"
                "100\nAcDbDictionaryVar\n280\n0\n1\nFOLLOWING_SENTINEL\n";
        }
        drawing += "0\nENDSEC\n0\nEOF\n";
        return drawing;
    };

    dx_data data;
    dx_iface iface;
    iface.cData = &data;

    // Exercise a real DXF parse: the WDFLT validity bit must survive both the
    // parser-to-adapter copy and ordinary value copies afterward; the next
    // object callback must still be delivered.
    std::string drawing = makeDrawing(true, false, true);
    dxfRW reader("named-object-callback-test");
    if (!reader.readAscii(&iface, true, drawing))
        return fail("could not parse generated DICTIONARYWDFLT callback control");
    if (data.dictionaryWithDefaults.size() != 1u
        || !data.dictionaryWithDefaults.front().hasCompleteDxfPayload()
        || !data.hasNamedObjectDictionary
        || data.namedObjectDictionary.handle != 0xCu
        || data.namedObjectDictionary.m_entries.size() != 9u
        || data.dictionaryVars.size() != 1u
        || data.dictionaryVars.front().handle != 0x12u
        || data.dictionaryVars.front().parentHandle != 0x21u
        || data.dictionaryVars.front().m_value != "FOLLOWING_SENTINEL"
        || data.rawNamedResourceObjects.size() != 1u
        || data.rawNamedResourceObjects.front().name != "DICTIONARYVAR"
        || data.rawNamedResourceObjects.front().handle != 0x12u
        || data.rawNamedResourceObjects.front().parentHandle != 0x21u)
        return fail("DICTIONARYWDFLT adapter copy lost payload-completeness evidence");

    const DRW_DictionaryWithDefault parsed =
        data.dictionaryWithDefaults.front();
    DRW_DictionaryWithDefault assigned;
    assigned = parsed;
    if (!parsed.hasCompleteDxfPayload() || !assigned.hasCompleteDxfPayload())
        return fail("DICTIONARYWDFLT copies did not preserve parsed validity");
    assigned.reset();
    if (assigned.hasCompleteDxfPayload() || assigned.m_defaultEntryHandle != 0
        || !parsed.hasCompleteDxfPayload())
        return fail("DICTIONARYWDFLT reset did not clear only the reset object's evidence");

    for (const auto& malformed : {std::make_pair(false, false),
                                   std::make_pair(true, true)}) {
        dx_data rejectedData;
        dx_iface rejectedIface;
        rejectedIface.cData = &rejectedData;
        std::string rejectedDrawing = makeDrawing(
            malformed.first, malformed.second, false);
        dxfRW rejectedReader("malformed-named-object-callback-test");
        if (rejectedReader.readAscii(
                &rejectedIface, true, rejectedDrawing)
            || !rejectedData.dictionaryWithDefaults.empty())
            return fail("missing or duplicate DICTIONARYWDFLT code 340 was accepted");
    }

    const std::array<std::pair<const char*, std::uint32_t>, 9> expectedRootEntries{{
        {"ACAD_PLOTSTYLENAME", 0x10u},
        {"ACAD_SCALELIST", 0x20u},
        {"AcDbVariableDictionary", 0x21u},
        {"ACAD_MLINESTYLE", 0x22u},
        {"ACAD_MLEADERSTYLE", 0x23u},
        {"ACAD_TABLESTYLE", 0x24u},
        {"ACAD_DETAILVIEWSTYLE", 0x25u},
        {"ACAD_SECTIONVIEWSTYLE", 0x26u},
        {"TEST_WDFLT", 0x27u}}};
    for (std::size_t index = 0; index < expectedRootEntries.size(); ++index) {
        const auto& actual = data.namedObjectDictionary.m_entries[index];
        if (actual.m_name != expectedRootEntries[index].first
            || actual.m_handle != expectedRootEntries[index].second)
            return fail("named-object root entry identity/order did not match the generated graph");
    }

    {
        // The parser routes DICTIONARYWDFLT as a typed record. The default
        // PLACEHOLDER is supplied through the same concrete adapter callback
        // used by the DWG reader, completing the rooted handle graph without
        // pretending the DXF generic-object path typed that record.
        DRW_AcDbPlaceholder placeholder;
        placeholder.handle = 0x41u;
        placeholder.parentHandle = 0x40u;
        iface.addAcDbPlaceholder(placeholder);
        placeholder.handle = 0xDEADu;

        DRW_MLineStyle mline;
        mline.handle = 0x102u;
        mline.parentHandle = 0x22u;
        iface.addMLineStyle(mline);
        mline.handle = 0xDEADu;

        DRW_MLeaderStyle mleader;
        mleader.handle = 0x103u;
        mleader.parentHandle = 0x23u;
        iface.addMLeaderStyle(&mleader);
        iface.addMLeaderStyle(nullptr);
        mleader.handle = 0xDEADu;

        DRW_TableStyle table;
        table.handle = 0x104u;
        table.parentHandle = 0x24u;
        iface.addTableStyle(table);
        table.handle = 0xDEADu;

        DRW_DetailViewStyle detail;
        detail.handle = 0x105u;
        detail.parentHandle = 0x25u;
        iface.addDetailViewStyle(detail);
        detail.handle = 0xDEADu;

        DRW_SectionViewStyle section;
        section.handle = 0x106u;
        section.parentHandle = 0x26u;
        iface.addSectionViewStyle(section);
        section.handle = 0xDEADu;

        DRW_Scale scale;
        scale.handle = 0x107u;
        scale.parentHandle = 0x20u;
        iface.addScale(scale);
        scale.handle = 0xDEADu;

        const std::array<RawSeed, 3> rawNames{{
            {"scale", 0x107u, "107", 0x20u, "20"},
            {"mLiNeStYle", 0x102u, "102", 0x22u, "22"},
            {"mleaderstyle", 0x103u, "103", 0x23u, "23"}}};
        for (const RawSeed& entry : rawNames) {
            DRW_RawDxfObject raw;
            raw.name = entry.name;
            raw.handle = entry.handle;
            raw.parentHandle = entry.owner;
            raw.groups.emplace_back(5, std::string(entry.handleText));
            raw.groups.emplace_back(330, std::string(entry.ownerText));
            iface.addRawDxfObject(raw);
            raw.handle = 0xDEADu;
            raw.groups.clear();
        }
    }

    {
        // Callback retention only: this deliberately does not exercise FIELD
        // serialization or the TABLE 344 graph gate.
        DRW_Field field;
        field.handle = 0x109u;
        field.parentHandle = 0x20u; // entity extension dictionary
        field.m_evaluatorId = "Text";
        field.m_fieldCode = "FIELD_CODE_SENTINEL";
        field.m_valueString = "FIELD_CACHE_SENTINEL";
        field.m_childHandles = {0x10Au};
        field.m_objectHandles = {0x10Bu};
        iface.addField(field);

        DRW_FieldList fieldList;
        fieldList.handle = 0x110u;
        fieldList.parentHandle = 0xCu; // NOD
        fieldList.m_fieldHandles = {field.handle};
        iface.addFieldList(fieldList);

        DRW_RawDxfObject rawField;
        rawField.name = "acdbfield";
        rawField.handle = field.handle;
        rawField.parentHandle = static_cast<std::uint32_t>(field.parentHandle);
        rawField.groups.emplace_back(5, std::string("109"));
        rawField.groups.emplace_back(330, std::string("20"));
        iface.addRawDxfObject(rawField);

        DRW_RawDxfObject rawFieldList;
        rawFieldList.name = "fieldlist";
        rawFieldList.handle = fieldList.handle;
        rawFieldList.parentHandle = static_cast<std::uint32_t>(fieldList.parentHandle);
        rawFieldList.groups.emplace_back(5, std::string("110"));
        rawFieldList.groups.emplace_back(330, std::string("C"));
        iface.addRawDxfObject(rawFieldList);

        field.m_fieldCode = "MUTATED_AFTER_CALLBACK";
        fieldList.m_fieldHandles.clear();
    }

    const auto hasIdentity = [](const auto& records, std::uint32_t handle,
                                std::uint32_t parent, DRW::TTYPE type) {
        return records.size() == 1u && records.front().handle == handle
            && records.front().parentHandle == parent
            && records.front().tType == type;
    };
    const auto& dictionary = data.dictionaryWithDefaults.front();
    if (dictionary.handle != 0x40u || dictionary.parentHandle != 0x27u
        || dictionary.tType != DRW::DICTIONARYWDFLT
        || dictionary.m_defaultEntryHandle != 0x41u
        || !hasIdentity(data.placeholders, 0x41u, 0x40u,
                        DRW::ACDBPLACEHOLDER)
        || data.mLineStyles.size() != 1u
        || data.mLineStyles.front().handle != 0x102u
        || data.mLineStyles.front().parentHandle != 0x22u
        || data.mLineStyles.front().tType != DRW::MLINESTYLE
        || data.mLeaderStyles.size() != 1u
        || data.mLeaderStyles.front().handle != 0x103u
        || data.mLeaderStyles.front().parentHandle != 0x23u
        || data.mLeaderStyles.front().tType != DRW::MLEADERSTYLE
        || data.tableStyles.size() != 1u
        || data.tableStyles.front().handle != 0x104u
        || data.tableStyles.front().parentHandle != 0x24u
        || data.tableStyles.front().tType != DRW::TABLESTYLE
        || data.detailViewStyles.size() != 1u
        || data.detailViewStyles.front().handle != 0x105u
        || data.detailViewStyles.front().parentHandle != 0x25u
        || data.detailViewStyles.front().tType != DRW::DETAILVIEWSTYLE
        || data.sectionViewStyles.size() != 1u
        || data.sectionViewStyles.front().handle != 0x106u
        || data.sectionViewStyles.front().parentHandle != 0x26u
        || data.sectionViewStyles.front().tType != DRW::SECTIONVIEWSTYLE
        || data.scales.size() != 1u
        || data.scales.front().handle != 0x107u
        || data.scales.front().parentHandle != 0x20u
        || data.scales.front().tType != DRW::SCALE
        || data.dictionaryVars.size() != 1u
        || data.dictionaryVars.front().handle != 0x12u
        || data.dictionaryVars.front().tType != DRW::DICTIONARYVAR
        || data.rawNamedResourceObjects.size() != 4u
        || data.fields.size() != 1u
        || data.fields.front().handle != 0x109u
        || data.fields.front().parentHandle != 0x20u
        || data.fields.front().m_fieldCode != "FIELD_CODE_SENTINEL"
        || data.fields.front().m_childHandles != std::vector<std::uint32_t>{0x10Au}
        || data.fields.front().m_objectHandles != std::vector<std::uint32_t>{0x10Bu}
        || data.fieldLists.size() != 1u
        || data.fieldLists.front().handle != 0x110u
        || data.fieldLists.front().parentHandle != 0xCu
        || data.fieldLists.front().m_fieldHandles != std::vector<std::uint32_t>{0x109u}
        || data.rawFields.size() != 1u
        || data.rawFields.front().name != "acdbfield"
        || data.rawFields.front().handle != 0x109u
        || data.rawFields.front().parentHandle != 0x20u
        || data.rawFieldLists.size() != 1u
        || data.rawFieldLists.front().name != "fieldlist"
        || data.rawFieldLists.front().handle != 0x110u
        || data.rawFieldLists.front().parentHandle != 0xCu
        || data.unmodeledDxfObjectSeen)
        return fail("named-object callbacks were not retained as owned values");
    const std::array<RawSeed, 4> expectedRaw{{
        {"DICTIONARYVAR", 0x12u, "12", 0x21u, "21"},
        {"scale", 0x107u, "107", 0x20u, "20"},
        {"mLiNeStYle", 0x102u, "102", 0x22u, "22"},
        {"mleaderstyle", 0x103u, "103", 0x23u, "23"}}};
    for (const RawSeed& expected : expectedRaw) {
        const auto matches = std::count_if(
            data.rawNamedResourceObjects.begin(),
            data.rawNamedResourceObjects.end(),
            [&expected](const DRW_RawDxfObject& raw) {
                return raw.name == expected.name
                    && raw.handle == expected.handle
                    && raw.parentHandle == expected.owner
                    && std::count_if(raw.groups.begin(), raw.groups.end(),
                        [&expected](const DRW_Variant& group) {
                            return group.code() == 5
                                && group.type() == DRW_Variant::STRING
                                && std::string(group.c_str())
                                    == expected.handleText;
                        }) == 1
                    && std::count_if(raw.groups.begin(), raw.groups.end(),
                        [&expected](const DRW_Variant& group) {
                            return group.code() == 330
                                && group.type() == DRW_Variant::STRING
                                && std::string(group.c_str())
                                    == expected.ownerText;
                        }) == 1;
            });
        if (matches != 1)
            return fail(std::string("raw named-resource companion identity/count mismatch: ")
                + expected.name);
    }
    if (!retainModelDocViewStyleCallbacks()
        || !retainDataLinkCallbackAndFailClosed()
        || !retainPlotSettingsCallbackAndFailClosed()
        || !retainRenderSettingsCallbackAndFailClosed()
        || !parseFieldDxfCallback() || !rejectUnserializableFieldCarriers()
        || !validateAutoCadFieldGraph() || !retainTableCallback())
        return false;

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::filesystem::path directory =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-unmodeled-object-" + std::to_string(nonce));
    if (!std::filesystem::create_directory(directory))
        return fail("could not create isolated unmodeled-object directory");
    struct Cleanup {
        std::filesystem::path directory;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove_all(directory, error);
        }
    } cleanup{directory};
    dx_data unmodeledData;
    dx_iface unmodeledIface;
    unmodeledIface.cData = &unmodeledData;
    std::string unmodeledDrawing =
        "0\nSECTION\n2\nOBJECTS\n"
        "0\nDICTIONARY\n5\nC\n330\n0\n100\nAcDbDictionary\n"
        "280\n1\n281\n1\n"
        "0\nUNMODELED_OBJECT_SENTINEL\n5\n900\n330\nC\n"
        "100\nAcDbUnmodeledObject\n1\nopaque sentinel\n"
        "0\nENDSEC\n0\nEOF\n";
    dxfRW unmodeledReader("unmodeled-object-callback-test");
    const std::filesystem::path refusedOutput =
        directory / "must-not-publish.dxf";
    if (!unmodeledReader.readAscii(&unmodeledIface, true, unmodeledDrawing)
        || !unmodeledData.unmodeledDxfObjectSeen
        || unmodeledIface.fileExport(refusedOutput.string(), DRW::AC1021,
                                     false, &unmodeledData, false, true)
        || std::filesystem::exists(refusedOutput))
        return fail("strict export silently omitted an unmodeled OBJECTS record");
    return true;
}

bool verifyAssociativeOwnerGraphControls(
        const std::filesystem::path& directory, std::error_code& filesystemError) {
    const auto ownerGraphDrawing = [](const std::string& dictionaryOwner,
                                      const std::string& dictionaryEntries,
                                      const std::string& actionOwner) {
        std::string drawing =
            "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n"
            "0\nENDSEC\n0\nSECTION\n2\nOBJECTS\n"
            "0\nDICTIONARY\n5\nC\n330\n0\n100\nAcDbDictionary\n"
            "280\n1\n281\n1\n3\nACAD_ASSOCIATIONS\n360\n20\n"
            "0\nDICTIONARY\n5\n20\n330\n" + dictionaryOwner
            + "\n100\nAcDbDictionary\n280\n1\n281\n1\n"
            + dictionaryEntries
            + "0\nACDBASSOCACTION\n5\n50\n330\n" + actionOwner
            + "\n100\nAcDbAssocAction\n90\n7\n";
        drawing +=
            "0\nDICTIONARYVAR\n5\n51\n330\n20\n"
            "100\nAcDbDictionaryVar\n280\n0\n"
            "1\nOWNER_CHAIN_SENTINEL\n";
        drawing += "0\nENDSEC\n0\nEOF\n";
        return drawing;
    };
    const auto verifyUnrootedOwnerGraph = [&](const std::string& stem,
                                               const std::string& drawing,
                                               bool binary) {
        const std::filesystem::path path = directory
            / (stem + (binary ? "-binary.dxf" : "-ascii.dxf"));
        if (binary) {
            if (!writeBinaryDxfControl(path.string(), drawing))
                return false;
        } else {
            std::ofstream output(path, std::ios::binary);
            if (!output)
                return fail("could not create generated associative owner-graph control");
            output.write(drawing.data(),
                         static_cast<std::streamsize>(drawing.size()));
            if (!output)
                return fail("could not write generated associative owner-graph control");
        }
        dx_data graphData;
        dx_iface graphImporter;
        if (!graphImporter.fileImport(path.string(), &graphData, false))
            return fail("generated associative negative owner-graph control was rejected");
        const dx_associativeDxfImportReceipt& graphReceipt =
            graphData.associativeDxfImport;
        if (!graphReceipt.captureComplete
            || !graphReceipt.handleCodeScanComplete
            || !graphReceipt.ownerChainScanComplete
            || graphReceipt.retainedRecords != 1u
            || graphReceipt.rootedOwnerChains != 0u
            || graphReceipt.qualifiedRecords != 0u
            || graphData.associativeObjects.size() != 1u
            || graphData.dictionaryVars.size() != 1u
            || graphData.dictionaryVars.front().m_value
                != "OWNER_CHAIN_SENTINEL")
            return fail("associative graph with an incomplete owner chain was rooted or lost its following object");
        return true;
    };
    const std::string completeActionDictionaryEntry =
        "3\nACDBASSOCACTION\n360\n50\n";
    const std::string unrelatedDictionaryEntry =
        "3\nACAD_UNUSED_ENTRY\n360\n51\n";
    const std::array<std::pair<const char*, std::string>, 3> unrootedGraphs{{
        {"missing-dictionary-membership", ownerGraphDrawing(
            "C", unrelatedDictionaryEntry, "20")},
        {"unknown-intermediate-owner", ownerGraphDrawing(
            "C", completeActionDictionaryEntry, "51")},
        {"owner-cycle", ownerGraphDrawing(
            "50", completeActionDictionaryEntry, "20")}
    }};
    class AmbiguousDictionaryProbe final : public dx_iface {
    public:
        void addDictionary(const DRW_Dictionary& data) override {
            dx_iface::addDictionary(data);
            if (data.handle == 0x20u)
                dx_iface::addDictionary(data);
        }
    };
    const auto verifyAmbiguousDictionary = [&](bool binary) {
        const std::string stem = "ambiguous-dictionary-owner"
            + std::string(binary ? "-binary.dxf" : "-ascii.dxf");
        const std::filesystem::path path = directory / stem;
        const std::string drawing = ownerGraphDrawing(
            "C", completeActionDictionaryEntry, "20");
        if (binary) {
            if (!writeBinaryDxfControl(path.string(), drawing))
                return false;
        } else {
            std::ofstream output(path, std::ios::binary);
            if (!output)
                return fail("could not create generated ambiguous dictionary control");
            output.write(drawing.data(),
                         static_cast<std::streamsize>(drawing.size()));
            if (!output)
                return fail("could not write generated ambiguous dictionary control");
        }
        dx_data graphData;
        AmbiguousDictionaryProbe graphImporter;
        if (!graphImporter.fileImport(path.string(), &graphData, false))
            return fail("generated ambiguous dictionary control was rejected before owner scan");
        const dx_associativeDxfImportReceipt& receipt =
            graphData.associativeDxfImport;
        if (!receipt.captureComplete || !receipt.handleCodeScanComplete
            || !receipt.ownerChainScanComplete
            || receipt.retainedRecords != 1u
            || receipt.rootedOwnerChains != 0u
            || receipt.qualifiedRecords != 0u
            || graphData.dictionaries.size() != 2u
            || graphData.associativeObjects.size() != 1u
            || graphData.dictionaryVars.size() != 1u
            || graphData.dictionaryVars.front().m_value
                != "OWNER_CHAIN_SENTINEL")
            return fail("ambiguous dictionary callback identity rooted an associative owner chain or lost its sentinel");
        return true;
    };
    for (const auto& graph : unrootedGraphs) {
        if (!verifyUnrootedOwnerGraph(graph.first, graph.second, false)
            || !verifyUnrootedOwnerGraph(graph.first, graph.second, true))
            return false;
    }
    if (!verifyAmbiguousDictionary(false)
        || !verifyAmbiguousDictionary(true))
        return false;

    const std::string priorGenerationDictionary =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n"
        "0\nENDSEC\n0\nSECTION\n2\nOBJECTS\n"
        "0\nDICTIONARY\n5\nC\n330\n0\n100\nAcDbDictionary\n"
        "280\n1\n281\n1\n3\nACAD_ASSOCIATIONS\n360\n20\n"
        "0\nDICTIONARY\n5\n20\n330\nC\n100\nAcDbDictionary\n"
        "280\n1\n281\n1\n3\nACDBASSOCACTION\n360\n50\n"
        "0\nENDSEC\n0\nEOF\n";
    const std::string currentGenerationWithoutDictionary =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n"
        "0\nENDSEC\n0\nSECTION\n2\nOBJECTS\n"
        "0\nDICTIONARY\n5\nC\n330\n0\n100\nAcDbDictionary\n"
        "280\n1\n281\n1\n3\nACAD_ASSOCIATIONS\n360\n20\n"
        "0\nACDBASSOCACTION\n5\n50\n330\n20\n"
        "100\nAcDbAssocAction\n90\n7\n"
        "0\nDICTIONARYVAR\n5\n51\n330\n20\n"
        "100\nAcDbDictionaryVar\n280\n0\n1\nGENERATION_SENTINEL\n"
        "0\nENDSEC\n0\nEOF\n";
    const std::string currentGenerationWithoutRoot =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n"
        "0\nENDSEC\n0\nSECTION\n2\nOBJECTS\n"
        "0\nACDBASSOCACTION\n5\n50\n330\n20\n"
        "100\nAcDbAssocAction\n90\n7\n"
        "0\nDICTIONARYVAR\n5\n51\n330\n20\n"
        "100\nAcDbDictionaryVar\n280\n0\n1\nGENERATION_SENTINEL\n"
        "0\nENDSEC\n0\nEOF\n";
    const auto writeGenerationControl = [&](const std::filesystem::path& path,
                                             const std::string& drawing,
                                             bool binary) {
        if (binary)
            return writeBinaryDxfControl(path.string(), drawing);
        std::ofstream output(path, std::ios::binary);
        if (!output)
            return false;
        output.write(drawing.data(),
                     static_cast<std::streamsize>(drawing.size()));
        return static_cast<bool>(output);
    };
    const std::array<bool, 2> ownerGraphEncodings{{false, true}};
    for (const bool binary : ownerGraphEncodings) {
        const std::string suffix = binary ? "-binary.dxf" : "-ascii.dxf";
        const std::filesystem::path priorPath = directory
            / ("prior-generation-dictionary" + suffix);
        const std::filesystem::path currentPath = directory
            / ("current-generation-dictionary-omission" + suffix);
        if (!writeGenerationControl(priorPath, priorGenerationDictionary,
                                   binary)
            || !writeGenerationControl(
                currentPath, currentGenerationWithoutDictionary, binary))
            return fail("could not create associative generation-boundary controls");
        dx_data reusedData;
        dx_iface reusedImporter;
        if (!reusedImporter.fileImport(priorPath.string(), &reusedData, false)
            || reusedData.dictionaries.size() != 1u
            || !reusedData.associativeDxfImport
                    .namedObjectDictionaryCallbackSeen
            || reusedData.associativeDxfImport.dictionaryRange.begin != 0u
            || reusedData.associativeDxfImport.dictionaryRange.end != 1u)
            return fail("prior-generation dictionary control was not retained");
        if (!reusedImporter.fileImport(currentPath.string(), &reusedData,
                                       false))
            return fail("current-generation associative control was rejected");
        const dx_associativeDxfImportReceipt& generationReceipt =
            reusedData.associativeDxfImport;
        if (!generationReceipt.captureComplete
            || !generationReceipt.handleCodeScanComplete
            || !generationReceipt.ownerChainScanComplete
            || generationReceipt.dictionaryRange.begin != 1u
            || generationReceipt.dictionaryRange.end != 1u
            || generationReceipt.retainedRecords != 1u
            || generationReceipt.rootedOwnerChains != 0u
            || generationReceipt.qualifiedRecords != 0u
            || reusedData.dictionaries.size() != 1u
            || reusedData.associativeObjects.size() != 1u
            || reusedData.dictionaryVars.empty()
            || reusedData.dictionaryVars.back().m_value
                != "GENERATION_SENTINEL")
            return fail("stale dictionary from an earlier import generation rooted an unowned associative record");

        const std::filesystem::path missingRootPath = directory
            / ("current-generation-nod-omission" + suffix);
        if (!writeGenerationControl(missingRootPath,
                                   currentGenerationWithoutRoot, binary))
            return fail("could not create current-generation missing-NOD control");
        dx_data staleRootData;
        dx_iface staleRootImporter;
        if (!staleRootImporter.fileImport(priorPath.string(), &staleRootData,
                                          false)
            || !staleRootImporter.fileImport(missingRootPath.string(),
                                             &staleRootData, false))
            return fail("current-generation missing-NOD control was rejected");
        const dx_associativeDxfImportReceipt& missingRootReceipt =
            staleRootData.associativeDxfImport;
        if (!missingRootReceipt.captureComplete
            || !missingRootReceipt.handleCodeScanComplete
            || missingRootReceipt.ownerChainScanComplete
            || missingRootReceipt.namedObjectDictionaryCallbackSeen
            || missingRootReceipt.rootedOwnerChains != 0u
            || missingRootReceipt.qualifiedRecords != 0u
            || staleRootData.hasNamedObjectDictionary != true
            || staleRootData.associativeObjects.size() != 1u
            || staleRootData.dictionaryVars.empty()
            || staleRootData.dictionaryVars.back().m_value
                != "GENERATION_SENTINEL")
            return fail("stale NOD from an earlier import generation was accepted as current owner evidence");
    }

    class AmbiguousNodProbe final : public dx_iface {
    public:
        void addNamedObjectDictionary(const DRW_Dictionary& data) override {
            dx_iface::addNamedObjectDictionary(data);
            dx_iface::addNamedObjectDictionary(data);
        }
    };
    for (const bool binary : ownerGraphEncodings) {
        const std::string suffix = binary ? "-binary.dxf" : "-ascii.dxf";
        const std::filesystem::path path = directory
            / ("ambiguous-current-generation-nod" + suffix);
        if (!writeGenerationControl(
                path, ownerGraphDrawing("C", completeActionDictionaryEntry,
                                        "20"),
                binary))
            return fail("could not create ambiguous current-generation NOD control");
        dx_data ambiguousNodData;
        AmbiguousNodProbe ambiguousNodImporter;
        if (!ambiguousNodImporter.fileImport(path.string(),
                                             &ambiguousNodData, false))
            return fail("ambiguous current-generation NOD control was rejected");
        const dx_associativeDxfImportReceipt& ambiguousNodReceipt =
            ambiguousNodData.associativeDxfImport;
        if (!ambiguousNodReceipt.captureComplete
            || !ambiguousNodReceipt.handleCodeScanComplete
            || ambiguousNodReceipt.ownerChainScanComplete
            || !ambiguousNodReceipt.namedObjectDictionaryCallbackSeen
            || !ambiguousNodReceipt.namedObjectDictionaryCallbackAmbiguous
            || ambiguousNodReceipt.rootedOwnerChains != 0u
            || ambiguousNodReceipt.qualifiedRecords != 0u
            || ambiguousNodData.associativeObjects.size() != 1u
            || ambiguousNodData.dictionaryVars.size() != 1u
            || ambiguousNodData.dictionaryVars.front().m_value
                != "OWNER_CHAIN_SENTINEL")
            return fail("ambiguous current-generation NOD callback identity was accepted as owner evidence");
    }

    std::filesystem::remove_all(directory, filesystemError);
    if (filesystemError)
        return fail("could not remove scratch associative callback controls");
    return true;
}

template <typename CallbackProbe, typename MakeDrawing, typename Next>
bool verifyAssociativeGeometryAndLimits(
        const std::filesystem::path& directory, const MakeDrawing& makeDrawing,
        const Next& next) {
    const std::string geomDependencyDrawing =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n"
        "0\nENDSEC\n0\nSECTION\n2\nOBJECTS\n"
        "0\nACDBASSOCGEOMDEPENDENCY\n5\n70\n330\n20\n"
        "100\nAcDbAssocDependency\n90\n1\n90\n0\n"
        "290\n1\n290\n1\n290\n1\n290\n1\n90\n-10000\n"
        "330\n21\n290\n0\n330\n22\n330\n23\n360\n24\n90\n7\n"
        "100\nAcDbAssocGeomDependency\n90\n0\n290\n1\n"
        "100\nAcDbAssocPersSubentId\n"
        "1\nAcDbAssocSingleEdgePersSubentId\n290\n0\n"
        "0\nENDSEC\n0\nEOF\n";
    for (const bool binary : {false, true}) {
        const std::filesystem::path path = directory
            / (binary ? "geom-dependency-binary.dxf"
                      : "geom-dependency-ascii.dxf");
        if (binary) {
            if (!writeBinaryDxfControl(path.string(),
                                       geomDependencyDrawing))
                return fail("could not create generated binary geometry-dependency control");
        } else {
            std::ofstream output(path, std::ios::binary);
            if (!output)
                return fail("could not create generated ASCII geometry-dependency control");
            output.write(geomDependencyDrawing.data(),
                         static_cast<std::streamsize>(
                             geomDependencyDrawing.size()));
            if (!output)
                return fail("could not write generated ASCII geometry-dependency control");
        }
        dx_data geomDependencyData;
        CallbackProbe geomDependencyProbe;
        if (!geomDependencyProbe.fileImport(path.string(),
                                            &geomDependencyData, false)
            || geomDependencyProbe.associative.size() != 1u
            || geomDependencyData.associativeObjects.size() != 1u) {
            return fail(binary
                ? "generated binary geometry-dependency subclass control was rejected"
                : "generated ASCII geometry-dependency subclass control was rejected");
        }
        const DRW_AssociativeObject& geomDependency =
            geomDependencyData.associativeObjects.front();
        if (!geomDependency.m_geomDependencyFieldsParsed
            || geomDependency.m_geomClassVersion != 0
            || !geomDependency.m_geomEnabled
            || geomDependency.m_geomPersistentSubentityClassName
                != "AcDbAssocSingleEdgePersSubentId"
            || geomDependency.m_geomDependentOnCompoundObject) {
            return fail(binary
                ? "binary geometry-dependency subclass fields were not retained"
                : "ASCII geometry-dependency subclass fields were not retained");
        }
    }

    const std::string edgeGeomDependencyDrawing =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n"
        "0\nENDSEC\n0\nSECTION\n2\nOBJECTS\n"
        "0\nACDBASSOCGEOMDEPENDENCY\n5\n71\n330\n20\n"
        "100\nAcDbAssocDependency\n90\n1\n90\n0\n"
        "290\n1\n290\n1\n290\n1\n290\n1\n90\n-10000\n"
        "330\n21\n290\n0\n330\n22\n330\n23\n360\n24\n90\n7\n"
        "100\nAcDbAssocGeomDependency\n90\n0\n290\n1\n"
        "100\nAcDbAssocPersSubentId\n"
        "1\nAcDbAssocEdgePersSubentId\n90\n2\n90\n1234\n90\n5678\n"
        "290\n1\n0\nENDSEC\n0\nEOF\n";
    for (const bool binary : {false, true}) {
        const std::filesystem::path path = directory
            / (binary ? "edge-geom-dependency-binary.dxf"
                      : "edge-geom-dependency-ascii.dxf");
        if (binary) {
            if (!writeBinaryDxfControl(path.string(),
                                       edgeGeomDependencyDrawing))
                return fail("could not create generated binary Edge dependency control");
        } else {
            std::ofstream output(path, std::ios::binary);
            if (!output)
                return fail("could not create generated ASCII Edge dependency control");
            output.write(edgeGeomDependencyDrawing.data(),
                         static_cast<std::streamsize>(
                             edgeGeomDependencyDrawing.size()));
            if (!output)
                return fail("could not write generated ASCII Edge dependency control");
        }
        dx_data edgeData;
        CallbackProbe edgeProbe;
        if (!edgeProbe.fileImport(path.string(), &edgeData, false)
            || edgeData.associativeObjects.size() != 1u
            || edgeProbe.associative.size() != 1u) {
            return fail(binary
                ? "generated binary Edge dependency control was rejected"
                : "generated ASCII Edge dependency control was rejected");
        }
        const DRW_AssociativeObject& edge =
            edgeData.associativeObjects.front();
        if (!edge.m_geomDependencyFieldsParsed
            || !edge.m_dependencyWireComplete
            || !edge.m_geomPersistentSubentityFieldsParsed
            || edge.m_geomPersistentSubentityClassName
                != "AcDbAssocEdgePersSubentId"
            || edge.m_geomPersistentSubentityClassVersion != 2
            || edge.m_geomPersistentSubentityIndex1 != 1234
            || edge.m_geomPersistentSubentityIndex2 != 5678
            || !edge.m_geomDependentOnCompoundObject) {
            return fail(binary
                ? "binary Edge persistent-subentity fields were not retained"
                : "ASCII Edge persistent-subentity fields were not retained");
        }
    }

    std::string incompleteEdgeDrawing = edgeGeomDependencyDrawing;
    const std::string lastIndex = "90\n5678\n";
    const std::size_t lastIndexPosition =
        incompleteEdgeDrawing.find(lastIndex);
    if (lastIndexPosition == std::string::npos)
        return fail("could not prepare incomplete Edge dependency control");
    incompleteEdgeDrawing.erase(lastIndexPosition, lastIndex.size());
    for (const bool binary : {false, true}) {
        const std::filesystem::path path = directory
            / (binary ? "edge-geom-dependency-missing-index-binary.dxf"
                      : "edge-geom-dependency-missing-index-ascii.dxf");
        if (binary) {
            if (!writeBinaryDxfControl(path.string(), incompleteEdgeDrawing))
                return fail("could not create incomplete binary Edge dependency control");
        } else {
            std::ofstream output(path, std::ios::binary);
            if (!output)
                return fail("could not create incomplete ASCII Edge dependency control");
            output.write(incompleteEdgeDrawing.data(),
                         static_cast<std::streamsize>(
                             incompleteEdgeDrawing.size()));
            if (!output)
                return fail("could not write incomplete ASCII Edge dependency control");
        }
        dx_data incompleteData;
        CallbackProbe incompleteProbe;
        if (!incompleteProbe.fileImport(path.string(), &incompleteData, false)
            || incompleteData.associativeObjects.size() != 1u
            || incompleteData.associativeObjects.front()
                   .m_geomDependencyFieldsParsed
            || incompleteData.associativeObjects.front()
                   .m_geomPersistentSubentityFieldsParsed
            || incompleteData.associativeObjects.front()
                   .m_dependencyWireComplete) {
            return fail(binary
                ? "incomplete binary Edge payload was promoted as complete"
                : "incomplete ASCII Edge payload was promoted as complete");
        }
    }

    const auto makeGroupLimitDrawing = [](bool overLimit) {
        std::string drawing =
            "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n"
            "0\nENDSEC\n0\nSECTION\n2\nOBJECTS\n"
            "0\nACDBASSOCACTION\n5\n50\n330\n20\n"
            "100\nAcDbAssocAction\n";
        constexpr std::size_t commonGroupCount = 3u;
        const std::size_t bodyGroupCount =
            DRW::kMaxDxfRawRecordGroups - commonGroupCount
            + (overLimit ? 1u : 0u);
        drawing.reserve(drawing.size() + bodyGroupCount * 7u + 160u);
        for (std::size_t index = 0; index < bodyGroupCount; ++index)
            drawing += "301\nR\n";
        drawing +=
            "0\nDICTIONARYVAR\n5\n51\n330\n20\n"
            "100\nAcDbDictionaryVar\n280\n0\n1\nFOLLOWING_GROUP_LIMIT_SENTINEL\n"
            "0\nENDSEC\n0\nEOF\n";
        return drawing;
    };
    const std::filesystem::path exactGroupLimitPath =
        directory / "exact-group-limit.dxf";
    const std::string exactGroupLimitDrawing = makeGroupLimitDrawing(false);
    {
        std::ofstream output(exactGroupLimitPath, std::ios::binary);
        if (!output)
            return fail("could not create exact associative group-limit control");
        output.write(exactGroupLimitDrawing.data(),
                     static_cast<std::streamsize>(
                         exactGroupLimitDrawing.size()));
        if (!output)
            return fail("could not write exact associative group-limit control");
    }
    dx_data exactGroupLimitData;
    CallbackProbe exactGroupLimitProbe;
    if (!exactGroupLimitProbe.fileImport(
            exactGroupLimitPath.string(), &exactGroupLimitData, false)
        || exactGroupLimitProbe.associative.size() != 1u
        || exactGroupLimitData.rawAssociativeObjects.size() != 1u
        || exactGroupLimitData.rawAssociativeObjects.front().groups.size()
            != DRW::kMaxDxfRawRecordGroups
        || exactGroupLimitProbe.dictionaryVarCallbacks != 1u)
        return fail("associative raw capture did not admit the exact record-group limit");

    const std::filesystem::path overGroupLimitPath =
        directory / "over-group-limit.dxf";
    const std::string overGroupLimitDrawing = makeGroupLimitDrawing(true);
    {
        std::ofstream output(overGroupLimitPath, std::ios::binary);
        if (!output)
            return fail("could not create over-limit associative group control");
        output.write(overGroupLimitDrawing.data(),
                     static_cast<std::streamsize>(
                         overGroupLimitDrawing.size()));
        if (!output)
            return fail("could not write over-limit associative group control");
    }
    dx_data overGroupLimitData;
    CallbackProbe overGroupLimitProbe;
    if (overGroupLimitProbe.fileImport(
            overGroupLimitPath.string(), &overGroupLimitData, false)
        || !overGroupLimitProbe.associative.empty()
        || !overGroupLimitData.associativeObjects.empty()
        || !overGroupLimitData.rawAssociativeObjects.empty()
        || overGroupLimitProbe.dictionaryVarCallbacks != 0u)
        return fail("over-limit associative record published itself or a following callback");

    const std::string malformed =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n"
        "0\nENDSEC\n0\nSECTION\n2\nOBJECTS\n"
        "0\nACDBASSOCACTION\n5\n50\n330\nNOT_A_HANDLE\n"
        "100\nAcDbAssocAction\n301\nMUST_NOT_PUBLISH\n"
        "0\nDICTIONARYVAR\n5\n51\n330\n20\n"
        "100\nAcDbDictionaryVar\n280\n0\n1\nLATE_SENTINEL\n"
        "0\nENDSEC\n0\nEOF\n";
    const std::filesystem::path malformedPath = directory / "malformed.dxf";
    {
        std::ofstream output(malformedPath, std::ios::binary);
        if (!output)
            return fail("could not create malformed associative DXF control");
        output.write(malformed.data(),
                     static_cast<std::streamsize>(malformed.size()));
    }
    dx_data malformedData;
    CallbackProbe malformedProbe;
    std::ostringstream malformedDiagnostics;
    std::ostringstream malformedOutput;
    std::streambuf* previousError = std::cerr.rdbuf(
        malformedDiagnostics.rdbuf());
    std::streambuf* previousOutput = std::cout.rdbuf(malformedOutput.rdbuf());
    const bool malformedImported = malformedProbe.fileImport(
        malformedPath.string(), &malformedData, false);
    std::cerr.rdbuf(previousError);
    std::cout.rdbuf(previousOutput);
    if (malformedImported
        || !malformedProbe.associative.empty()
        || !malformedData.associativeObjects.empty()
        || !malformedData.rawAssociativeObjects.empty()
        || std::any_of(malformedProbe.rawObjects.begin(),
            malformedProbe.rawObjects.end(), [](const DRW_RawDxfObject& raw) {
                return raw.name == "ACDBASSOCACTION";
            })
        || malformedProbe.dictionaryVarCallbacks != 0u)
        return fail("malformed associative record published itself or a later callback");

    const std::filesystem::path truncatedPath = directory / "truncated.dxf";
    if (!writeBinaryDxfControl(
            truncatedPath.string(), makeDrawing(false)))
        return false;
    std::ifstream binaryInput(truncatedPath, std::ios::binary);
    std::string binaryBytes((std::istreambuf_iterator<char>(binaryInput)),
                            std::istreambuf_iterator<char>());
    const std::size_t endSection = binaryBytes.rfind("ENDSEC");
    if (binaryInput.bad() || endSection == std::string::npos
        || endSection == 0u || binaryBytes[endSection - 1u] != '\0')
        return fail("could not locate the generated binary OBJECTS boundary for truncation");
    binaryBytes.resize(endSection - 1u);
    {
        std::ofstream output(truncatedPath, std::ios::binary | std::ios::trunc);
        if (!output)
            return fail("could not truncate generated binary associative control");
        output.write(binaryBytes.data(),
                     static_cast<std::streamsize>(binaryBytes.size()));
    }
    dx_data truncatedData;
    CallbackProbe truncatedProbe;
    std::ostringstream truncatedDiagnostics;
    std::ostringstream truncatedOutput;
    previousError = std::cerr.rdbuf(truncatedDiagnostics.rdbuf());
    previousOutput = std::cout.rdbuf(truncatedOutput.rdbuf());
    const bool truncatedImported = truncatedProbe.fileImport(
        truncatedPath.string(), &truncatedData, false);
    std::cerr.rdbuf(previousError);
    std::cout.rdbuf(previousOutput);
    if (truncatedImported
        || !truncatedProbe.associative.empty()
        || !truncatedData.associativeObjects.empty()
        || !truncatedData.rawAssociativeObjects.empty()
        || std::any_of(truncatedProbe.rawObjects.begin(),
            truncatedProbe.rawObjects.end(), [](const DRW_RawDxfObject& raw) {
                return raw.name == "ACDBASSOCACTION";
            })
        || truncatedProbe.dictionaryVarCallbacks != 0u)
        return fail("truncated associative record published before its boundary");

    return next();
}

template <typename CallbackProbe, typename MakeDrawing, typename Next>
bool verifyAssociativeDispatchControls(
        const std::filesystem::path& directory, const MakeDrawing& makeDrawing,
        const Next& next) {
    const auto importAndCheck = [&](bool binary) {
        const std::filesystem::path inputPath = directory
            / (binary ? "valid-binary.dxf" : "valid-ascii.dxf");
        const std::string drawing = makeDrawing(true);
        if (binary) {
            if (!writeBinaryDxfControl(inputPath.string(), drawing))
                return false;
        } else {
            std::ofstream output(inputPath, std::ios::binary);
            if (!output)
                return fail("could not create generated ASCII associative DXF control");
            output.write(drawing.data(),
                         static_cast<std::streamsize>(drawing.size()));
            if (!output)
                return fail("could not write generated ASCII associative DXF control");
        }

        dx_data data;
        CallbackProbe probe;
        if (!probe.fileImport(inputPath.string(), &data, false))
            return fail(binary
                ? "generated binary associative OBJECTS control was rejected"
                : "generated ASCII associative OBJECTS control was rejected");

        std::vector<const DRW_RawDxfObject*> associativeRaw;
        for (const DRW_RawDxfObject& raw : probe.rawObjects) {
            if (raw.name == "ACDBASSOCACTION")
                associativeRaw.push_back(&raw);
        }
        if (probe.associative.size() != 1u
            || probe.associative.front().m_recordName != "ACDBASSOCACTION"
            || probe.associative.front().handle != 0x50u
            || probe.associative.front().parentHandle != 0x20u
            || probe.associative.front().tType != DRW::ASSOCIATIVEOBJECT
            || associativeRaw.size() != 1u
            || probe.dictionaryVarCallbacks != 1u
            || data.dictionaryVars.size() != 1u
            || data.dictionaryVars.front().handle != 0x51u
            || data.dictionaryVars.front().parentHandle != 0x20u
            || data.dictionaryVars.front().m_value
                != "FOLLOWING_OBJECT_SENTINEL") {
            return fail(binary
                ? "binary associative callbacks or following-object sentinel were lost"
                : "ASCII associative callbacks or following-object sentinel were lost");
        }
        const dx_associativeDxfImportReceipt& receipt =
            data.associativeDxfImport;
        if (receipt.generation != data.importGeneration
            || receipt.sourceFormat != dx_source_format::DXF
            || receipt.sourceVersion != DRW::AC1027
            || !receipt.successful || receipt.typedCallbacks != 1u
            || receipt.rawCallbacks != 1u || !receipt.captureComplete
            || receipt.retainedRecords != 1u || receipt.retainedBytes == 0u
            || receipt.qualifiedRecords != 0u
            || receipt.rawGroupCount != 7u
            || receipt.unclassifiedHandleCodeGroups != 1u
            || !receipt.handleCodeScanComplete
            || receipt.rootedOwnerChains != 1u
            || !receipt.ownerChainScanComplete
            || receipt.resourceLimitExceeded
            || data.associativeObjects.size() != 1u
            || data.rawAssociativeObjects.size() != 1u
            || data.associativeObjects.front().handle != 0x50u
            || data.rawAssociativeObjects.front().handle != 0x50u) {
            return fail(binary
                ? "binary associative callbacks were not bound to the import receipt"
                : "ASCII associative callbacks were not bound to the import receipt");
        }

        const DRW_RawDxfObject& raw = *associativeRaw.front();
        const std::array<int, 7> expectedCodes{{5, 330, 100, 90, 301, 90, 301}};
        const DRW_RawDxfObject& storedRaw =
            data.rawAssociativeObjects.front();
        if (raw.handle != 0x50u || raw.parentHandle != 0x20u
            || raw.m_version != DRW::AC1027
            || raw.groups.size() != expectedCodes.size()
            || raw.hasRawValues == binary
            || (raw.hasRawValues && raw.rawValues.size() != raw.groups.size())
            || storedRaw.name != raw.name || storedRaw.handle != raw.handle
            || storedRaw.parentHandle != raw.parentHandle
            || storedRaw.m_version != raw.m_version
            || storedRaw.groups.size() != raw.groups.size()
            || storedRaw.rawValues != raw.rawValues
            || storedRaw.hasRawValues != raw.hasRawValues)
            return fail(binary
                ? "binary associative raw carrier identity/profile was incomplete"
                : "ASCII associative raw carrier identity/profile was incomplete");
        for (std::size_t index = 0; index < expectedCodes.size(); ++index) {
            if (raw.groups[index].code() != expectedCodes[index]
                || storedRaw.groups[index].code() != expectedCodes[index])
                return fail("associative raw carrier did not preserve ordered repeated tags");
        }
        const auto hasStringGroup = [&raw](int code, const char* expected) {
            return std::any_of(raw.groups.begin(), raw.groups.end(),
                [code, expected](const DRW_Variant& group) {
                    return group.code() == code
                        && group.type() == DRW_Variant::STRING
                        && group.c_str() != nullptr
                        && std::string(group.c_str()) == expected;
                });
        };
        if (!hasStringGroup(301, "ASSOC_RAW_FIRST")
            || !hasStringGroup(301, "ASSOC_RAW_SECOND"))
            return fail("associative raw carrier lost repeated opaque string values");
        if (raw.hasRawValues
            && (raw.rawValues[4] != "ASSOC_RAW_FIRST"
                || raw.rawValues[6] != "ASSOC_RAW_SECOND"))
            return fail("ASCII associative carrier changed raw source spellings");
        return true;
    };

    if (!importAndCheck(false) || !importAndCheck(true))
        return false;

    const auto verifyDispatchAlias = [&](const std::string& recordName,
                                         bool binary) {
        const std::string stem = recordName
            + (binary ? "-alias-binary" : "-alias-ascii");
        const std::filesystem::path path = directory / (stem + ".dxf");
        const std::string drawing =
            "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n"
            "0\nENDSEC\n0\nSECTION\n2\nOBJECTS\n0\n"
            + recordName
            + "\n5\n52\n330\n20\n100\nAcDbAssocAction\n"
              "301\nDISPATCH_ALIAS_SENTINEL\n"
              "0\nDICTIONARYVAR\n5\n53\n330\n20\n"
              "100\nAcDbDictionaryVar\n280\n0\n"
              "1\nFOLLOWING_ALIAS_SENTINEL\n"
              "0\nENDSEC\n0\nEOF\n";
        if (binary) {
            if (!writeBinaryDxfControl(path.string(), drawing))
                return false;
        } else {
            std::ofstream output(path, std::ios::binary);
            if (!output)
                return fail("could not create generated associative alias control");
            output.write(drawing.data(),
                         static_cast<std::streamsize>(drawing.size()));
            if (!output)
                return fail("could not write generated associative alias control");
        }

        dx_data aliasData;
        CallbackProbe aliasProbe;
        if (!aliasProbe.fileImport(path.string(), &aliasData, false))
            return fail("generated associative alias/prefix control was rejected");
        const std::size_t matchingRawCallbacks = static_cast<std::size_t>(
            std::count_if(aliasProbe.rawObjects.begin(),
                aliasProbe.rawObjects.end(), [&recordName](
                    const DRW_RawDxfObject& raw) {
                    return raw.name == recordName;
                }));
        if (aliasProbe.associative.size() != 1u
            || matchingRawCallbacks != 1u
            || aliasProbe.associative.front().m_recordName != recordName
            || aliasProbe.associative.front().handle != 0x52u
            || aliasProbe.associative.front().parentHandle != 0x20u
            || aliasData.associativeDxfImport.typedCallbacks != 1u
            || aliasData.associativeDxfImport.rawCallbacks != 1u
            || !aliasData.associativeDxfImport.captureComplete
            || aliasData.associativeObjects.size() != 1u
            || aliasData.rawAssociativeObjects.size() != 1u
            || aliasProbe.dictionaryVarCallbacks != 1u
            || aliasData.dictionaryVars.size() != 1u
            || aliasData.dictionaryVars.front().m_value
                != "FOLLOWING_ALIAS_SENTINEL")
            return fail("associative alias/prefix control mismatch for "
                + recordName + (binary ? " (binary)" : " (ascii)")
                + ": typed=" + std::to_string(aliasProbe.associative.size())
                + ", raw=" + std::to_string(aliasProbe.rawObjects.size())
                + ", typedCallbacks=" + std::to_string(
                    aliasData.associativeDxfImport.typedCallbacks)
                + ", rawCallbacks=" + std::to_string(
                    aliasData.associativeDxfImport.rawCallbacks)
                + ", captureComplete=" + std::to_string(
                    aliasData.associativeDxfImport.captureComplete)
                + ", dictionaryVarCallbacks=" + std::to_string(
                    aliasProbe.dictionaryVarCallbacks)
                + ", recordName=" + (aliasProbe.associative.empty()
                    ? std::string("<none>")
                    : aliasProbe.associative.front().m_recordName)
                + ", matchingRaw=" + std::to_string(matchingRawCallbacks)
                + ", rawName=" + (aliasProbe.rawObjects.empty()
                    ? std::string("<none>")
                    : aliasProbe.rawObjects.front().name));
        const DRW_RawDxfObject& raw = aliasData.rawAssociativeObjects.front();
        if (raw.groups.size() != 4u
            || raw.groups[0].code() != 5
            || raw.groups[1].code() != 330
            || raw.groups[2].code() != 100
            || raw.groups[3].code() != 301
            || raw.groups[3].type() != DRW_Variant::STRING
            || raw.groups[3].c_str() == nullptr
            || std::string(raw.groups[3].c_str())
                != "DISPATCH_ALIAS_SENTINEL")
            return fail("associative alias/prefix raw record lost its ordered groups");
        return true;
    };
    const std::array<const char*, 4> associativeDispatchNames{{
        "PERSISTENTSUBENTITYMANAGER",
        "PERSUBENTMGR",
        "ASSOCLOCALTEST",
        "ACDBASSOCLOCALTEST"}};
    for (const char* recordName : associativeDispatchNames) {
        for (const bool binary : {false, true}) {
            if (!verifyDispatchAlias(recordName, binary))
                return false;
        }
    }

    const std::string persistentSubentityDrawing =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n"
        "0\nENDSEC\n0\nSECTION\n2\nOBJECTS\n"
        "0\nACDBPERSSUBENTMANAGER\n5\n52\n330\n20\n"
        "100\nAcDbPersSubentManager\n90\n5\n90\n0\n90\n2\n"
        "90\n1\n90\n2\n90\n2\n90\n11\n90\n12\n"
        "90\n2\n90\n21\n90\n22\n330\n60\n"
        "0\nDICTIONARYVAR\n5\n53\n330\n20\n"
        "100\nAcDbDictionaryVar\n280\n0\n"
        "1\nPERSUBENT_FOLLOWING_SENTINEL\n"
        "0\nENDSEC\n0\nEOF\n";
    for (const bool binary : {false, true}) {
        const std::filesystem::path persistentSubentityPath = directory
            / (binary ? "persistent-subentity-manager.dxf" :
                        "persistent-subentity-manager-ascii.dxf");
        if (binary) {
            if (!writeBinaryDxfControl(persistentSubentityPath.string(),
                                       persistentSubentityDrawing))
                return fail("could not write generated binary PERSUBENTMGR control");
        } else {
            std::ofstream output(persistentSubentityPath, std::ios::binary);
            if (!output)
                return fail("could not create generated PERSUBENTMGR control");
            output.write(persistentSubentityDrawing.data(),
                static_cast<std::streamsize>(persistentSubentityDrawing.size()));
            if (!output)
                return fail("could not write generated PERSUBENTMGR control");
        }
        dx_data persistentSubentityData;
        CallbackProbe persistentSubentityProbe;
        if (!persistentSubentityProbe.fileImport(
                persistentSubentityPath.string(), &persistentSubentityData,
                false)
            || persistentSubentityProbe.associative.size() != 1u
            || persistentSubentityProbe.associative.front().m_recordName
                != "ACDBPERSSUBENTMANAGER"
            || persistentSubentityProbe.associative.front().handle != 0x52u
            || persistentSubentityProbe.associative.front().parentHandle != 0x20u
            || persistentSubentityProbe.associative.front().m_classVersion != 0u
            || persistentSubentityProbe.associative.front().m_persistentUnknown0
                != 0u
            || persistentSubentityProbe.associative.front().m_persistentUnknown2
                != 0u
            || persistentSubentityProbe.associative.front()
                   .m_persistentAssocStepCount != 0u
            || persistentSubentityProbe.associative.front()
                   .m_persistentAssocSubentityCount != 0u
            || persistentSubentityProbe.associative.front().m_persistentSteps
                .size() != 0u
            || persistentSubentityProbe.associative.front()
                   .m_persistentSubentityCount != 0u
            || persistentSubentityProbe.associative.front()
                   .m_persistentSubentityIds
                .size() != 0u
            || !persistentSubentityProbe.associative.front()
                   .m_persistentSubentityHandles.empty()
            || persistentSubentityData.associativeDxfImport.rawGroupCount != 15u
            || persistentSubentityData.associativeDxfImport
                   .unclassifiedHandleCodeGroups != 2u
            || !persistentSubentityData.associativeDxfImport
                   .handleCodeScanComplete
            || !persistentSubentityData.associativeDxfImport.captureComplete
            || persistentSubentityData.associativeObjects.size() != 1u
            || persistentSubentityData.rawAssociativeObjects.size() != 1u
            || persistentSubentityProbe.dictionaryVarCallbacks != 1u
            || persistentSubentityData.dictionaryVars.size() != 1u
            || persistentSubentityData.dictionaryVars.front().m_value
                != "PERSUBENT_FOLLOWING_SENTINEL"
            || persistentSubentityData.associativeObjects.front().m_classVersion
                != 0u
            || persistentSubentityData.associativeObjects.front().parentHandle
                != 0x20u
            || persistentSubentityData.rawAssociativeObjects.front().groups.size()
                != 15u
            || persistentSubentityData.rawAssociativeObjects.front().groups[1]
                   .code() != 330
            || persistentSubentityData.rawAssociativeObjects.front().groups[2]
                   .code() != 100
            || !std::all_of(
                persistentSubentityData.rawAssociativeObjects.front().groups
                    .begin() + 3,
                persistentSubentityData.rawAssociativeObjects.front().groups
                    .end() - 1,
                [](const DRW_Variant& group) { return group.code() == 90; })
            || persistentSubentityData.rawAssociativeObjects.front()
                   .groups.back().code() != 330)
            return fail(binary
                ? "binary PERSUBENTMGR DXF projection or raw pair failed"
                : "ASCII PERSUBENTMGR DXF projection or raw pair failed");
    }

    return next();
}

bool associativeDxfCallbackContract() {
    class CallbackProbe final : public dx_iface {
    public:
        std::vector<DRW_AssociativeObject> associative;
        std::vector<DRW_RawDxfObject> rawObjects;
        std::size_t dictionaryVarCallbacks{0};

        void addAssociativeObject(
                const DRW_AssociativeObject& data) override {
            associative.push_back(data);
            dx_iface::addAssociativeObject(data);
        }

        void addRawDxfObject(const DRW_RawDxfObject& data) override {
            rawObjects.push_back(data);
            dx_iface::addRawDxfObject(data);
        }

        void addDictionaryVar(const DRW_DictionaryVar& data) override {
            ++dictionaryVarCallbacks;
            dx_iface::addDictionaryVar(data);
        }
    };

    const auto makeDrawing = [](bool includeFollowing) {
        std::string drawing =
            "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n"
            "0\nENDSEC\n0\nSECTION\n2\nOBJECTS\n"
            "0\nDICTIONARY\n5\nC\n330\n0\n100\nAcDbDictionary\n"
            "280\n1\n281\n1\n3\nACAD_ASSOCIATIONS\n360\n20\n"
            "0\nDICTIONARY\n5\n20\n330\nC\n100\nAcDbDictionary\n"
            "280\n1\n281\n1\n3\nACDBASSOCACTION\n360\n50\n"
            "0\nACDBASSOCACTION\n5\n50\n330\n20\n"
            "100\nAcDbAssocAction\n90\n7\n301\nASSOC_RAW_FIRST\n"
            "90\n9\n301\nASSOC_RAW_SECOND\n";
        if (includeFollowing) {
            drawing +=
                "0\nDICTIONARYVAR\n5\n51\n330\n20\n"
                "100\nAcDbDictionaryVar\n280\n0\n"
                "1\nFOLLOWING_OBJECT_SENTINEL\n";
        }
        drawing += "0\nENDSEC\n0\nEOF\n";
        return drawing;
    };

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::filesystem::path directory =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-associative-callback-" + std::to_string(nonce));
    std::error_code filesystemError;
    if (!std::filesystem::create_directories(directory, filesystemError)
        || filesystemError)
        return fail("could not create scratch directory for associative callback controls");

    return verifyAssociativeDispatchControls<CallbackProbe>(directory, makeDrawing, [&]() {
        return verifyAssociativeGeometryAndLimits<CallbackProbe>(directory, makeDrawing, [&]() {
            return verifyAssociativeOwnerGraphControls(directory, filesystemError);
        });
    });
}
}
