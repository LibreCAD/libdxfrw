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
bool lightListCallbackCaptureLimitsFailClosed() {
    const std::string lightListDxf =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n"
        "0\nENDSEC\n0\nSECTION\n2\nOBJECTS\n"
        "0\nLIGHTLIST\n5\n70\n100\nAcDbObject\n"
        "102\n{ACAD_REACTORS\n330\nA0\n102\n}\n"
        "330\nC\n100\nAcDbLightList\n90\n1\n90\n1\n"
        "5\nB0\n1\nkey-light\n"
        "0\nENDSEC\n0\nEOF\n";
    dx_data parsedLightListData;
    dx_iface lightListParser;
    lightListParser.cData = &parsedLightListData;
    dxfRW lightListReader("generated-lightlist-owner-role");
    std::string lightListInput = lightListDxf;
    if (!lightListReader.readAscii(
            &lightListParser, true, lightListInput)
        || parsedLightListData.lightLists.size() != 1u)
        return fail("could not parse generated LIGHTLIST owner-role control");
    const DRW_LightList& parsedLightList =
        parsedLightListData.lightLists.front();
    std::uint32_t acLightDictionaryHandle = 0u;
    const bool hasAcLightDictionary =
        parsedLightList.getAcLightDictionaryHandle(acLightDictionaryHandle);
    if (!hasAcLightDictionary || acLightDictionaryHandle != 0xA0u
        || parsedLightList.parentHandle != 0xCu
        || !parsedLightList.reactorHandles.empty()
        || parsedLightList.m_lights.size() != 1u
        || parsedLightList.m_lights.front().m_handle != 0xB0u
        || parsedLightList.m_lights.front().m_name != "key-light"
        || parsedLightList.appData.size() != 1u
        || parsedLightList.appData.front().size() != 3u) {
        return fail("LIGHTLIST ACAD_LIGHT dictionary pointer was classified as a reactor or lost from the retained app-data group");
    }
    auto retainedOwnerIt = parsedLightList.appData.front().begin();
    ++retainedOwnerIt;
    if (retainedOwnerIt->code() != 330
        || retainedOwnerIt->content.s == nullptr
        || *retainedOwnerIt->content.s != "A0")
        return fail("LIGHTLIST ACAD_LIGHT owner pointer changed in the retained app-data group");

    DRW_LightList lightList;
    lightList.handle = 0xF201u;
    lightList.parentHandle = 0xF2F0u;
    lightList.name = "lighting-set";
    lightList.reactorHandles.push_back(0xF202u);
    lightList.m_classVersion = 3u;
    lightList.m_lightCount = 2u;
    lightList.m_lights = {
        DRW_LightListEntry{0xA201u, "key-light"},
        DRW_LightListEntry{0xA202u, "fill-light"}};

    const std::size_t expectedBytes = sizeof(DRW_LightList)
        + lightList.name.size() + 1u
        + lightList.reactorHandles.size() * sizeof(std::uint32_t)
        + lightList.m_lights.size() * sizeof(DRW_LightListEntry)
        + lightList.m_lights[0].m_name.size() + 1u
        + lightList.m_lights[1].m_name.size() + 1u
        + dx_iface::LightListNodeBytes;

    dx_data captured;
    dx_iface receiver;
    receiver.cData = &captured;
    receiver.addLightList(lightList);
    if (captured.lightListCaptureFailed
        || captured.lightListRetainedRecords != 1u
        || captured.lightListRetainedItems != lightList.m_lights.size()
        || captured.lightListRetainedBytes != expectedBytes
        || captured.lightLists.size() != 1u)
        return fail("LIGHTLIST callback did not retain its bounded reference list");

    const DRW_LightList& retained = captured.lightLists.front();
    if (retained.handle != lightList.handle
        || retained.parentHandle != lightList.parentHandle
        || retained.name != lightList.name
        || retained.reactorHandles != lightList.reactorHandles
        || retained.m_classVersion != lightList.m_classVersion
        || retained.m_lightCount != lightList.m_lightCount
        || retained.m_lights.size() != lightList.m_lights.size()
        || retained.m_lights[0].m_handle != lightList.m_lights[0].m_handle
        || retained.m_lights[0].m_name != lightList.m_lights[0].m_name
        || retained.m_lights[1].m_handle != lightList.m_lights[1].m_handle
        || retained.m_lights[1].m_name != lightList.m_lights[1].m_name)
        return fail("LIGHTLIST callback handles, names, or common metadata changed during retention");

    dx_data recordLimited;
    recordLimited.lightListRetainedRecords =
        dx_iface::LightListCaptureMaxRecords - 1u;
    dx_iface recordLimitedReceiver;
    recordLimitedReceiver.cData = &recordLimited;
    recordLimitedReceiver.addLightList(lightList);
    recordLimitedReceiver.addLightList(lightList);
    if (!recordLimited.lightListCaptureFailed
        || recordLimited.lightListRetainedRecords
            != dx_iface::LightListCaptureMaxRecords
        || recordLimited.lightLists.size() != 1u)
        return fail("LIGHTLIST exact record limit or sticky refusal changed");

    dx_data itemLimited;
    itemLimited.lightListRetainedItems =
        dx_iface::LightListCaptureMaxItems - 1u;
    dx_iface itemLimitedReceiver;
    itemLimitedReceiver.cData = &itemLimited;
    itemLimitedReceiver.addLightList(lightList);
    if (!itemLimited.lightListCaptureFailed
        || itemLimited.lightListRetainedRecords != 0u
        || !itemLimited.lightLists.empty())
        return fail("LIGHTLIST aggregate item limit admitted a partial callback");

    dx_data byteLimited;
    byteLimited.lightListRetainedBytes =
        dx_iface::LightListCaptureMaxRetainedBytes - expectedBytes + 1u;
    dx_iface byteLimitedReceiver;
    byteLimitedReceiver.cData = &byteLimited;
    byteLimitedReceiver.addLightList(lightList);
    if (!byteLimited.lightListCaptureFailed
        || byteLimited.lightListRetainedRecords != 0u
        || byteLimited.lightListRetainedItems != 0u
        || !byteLimited.lightLists.empty())
        return fail("LIGHTLIST one-byte-over-budget admission retained data");

    DRW_LightList invalidCount = lightList;
    invalidCount.m_lightCount = DRW_LightList::kMaxLightCount + 1u;
    dx_data invalid;
    dx_iface invalidReceiver;
    invalidReceiver.cData = &invalid;
    invalidReceiver.addLightList(invalidCount);
    if (!invalid.lightListCaptureFailed || !invalid.lightLists.empty())
        return fail("LIGHTLIST callback exceeded its validated record-count bound");

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch().count();
    const std::filesystem::path refusedOutput =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-lightlist-capture-refusal-"
           + std::to_string(nonce) + ".dxf");
    std::ostringstream diagnostics;
    std::streambuf* previousErrorBuffer = std::cerr.rdbuf(diagnostics.rdbuf());
    dx_iface refusingWriter;
    const bool outputSucceeded = refusingWriter.fileExport(
        refusedOutput.string(), DRW::AC1027, false, &byteLimited, true);
    std::cerr.rdbuf(previousErrorBuffer);
    const bool outputWasPublished = std::filesystem::exists(refusedOutput);
    if (outputWasPublished) {
        std::error_code ignored;
        std::filesystem::remove(refusedOutput, ignored);
    }
    if (outputSucceeded || outputWasPublished
        || diagnostics.str().find("LIGHTLIST callback capture")
            == std::string::npos)
        return fail("LIGHTLIST capture failure did not block output before publication");

    if (!adapterRefusesUnqualifiedCapturedObjects(
            captured, "LIGHTLIST records are retained",
            "libdxfrw-lightlist-unqualified"))
        return fail("retained LIGHTLIST record changed the destination instead of refusing unqualified output");

    std::cout << "bounded LIGHTLIST callback retention and limits pass; target/output qualification remains separate\n";
    return true;
}

bool geoMapImageCallbackCaptureLimitsFailClosed() {
    DRW_GeoMapImage image;
    image.handle = 0xF301u;
    image.parentHandle = 0xF3F0u;
    image.name = "site-map";
    image.reactorHandles.push_back(0xF302u);
    image.m_classVersion = 5;
    image.m_insertionPoint = DRW_Coord{100.25, 200.5, 30.75};
    image.m_imageSize = DRW_Coord{2048.0, 1024.0, 0.0};
    image.m_displayProps = 0x1234u;
    image.m_clipping = true;
    image.m_brightness = 73u;
    image.m_contrast = 64u;
    image.m_fade = 18u;
    const std::size_t expectedBytes = sizeof(DRW_GeoMapImage)
        + image.name.size() + 1u
        + image.reactorHandles.size() * sizeof(std::uint32_t)
        + dx_iface::GeoMapImageListNodeBytes;

    dx_data captured;
    dx_iface receiver;
    receiver.cData = &captured;
    receiver.addGeoMapImage(image);
    if (captured.geoMapImageCaptureFailed
        || captured.geoMapImageRetainedRecords != 1u
        || captured.geoMapImageRetainedBytes != expectedBytes
        || captured.geoMapImages.size() != 1u)
        return fail("GEOMAPIMAGE callback did not retain its bounded display payload");

    const DRW_GeoMapImage& retained = captured.geoMapImages.front();
    if (retained.handle != image.handle
        || retained.parentHandle != image.parentHandle
        || retained.name != image.name
        || retained.reactorHandles != image.reactorHandles
        || retained.m_classVersion != image.m_classVersion
        || retained.m_insertionPoint.x != image.m_insertionPoint.x
        || retained.m_insertionPoint.y != image.m_insertionPoint.y
        || retained.m_insertionPoint.z != image.m_insertionPoint.z
        || retained.m_imageSize.x != image.m_imageSize.x
        || retained.m_imageSize.y != image.m_imageSize.y
        || retained.m_imageSize.z != image.m_imageSize.z
        || retained.m_displayProps != image.m_displayProps
        || retained.m_clipping != image.m_clipping
        || retained.m_brightness != image.m_brightness
        || retained.m_contrast != image.m_contrast
        || retained.m_fade != image.m_fade)
        return fail("GEOMAPIMAGE callback fields changed during typed retention");

    dx_data recordLimited;
    recordLimited.geoMapImageRetainedRecords =
        dx_iface::GeoMapImageCaptureMaxRecords - 1u;
    dx_iface recordLimitedReceiver;
    recordLimitedReceiver.cData = &recordLimited;
    recordLimitedReceiver.addGeoMapImage(image);
    recordLimitedReceiver.addGeoMapImage(image);
    if (!recordLimited.geoMapImageCaptureFailed
        || recordLimited.geoMapImageRetainedRecords
            != dx_iface::GeoMapImageCaptureMaxRecords
        || recordLimited.geoMapImages.size() != 1u)
        return fail("GEOMAPIMAGE exact record limit or sticky refusal changed");

    dx_data byteLimited;
    byteLimited.geoMapImageRetainedBytes =
        dx_iface::GeoMapImageCaptureMaxRetainedBytes - expectedBytes + 1u;
    dx_iface byteLimitedReceiver;
    byteLimitedReceiver.cData = &byteLimited;
    byteLimitedReceiver.addGeoMapImage(image);
    if (!byteLimited.geoMapImageCaptureFailed
        || byteLimited.geoMapImageRetainedRecords != 0u
        || byteLimited.geoMapImageRetainedBytes
            != dx_iface::GeoMapImageCaptureMaxRetainedBytes - expectedBytes + 1u
        || !byteLimited.geoMapImages.empty())
        return fail("GEOMAPIMAGE one-byte-over-budget admission retained data");

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch().count();
    const std::filesystem::path refusedOutput =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-geomapimage-capture-refusal-"
           + std::to_string(nonce) + ".dxf");
    std::ostringstream diagnostics;
    std::streambuf* previousErrorBuffer = std::cerr.rdbuf(diagnostics.rdbuf());
    dx_iface refusingWriter;
    const bool outputSucceeded = refusingWriter.fileExport(
        refusedOutput.string(), DRW::AC1027, false, &byteLimited, true);
    std::cerr.rdbuf(previousErrorBuffer);
    const bool outputWasPublished = std::filesystem::exists(refusedOutput);
    if (outputWasPublished) {
        std::error_code ignored;
        std::filesystem::remove(refusedOutput, ignored);
    }
    if (outputSucceeded || outputWasPublished
        || diagnostics.str().find("GEOMAPIMAGE callback capture")
            == std::string::npos)
        return fail("GEOMAPIMAGE capture failure did not block output before publication");

    if (!adapterRefusesUnqualifiedCapturedObjects(
            captured, "GEOMAPIMAGE records are retained",
            "libdxfrw-geomapimage-unqualified"))
        return fail("retained GEOMAPIMAGE record changed the destination instead of refusing unqualified output");

    std::cout << "bounded GEOMAPIMAGE callback retention passes; asset/source/rendering qualification remains separate\n";
    return true;
}

std::size_t commonEntityStringBytes(const DRW_Entity& entity) {
    return entity.layer.size() + 1u
        + entity.lineType.size() + 1u
        + entity.proxyGraphics.size() + 1u
        + entity.colorName.size() + 1u
        + entity.dataStorageHandleKey.size() + 1u
        + entity.dataStoragePayloadMarkerSection.size() + 1u
        + entity.proxyGraphicsProvenance().sourceCodePage.size() + 1u;
}

bool commonEntityCollectionsEmpty(const DRW_Entity& entity) {
    return entity.reactorHandles.empty()
        && entity.pendingAppIdResolutions.empty()
        && entity.pendingLayerRefResolutions.empty()
        && entity.dataStorageData.empty()
        && entity.extData.empty() && entity.appData.empty();
}

static bool typedEntityComplexPayloadByteControls(
        const DRW_Image& emptyImage, const DRW_Image& clippedImage,
        std::size_t expectedEmptyImageBytes,
        std::size_t expectedImageClipBytes,
        std::size_t expectedEmptyImageEntityBytes,
        std::size_t imageIndexNodeBytes) {
    constexpr std::size_t typedEntityListNodeBytes =
        dx_iface::TypedEntityListNodeBytes;
    DRW_MPolygon emptyMPolygon;
    dx_data emptyMPolygonBytes;
    dx_iface emptyMPolygonIface;
    dx_ifaceBlock emptyMPolygonBlock;
    emptyMPolygonIface.cData = &emptyMPolygonBytes;
    emptyMPolygonIface.currentBlock = &emptyMPolygonBlock;
    emptyMPolygonIface.addMPolygon(&emptyMPolygon);
    if (!commonEntityCollectionsEmpty(emptyMPolygon))
        return fail("MPOLYGON retained-byte control assumptions changed");
    const std::size_t expectedEmptyMPolygonBytes = sizeof(DRW_MPolygon)
        + commonEntityStringBytes(emptyMPolygon) + 4u
        + typedEntityListNodeBytes;
    if (emptyMPolygonBytes.typedEntityCaptureFailed
        || emptyMPolygonBytes.typedEntityRetainedBytes
            != expectedEmptyMPolygonBytes)
        return fail("MPOLYGON empty dynamic payload was not byte-accounted exactly");

    DRW_MPolygon coloredMPolygon;
    coloredMPolygon.fillColorName = "RAL 3020 traffic red";
    coloredMPolygon.fillColorBookName = "RAL";
    dx_data coloredMPolygonBytes;
    dx_iface coloredMPolygonIface;
    dx_ifaceBlock coloredMPolygonBlock;
    coloredMPolygonIface.cData = &coloredMPolygonBytes;
    coloredMPolygonIface.currentBlock = &coloredMPolygonBlock;
    coloredMPolygonIface.addMPolygon(&coloredMPolygon);
    const auto* capturedMPolygon = coloredMPolygonBlock.ent.empty() ? nullptr
        : dynamic_cast<const DRW_MPolygon*>(
              coloredMPolygonBlock.ent.front());
    if (coloredMPolygonBytes.typedEntityCaptureFailed
        || coloredMPolygonBytes.typedEntityRetainedRecords != 1u
        || capturedMPolygon == nullptr
        || capturedMPolygon->fillColorName != coloredMPolygon.fillColorName
        || capturedMPolygon->fillColorBookName
            != coloredMPolygon.fillColorBookName
        || coloredMPolygonBytes.typedEntityRetainedBytes
            != expectedEmptyMPolygonBytes
                + coloredMPolygon.fillColorName.size()
                + coloredMPolygon.fillColorBookName.size())
        return fail("MPOLYGON fill color/book names were not copied and byte-accounted");

    dx_data mpolygonByteLimited;
    mpolygonByteLimited.typedEntityRetainedBytes =
        dx_iface::TypedEntityCaptureMaxRetainedBytes
        - coloredMPolygonBytes.typedEntityRetainedBytes + 1u;
    dx_iface mpolygonByteLimitedIface;
    dx_ifaceBlock mpolygonByteLimitedBlock;
    mpolygonByteLimitedIface.cData = &mpolygonByteLimited;
    mpolygonByteLimitedIface.currentBlock = &mpolygonByteLimitedBlock;
    mpolygonByteLimitedIface.addMPolygon(&coloredMPolygon);
    if (!mpolygonByteLimited.typedEntityCaptureFailed
        || mpolygonByteLimited.typedEntityRetainedRecords != 0u
        || !mpolygonByteLimitedBlock.ent.empty()
        || mpolygonByteLimited.typedEntityRetainedBytes
            != dx_iface::TypedEntityCaptureMaxRetainedBytes
                - coloredMPolygonBytes.typedEntityRetainedBytes + 1u)
        return fail("MPOLYGON fill color name bypassed the aggregate byte limit");

    DRW_Tolerance emptyTolerance;
    dx_data emptyToleranceBytes;
    dx_iface emptyToleranceIface;
    dx_ifaceBlock emptyToleranceBlock;
    emptyToleranceIface.cData = &emptyToleranceBytes;
    emptyToleranceIface.currentBlock = &emptyToleranceBlock;
    emptyToleranceIface.addTolerance(emptyTolerance);
    if (!commonEntityCollectionsEmpty(emptyTolerance))
        return fail("TOLERANCE retained-byte control assumptions changed");
    const std::size_t expectedEmptyToleranceBytes = sizeof(DRW_Tolerance)
        + commonEntityStringBytes(emptyTolerance)
        + emptyTolerance.text.size() + 1u
        + emptyTolerance.dimStyleName.size() + 1u
        + typedEntityListNodeBytes;
    if (emptyToleranceBytes.typedEntityCaptureFailed
        || emptyToleranceBytes.typedEntityRetainedBytes
            != expectedEmptyToleranceBytes)
        return fail("TOLERANCE empty dynamic payload was not byte-accounted exactly");

    DRW_Tolerance populatedTolerance;
    populatedTolerance.text = "diameter %%c20";
    populatedTolerance.dimStyleName = "ANSI-25";
    dx_data populatedToleranceBytes;
    dx_iface populatedToleranceIface;
    dx_ifaceBlock populatedToleranceBlock;
    populatedToleranceIface.cData = &populatedToleranceBytes;
    populatedToleranceIface.currentBlock = &populatedToleranceBlock;
    populatedToleranceIface.addTolerance(populatedTolerance);
    const auto* capturedTolerance = populatedToleranceBlock.ent.empty()
        ? nullptr
        : dynamic_cast<const DRW_Tolerance*>(
              populatedToleranceBlock.ent.front());
    const std::size_t expectedPopulatedToleranceBytes =
        sizeof(DRW_Tolerance) + commonEntityStringBytes(populatedTolerance)
        + populatedTolerance.text.size() + 1u
        + populatedTolerance.dimStyleName.size() + 1u
        + typedEntityListNodeBytes;
    if (populatedToleranceBytes.typedEntityCaptureFailed
        || populatedToleranceBytes.typedEntityRetainedRecords != 1u
        || capturedTolerance == nullptr
        || capturedTolerance->text != populatedTolerance.text
        || capturedTolerance->dimStyleName != populatedTolerance.dimStyleName
        || populatedToleranceBytes.typedEntityRetainedBytes
            != expectedPopulatedToleranceBytes)
        return fail("TOLERANCE text and dim-style names were not copied and byte-accounted");

    dx_data toleranceByteLimited;
    toleranceByteLimited.typedEntityRetainedBytes =
        dx_iface::TypedEntityCaptureMaxRetainedBytes
        - expectedPopulatedToleranceBytes + 1u;
    dx_iface toleranceByteLimitedIface;
    dx_ifaceBlock toleranceByteLimitedBlock;
    toleranceByteLimitedIface.cData = &toleranceByteLimited;
    toleranceByteLimitedIface.currentBlock = &toleranceByteLimitedBlock;
    toleranceByteLimitedIface.addTolerance(populatedTolerance);
    if (!toleranceByteLimited.typedEntityCaptureFailed
        || toleranceByteLimited.typedEntityRetainedRecords != 0u
        || !toleranceByteLimitedBlock.ent.empty()
        || toleranceByteLimited.typedEntityRetainedBytes
            != dx_iface::TypedEntityCaptureMaxRetainedBytes
                - expectedPopulatedToleranceBytes + 1u)
        return fail("TOLERANCE strings bypassed the aggregate byte limit");

    DRW_MLeader emptyMLeader;
    dx_data emptyMLeaderBytes;
    dx_iface emptyMLeaderIface;
    dx_ifaceBlock emptyMLeaderBlock;
    emptyMLeaderIface.cData = &emptyMLeaderBytes;
    emptyMLeaderIface.currentBlock = &emptyMLeaderBlock;
    emptyMLeaderIface.addMLeader(&emptyMLeader);
    const std::size_t expectedEmptyMLeaderBytes = sizeof(DRW_MLeader)
        + commonEntityStringBytes(emptyMLeader) + 1u
        + typedEntityListNodeBytes;
    if (emptyMLeaderBytes.typedEntityCaptureFailed
        || emptyMLeaderBytes.typedEntityRetainedBytes
            != expectedEmptyMLeaderBytes)
        return fail("MLEADER empty retained payload was not byte-accounted exactly");

    DRW_MLeader labeledMLeader;
    DRW_MLeader::BlockLabelEntry mleaderLabel;
    mleaderLabel.labelText = "leader block label";
    labeledMLeader.blockLabels.push_back(mleaderLabel);
    dx_data labeledMLeaderBytes;
    dx_iface labeledMLeaderIface;
    dx_ifaceBlock labeledMLeaderBlock;
    labeledMLeaderIface.cData = &labeledMLeaderBytes;
    labeledMLeaderIface.currentBlock = &labeledMLeaderBlock;
    labeledMLeaderIface.addMLeader(&labeledMLeader);
    const auto* capturedMLeader = labeledMLeaderBlock.ent.empty() ? nullptr
        : dynamic_cast<const DRW_MLeader*>(labeledMLeaderBlock.ent.front());
    const std::size_t expectedLabeledMLeaderBytes = expectedEmptyMLeaderBytes
        + sizeof(DRW_MLeader::BlockLabelEntry) + sizeof(std::size_t)
        + mleaderLabel.labelText.size() + 1u;
    if (labeledMLeaderBytes.typedEntityCaptureFailed
        || labeledMLeaderBytes.typedEntityRetainedRecords != 1u
        || capturedMLeader == nullptr
        || capturedMLeader->blockLabels.size() != 1u
        || capturedMLeader->blockLabels.front().labelText
            != mleaderLabel.labelText
        || labeledMLeaderBytes.typedEntityRetainedBytes
            != expectedLabeledMLeaderBytes)
        return fail("MLEADER block-label parser accounting slots were not charged");

    dx_data mleaderByteLimited;
    mleaderByteLimited.typedEntityRetainedBytes =
        dx_iface::TypedEntityCaptureMaxRetainedBytes
        - expectedLabeledMLeaderBytes + 1u;
    dx_iface mleaderByteLimitedIface;
    dx_ifaceBlock mleaderByteLimitedBlock;
    mleaderByteLimitedIface.cData = &mleaderByteLimited;
    mleaderByteLimitedIface.currentBlock = &mleaderByteLimitedBlock;
    mleaderByteLimitedIface.addMLeader(&labeledMLeader);
    if (!mleaderByteLimited.typedEntityCaptureFailed
        || mleaderByteLimited.typedEntityRetainedRecords != 0u
        || !mleaderByteLimitedBlock.ent.empty()
        || mleaderByteLimited.typedEntityRetainedBytes
            != dx_iface::TypedEntityCaptureMaxRetainedBytes
                - expectedLabeledMLeaderBytes + 1u)
        return fail("MLEADER block-label accounting slots bypassed the aggregate byte limit");

    dx_data clipByteLimited;
    clipByteLimited.typedEntityRetainedBytes =
        dx_iface::TypedEntityCaptureMaxRetainedBytes
        - expectedEmptyImageBytes - expectedImageClipBytes + 1u;
    dx_iface clipByteLimitedIface;
    dx_ifaceBlock clipByteLimitedBlock;
    clipByteLimitedIface.cData = &clipByteLimited;
    clipByteLimitedIface.currentBlock = &clipByteLimitedBlock;
    clipByteLimitedIface.addImage(&clippedImage);
    if (!clipByteLimited.typedEntityCaptureFailed
        || clipByteLimited.typedEntityRetainedRecords != 0u
        || !clipByteLimitedBlock.ent.empty()
        || !clipByteLimited.images.empty()
        || clipByteLimited.typedEntityRetainedBytes
            != dx_iface::TypedEntityCaptureMaxRetainedBytes
                - expectedEmptyImageBytes - expectedImageClipBytes + 1u)
        return fail("IMAGE clip-boundary copy bypassed the aggregate byte limit");

    dx_data imageIndexByteLimited;
    imageIndexByteLimited.typedEntityRetainedBytes =
        dx_iface::TypedEntityCaptureMaxRetainedBytes
        - expectedEmptyImageEntityBytes - imageIndexNodeBytes + 1u;
    dx_iface imageIndexByteLimitedIface;
    dx_ifaceBlock imageIndexByteLimitedBlock;
    imageIndexByteLimitedIface.cData = &imageIndexByteLimited;
    imageIndexByteLimitedIface.currentBlock = &imageIndexByteLimitedBlock;
    imageIndexByteLimitedIface.addImage(&emptyImage);
    if (!imageIndexByteLimited.typedEntityCaptureFailed
        || imageIndexByteLimited.typedEntityRetainedRecords != 0u
        || !imageIndexByteLimitedBlock.ent.empty()
        || !imageIndexByteLimited.images.empty()
        || imageIndexByteLimited.typedEntityRetainedBytes
            != dx_iface::TypedEntityCaptureMaxRetainedBytes
                - expectedEmptyImageEntityBytes - imageIndexNodeBytes + 1u)
        return fail("IMAGE lookup-list node bypassed the aggregate byte limit");

    DRW_ArcAlignedText arcText;
    arcText.text = "arc-aligned-text";
    arcText.style = "arc-aligned-style";
    arcText.m_textSize = "0.8";
    arcText.m_xScale = "1.1";
    arcText.m_charSpacing = "0.95";
    arcText.m_offsetFromArc = "0.2";
    arcText.m_rightOffset = "0.3";
    arcText.m_leftOffset = "0.4";
    arcText.m_fontName = "arc-font";
    arcText.m_bigFontName = "arc-big-font";
    dx_data arcTextBytes;
    dx_iface arcTextIface;
    dx_ifaceBlock arcTextBlock;
    arcTextIface.cData = &arcTextBytes;
    arcTextIface.currentBlock = &arcTextBlock;
    arcTextIface.addText(arcText);
    const std::size_t arcTextOwnedStrings =
        arcText.text.size() + arcText.style.size()
        + arcText.m_textSize.size() + arcText.m_xScale.size()
        + arcText.m_charSpacing.size() + arcText.m_offsetFromArc.size()
        + arcText.m_rightOffset.size() + arcText.m_leftOffset.size()
        + arcText.m_fontName.size() + arcText.m_bigFontName.size();
    const auto* capturedArcText = arcTextBlock.ent.empty() ? nullptr
        : dynamic_cast<const DRW_ArcAlignedText*>(
              arcTextBlock.ent.front());
    if (arcTextBytes.typedEntityCaptureFailed
        || arcTextBytes.typedEntityRetainedRecords != 1u
        || capturedArcText == nullptr
        || capturedArcText->m_textSize != arcText.m_textSize
        || capturedArcText->m_bigFontName != arcText.m_bigFontName
        || arcTextBytes.typedEntityRetainedBytes
            < sizeof(DRW_ArcAlignedText) + arcTextOwnedStrings)
        return fail("ARCALIGNEDTEXT D2T and font strings were not byte-accounted");

    DRW_ArcAlignedText arcTextBase = arcText;
    arcTextBase.m_textSize.clear();
    arcTextBase.m_xScale.clear();
    arcTextBase.m_charSpacing.clear();
    arcTextBase.m_offsetFromArc.clear();
    arcTextBase.m_rightOffset.clear();
    arcTextBase.m_leftOffset.clear();
    arcTextBase.m_fontName.clear();
    arcTextBase.m_bigFontName.clear();
    dx_data arcTextBaseBytes;
    dx_iface arcTextBaseIface;
    dx_ifaceBlock arcTextBaseBlock;
    arcTextBaseIface.cData = &arcTextBaseBytes;
    arcTextBaseIface.currentBlock = &arcTextBaseBlock;
    arcTextBaseIface.addText(arcTextBase);
    if (arcTextBaseBytes.typedEntityCaptureFailed
        || arcTextBaseBytes.typedEntityRetainedRecords != 1u
        || arcTextBaseBlock.ent.size() != 1u)
        return fail("ARCALIGNEDTEXT base-byte control was not admitted");

    dx_data arcTextByteLimited;
    arcTextByteLimited.typedEntityRetainedBytes =
        dx_iface::TypedEntityCaptureMaxRetainedBytes
        - arcTextBaseBytes.typedEntityRetainedBytes - 1u;
    dx_iface arcTextByteLimitedIface;
    dx_ifaceBlock arcTextByteLimitedBlock;
    arcTextByteLimitedIface.cData = &arcTextByteLimited;
    arcTextByteLimitedIface.currentBlock = &arcTextByteLimitedBlock;
    arcTextByteLimitedIface.addText(arcText);
    if (!arcTextByteLimited.typedEntityCaptureFailed
        || arcTextByteLimited.typedEntityRetainedRecords != 0u
        || !arcTextByteLimitedBlock.ent.empty()
        || arcTextByteLimited.typedEntityRetainedBytes
            != dx_iface::TypedEntityCaptureMaxRetainedBytes
                - arcTextBaseBytes.typedEntityRetainedBytes - 1u)
        return fail("ARCALIGNEDTEXT extra strings bypassed the aggregate byte limit");

    return true;
}

template<class SameClipPath>
bool typedEntityCommonAndClipByteControls(
    DRW_Line& line, const SameClipPath& sameClipPath) {
    dx_data entityBytes;
    dx_iface entityBytesIface;
    dx_ifaceBlock entityBytesBlock;
    entityBytesIface.cData = &entityBytes;
    entityBytesIface.currentBlock = &entityBytesBlock;
    line.proxyGraphics = "opaque-proxy";
    entityBytesIface.addLine(line);
    if (entityBytes.typedEntityCaptureFailed
        || entityBytes.typedEntityRetainedRecords != 1u
        || entityBytes.typedEntityRetainedBytes
            < sizeof(DRW_Line) + line.proxyGraphics.size())
        return fail("typed entity common dynamic payload was not byte-accounted");

    DRW_Image emptyImage;
    dx_data emptyImageBytes;
    dx_iface emptyImageIface;
    dx_ifaceBlock emptyImageBlock;
    emptyImageIface.cData = &emptyImageBytes;
    emptyImageIface.currentBlock = &emptyImageBlock;
    emptyImageIface.addImage(&emptyImage);
    constexpr std::size_t imageIndexNodeBytes =
        sizeof(dx_ifaceImg*) + 2u * sizeof(void*);
    constexpr std::size_t typedEntityListNodeBytes =
        dx_iface::TypedEntityListNodeBytes;
    if (!commonEntityCollectionsEmpty(emptyImage))
        return fail("IMAGE retained-byte control assumptions changed");
    const std::size_t expectedEmptyImageEntityBytes =
        sizeof(dx_ifaceImg) + commonEntityStringBytes(emptyImage)
        + typedEntityListNodeBytes;
    const std::size_t expectedEmptyImageBytes =
        expectedEmptyImageEntityBytes + imageIndexNodeBytes;
    if (emptyImageBytes.typedEntityCaptureFailed
        || emptyImageBytes.typedEntityRetainedBytes
            != expectedEmptyImageBytes)
        return fail("IMAGE index-node storage was not byte-accounted exactly");
    DRW_Image clippedImage;
    clippedImage.clipPath = {
        DRW_Coord(1.0, 2.0, 0.0), DRW_Coord(3.0, 4.0, 0.0),
        DRW_Coord(5.0, 6.0, 0.0)};
    dx_data clippedImageBytes;
    dx_iface clippedImageIface;
    dx_ifaceBlock clippedImageBlock;
    clippedImageIface.cData = &clippedImageBytes;
    clippedImageIface.currentBlock = &clippedImageBlock;
    clippedImageIface.addImage(&clippedImage);
    const std::size_t expectedImageClipBytes =
        clippedImage.clipPath.size() * sizeof(DRW_Coord);
    const auto* capturedImage = clippedImageBlock.ent.empty() ? nullptr
        : dynamic_cast<const DRW_Image*>(clippedImageBlock.ent.front());
    if (emptyImageBytes.typedEntityCaptureFailed
        || clippedImageBytes.typedEntityCaptureFailed
        || clippedImageBytes.typedEntityRetainedRecords != 1u
        || clippedImageBytes.images.size() != 1u
        || capturedImage == nullptr
        || !sameClipPath(capturedImage->clipPath, clippedImage.clipPath)
        || clippedImageBytes.typedEntityRetainedBytes
            != expectedEmptyImageBytes + expectedImageClipBytes)
        return fail("IMAGE clip-boundary and image-index copies were not byte-accounted");

    DRW_Wipeout emptyWipeout;
    dx_data emptyWipeoutBytes;
    dx_iface emptyWipeoutIface;
    dx_ifaceBlock emptyWipeoutBlock;
    emptyWipeoutIface.cData = &emptyWipeoutBytes;
    emptyWipeoutIface.currentBlock = &emptyWipeoutBlock;
    emptyWipeoutIface.addWipeout(&emptyWipeout);
    if (!commonEntityCollectionsEmpty(emptyWipeout))
        return fail("WIPEOUT retained-byte control assumptions changed");
    const std::size_t expectedEmptyWipeoutBytes =
        sizeof(DRW_Wipeout) + commonEntityStringBytes(emptyWipeout)
        + typedEntityListNodeBytes;
    if (emptyWipeoutBytes.typedEntityCaptureFailed
        || emptyWipeoutBytes.typedEntityRetainedBytes
            != expectedEmptyWipeoutBytes)
        return fail("WIPEOUT base dynamic bytes were not accounted exactly");
    DRW_Wipeout clippedWipeout;
    clippedWipeout.clipPath = {
        DRW_Coord(-2.0, 1.0, 0.0), DRW_Coord(4.0, 1.0, 0.0),
        DRW_Coord(4.0, 5.0, 0.0), DRW_Coord(-2.0, 5.0, 0.0)};
    dx_data clippedWipeoutBytes;
    dx_iface clippedWipeoutIface;
    dx_ifaceBlock clippedWipeoutBlock;
    clippedWipeoutIface.cData = &clippedWipeoutBytes;
    clippedWipeoutIface.currentBlock = &clippedWipeoutBlock;
    clippedWipeoutIface.addWipeout(&clippedWipeout);
    const std::size_t expectedWipeoutClipBytes =
        clippedWipeout.clipPath.size() * sizeof(DRW_Coord);
    const auto* capturedWipeout = clippedWipeoutBlock.ent.empty() ? nullptr
        : dynamic_cast<const DRW_Wipeout*>(clippedWipeoutBlock.ent.front());
    if (emptyWipeoutBytes.typedEntityCaptureFailed
        || clippedWipeoutBytes.typedEntityCaptureFailed
        || clippedWipeoutBytes.typedEntityRetainedRecords != 1u
        || capturedWipeout == nullptr
        || !sameClipPath(capturedWipeout->clipPath,
                         clippedWipeout.clipPath)
        || clippedWipeoutBytes.typedEntityRetainedBytes
                != emptyWipeoutBytes.typedEntityRetainedBytes
                    + expectedWipeoutClipBytes)
        return fail("WIPEOUT clip-boundary copies were not byte-accounted");

    DRW_Viewport emptyViewport;
    dx_data emptyViewportBytes;
    dx_iface emptyViewportIface;
    dx_ifaceBlock emptyViewportBlock;
    emptyViewportIface.cData = &emptyViewportBytes;
    emptyViewportIface.currentBlock = &emptyViewportBlock;
    emptyViewportIface.addViewport(emptyViewport);
    if (!commonEntityCollectionsEmpty(emptyViewport))
        return fail("VIEWPORT retained-byte control assumptions changed");
    const std::size_t expectedEmptyViewportBytes = sizeof(DRW_Viewport)
        + commonEntityStringBytes(emptyViewport) + 2u
        + typedEntityListNodeBytes;
    if (emptyViewportBytes.typedEntityCaptureFailed
        || emptyViewportBytes.typedEntityRetainedBytes
            != expectedEmptyViewportBytes)
        return fail("VIEWPORT empty dynamic payload was not byte-accounted exactly");

    DRW_Viewport populatedViewport;
    populatedViewport.styleSheet = "viewport-style-sheet";
    populatedViewport.ambientColorName = "viewport-ambient-color";
    populatedViewport.frozenLayerHandles = {0xA10u, 0xA20u, 0xA30u};
    dx_data populatedViewportBytes;
    dx_iface populatedViewportIface;
    dx_ifaceBlock populatedViewportBlock;
    populatedViewportIface.cData = &populatedViewportBytes;
    populatedViewportIface.currentBlock = &populatedViewportBlock;
    populatedViewportIface.addViewport(populatedViewport);
    const std::size_t expectedViewportDynamicBytes =
        populatedViewport.styleSheet.size()
        + populatedViewport.ambientColorName.size()
        + populatedViewport.frozenLayerHandles.size()
            * sizeof(std::uint32_t);
    const std::size_t expectedPopulatedViewportBytes =
        sizeof(DRW_Viewport) + commonEntityStringBytes(populatedViewport)
        + populatedViewport.styleSheet.size() + 1u
        + populatedViewport.ambientColorName.size() + 1u
        + populatedViewport.frozenLayerHandles.size()
            * sizeof(std::uint32_t)
        + typedEntityListNodeBytes;
    const auto* capturedViewport = populatedViewportBlock.ent.empty() ? nullptr
        : dynamic_cast<const DRW_Viewport*>(
              populatedViewportBlock.ent.front());
    if (populatedViewportBytes.typedEntityCaptureFailed
        || populatedViewportBytes.typedEntityRetainedRecords != 1u
        || capturedViewport == nullptr
        || capturedViewport->styleSheet != populatedViewport.styleSheet
        || capturedViewport->ambientColorName
            != populatedViewport.ambientColorName
        || capturedViewport->frozenLayerHandles
            != populatedViewport.frozenLayerHandles
        || populatedViewportBytes.typedEntityRetainedBytes
            != expectedPopulatedViewportBytes
        || populatedViewportBytes.typedEntityRetainedBytes
            != expectedEmptyViewportBytes + expectedViewportDynamicBytes)
        return fail("VIEWPORT strings and frozen-layer handles were not copied and byte-accounted");

    dx_data viewportByteLimited;
    viewportByteLimited.typedEntityRetainedBytes =
        dx_iface::TypedEntityCaptureMaxRetainedBytes
        - expectedPopulatedViewportBytes + 1u;
    dx_iface viewportByteLimitedIface;
    dx_ifaceBlock viewportByteLimitedBlock;
    viewportByteLimitedIface.cData = &viewportByteLimited;
    viewportByteLimitedIface.currentBlock = &viewportByteLimitedBlock;
    viewportByteLimitedIface.addViewport(populatedViewport);
    if (!viewportByteLimited.typedEntityCaptureFailed
        || viewportByteLimited.typedEntityRetainedRecords != 0u
        || !viewportByteLimitedBlock.ent.empty()
        || viewportByteLimited.typedEntityRetainedBytes
            != dx_iface::TypedEntityCaptureMaxRetainedBytes
                - expectedPopulatedViewportBytes + 1u)
        return fail("VIEWPORT dynamic payload bypassed the aggregate byte limit");

    if (!typedEntityComplexPayloadByteControls(
            emptyImage, clippedImage, expectedEmptyImageBytes,
            expectedImageClipBytes, expectedEmptyImageEntityBytes,
            imageIndexNodeBytes))
        return false;
    return true;
}

bool typedEntitySurfaceDispatchControls() {
    dx_data surfaceTypes;
    dx_iface surfaceTypesIface;
    dx_ifaceBlock surfaceTypesBlock;
    surfaceTypesIface.cData = &surfaceTypes;
    surfaceTypesIface.currentBlock = &surfaceTypesBlock;
    DRW_PlaneSurface planeSurface;
    DRW_ExtrudedSurface extrudedSurface;
    DRW_RevolvedSurface revolvedSurface;
    DRW_SweptSurface sweptSurface;
    DRW_LoftedSurface loftedSurface;
    DRW_NurbsSurface nurbsSurface;
    const std::array<const DRW_Surface*, 6> sourceSurfaces{{
        &planeSurface, &extrudedSurface, &revolvedSurface, &sweptSurface,
        &loftedSurface, &nurbsSurface}};
    const std::array<DRW::ETYPE, 6> surfaceTypesExpected{{
        DRW::PLANESURFACE, DRW::EXTRUDEDSURFACE, DRW::REVOLVEDSURFACE,
        DRW::SWEPTSURFACE, DRW::LOFTEDSURFACE, DRW::NURBSURFACE}};
    for (const DRW_Surface* sourceSurface : sourceSurfaces)
        surfaceTypesIface.addSurface(sourceSurface);
    const auto hasExpectedSurfaceRuntimeType =
        [](const DRW_Entity* entity, std::size_t index) {
            switch (index) {
            case 0: return dynamic_cast<const DRW_PlaneSurface*>(entity) != nullptr;
            case 1: return dynamic_cast<const DRW_ExtrudedSurface*>(entity) != nullptr;
            case 2: return dynamic_cast<const DRW_RevolvedSurface*>(entity) != nullptr;
            case 3: return dynamic_cast<const DRW_SweptSurface*>(entity) != nullptr;
            case 4: return dynamic_cast<const DRW_LoftedSurface*>(entity) != nullptr;
            case 5: return dynamic_cast<const DRW_NurbsSurface*>(entity) != nullptr;
            default: return false;
            }
        };
    if (surfaceTypes.typedEntityCaptureFailed
        || surfaceTypes.typedEntityRetainedRecords != sourceSurfaces.size()
        || surfaceTypesBlock.ent.size() != sourceSurfaces.size())
        return fail("typed surface callbacks did not retain all six subtypes");
    std::size_t retainedSurfaceIndex = 0u;
    for (const DRW_Entity* retainedSurface : surfaceTypesBlock.ent) {
        if (retainedSurface == nullptr
            || retainedSurface->eType
                != surfaceTypesExpected[retainedSurfaceIndex]
            || !hasExpectedSurfaceRuntimeType(
                retainedSurface, retainedSurfaceIndex))
            return fail("typed surface callback sliced or misidentified a subtype");
        ++retainedSurfaceIndex;
    }

    const auto rejectsInvalidSurface = [](const DRW_Surface* invalid) {
        dx_data rejectedData;
        dx_iface rejectedIface;
        dx_ifaceBlock rejectedBlock;
        rejectedIface.cData = &rejectedData;
        rejectedIface.currentBlock = &rejectedBlock;
        rejectedIface.addSurface(invalid);
        return rejectedData.typedEntityCaptureFailed
            && rejectedData.typedEntityRetainedRecords == 0u
            && rejectedBlock.ent.empty();
    };
    DRW_Surface baseSurfaceWithSubtypeTag;
    baseSurfaceWithSubtypeTag.eType = DRW::REVOLVEDSURFACE;
    DRW_PlaneSurface subtypeWithWrongTag;
    subtypeWithWrongTag.eType = DRW::REVOLVEDSURFACE;
    DRW_Surface unsupportedSurface;
    unsupportedSurface.eType = DRW::UNKNOWN;
    if (!rejectsInvalidSurface(&baseSurfaceWithSubtypeTag)
        || !rejectsInvalidSurface(&subtypeWithWrongTag)
        || !rejectsInvalidSurface(&unsupportedSurface)
        || !rejectsInvalidSurface(nullptr))
        return fail("surface capture admitted a mismatched runtime subtype");

    dx_data mutatedEntityType;
    dx_iface mutatedEntityTypeIface;
    mutatedEntityTypeIface.cData = &mutatedEntityType;
    mutatedEntityTypeIface.currentBlock = mutatedEntityType.mBlock;
    DRW_Line capturedLine;
    mutatedEntityTypeIface.addLine(capturedLine);
    if (mutatedEntityType.mBlock == nullptr
        || mutatedEntityType.mBlock->ent.size() != 1u
        || mutatedEntityType.mBlock->ent.front() == nullptr
        || mutatedEntityType.typedEntityCaptureFailed)
        return fail("surface-dispatch mutation control did not capture its source line");
    mutatedEntityType.mBlock->ent.front()->eType = DRW::PLANESURFACE;
    const auto mutatedSurfaceOutput = std::filesystem::temp_directory_path()
        / ("libdxfrw-mutated-surface-runtime-type-"
           + std::to_string(std::chrono::steady_clock::now()
                                .time_since_epoch().count())
           + ".dxf");
    if (std::filesystem::exists(mutatedSurfaceOutput))
        return fail("mutated-surface output path unexpectedly exists");
    if (mutatedEntityTypeIface.fileExport(
            mutatedSurfaceOutput.string(), DRW::AC1027, false,
            &mutatedEntityType, true)
        || std::filesystem::exists(mutatedSurfaceOutput)) {
        std::error_code ignored;
        std::filesystem::remove(mutatedSurfaceOutput, ignored);
        return fail("surface writer dispatch accepted a non-surface runtime type");
    }

    const std::array<DRW::ETYPE, 6> threeDDispatchTags{{
        DRW::E3DSOLID, DRW::REGION, DRW::BODY, DRW::MESH, DRW::HELIX,
        DRW::SPLINE}};
    unsigned threeDDispatchCases = 0u;
    for (const DRW::ETYPE threeDTag : threeDDispatchTags) {
        for (const bool binary : {false, true}) {
            dx_data modelerDispatchData;
            dx_iface modelerDispatchIface;
            modelerDispatchIface.cData = &modelerDispatchData;
            modelerDispatchIface.currentBlock = modelerDispatchData.mBlock;
            DRW_Line modelerDispatchSource;
            modelerDispatchSource.handle =
                0xA5000u + threeDDispatchCases;
            modelerDispatchSource.basePoint = DRW_Coord(1.0, 2.0, 3.0);
            modelerDispatchSource.secPoint = DRW_Coord(4.0, 5.0, 6.0);
            modelerDispatchIface.addLine(modelerDispatchSource);
            if (modelerDispatchData.mBlock == nullptr
                || modelerDispatchData.mBlock->ent.size() != 1u
                || modelerDispatchData.mBlock->ent.front() == nullptr
                || modelerDispatchData.typedEntityCaptureFailed)
                return fail("3D-dispatch mutation control did not capture its source line");

            DRW_Entity* const captured =
                modelerDispatchData.mBlock->ent.front();
            captured->eType = threeDTag;
            const auto output = std::filesystem::temp_directory_path()
                / ("libdxfrw-mutated-3d-runtime-type-"
                   + std::to_string(std::chrono::steady_clock::now()
                                        .time_since_epoch().count())
                   + ".dxf");
            if (std::filesystem::exists(output))
                return fail("mutated-3D output path unexpectedly exists");
            struct ModelerDispatchCleanup {
                std::filesystem::path path;
                ~ModelerDispatchCleanup() {
                    std::error_code ignored;
                    std::filesystem::remove(path, ignored);
                }
            } cleanup{output};
            const std::string sentinel =
                "MODEL_GEOMETRY_DISPATCH_DESTINATION\n";
            { std::ofstream previous(output, std::ios::binary);
              previous << sentinel; }
            if (modelerDispatchIface.fileExport(
                    output.string(), DRW::AC1027, binary,
                    &modelerDispatchData, false, true))
                return fail("3D dispatch accepted a mismatched runtime entity");
            std::ifstream refusedOutput(output, std::ios::binary);
            const std::string retained(
                (std::istreambuf_iterator<char>(refusedOutput)), {});
            if (retained != sentinel)
                return fail("mismatched 3D dispatch changed the prior destination");

            captured->eType = DRW::LINE;
            if (!modelerDispatchIface.fileExport(
                    output.string(), DRW::AC1027, binary,
                    &modelerDispatchData, false, true))
                return fail("corrected 3D-dispatch type did not retry successfully");
            dx_data modelerReadback;
            dx_iface modelerReader;
            if (!modelerReader.fileImport(
                    output.string(), &modelerReadback, false)
                || modelerReadback.mBlock == nullptr
                || modelerReadback.mBlock->ent.size() != 1u) {
                return fail("corrected 3D-dispatch retry did not read back");
            }
            const auto* line = dynamic_cast<const DRW_Line*>(
                modelerReadback.mBlock->ent.front());
            if (line == nullptr || line->basePoint.x != 1.0
                || line->basePoint.y != 2.0
                || line->basePoint.z != 3.0 || line->secPoint.x != 4.0
                || line->secPoint.y != 5.0 || line->secPoint.z != 6.0)
                return fail("corrected 3D-dispatch retry changed the source line");
            ++threeDDispatchCases;
        }
    }

    return true;
}

bool typedEntityModelerAndBlockByteControls() {
    dx_data modelerBytes;
    dx_iface modelerBytesIface;
    dx_ifaceBlock modelerBytesBlock;
    modelerBytesIface.cData = &modelerBytes;
    modelerBytesIface.currentBlock = &modelerBytesBlock;
    DRW_ModelerGeometry modeler;
    modeler.m_rawBytes.assign(128u, 0x41u);
    modeler.m_dwgAcisPayload.assign(256u, 0x42u);
    modeler.dataStorageData.assign(64u, 0x43u);
    modelerBytesIface.addModelerGeometry(modeler);
    if (modelerBytes.typedEntityCaptureFailed
        || modelerBytes.typedEntityRetainedRecords != 1u
        || modelerBytes.typedEntityRetainedBytes
            < sizeof(DRW_ModelerGeometry) + modeler.m_rawBytes.size()
                + modeler.m_dwgAcisPayload.size()
                + modeler.dataStorageData.size())
        return fail("modeler carrier and owner payload copies were not byte-accounted");

    const std::size_t afterModelerBytes =
        modelerBytes.typedEntityRetainedBytes;
    DRW_ExtrudedSurface surface;
    surface.rawAcisData.assign(32u, 0x44u);
    surface.dxfBinaryData.assign(48u, 0x45u);
    modelerBytesIface.addSurface(&surface);
    if (modelerBytes.typedEntityCaptureFailed
        || modelerBytes.typedEntityRetainedRecords != 2u
        || modelerBytes.typedEntityRetainedBytes
            < afterModelerBytes + sizeof(DRW_ExtrudedSurface)
                + surface.rawAcisData.size()
                + surface.dxfBinaryData.size())
        return fail("ACIS surface carrier copies were not byte-accounted");

    if (!typedEntitySurfaceDispatchControls())
        return false;

    const std::size_t afterSurfaceBytes =
        modelerBytes.typedEntityRetainedBytes;
    DRW_Mesh mesh;
    mesh.vertices.resize(3u);
    mesh.faces.push_back({0, 1, 2});
    mesh.propertyOverrides.push_back({});
    mesh.propertyOverrides.back().propertyTypes = {7, 11, 19};
    modelerBytesIface.addMesh(mesh);
    const std::size_t meshPayloadBytes =
        mesh.vertices.size() * sizeof(DRW_Coord)
        + sizeof(std::vector<std::int32_t>)
        + mesh.faces.front().size() * sizeof(std::int32_t)
        + sizeof(DRW_MeshPropertyOverride)
        + mesh.propertyOverrides.front().propertyTypes.size()
            * sizeof(std::int32_t);
    if (modelerBytes.typedEntityCaptureFailed
        || modelerBytes.typedEntityRetainedRecords != 3u
        || modelerBytes.typedEntityRetainedBytes
            < afterSurfaceBytes + sizeof(DRW_Mesh) + meshPayloadBytes)
        return fail("3D mesh topology and override copies were not byte-accounted");

    DRW_Spline spline;
    spline.knotslist = {0.0, 0.25, 0.75, 1.0};
    spline.weightlist = {1.0, 0.5, 1.0};
    spline.controllist.push_back(
        std::make_shared<DRW_Coord>(1.0, 2.0, 3.0));
    spline.controllist.push_back(
        std::make_shared<DRW_Coord>(4.0, 5.0, 6.0));
    spline.fitlist.push_back(
        std::make_shared<DRW_Coord>(7.0, 8.0, 9.0));
    const std::size_t beforeSpline = modelerBytes.typedEntityRetainedBytes;
    modelerBytesIface.addSpline(&spline);
    const std::size_t splinePayloadBytes =
        spline.knotslist.size() * sizeof(double)
        + spline.weightlist.size() * sizeof(double)
        + (spline.controllist.size() + spline.fitlist.size())
            * (sizeof(std::shared_ptr<DRW_Coord>) + sizeof(DRW_Coord));
    if (modelerBytes.typedEntityCaptureFailed
        || modelerBytes.typedEntityRetainedRecords != 4u
        || modelerBytes.typedEntityRetainedBytes
            < beforeSpline + sizeof(DRW_Spline) + splinePayloadBytes)
        return fail("SPLINE control/fitting data copies were not byte-accounted");

    DRW_LWPolyline lwPolyline;
    lwPolyline.addVertex(DRW_Vertex2D(1.0, 2.0, 0.0));
    lwPolyline.addVertex(DRW_Vertex2D(3.0, 4.0, 0.5));
    const std::size_t beforeLwPolyline =
        modelerBytes.typedEntityRetainedBytes;
    modelerBytesIface.addLWPolyline(lwPolyline);
    if (modelerBytes.typedEntityCaptureFailed
        || modelerBytes.typedEntityRetainedRecords != 5u
        || modelerBytes.typedEntityRetainedBytes
            < beforeLwPolyline + sizeof(DRW_LWPolyline)
                + lwPolyline.vertlist.size()
                    * (sizeof(std::shared_ptr<DRW_Vertex2D>)
                       + sizeof(DRW_Vertex2D)))
        return fail("LWPOLYLINE vertex copies were not byte-accounted");

    DRW_Polyline polyline;
    DRW_Vertex vertex;
    vertex.layer = "polyline-vertex-layer";
    vertex.extData.push_back(std::make_shared<DRW_Variant>(
        1000, UTF8STRING("vertex-xdata")));
    polyline.appendVertex(std::make_shared<DRW_Vertex>(vertex));
    polyline.seqEndEntity = std::make_shared<DRW_SeqEnd>();
    const std::size_t beforePolyline =
        modelerBytes.typedEntityRetainedBytes;
    modelerBytesIface.addPolyline(polyline);
    if (modelerBytes.typedEntityCaptureFailed
        || modelerBytes.typedEntityRetainedRecords != 6u
        || modelerBytes.typedEntityRetainedBytes
            < beforePolyline + sizeof(DRW_Polyline)
                + sizeof(DRW_Vertex) + sizeof(DRW_SeqEnd)
                + sizeof(std::shared_ptr<DRW_Vertex>))
        return fail("POLYLINE vertex/SEQEND owned copies were not byte-accounted");

    DRW_MLine mline;
    DRW_MLineVertex mlineVertex;
    mlineVertex.segParms = {{1.0, 2.0}, {3.0}};
    mlineVertex.areaFillParms = {{4.0, 5.0, 6.0}};
    mline.vertlist.push_back(mlineVertex);
    const std::size_t beforeMLine =
        modelerBytes.typedEntityRetainedBytes;
    modelerBytesIface.addMLine(&mline);
    if (modelerBytes.typedEntityCaptureFailed
        || modelerBytes.typedEntityRetainedRecords != 7u
        || modelerBytes.typedEntityRetainedBytes
            < beforeMLine + sizeof(DRW_MLine)
                + sizeof(DRW_MLineVertex)
                + sizeof(std::vector<double>) * 3u
                + sizeof(double) * 6u)
        return fail("MLINE nested per-vertex parameter copies were not byte-accounted");

    DRW_Hatch hatch;
    hatch.name = "generated-hatch";
    hatch.gradName = "LINEAR";
    DRW_Hatch::PatternLine patternLine;
    patternLine.dashList = {1.0, -0.5, 2.0};
    hatch.patternLines.push_back(patternLine);
    DRW_Hatch::GradientStop stop;
    stop.colorName = "named-color";
    stop.colorBookName = "book-name";
    hatch.gradColors.push_back(stop);
    hatch.seedPoints.emplace_back(1.0, 2.0, 0.0);
    auto hatchLoop = std::make_shared<DRW_HatchLoop>(2);
    hatchLoop->m_boundaryHandles.push_back(0x1234u);
    hatchLoop->objlist.push_back(std::make_shared<DRW_Line>());
    auto boundarySpline = std::make_shared<DRW_Spline>(spline);
    hatchLoop->objlist.push_back(boundarySpline);
    hatch.looplist.push_back(hatchLoop);
    const std::size_t beforeHatch = modelerBytes.typedEntityRetainedBytes;
    modelerBytesIface.addHatch(&hatch);
    if (modelerBytes.typedEntityCaptureFailed
        || modelerBytes.typedEntityRetainedRecords != 8u
        || modelerBytes.typedEntityRetainedBytes
            <= beforeHatch + sizeof(DRW_Hatch))
        return fail("HATCH loop, boundary, pattern, and gradient copies were not byte-accounted");

    DRW_Text text;
    text.text = "generated text value";
    text.style = "generated text style";
    const std::size_t beforeText = modelerBytes.typedEntityRetainedBytes;
    modelerBytesIface.addText(text);
    if (modelerBytes.typedEntityCaptureFailed
        || modelerBytes.typedEntityRetainedRecords != 9u
        || modelerBytes.typedEntityRetainedBytes
            < beforeText + sizeof(DRW_Text) + text.text.size()
                + text.style.size())
        return fail("TEXT string fields were not byte-accounted");

    DRW_Insert insert;
    insert.name = "generated-block-reference";
    dwgHandle firstAttributeHandle;
    firstAttributeHandle.ref = 0x123u;
    dwgHandle secondAttributeHandle;
    secondAttributeHandle.ref = 0x456u;
    insert.attribHandles = {firstAttributeHandle, secondAttributeHandle};
    insert.seqEndEntity = std::make_shared<DRW_SeqEnd>();
    auto attribute = std::make_shared<DRW_Attrib>();
    attribute->tag = "GENERATED_TAG";
    attribute->text = "attribute text value";
    attribute->style = "attribute style";
    attribute->m_r2018OuterAnnotativeAppIdName = "APPID_NAME";
    attribute->m_r2018OuterAnnotativeData = {1u, 2u, 3u, 4u};
    attribute->mtext = std::make_unique<DRW_MText>();
    attribute->mtext->text = "multiline attribute text";
    attribute->mtext->m_backgroundColorName = "background-color";
    attribute->mtext->m_r2018ColumnHeights = {1.0, 2.0, 3.0};
    insert.attlist.push_back(attribute);
    const std::size_t beforeInsert = modelerBytes.typedEntityRetainedBytes;
    modelerBytesIface.addInsert(insert);
    if (modelerBytes.typedEntityCaptureFailed
        || modelerBytes.typedEntityRetainedRecords != 10u
        || modelerBytes.typedEntityRetainedBytes
            < beforeInsert + sizeof(DRW_Insert) + sizeof(DRW_Attrib)
                + sizeof(DRW_MText) + sizeof(DRW_SeqEnd)
                + insert.name.size() + attribute->tag.size()
                + attribute->text.size() + attribute->style.size()
                + attribute->mtext->text.size()
                + attribute->mtext->m_backgroundColorName.size()
                + attribute->mtext->m_r2018ColumnHeights.size()
                    * sizeof(double))
        return fail("INSERT, ATTRIB, and nested MTEXT copies were not byte-accounted");

    DRW_DimAligned dimension;
    dimension.setName("dimension-block-name");
    dimension.setText("dimension text");
    dimension.setStyle("dimension style");
    const std::size_t beforeDimension =
        modelerBytes.typedEntityRetainedBytes;
    modelerBytesIface.addDimAlign(&dimension);
    if (modelerBytes.typedEntityCaptureFailed
        || modelerBytes.typedEntityRetainedRecords != 11u
        || modelerBytes.typedEntityRetainedBytes
            < beforeDimension + sizeof(DRW_DimAligned)
                + dimension.getName().size() + dimension.getText().size()
                + dimension.getStyle().size())
        return fail("DIMENSION owned strings were not byte-accounted");

    DRW_Leader leader;
    leader.style = "leader-style";
    leader.vertexlist.push_back(
        std::make_shared<DRW_Coord>(1.0, 2.0, 3.0));
    leader.vertexlist.push_back(
        std::make_shared<DRW_Coord>(4.0, 5.0, 6.0));
    const std::size_t beforeLeader = modelerBytes.typedEntityRetainedBytes;
    modelerBytesIface.addLeader(&leader);
    if (modelerBytes.typedEntityCaptureFailed
        || modelerBytes.typedEntityRetainedRecords != 12u
        || modelerBytes.typedEntityRetainedBytes
            < beforeLeader + sizeof(DRW_Leader) + leader.style.size()
                + leader.vertexlist.size()
                    * (sizeof(std::shared_ptr<DRW_Coord>)
                       + sizeof(DRW_Coord)))
        return fail("LEADER vertex-list copies were not byte-accounted");

    DRW_MLeader mleader;
    DRW_MLeader::BlockLabelEntry blockLabel;
    blockLabel.labelText = "block-content-label";
    mleader.blockLabels.push_back(blockLabel);
    mleader.context.textLabel = "multileader-text";
    mleader.context.columnSizes = {4.0, 8.0};
    DRW_MLeaderRoot root;
    root.breaks.push_back({DRW_Coord(1.0, 1.0, 0.0),
                           DRW_Coord(2.0, 2.0, 0.0)});
    DRW_MLeaderLeaderLine leaderLine;
    leaderLine.points = {DRW_Coord(0.0, 0.0, 0.0),
                         DRW_Coord(5.0, 6.0, 0.0)};
    leaderLine.breaks.push_back({DRW_Coord(3.0, 3.0, 0.0),
                                 DRW_Coord(4.0, 4.0, 0.0)});
    root.leaderLines.push_back(leaderLine);
    mleader.context.roots.push_back(root);
    const std::size_t beforeMLeader =
        modelerBytes.typedEntityRetainedBytes;
    modelerBytesIface.addMLeader(&mleader);
    if (modelerBytes.typedEntityCaptureFailed
        || modelerBytes.typedEntityRetainedRecords != 13u
        || modelerBytes.typedEntityRetainedBytes
            < beforeMLeader + sizeof(DRW_MLeader)
                + sizeof(DRW_MLeaderRoot)
                + sizeof(DRW_MLeaderLeaderLine)
                + blockLabel.labelText.size()
                + mleader.context.textLabel.size()
                + mleader.context.columnSizes.size() * sizeof(double)
                + root.breaks.size()
                    * sizeof(std::pair<DRW_Coord, DRW_Coord>)
                + leaderLine.points.size() * sizeof(DRW_Coord)
                + leaderLine.breaks.size()
                    * sizeof(std::pair<DRW_Coord, DRW_Coord>))
        return fail("MLEADER nested roots, lines, and content were not byte-accounted");

    dx_data entityByteLimited;
    entityByteLimited.typedEntityRetainedBytes =
        dx_iface::TypedEntityCaptureMaxRetainedBytes - 1u;
    dx_iface entityByteLimitedIface;
    dx_ifaceBlock entityByteLimitedBlock;
    entityByteLimitedIface.cData = &entityByteLimited;
    entityByteLimitedIface.currentBlock = &entityByteLimitedBlock;
    entityByteLimitedIface.addModelerGeometry(modeler);
    if (!entityByteLimited.typedEntityCaptureFailed
        || entityByteLimited.typedEntityRetainedRecords != 0u
        || entityByteLimited.typedEntityRetainedBytes
            != dx_iface::TypedEntityCaptureMaxRetainedBytes - 1u
        || !entityByteLimitedBlock.ent.empty())
        return fail("typed entity callback exceeded its aggregate byte limit");

    dx_data blockLimited;
    blockLimited.blocks.resize(
        dx_iface::TypedEntityCaptureMaxRecords, nullptr);
    dx_iface blockIface;
    blockIface.cData = &blockLimited;
    DRW_Block block;
    blockIface.addBlock(block);
    if (!blockLimited.typedEntityCaptureFailed
        || blockLimited.blocks.size()
            != dx_iface::TypedEntityCaptureMaxRecords)
        return fail("typed block callback exceeded its record limit");

    dx_data blockBytes;
    dx_iface blockBytesIface;
    blockBytesIface.cData = &blockBytes;
    DRW_Block blockWithPreview;
    blockWithPreview.previewData.assign(96u, 0x5Au);
    constexpr std::size_t blockListNodeBytes =
        dx_iface::TypedBlockListNodeBytes;
    if (!commonEntityCollectionsEmpty(blockWithPreview))
        return fail("typed BLOCK retained-byte control assumptions changed");
    const std::size_t expectedBlockStartBytes = sizeof(dx_ifaceBlock)
        + blockListNodeBytes + commonEntityStringBytes(blockWithPreview)
        + blockWithPreview.name.size() + 1u
        + blockWithPreview.xrefPath.size() + 1u
        + blockWithPreview.description.size() + 1u
        + blockWithPreview.previewData.size();
    blockBytesIface.addBlock(blockWithPreview);
    if (blockBytes.typedEntityCaptureFailed
        || blockBytes.blocks.size() != 1u
        || blockBytes.typedBlockRetainedBytes
            != expectedBlockStartBytes)
        return fail("typed BLOCK start/end storage was not byte-accounted");
    DRW_Block blockEnd;
    blockEnd.description.assign(48u, 'd');
    const std::size_t expectedBlockEndDynamicBytes =
        commonEntityStringBytes(blockEnd) + blockEnd.name.size() + 1u
        + blockEnd.xrefPath.size() + 1u
        + blockEnd.description.size() + 1u
        + blockEnd.previewData.size();
    blockBytesIface.addBlockEnd(blockEnd);
    if (blockBytes.typedEntityCaptureFailed
        || blockBytes.typedBlockRetainedBytes
            != expectedBlockStartBytes + expectedBlockEndDynamicBytes)
        return fail("typed ENDBLK dynamic metadata was not byte-accounted");

    dx_data blockByteLimited;
    blockByteLimited.typedBlockRetainedBytes =
        dx_iface::TypedBlockCaptureMaxRetainedBytes
        - expectedBlockStartBytes + 1u;
    dx_iface blockByteLimitedIface;
    blockByteLimitedIface.cData = &blockByteLimited;
    blockByteLimitedIface.addBlock(blockWithPreview);
    if (!blockByteLimited.typedEntityCaptureFailed
        || !blockByteLimited.blocks.empty()
        || blockByteLimited.typedBlockRetainedBytes
            != dx_iface::TypedBlockCaptureMaxRetainedBytes
                - expectedBlockStartBytes + 1u)
        return fail("typed BLOCK callback exceeded its aggregate byte limit");

    dx_data blockEndByteLimited;
    blockEndByteLimited.typedBlockRetainedBytes =
        dx_iface::TypedBlockCaptureMaxRetainedBytes
        - expectedBlockEndDynamicBytes + 1u;
    dx_iface blockEndByteLimitedIface;
    dx_ifaceBlock blockEndOwner;
    blockEndByteLimitedIface.cData = &blockEndByteLimited;
    blockEndByteLimitedIface.currentBlock = &blockEndOwner;
    blockEndByteLimitedIface.addBlockEnd(blockEnd);
    if (!blockEndByteLimited.typedEntityCaptureFailed
        || blockEndOwner.hasEndBlockData
        || blockEndByteLimited.typedBlockRetainedBytes
            != dx_iface::TypedBlockCaptureMaxRetainedBytes
                - expectedBlockEndDynamicBytes + 1u)
        return fail("typed ENDBLK callback exceeded its aggregate byte limit");

    return true;
}

bool typedEntityTableByteControls() {
    dx_data tableLimited;
    tableLimited.typedTableRetainedRecords =
        dx_iface::TypedEntityCaptureMaxRecords;
    dx_iface tableIface;
    dx_ifaceBlock tableBlock;
    tableIface.cData = &tableLimited;
    tableIface.currentBlock = &tableBlock;
    DRW_Table table;
    tableIface.addTable(table);
    if (!tableLimited.typedEntityCaptureFailed
        || !tableLimited.tables.empty() || !tableBlock.ent.empty())
        return fail("typed TABLE callback exceeded its record limit");

    DRW_Table emptyTable;
    const std::size_t expectedEmptyTableBytes = sizeof(DRW_Table)
        + emptyTable.layer.size() + 1u
        + emptyTable.lineType.size() + 1u
        + emptyTable.proxyGraphics.size() + 1u
        + emptyTable.colorName.size() + 1u
        + emptyTable.dataStorageHandleKey.size() + 1u
        + emptyTable.dataStoragePayloadMarkerSection.size() + 1u
        + emptyTable.proxyGraphicsProvenance().sourceCodePage.size() + 1u
        + emptyTable.name.size() + 1u
        + emptyTable.m_content.m_name.size() + 1u
        + emptyTable.m_content.m_description.size() + 1u
        + 2u * sizeof(void*);
    dx_data tableExactCap;
    tableExactCap.typedEntityRetainedBytes =
        dx_iface::TypedEntityCaptureMaxRetainedBytes
        - expectedEmptyTableBytes;
    dx_iface tableExactCapIface;
    dx_ifaceBlock tableExactCapBlock;
    tableExactCapIface.cData = &tableExactCap;
    tableExactCapIface.currentBlock = &tableExactCapBlock;
    tableExactCapIface.addTable(emptyTable);
    if (!tableExactCap.typedEntityCaptureFailed
        || tableExactCap.tables.size() != 1u
        || tableExactCap.typedTableRetainedBytes != expectedEmptyTableBytes
        || tableExactCap.typedEntityRetainedBytes
            != dx_iface::TypedEntityCaptureMaxRetainedBytes)
        return fail("typed TABLE list-node estimate did not admit its exact cap");

    dx_data tableOneByteOver;
    tableOneByteOver.typedEntityRetainedBytes =
        dx_iface::TypedEntityCaptureMaxRetainedBytes
        - expectedEmptyTableBytes + 1u;
    dx_iface tableOneByteOverIface;
    dx_ifaceBlock tableOneByteOverBlock;
    tableOneByteOverIface.cData = &tableOneByteOver;
    tableOneByteOverIface.currentBlock = &tableOneByteOverBlock;
    tableOneByteOverIface.addTable(emptyTable);
    if (!tableOneByteOver.typedEntityCaptureFailed
        || !tableOneByteOver.tables.empty()
        || tableOneByteOver.typedTableRetainedRecords != 0u
        || tableOneByteOver.typedTableRetainedBytes != 0u)
        return fail("typed TABLE list-node estimate accepted a one-byte-over cap");

    dx_data tableByteAccounting;
    dx_iface tableByteIface;
    dx_ifaceBlock tableByteBlock;
    tableByteIface.cData = &tableByteAccounting;
    tableByteIface.currentBlock = &tableByteBlock;
    DRW_Table populatedTable;
    DRW_TableColumn column;
    column.m_name = "column-name";
    populatedTable.m_content.m_columns.push_back(column);
    DRW_TableCell cell;
    cell.m_toolTip = "cell-tooltip";
    cell.m_textStyleName = "table-text-style";
    DRW_TableCellAttribute cellAttribute;
    cellAttribute.m_text = "attribute-text";
    cell.m_attributes.push_back(cellAttribute);
    DRW_TableCellContent cellContent;
    cellContent.m_text = "table-cell-text";
    cellContent.m_value.m_formatString = "format-string";
    cellContent.m_value.m_valueString = "value-string";
    cellContent.m_value.m_rawData = {0x11u, 0x22u, 0x33u};
    cellContent.m_value.m_value.addString(1, "variant-value");
    cell.m_contents.push_back(cellContent);
    DRW_TableRow row;
    row.m_cells.push_back(cell);
    populatedTable.m_content.m_rows.push_back(row);
    const std::size_t expectedTableDynamicBytes =
        column.m_name.size() + cell.m_toolTip.size()
        + cell.m_textStyleName.size() + cellAttribute.m_text.size()
        + cellContent.m_text.size()
        + cellContent.m_value.m_formatString.size()
        + cellContent.m_value.m_valueString.size()
        + cellContent.m_value.m_rawData.size()
        + std::char_traits<char>::length(
            cellContent.m_value.m_value.c_str());
    tableByteIface.addTable(populatedTable);
    if (tableByteAccounting.typedEntityCaptureFailed
        || tableByteAccounting.typedTableRetainedRecords != 1u
        || tableByteAccounting.tables.size() != 1u
        || tableByteBlock.ent.size() != 1u
        || tableByteAccounting.typedTableRetainedBytes
            < sizeof(DRW_Table) + expectedTableDynamicBytes
                + 2u * sizeof(void*)
        || tableByteAccounting.typedEntityRetainedBytes
            <= tableByteAccounting.typedTableRetainedBytes)
        return fail("typed TABLE snapshot and entity copies were not byte-accounted");

    dx_data tableByteLimited;
    tableByteLimited.typedEntityRetainedBytes =
        dx_iface::TypedEntityCaptureMaxRetainedBytes - 1u;
    dx_iface tableByteLimitedIface;
    dx_ifaceBlock tableByteLimitedBlock;
    tableByteLimitedIface.cData = &tableByteLimited;
    tableByteLimitedIface.currentBlock = &tableByteLimitedBlock;
    tableByteLimitedIface.addTable(populatedTable);
    if (!tableByteLimited.typedEntityCaptureFailed
        || tableByteLimited.typedTableRetainedRecords != 0u
        || !tableByteLimited.tables.empty()
        || !tableByteLimitedBlock.ent.empty()
        || tableByteLimited.typedEntityRetainedBytes
            != dx_iface::TypedEntityCaptureMaxRetainedBytes - 1u)
        return fail("typed TABLE callback exceeded the shared aggregate byte limit");

    return true;
}

bool typedEntityCallbackCaptureLimitsFailClosed() {
    const auto sameClipPath = [](const std::vector<DRW_Coord>& lhs,
                                 const std::vector<DRW_Coord>& rhs) {
        if (lhs.size() != rhs.size())
            return false;
        for (std::size_t index = 0; index < lhs.size(); ++index) {
            if (lhs[index].x != rhs[index].x
                || lhs[index].y != rhs[index].y
                || lhs[index].z != rhs[index].z)
                return false;
        }
        return true;
    };

    DRW_Line line;
    line.handle = 0xE7710u;
    line.basePoint = DRW_Coord(1.0, 2.0, 3.0);
    DRW_Line secondLine;
    secondLine.handle = 0xE7711u;

    dx_data exact;
    exact.typedEntityRetainedRecords =
        dx_iface::TypedEntityCaptureMaxRecords - 1u;
    dx_iface exactIface;
    dx_ifaceBlock exactBlock;
    exactIface.cData = &exact;
    exactIface.currentBlock = &exactBlock;
    exactIface.addLine(line);
    if (exact.typedEntityCaptureFailed
        || exact.typedEntityRetainedRecords
            != dx_iface::TypedEntityCaptureMaxRecords
        || exactBlock.ent.size() != 1u
        || exactBlock.ent.front()->handle != line.handle)
        return fail("typed entity callback did not admit the exact record limit");
    exactIface.addLine(secondLine);
    if (!exact.typedEntityCaptureFailed
        || exact.typedEntityRetainedRecords
            != dx_iface::TypedEntityCaptureMaxRecords
        || exactBlock.ent.size() != 1u)
        return fail("typed entity callback exceeded its sticky record limit");

    if (!typedEntityCommonAndClipByteControls(line, sameClipPath)
        || !typedEntityModelerAndBlockByteControls()
        || !typedEntityTableByteControls())
        return false;

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::filesystem::path output =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-typed-entity-limit-"
           + std::to_string(nonce) + ".dxf");
    struct OutputCleanup {
        std::filesystem::path path;
        ~OutputCleanup() {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    } cleanup{output};
    const std::string sentinel = "existing destination must survive\n";
    {
        std::ofstream existing(output, std::ios::binary | std::ios::trunc);
        existing << sentinel;
        if (!existing)
            return fail("could not create typed-entity destination sentinel");
    }
    std::ostringstream diagnostics;
    struct CerrRestore {
        std::streambuf* previous;
        explicit CerrRestore(std::streambuf* replacement)
            : previous(std::cerr.rdbuf(replacement)) {}
        ~CerrRestore() { std::cerr.rdbuf(previous); }
    } cerrRestore(diagnostics.rdbuf());
    const bool exportSucceeded = exactIface.fileExport(
        output.string(), DRW::AC1027, false, &exact, true);
    const std::string exportDiagnostics = diagnostics.str();
    std::cerr.rdbuf(cerrRestore.previous);
    if (exportSucceeded
        || exportDiagnostics.find(
            "typed entity/block/table callback capture incomplete or over record/byte limit")
            == std::string::npos)
        return fail("typed entity callback refusal did not stop at export preflight");
    std::ifstream preservedInput(output, std::ios::binary);
    const std::string preserved{
        std::istreambuf_iterator<char>(preservedInput),
        std::istreambuf_iterator<char>()};
    if (preserved != sentinel)
        return fail("typed entity callback refusal replaced the destination");
    return true;
}

bool hatchMPolygonRuntimeDispatchGuard() {
    const auto runCase = [](bool sourceIsMPolygon, bool binary) {
        dx_data data;
        dx_iface adapter;
        adapter.cData = &data;
        adapter.currentBlock = data.mBlock;
        if (sourceIsMPolygon) {
            DRW_MPolygon source;
            source.fillColorAci = 42;
            source.annotatedBoundary = 1;
            source.xDirX = 1.25;
            source.xDirY = -2.0;
            adapter.addMPolygon(&source);
        } else {
            DRW_Hatch source;
            adapter.addHatch(&source);
        }
        if (data.mBlock == nullptr || data.mBlock->ent.size() != 1u
            || data.mBlock->ent.front() == nullptr
            || data.typedEntityCaptureFailed)
            return fail("HATCH/MPOLYGON callback did not retain its source subtype");

        DRW_Entity* const retained = data.mBlock->ent.front();
        const DRW::ETYPE correctType = sourceIsMPolygon
            ? DRW::MPOLYGON : DRW::HATCH;
        const DRW::ETYPE wrongType = sourceIsMPolygon
            ? DRW::HATCH : DRW::MPOLYGON;
        retained->eType = wrongType;

        const auto path = std::filesystem::temp_directory_path()
            / ("libdxfrw-hatch-mpolygon-runtime-"
               + std::to_string(std::chrono::steady_clock::now()
                                    .time_since_epoch().count())
               + ".dxf");
        if (std::filesystem::exists(path))
            return fail("HATCH/MPOLYGON runtime output path unexpectedly exists");
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{path};
        const std::string sentinel = "HATCH_MPOLYGON_DISPATCH_DESTINATION\n";
        { std::ofstream previous(path, std::ios::binary);
          previous << sentinel; }
        if (adapter.fileExport(path.string(), DRW::AC1027, binary,
                               &data, false, true))
            return fail("mismatched HATCH/MPOLYGON runtime subtype was emitted");
        std::ifstream previous(path, std::ios::binary);
        const std::string retainedBytes(
            (std::istreambuf_iterator<char>(previous)), {});
        previous.close();
        if (retainedBytes != sentinel)
            return fail("mismatched HATCH/MPOLYGON subtype changed the destination");

        retained->eType = correctType;
        if (!adapter.fileExport(path.string(), DRW::AC1027, binary,
                                &data, false, true))
            return fail("corrected HATCH/MPOLYGON subtype did not retry successfully");
        dx_data readback;
        dx_iface reader;
        if (!reader.fileImport(path.string(), &readback, false)
            || readback.mBlock == nullptr
            || readback.mBlock->ent.size() != 1u)
            return fail("corrected HATCH/MPOLYGON subtype did not read back");
        const DRW_Entity* const actual = readback.mBlock->ent.front();
        if (sourceIsMPolygon) {
            const auto* polygon = dynamic_cast<const DRW_MPolygon*>(actual);
            if (polygon == nullptr || polygon->eType != DRW::MPOLYGON
                || polygon->fillColorAci != 42
                || polygon->annotatedBoundary != 1
                || polygon->xDirX != 1.25 || polygon->xDirY != -2.0)
                return fail("MPOLYGON-specific fields were lost on corrected retry");
        } else if (actual == nullptr || actual->eType != DRW::HATCH
                   || dynamic_cast<const DRW_MPolygon*>(actual) != nullptr) {
            return fail("corrected HATCH retry changed the runtime subtype");
        }
        return true;
    };

    for (const bool sourceIsMPolygon : {false, true}) {
        for (const bool binary : {false, true}) {
            if (!runCase(sourceIsMPolygon, binary))
                return false;
        }
    }
    return true;
}

bool viewportRuntimeDispatchGuard() {
    for (const bool binary : {false, true}) {
        dx_data data;
        dx_iface adapter;
        adapter.cData = &data;
        adapter.currentBlock = data.mBlock;
        DRW_Point source;
        source.basePoint.x = 12.5;
        source.basePoint.y = -7.25;
        adapter.addPoint(source);
        if (data.mBlock == nullptr || data.mBlock->ent.size() != 1u
            || data.mBlock->ent.front() == nullptr
            || data.typedEntityCaptureFailed)
            return fail("POINT callback did not retain its source entity");

        DRW_Entity* const retained = data.mBlock->ent.front();
        retained->eType = DRW::VIEWPORT;
        const auto path = std::filesystem::temp_directory_path()
            / ("libdxfrw-viewport-runtime-"
               + std::to_string(std::chrono::steady_clock::now()
                                    .time_since_epoch().count())
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        if (std::filesystem::exists(path))
            return fail("VIEWPORT runtime output path unexpectedly exists");
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{path};
        const std::string sentinel = "VIEWPORT_DISPATCH_DESTINATION\n";
        {
            std::ofstream existing(path, std::ios::binary);
            existing << sentinel;
            if (!existing)
                return fail("could not create VIEWPORT destination sentinel");
        }
        if (adapter.fileExport(path.string(), DRW::AC1027, binary,
                               &data, false, true))
            return fail("mismatched VIEWPORT runtime subtype was emitted");
        {
            std::ifstream previous(path, std::ios::binary);
            const std::string bytes{std::istreambuf_iterator<char>(previous), {}};
            if (bytes != sentinel)
                return fail("mismatched VIEWPORT subtype changed the destination");
        }

        retained->eType = DRW::POINT;
        if (!adapter.fileExport(path.string(), DRW::AC1027, binary,
                                &data, false, true))
            return fail("corrected VIEWPORT mismatch did not retry successfully");
        dx_data readback;
        dx_iface reader;
        if (!reader.fileImport(path.string(), &readback, false)
            || readback.mBlock == nullptr
            || readback.mBlock->ent.size() != 1u)
            return fail("corrected VIEWPORT mismatch did not read back");
        const auto* actual = dynamic_cast<const DRW_Point*>(
            readback.mBlock->ent.front());
        if (actual == nullptr || actual->eType != DRW::POINT
            || actual->basePoint.x != 12.5 || actual->basePoint.y != -7.25)
            return fail("corrected VIEWPORT mismatch changed POINT data");
    }
    return true;
}

bool insertRuntimeDispatchGuard() {
    for (const bool binary : {false, true}) {
        dx_data data;
        dx_iface adapter;
        adapter.cData = &data;
        adapter.currentBlock = data.mBlock;
        DRW_Point source;
        source.basePoint.x = -4.5;
        source.basePoint.y = 8.25;
        adapter.addPoint(source);
        if (data.mBlock == nullptr || data.mBlock->ent.size() != 1u
            || data.mBlock->ent.front() == nullptr
            || data.typedEntityCaptureFailed)
            return fail("POINT callback did not retain its source entity");

        DRW_Entity* const retained = data.mBlock->ent.front();
        retained->eType = DRW::INSERT;
        const auto path = std::filesystem::temp_directory_path()
            / ("libdxfrw-insert-runtime-"
               + std::to_string(std::chrono::steady_clock::now()
                                    .time_since_epoch().count())
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        if (std::filesystem::exists(path))
            return fail("INSERT runtime output path unexpectedly exists");
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{path};
        const std::string sentinel = "INSERT_DISPATCH_DESTINATION\n";
        {
            std::ofstream existing(path, std::ios::binary);
            existing << sentinel;
            if (!existing)
                return fail("could not create INSERT destination sentinel");
        }
        if (adapter.fileExport(path.string(), DRW::AC1027, binary,
                               &data, false, true))
            return fail("mismatched INSERT runtime subtype was emitted");
        {
            std::ifstream previous(path, std::ios::binary);
            const std::string bytes{
                std::istreambuf_iterator<char>(previous), {}};
            if (bytes != sentinel)
                return fail("mismatched INSERT subtype changed the destination");
        }

        retained->eType = DRW::POINT;
        if (!adapter.fileExport(path.string(), DRW::AC1027, binary,
                                &data, false, true))
            return fail("corrected INSERT mismatch did not retry successfully");
        dx_data readback;
        dx_iface reader;
        if (!reader.fileImport(path.string(), &readback, false)
            || readback.mBlock == nullptr
            || readback.mBlock->ent.size() != 1u)
            return fail("corrected INSERT mismatch did not read back");
        const auto* actual = dynamic_cast<const DRW_Point*>(
            readback.mBlock->ent.front());
        if (actual == nullptr || actual->eType != DRW::POINT
            || actual->basePoint.x != -4.5 || actual->basePoint.y != 8.25)
            return fail("corrected INSERT mismatch changed POINT data");
    }
    return true;
}

bool entityRuntimeDispatchGuard() {
    for (const bool binary : {false, true}) {
        for (const bool derivedAsBase : {false, true}) {
            dx_data data;
            dx_iface adapter;
            adapter.cData = &data;
            adapter.currentBlock = data.mBlock;
            if (derivedAsBase) {
                DRW_Circle source;
                source.basePoint.x = 3.25;
                source.basePoint.y = -6.5;
                source.radious = 9.75;
                adapter.addCircle(source);
            } else {
                DRW_Point source;
                source.basePoint.x = -4.5;
                source.basePoint.y = 8.25;
                adapter.addPoint(source);
            }
            if (data.mBlock == nullptr || data.mBlock->ent.size() != 1u
                || data.mBlock->ent.front() == nullptr
                || data.typedEntityCaptureFailed)
                return fail("primitive callback did not retain its source entity");

            DRW_Entity* const retained = data.mBlock->ent.front();
            const DRW::ETYPE correctType = derivedAsBase
                ? DRW::CIRCLE : DRW::POINT;
            retained->eType = derivedAsBase ? DRW::POINT : DRW::LINE;
            const auto path = std::filesystem::temp_directory_path()
                / ("libdxfrw-entity-runtime-"
                   + std::to_string(std::chrono::steady_clock::now()
                                        .time_since_epoch().count())
                   + (derivedAsBase ? "-derived-as-base" : "-base-as-derived")
                   + (binary ? "-binary.dxf" : "-ascii.dxf"));
            if (std::filesystem::exists(path))
                return fail("entity runtime output path unexpectedly exists");
            struct Cleanup {
                std::filesystem::path path;
                ~Cleanup() {
                    std::error_code ignored;
                    std::filesystem::remove(path, ignored);
                }
            } cleanup{path};
            const std::string sentinel = "ENTITY_DISPATCH_DESTINATION\n";
            {
                std::ofstream existing(path, std::ios::binary);
                existing << sentinel;
                if (!existing)
                    return fail("could not create entity destination sentinel");
            }
            if (adapter.fileExport(path.string(), DRW::AC1027, binary,
                                   &data, false, true))
                return fail("mismatched primitive runtime type was emitted");
            {
                std::ifstream previous(path, std::ios::binary);
                const std::string bytes{
                    std::istreambuf_iterator<char>(previous), {}};
                if (bytes != sentinel)
                    return fail("mismatched primitive changed the destination");
            }

            retained->eType = correctType;
            if (!adapter.fileExport(path.string(), DRW::AC1027, binary,
                                    &data, false, true))
                return fail("corrected primitive mismatch did not retry successfully");
            dx_data readback;
            dx_iface reader;
            if (!reader.fileImport(path.string(), &readback, false)
                || readback.mBlock == nullptr
                || readback.mBlock->ent.size() != 1u)
                return fail("corrected primitive mismatch did not read back");
            const DRW_Entity* actual = readback.mBlock->ent.front();
            if (derivedAsBase) {
                const auto* circle = dynamic_cast<const DRW_Circle*>(actual);
                if (circle == nullptr || typeid(*actual) != typeid(DRW_Circle)
                    || actual->eType != DRW::CIRCLE
                    || circle->basePoint.x != 3.25
                    || circle->basePoint.y != -6.5
                    || circle->radious != 9.75)
                    return fail("corrected CIRCLE tag lost subtype or geometry");
            } else {
                const auto* point = dynamic_cast<const DRW_Point*>(actual);
                if (point == nullptr || typeid(*actual) != typeid(DRW_Point)
                    || actual->eType != DRW::POINT
                    || point->basePoint.x != -4.5
                    || point->basePoint.y != 8.25)
                    return fail("corrected POINT tag changed its coordinates");
            }
        }
    }
    return true;
}

bool meshHelixRuntimeSubclassDispatchGuard() {
    struct DerivedMesh final : DRW_Mesh {
        std::string unrepresentedMetadata{"must-not-be-dropped"};
    };
    struct DerivedHelix final : DRW_Helix {
        std::string unrepresentedMetadata{"must-not-be-dropped"};
    };
    struct DerivedPlaneSurface final : DRW_PlaneSurface {
        std::string unrepresentedMetadata{"must-not-be-dropped"};
    };
    struct DerivedModeler final : DRW_ModelerGeometry {
        DerivedModeler() : DRW_ModelerGeometry(DRW::E3DSOLID) {}
        std::string unrepresentedMetadata{"must-not-be-dropped"};
    };
    class DirectWriterAuthor final : public dx_iface {
    public:
        enum class Kind { Mesh, Helix, Surface, Modeler };
        DRW_Entity* entity{nullptr};
        Kind kind{Kind::Mesh};
        bool wrote{false};

        void writeHeader(DRW_Header& header) override {
            header.vars.clear();
        }
        void writeBlockRecords() override {}
        void writeBlocks() override {}
        void writeEntities() override {
            if (dxfW == nullptr || entity == nullptr)
                return;
            if (kind == Kind::Mesh)
                wrote = dxfW->writeMesh(dynamic_cast<DRW_Mesh*>(entity));
            else if (kind == Kind::Helix)
                wrote = dxfW->writeHelix(dynamic_cast<DRW_Helix*>(entity));
            else if (kind == Kind::Surface)
                wrote = dxfW->writeSurface(dynamic_cast<DRW_Surface*>(entity));
            else
                wrote = dxfW->writeModelerGeometry(
                    dynamic_cast<DRW_ModelerGeometry*>(entity));
        }
        void writeObjects() override {}
        bool finalizeDxfWrite() override { return true; }
    };

    const auto populateMesh = [](DRW_Mesh& mesh) {
        mesh.vertices = {DRW_Coord{0.0, 0.0, 0.0},
                         DRW_Coord{2.0, 0.0, 0.0},
                         DRW_Coord{0.0, 3.0, 0.0}};
        mesh.faces.push_back({0, 1, 2});
    };
    const auto populateHelix = [](DRW_Helix& helix) {
        helix.degree = 1;
        helix.fitlist.push_back(std::make_shared<DRW_Coord>(
            DRW_Coord{1.0, 0.0, 0.0}));
        helix.fitlist.push_back(std::make_shared<DRW_Coord>(
            DRW_Coord{0.0, 1.0, 2.0}));
        helix.axisBasePt = DRW_Coord{0.0, 0.0, 0.0};
        helix.startPt = DRW_Coord{1.0, 0.0, 0.0};
        helix.axisVector = DRW_Coord{0.0, 0.0, 1.0};
        helix.radius = 1.0;
        helix.turns = 2.0;
        helix.turnHeight = 1.0;
    };

    for (const bool binary : {false, true}) {
        for (const bool meshCase : {true, false}) {
            dx_data data;
            dx_iface adapter;
            adapter.cData = &data;
            adapter.currentBlock = data.mBlock;
            DRW_Entity* derived = meshCase
                ? static_cast<DRW_Entity*>(new DerivedMesh())
                : static_cast<DRW_Entity*>(new DerivedHelix());
            data.mBlock->ent.push_back(derived);

            const std::string entityName = meshCase ? "MESH" : "HELIX";
            const auto path = std::filesystem::temp_directory_path()
                / (std::string("libdxfrw-")
                   + (meshCase ? "mesh" : "helix")
                   + "-runtime-subclass-"
                   + std::to_string(std::chrono::steady_clock::now()
                                        .time_since_epoch().count())
                   + (binary ? "-binary.dxf" : "-ascii.dxf"));
            if (std::filesystem::exists(path))
                return fail(entityName + " runtime output path unexpectedly exists");
            struct Cleanup {
                std::filesystem::path path;
                ~Cleanup() {
                    std::error_code ignored;
                    std::filesystem::remove(path, ignored);
                }
            } cleanup{path};

            const std::string sentinel = entityName + "_RUNTIME_DESTINATION\n";
            {
                std::ofstream existing(path, std::ios::binary);
                existing << sentinel;
                if (!existing)
                    return fail("could not create " + entityName
                                + " destination sentinel");
            }
            if (adapter.fileExport(path.string(), DRW::AC1027, binary,
                                   &data, false, true))
                return fail("derived " + entityName
                            + " runtime type was serialized as its base");
            {
                std::ifstream previous(path, std::ios::binary);
                const std::string bytes{
                    std::istreambuf_iterator<char>(previous), {}};
                if (bytes != sentinel)
                    return fail("derived " + entityName
                                + " changed the destination before refusal");
            }

            delete data.mBlock->ent.front();
            data.mBlock->ent.clear();
            if (meshCase) {
                auto* mesh = new DRW_Mesh();
                populateMesh(*mesh);
                data.mBlock->ent.push_back(mesh);
            } else {
                auto* helix = new DRW_Helix();
                populateHelix(*helix);
                data.mBlock->ent.push_back(helix);
            }

            if (!adapter.fileExport(path.string(), DRW::AC1027, binary,
                                    &data, false, true))
                return fail("exact " + entityName
                            + " runtime type did not retry successfully");
            dx_data readback;
            dx_iface reader;
            if (!reader.fileImport(path.string(), &readback, false)
                || readback.mBlock == nullptr
                || readback.mBlock->ent.size() != 1u)
                return fail("exact " + entityName + " retry did not read back");
            const DRW_Entity* actual = readback.mBlock->ent.front();
            if (meshCase) {
                const auto* mesh = dynamic_cast<const DRW_Mesh*>(actual);
                if (mesh == nullptr || typeid(*actual) != typeid(DRW_Mesh)
                    || actual->eType != DRW::MESH
                    || mesh->vertices.size() != 3u
                    || mesh->faces.size() != 1u
                    || mesh->faces.front() != std::vector<std::int32_t>{0, 1, 2})
                    return fail("exact MESH retry changed its runtime type or topology");
            } else {
                const auto* helix = dynamic_cast<const DRW_Helix*>(actual);
                if (helix == nullptr || typeid(*actual) != typeid(DRW_Helix)
                    || actual->eType != DRW::HELIX
                    || helix->fitlist.size() != 2u
                    || helix->fitlist[1]->z != 2.0
                    || helix->radius != 1.0 || helix->turns != 2.0
                    || helix->turnHeight != 1.0)
                    return fail("exact HELIX retry changed its runtime type or payload");
            }

            dx_data directData;
            DirectWriterAuthor author;
            author.cData = &directData;
            author.kind = meshCase ? DirectWriterAuthor::Kind::Mesh
                                   : DirectWriterAuthor::Kind::Helix;
            DerivedMesh derivedMesh;
            DerivedHelix derivedHelix;
            if (meshCase) {
                populateMesh(derivedMesh);
                author.entity = &derivedMesh;
            } else {
                populateHelix(derivedHelix);
                author.entity = &derivedHelix;
            }
            const auto directPath = std::filesystem::temp_directory_path()
                / (std::string("libdxfrw-")
                   + (meshCase ? "mesh" : "helix")
                   + "-direct-runtime-subclass-"
                   + std::to_string(std::chrono::steady_clock::now()
                                        .time_since_epoch().count())
                   + (binary ? "-binary.dxf" : "-ascii.dxf"));
            if (std::filesystem::exists(directPath))
                return fail("direct " + entityName
                            + " output path unexpectedly exists");
            struct DirectCleanup {
                std::filesystem::path path;
                ~DirectCleanup() {
                    std::error_code ignored;
                    std::filesystem::remove(path, ignored);
                }
            } directCleanup{directPath};
            const std::string directSentinel =
                entityName + "_DIRECT_RUNTIME_DESTINATION\n";
            {
                std::ofstream existing(directPath, std::ios::binary);
                existing << directSentinel;
                if (!existing)
                    return fail("could not create direct " + entityName
                                + " destination sentinel");
            }
            dxfRW directWriter(directPath.string().c_str());
            author.dxfW = &directWriter;
            if (directWriter.write(&author, DRW::AC1027, binary)
                || author.wrote)
                return fail("direct low-level " + entityName
                            + " writer accepted a derived runtime class");
            {
                std::ifstream previous(directPath, std::ios::binary);
                const std::string bytes{
                    std::istreambuf_iterator<char>(previous), {}};
                if (bytes != directSentinel)
                    return fail("direct low-level " + entityName
                                + " refusal changed the destination");
            }
            DRW_Mesh exactMesh;
            DRW_Helix exactHelix;
            if (meshCase) {
                populateMesh(exactMesh);
                author.entity = &exactMesh;
            } else {
                populateHelix(exactHelix);
                author.entity = &exactHelix;
            }
            author.wrote = false;
            if (!directWriter.write(&author, DRW::AC1027, binary)
                || !author.wrote)
                return fail("direct exact " + entityName
                            + " retry did not succeed");
            dx_data directReadback;
            dx_iface directReader;
            if (!directReader.fileImport(directPath.string(),
                                         &directReadback, false)
                || directReadback.mBlock == nullptr
                || directReadback.mBlock->ent.size() != 1u)
                return fail("direct exact " + entityName
                            + " retry did not read back");
            const DRW_Entity* directActual =
                directReadback.mBlock->ent.front();
            if (meshCase) {
                const auto* mesh =
                    dynamic_cast<const DRW_Mesh*>(directActual);
                if (mesh == nullptr
                    || typeid(*directActual) != typeid(DRW_Mesh)
                    || directActual->eType != DRW::MESH
                    || mesh->vertices.size() != 3u
                    || mesh->faces.size() != 1u
                    || mesh->faces.front()
                        != std::vector<std::int32_t>{0, 1, 2})
                    return fail("direct MESH retry changed its runtime type or topology");
            } else {
                const auto* helix =
                    dynamic_cast<const DRW_Helix*>(directActual);
                if (helix == nullptr
                    || typeid(*directActual) != typeid(DRW_Helix)
                    || directActual->eType != DRW::HELIX
                    || helix->fitlist.size() != 2u
                    || helix->fitlist[1]->z != 2.0
                    || helix->radius != 1.0 || helix->turns != 2.0
                    || helix->turnHeight != 1.0)
                    return fail("direct HELIX retry changed its runtime type or payload");
            }
        }
    }

    const auto verifyDirectSubclassRefusalAndRetry = [](
            bool binary, const std::string& entityName,
            DirectWriterAuthor::Kind kind, DRW_Entity& derived,
            DRW_Entity& exact, const auto& verifyReadback) {
        dx_data data;
        DirectWriterAuthor author;
        author.cData = &data;
        author.kind = kind;
        author.entity = &derived;
        const auto path = std::filesystem::temp_directory_path()
            / ("libdxfrw-" + entityName
               + "-direct-subclass-"
               + std::to_string(std::chrono::steady_clock::now()
                                    .time_since_epoch().count())
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        if (std::filesystem::exists(path))
            return fail("direct " + entityName
                        + " output path unexpectedly exists");
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{path};
        const std::string sentinel =
            entityName + "_DIRECT_SUBCLASS_DESTINATION\n";
        {
            std::ofstream existing(path, std::ios::binary);
            existing << sentinel;
            if (!existing)
                return fail("could not create direct " + entityName
                            + " destination sentinel");
        }
        dxfRW writer(path.string().c_str());
        author.dxfW = &writer;
        if (writer.write(&author, DRW::AC1027, binary) || author.wrote)
            return fail("direct low-level " + entityName
                        + " writer accepted a derived runtime class");
        {
            std::ifstream previous(path, std::ios::binary);
            const std::string bytes{
                std::istreambuf_iterator<char>(previous), {}};
            if (bytes != sentinel)
                return fail("direct low-level " + entityName
                            + " refusal changed the destination");
        }
        author.entity = &exact;
        author.wrote = false;
        if (!writer.write(&author, DRW::AC1027, binary) || !author.wrote)
            return fail("direct exact " + entityName
                        + " retry did not succeed");
        dx_data readback;
        dx_iface reader;
        if (!reader.fileImport(path.string(), &readback, false)
            || readback.mBlock == nullptr
            || readback.mBlock->ent.size() != 1u
            || !verifyReadback(readback.mBlock->ent.front()))
            return fail("direct exact " + entityName
                        + " retry did not preserve typed readback");
        return true;
    };

    for (const bool binary : {false, true}) {
        DerivedPlaneSurface derivedSurface;
        DRW_PlaneSurface exactSurface;
        if (!verifyDirectSubclassRefusalAndRetry(
                binary, "plane-surface", DirectWriterAuthor::Kind::Surface,
                derivedSurface, exactSurface,
                [](const DRW_Entity* entity) {
                    return entity != nullptr
                        && entity->eType == DRW::PLANESURFACE
                        && typeid(*entity) == typeid(DRW_PlaneSurface);
                }))
            return false;

        DerivedModeler derivedModeler;
        DRW_ModelerGeometry exactModeler(DRW::E3DSOLID);
        if (!verifyDirectSubclassRefusalAndRetry(
                binary, "modeler", DirectWriterAuthor::Kind::Modeler,
                derivedModeler, exactModeler,
                [](const DRW_Entity* entity) {
                    return entity != nullptr
                        && entity->eType == DRW::E3DSOLID
                        && typeid(*entity) == typeid(DRW_ModelerGeometry);
                }))
            return false;
    }
    return true;
}
}
