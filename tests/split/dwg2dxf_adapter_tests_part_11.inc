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
bool standardDwgSourceTextObservations() {
    using Access = DxIfaceStandardDwgCaptureTestAccess;
    using Issue = DRW::DxfTextIssue;
    const auto replacement = DRW::dxfTextIssueMask(Issue::MalformedUtf16)
        | DRW::dxfTextIssueMask(Issue::ReplacedSource);
    const auto discarded = DRW::dxfTextIssueMask(Issue::UndefinedByteSequence)
        | DRW::dxfTextIssueMask(Issue::DiscardedSource);
    struct Cell {
        DRW::Version version;
        const char* page;
        std::uint16_t pageId;
        std::string bytes, expected;
        std::uint32_t issues;
        std::uint8_t applicationPage{0u};
    };
    const Cell cells[] = {
        {DRW::AC1018, "ANSI_1252", 30u, "L\x81R", "LR", discarded},
        {DRW::AC1018, "ANSI_1252", 30u, "LR", "LR", 0u},
        {DRW::AC1018, "ANSI_936", 31u, "L\x81", "L?", DRW::dxfTextIssueMask(Issue::UndefinedByteSequence) | DRW::dxfTextIssueMask(Issue::ReplacedSource)},
        {DRW::AC1018, "ANSI_936", 31u, "L?", "L?", 0u},
        {DRW::AC1021, "ANSI_1252", 30u, std::string("\0\xD8", 2), "\xEF\xBF\xBD", replacement},
        {DRW::AC1021, "ANSI_1252", 30u, std::string("\0\xDC", 2), "\xEF\xBF\xBD", replacement},
        {DRW::AC1021, "ANSI_1252", 30u, std::string("\xFD\xFF", 2), "\xEF\xBF\xBD", 0u},
        {DRW::AC1021, "ANSI_1252", 30u, std::string("\x3D\xD8\0\xDE", 4), "\xF0\x9F\x98\x80", 0u},
        {DRW::AC1018, "ANSI_1252", 30u, "\xD6\xD0", "\xE4\xB8\xAD", 0u, 39u},
        {DRW::AC1018, "ANSI_936", 39u, "\xE9", "\xC3\xA9", 0u, 30u},
        {DRW::AC1018, "ANSI_1252", 30u, "plain", "plain", DRW::dxfTextIssueMask(Issue::CompatibilityCodePage), 31u},
        {DRW::AC1018, "ANSI_1252", 30u, "", "", DRW::dxfTextIssueMask(Issue::CompatibilityCodePage), 31u},
        {DRW::AC1018, "ANSI_1252", 30u, "\xD6\xD0", "\xE4\xB8\xAD", DRW::dxfTextIssueMask(Issue::CompatibilityCodePage), 31u},
        {DRW::AC1018, "ANSI_1252", 30u, "plain", "plain", DRW::dxfTextIssueMask(Issue::UnknownCodePage), 255u},
        {DRW::AC1018, "ANSI_1252", 30u, "", "", DRW::dxfTextIssueMask(Issue::UnknownCodePage), 255u},
        {DRW::AC1018, "ANSI_1252", 30u, "\xE9", "\xC3\xA9", DRW::dxfTextIssueMask(Issue::UnknownCodePage), 255u},
        {DRW::AC1018, "ANSI_1252", 30u, std::string("A\0", 2), "A", DRW::dxfTextIssueMask(Issue::DiscardedSource)},
        {DRW::AC1018, "ANSI_1252", 30u, std::string("A\0\0", 3), "A", DRW::dxfTextIssueMask(Issue::DiscardedSource), 30u},
        {DRW::AC1018, "ANSI_1252", 30u, "A", "A", 0u, 30u},
        {DRW::AC1021, "ANSI_1252", 30u, std::string("A\0\0\0", 4), "A", DRW::dxfTextIssueMask(Issue::DiscardedSource)}
    };
    unsigned count = 0u;
    for (const auto& cell : cells) {
        dx_data data;
        dx_iface iface;
        iface.cData = &data;
        data.sourceFormat = dx_source_format::DWG;
        data.sourceVersion = cell.version;
        data.importGeneration = 1u;
        data.dwgReadOutcome.attempted = true;
        data.dwgReadOutcome.sourceVersion = cell.version;
        data.dwgReadOutcome.sourceCodePageId = cell.pageId;
        data.dwgReadOutcome.sourceCodePageFieldPresent = true;
        data.dwgReadOutcome.sourceCodePageRecognized = true;
        const auto textBytes = [&](std::string_view text) {
            std::string result;
            for (const char value : text) {
                result.push_back(value);
                if (cell.version > DRW::AC1018) result.push_back('\0');
            }
            return result;
        };
        // Each source ends with a clean field, then a separate adjacent clean
        // frame reuses the decoder profile. Neither may hide/carry earlier loss.
        for (unsigned recordIndex = 0u; recordIndex < 2u; ++recordIndex) {
            dwgBufferW payload;
            const auto writeText = [&](int code, std::string_view bytes, std::uint8_t applicationPage = 0u) {
                payload.putRawShort16(static_cast<std::uint16_t>(code));
                payload.putRawShort16(static_cast<std::uint16_t>(cell.version > DRW::AC1018 ? bytes.size() / 2u : bytes.size()));
                if (cell.version <= DRW::AC1018) payload.putRawChar8(applicationPage);
                payload.putBytes(reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size());
            };
            writeText(1, recordIndex == 0u ? cell.bytes : textBytes("next"), recordIndex == 0u ? cell.applicationPage : 0u);
            writeText(2, textBytes("clean"));
            const auto handle = 0xA620u + recordIndex;
            const auto bytes = xrecord_test::frameWithData(cell.version, payload.data(), {}, handle);
            DRW_TextCodec codec;
            codec.setVersion(cell.version, false);
            codec.setByteCodePage(cell.page);
            if (cell.version <= DRW::AC1018) codec.setCodePage(cell.page, false);
            dwgBuffer body(bytes.data(), bytes.size(), &codec);
            xrecord_test::CodecProbe parsed;
            if (!parsed.parseDwg(cell.version, &body) || !body.isGood()
                || parsed.m_dataEntries.size() != 2u
                || !parsed.m_dataEntries[0].content.s || !parsed.m_dataEntries[1].content.s
                || *parsed.m_dataEntries[0].content.s != (recordIndex == 0u ? cell.expected : "next")
                || *parsed.m_dataEntries[1].content.s != "clean"
                || codec.lastDecodeObservation().issues != 0u
                || codec.accumulatedDecodeIssues() != (recordIndex == 0u ? cell.issues : 0u))
                return fail("source text control lost tolerant output or issue accumulation: " + std::to_string(count));
            DRW_UnsupportedObject raw;
            raw.m_objectType = 79;
            raw.m_version = cell.version;
            raw.m_handle = handle;
            raw.m_objectOffset = 100u + recordIndex;
            raw.m_objectSize = static_cast<std::uint32_t>(bytes.size());
            raw.m_rawBytes = bytes;
            if (cell.version > DRW::AC1018) {
                raw.setCommonLinkEvidence(DRW_DwgCommonLinkEvidence::Validated);
                raw.m_parentHandle = parsed.parentHandle;
                raw.m_xDictFlag = parsed.extensionDictionaryFlag();
            }
            DRW_DwgFramePublication publication;
            publication.m_version = cell.version;
            publication.m_handle = handle;
            publication.m_sourceOffset = raw.m_objectOffset;
            publication.m_sourceMapOrdinal = 7u + recordIndex;
            publication.m_sourceOffsetSpace = DRW_DwgFrameOffsetSpace::DecodedBuffer;
            publication.m_hasSourceLocation = true;
            publication.m_encodedType = publication.m_resolvedType = 79;
            publication.setCommonLinkEvidence(raw.m_commonLinkEvidence);
            publication.m_parentHandle = raw.m_parentHandle;
            publication.m_xDictFlag = parsed.extensionDictionaryFlag();
            publication.m_carrier = DRW_DwgFramePublication::Carrier::TypedAndRaw;
            iface.addXRecord(parsed);
            iface.addUnsupportedObject(raw);
            iface.addDwgFramePublication(publication);
        }
        Access::finish(iface, true);
        Access::validate(iface);
        const auto verify = [&]() {
            return !data.hasStandardDwgObjectCaptureFailure() && !data.hasStandardDwgObjectPayloadFailure()
                && Access::payloadMatched(data, 1u, 0xA620u, false)
                && Access::payloadMatched(data, 1u, 0xA621u, false)
                && Access::textObservation(data, 0xA620u, cell.issues)
                && Access::textObservation(data, 0xA621u, 0u)
                && data.dwgReadOutcome.opaqueFramesRetainedByAdapter == 0u;
        };
        if (!verify()) return fail("raw/typed equality promoted known text loss or contaminated a neighboring frame: " + std::to_string(count));
        const auto retainedBytes = Access::bytes(data);
        const auto retainedItems = Access::entries(data);
        Access::validate(iface);
        if (!verify() || Access::bytes(data) != retainedBytes || Access::entries(data) != retainedItems)
            return fail("text evidence revalidation changed or double-charged a frozen source snapshot");
        ++count;
    }
    std::cout << "DWG source-text observation cells=" << count << " frames=" << count * 2u << '\n';
    return true;
}

bool standardDwgAppIdDependencies() {
    using Access = DxIfaceStandardDwgCaptureTestAccess;
    using Issue = DRW::DxfTextIssue;
    const auto unbound = DRW::dxfTextIssueMask(Issue::UnsupportedEncodingProfile);
    unsigned cells = 0u, edits = 0u;
    std::size_t sourceBytes = 0u;
    for (const auto version : {DRW::AC1018, DRW::AC1021}) for (unsigned mode = 0u; mode < 11u; ++mode) {
        const bool modern = version > DRW::AC1018;
        dx_data data; dx_iface iface; iface.cData = &data;
        data.sourceFormat = dx_source_format::DWG;
        data.sourceVersion = version; data.importGeneration = 1u;
        data.dwgReadOutcome.attempted = true;
        data.dwgReadOutcome.sourceVersion = version;
        data.dwgReadOutcome.sourceCodePageId = mode == 6u ? 31u : 30u;
        data.dwgReadOutcome.sourceCodePageFieldPresent = true;
        data.dwgReadOutcome.sourceCodePageRecognized = true;
        const auto rawName = mode == 1u ? modern
            ? appid_test::unicodeBytes("A") + std::string("\0\xD8", 2) + appid_test::unicodeBytes("B")
            : "A\x81" "B" : modern ? appid_test::unicodeBytes(mode == 10u ? "ABCD" : "APP") : "APP";
        DRW_AppId app;
        const auto nameVersion = mode == 5u ? DRW::AC1015 : version;
        const auto nameBytes = mode == 5u ? "APP" : rawName;
        const char* page = mode == 7u ? "NOT_A_DWG_PAGE" : mode == 8u ? "LATIN1"
            : mode == 4u || mode == 6u ? "ANSI_936" : "ANSI_1252";
        if (!appid_test::parse(nameVersion, nameBytes, page, app, 0x123u, mode == 9u ? 68u : 67u, mode == 10u))
            return fail("literal dependency APPID did not parse");
        if (mode == 2u) { DRW_AppId authored; authored.handle = app.handle; authored.name = app.name; app = authored; }
        if (mode != 3u) iface.addAppId(app);
        if (mode == 0u && !modern) sourceBytes = Access::bytes(data);
        std::uint32_t expectedIssues = mode == 1u
            ? modern ? DRW::dxfTextIssueMask(Issue::MalformedUtf16) | DRW::dxfTextIssueMask(Issue::ReplacedSource)
                     : DRW::dxfTextIssueMask(Issue::UndefinedByteSequence) | DRW::dxfTextIssueMask(Issue::DiscardedSource)
            : mode == 2u || mode == 3u || mode == 5u || mode == 9u
                || (mode == 4u && !modern) || (mode == 10u && modern) ? unbound
            : (mode == 6u || mode == 8u) && !modern ? DRW::dxfTextIssueMask(Issue::CompatibilityCodePage)
            : mode == 7u && !modern ? DRW::dxfTextIssueMask(Issue::UnknownCodePage) : 0u;
        std::vector<std::uint8_t> eed = modern
            ? std::vector<std::uint8_t>{0u, 3u, 0u, 'e', 0u, 'e', 0u, 'd', 0u}
            : std::vector<std::uint8_t>{0u, 3u, 0u, 30u, 'e', 'e', 'd'};
        const auto bytes = xrecord_test::frame(version, false, 500u, false, eed);
        DRW_TextCodec codec; codec.setVersion(version, false);
        codec.setByteCodePage("ANSI_1252");
        dwgBuffer body(bytes.data(), bytes.size(), &codec);
        xrecord_test::CodecProbe parsed;
        if (!parsed.parseDwg(version, &body) || parsed.extData.size() != 2u)
            return fail("APPID-dependent common EED control did not parse");
        parsed.extData[0]->addString(1001, mode == 3u ? "ACAD_123" : app.name);
        parsed.pendingAppIdResolutions.clear();
        iface.addXRecord(parsed);
        DRW_UnsupportedObject raw;
        raw.m_objectType = 79; raw.m_version = version; raw.m_handle = parsed.handle;
        raw.m_objectOffset = 100u; raw.m_objectSize = static_cast<std::uint32_t>(bytes.size());
        raw.m_rawBytes = bytes;
        if (modern) {
            raw.setCommonLinkEvidence(DRW_DwgCommonLinkEvidence::Validated);
            raw.m_parentHandle = parsed.parentHandle; raw.m_xDictFlag = parsed.extensionDictionaryFlag();
        }
        iface.addUnsupportedObject(raw);
        DRW_DwgFramePublication publication;
        publication.m_version = version; publication.m_handle = parsed.handle;
        publication.m_sourceOffset = 100u; publication.m_sourceMapOrdinal = 7u;
        publication.m_sourceOffsetSpace = DRW_DwgFrameOffsetSpace::DecodedBuffer;
        publication.m_hasSourceLocation = true;
        publication.m_encodedType = publication.m_resolvedType = 79;
        publication.setCommonLinkEvidence(raw.m_commonLinkEvidence);
        publication.m_parentHandle = raw.m_parentHandle; publication.m_xDictFlag = parsed.extensionDictionaryFlag();
        publication.m_carrier = DRW_DwgFramePublication::Carrier::TypedAndRaw;
        iface.addDwgFramePublication(publication);
        Access::finish(iface, true); Access::validate(iface);
        if (data.hasStandardDwgObjectCaptureFailure() || data.hasStandardDwgObjectPayloadFailure()
            || !Access::textObservation(data, parsed.handle, expectedIssues) || !Access::unchanged(iface))
            return fail("APPID source profile/loss was laundered or tolerant dependency correlation failed: "
                + std::to_string(cells));
        const auto retained = Access::bytes(data), items = Access::entries(data);
        Access::validate(iface);
        if (!Access::textObservation(data, parsed.handle, expectedIssues)
            || Access::bytes(data) != retained || Access::entries(data) != items)
            return fail("APPID dependency revalidation refreshed or double-charged source evidence");
        if (mode != 3u) {
            const auto original = data.appIds.front();
            data.appIds.front().name += "EDIT";
            if (Access::unchanged(iface)) return fail("APPID-only name edit reused source correspondence");
            data.appIds.front() = original;
            data.appIds.push_back(original);
            if (Access::unchanged(iface)) return fail("duplicate APPID dependency was guessed");
            data.appIds.clear();
            if (Access::unchanged(iface)) return fail("removed APPID dependency retained evidence");
            data.appIds.push_back(original);
            if (!Access::unchanged(iface)) return fail("restoring APPID values/proof could not recover same-adapter admission");
            edits += 3u;
            if (mode != 2u) {
                DRW_AppId authored; authored.handle = original.handle; authored.name = original.name;
                data.appIds.front() = authored;
                if (Access::unchanged(iface)) return fail("equal authored name replaced the actual source field/profile");
                data.appIds.front() = original;
                if (!Access::unchanged(iface)) return fail("source-proof restoration poisoned the import receipt");
                ++edits;
            }
            if (mode == 1u) {
                DRW_AppId replacement;
                const auto replacementName = modern ? appid_test::unicodeBytes("A")
                    + std::string("\0\xDC", 2) + appid_test::unicodeBytes("B") : "A\x81\x81" "B";
                if (!appid_test::parse(version, replacementName, "ANSI_1252", replacement)
                    || replacement.name != original.name
                    || replacement.dwgNameDecodeIssues() != original.dwgNameDecodeIssues())
                    return fail("equal-output/equal-issue APPID raw-source control was not constructed");
                data.appIds.front() = replacement;
                if (Access::unchanged(iface)) return fail("different raw APPID field with equal values/issues refreshed provenance");
                data.appIds.front() = original;
                if (!Access::unchanged(iface)) return fail("original raw-field identity could not be restored");
                ++edits;
            }
        } else {
            // A late callback may add editable state, never source evidence
            // for an import generation already closed by finish().
            DRW_AppId late; late.handle = 0x123u; late.name = "ACAD_123";
            iface.addAppId(late);
            if (Access::appIdSources(data) != 0u || !Access::unchanged(iface)
                || !Access::textObservation(data, parsed.handle, unbound))
                return fail("late APPID callback refreshed a synthetic source dependency");
        }
        if (mode == 0u) {
            DRW_AppId second;
            if (!appid_test::parse(version, modern ? appid_test::unicodeBytes("SECOND") : "SECOND",
                                  "ANSI_1252", second)) return false;
            data.importGeneration = 2u;
            iface.addAppId(second);
            auto nextRecord = parsed;
            nextRecord.extData[0]->addString(1001, "SECOND");
            iface.addXRecord(nextRecord);
            iface.addUnsupportedObject(raw);
            iface.addDwgFramePublication(publication);
            Access::finish(iface, true);
            Access::validate(iface, 1u, 1u);
            if (data.hasStandardDwgObjectCaptureFailure() || data.hasStandardDwgObjectPayloadFailure()
                || Access::appIdSources(data) != 2u || !Access::textObservation(data, parsed.handle, 0u)
                || Access::unchanged(iface))
                return fail("reused APPID handles escaped their import namespace or got guessed output aliases");
        }
        ++cells;
    }
    if (sourceBytes == 0u) return fail("APPID source snapshot was not charged");
    for (const bool below : {false, true}) {
        dx_data data; dx_iface iface; iface.cData = &data;
        data.sourceFormat = dx_source_format::DWG; data.importGeneration = 1u;
        DRW_AppId app;
        if (!appid_test::parse(DRW::AC1018, "APP", "ANSI_1252", app)) return false;
        Access::seedBytes(data, dx_iface::StandardDwgObjectCaptureMaxRetainedBytes - sourceBytes + (below ? 1u : 0u));
        iface.addAppId(app);
        if (data.hasStandardDwgObjectCaptureFailure() != below || Access::appIdSources(data) != (below ? 0u : 1u))
            return fail("APPID snapshot aggregate exact/one-below bound failed");
    }
    // Source handles share one namespace across table and object carriers.
    for (const bool tableFirst : {false, true}) {
        dx_data data; dx_iface iface; iface.cData = &data;
        data.sourceFormat = dx_source_format::DWG; data.importGeneration = 1u;
        data.dwgReadOutcome.attempted = true;
        DRW_AppId app;
        if (!appid_test::parse(DRW::AC1018, "APP", "ANSI_1252", app, 0xA620u)) return false;
        DRW_UnsupportedObject raw;
        raw.m_objectType = 79; raw.m_version = DRW::AC1018; raw.m_handle = 0xA620u;
        raw.m_objectOffset = 100u; raw.m_rawBytes = xrecord_test::frame(DRW::AC1018, false);
        raw.m_objectSize = static_cast<std::uint32_t>(raw.m_rawBytes.size());
        if (tableFirst) { iface.addAppId(app); iface.addUnsupportedObject(raw); }
        else { iface.addUnsupportedObject(raw); iface.addAppId(app); }
        if (!data.hasStandardDwgObjectCaptureFailure() || Access::frames(data) != (tableFirst ? 0u : 1u)
            || Access::appIdSources(data) != (tableFirst ? 1u : 0u))
            return fail("same-generation APPID/object handle collision was guessed or double-published");
    }
    std::cout << "APPID dependency cells=" << cells << " edit/restoration controls=" << edits
              << " budget controls=2 cross-type collisions=2 snapshot bytes=" << sourceBytes << '\n';
    return true;
}

bool standardDwgLayerDependencies() {
    using Access = DxIfaceStandardDwgCaptureTestAccess;
    using Issue = DRW::DxfTextIssue;
    const auto unbound = DRW::dxfTextIssueMask(Issue::UnsupportedEncodingProfile);
    unsigned cells = 0u, edits = 0u;
    std::size_t sourceBytes = 0u;
    for (const auto version : {DRW::AC1018, DRW::AC1021}) for (unsigned mode = 0u; mode < 12u; ++mode) {
        const bool modern = version > DRW::AC1018;
        dx_data data; dx_iface iface; iface.cData = &data;
        data.sourceFormat = dx_source_format::DWG; data.sourceVersion = version; data.importGeneration = 1u;
        data.dwgReadOutcome.attempted = true; data.dwgReadOutcome.sourceVersion = version;
        data.dwgReadOutcome.sourceCodePageId = mode == 11u ? 31u : 30u;
        data.dwgReadOutcome.sourceCodePageFieldPresent = data.dwgReadOutcome.sourceCodePageRecognized = true;
        DRW_AppId app;
        if (!appid_test::parse(version, modern ? appid_test::unicodeBytes("APP") : "APP",
                              mode == 11u ? "ANSI_936" : "ANSI_1252", app)) return false;
        iface.addAppId(app);
        DRW_Layer layer;
        const auto nameVersion = mode == 5u ? DRW::AC1015 : version;
        const auto rawName = mode == 5u ? std::string("AB") : mode == 1u
            ? modern ? appid_test::unicodeBytes("A") + std::string("\0\xD8", 2) + appid_test::unicodeBytes("B") : std::string("A\x81" "B")
            : modern ? appid_test::unicodeBytes(mode == 7u ? "ABCD" : "AB") : std::string("AB");
        const auto* page = mode == 4u || mode == 11u ? "ANSI_936" : mode == 6u ? "NOT_A_PAGE" : "ANSI_1252";
        if (!layer_test::parse(nameVersion, rawName, page, layer, 0x234u, mode == 10u ? 52u : 51u, mode == 7u)) return false;
        if (mode == 2u) { DRW_Layer authored; authored.handle = layer.handle; authored.name = layer.name; layer = authored; }
        const auto before = Access::bytes(data);
        if (mode != 3u) iface.addLayer(layer);
        if (mode == 0u && !modern) sourceBytes = Access::bytes(data) - before;
        const std::uint64_t reference = mode == 8u ? 0x100000234ULL : mode == 9u ? 0u : 0x234u;
        dwgBufferW eed; eed.putRawChar8(3u); eed.putRawLong64(reference);
        const auto bytes = xrecord_test::frame(version, false, 500u, false, eed.data());
        DRW_TextCodec codec; codec.setVersion(version, false); codec.setByteCodePage("ANSI_1252");
        dwgBuffer body(bytes.data(), bytes.size(), &codec);
        xrecord_test::CodecProbe parsed;
        if (!parsed.parseDwg(version, &body) || parsed.extData.size() != 2u) return false;
        parsed.extData[0]->addString(1001, "APP");
        if (mode != 3u && mode != 8u && mode != 9u) parsed.extData[1]->setLayerRefName(layer.name);
        parsed.pendingAppIdResolutions.clear(); parsed.pendingLayerRefResolutions.clear();
        iface.addXRecord(parsed);
        DRW_UnsupportedObject raw; raw.m_objectType = 79; raw.m_version = version; raw.m_handle = parsed.handle;
        raw.m_objectOffset = 100u; raw.m_objectSize = static_cast<std::uint32_t>(bytes.size()); raw.m_rawBytes = bytes;
        if (modern) { raw.setCommonLinkEvidence(DRW_DwgCommonLinkEvidence::Validated); raw.m_parentHandle = parsed.parentHandle; raw.m_xDictFlag = parsed.extensionDictionaryFlag(); }
        iface.addUnsupportedObject(raw);
        DRW_DwgFramePublication publication; publication.m_version = version; publication.m_handle = parsed.handle;
        publication.m_sourceOffset = 100u; publication.m_sourceMapOrdinal = 7u;
        publication.m_sourceOffsetSpace = DRW_DwgFrameOffsetSpace::DecodedBuffer; publication.m_hasSourceLocation = true;
        publication.m_encodedType = publication.m_resolvedType = 79;
        publication.setCommonLinkEvidence(raw.m_commonLinkEvidence); publication.m_parentHandle = raw.m_parentHandle;
        publication.m_xDictFlag = parsed.extensionDictionaryFlag(); publication.m_carrier = DRW_DwgFramePublication::Carrier::TypedAndRaw;
        iface.addDwgFramePublication(publication);
        const auto expected = mode == 1u ? modern
            ? DRW::dxfTextIssueMask(Issue::MalformedUtf16) | DRW::dxfTextIssueMask(Issue::ReplacedSource)
            : DRW::dxfTextIssueMask(Issue::UndefinedByteSequence) | DRW::dxfTextIssueMask(Issue::DiscardedSource)
            : mode == 2u || mode == 3u || mode == 5u || mode == 8u || mode == 9u || mode == 10u
                || (mode == 4u && !modern) || (mode == 7u && modern) ? unbound
            : mode == 6u && !modern ? DRW::dxfTextIssueMask(Issue::UnknownCodePage)
            : mode == 11u && !modern ? DRW::dxfTextIssueMask(Issue::CompatibilityCodePage) : 0u;
        Access::finish(iface, true); Access::validate(iface);
        if (data.hasStandardDwgObjectCaptureFailure() || data.hasStandardDwgObjectPayloadFailure()
            || !Access::textObservation(data, parsed.handle, expected) || !Access::unchanged(iface)
            || data.xRecords.front().extData[1]->rawDwgLayerReference() != reference)
            return fail("layer dependency lost profile/raw identity or qualified missing/wide source: " + std::to_string(cells));
        const auto retained = Access::bytes(data), items = Access::entries(data);
        Access::validate(iface);
        if (Access::bytes(data) != retained || Access::entries(data) != items || !Access::textObservation(data, parsed.handle, expected))
            return fail("layer revalidation refreshed or double-charged immutable name evidence");
        if (mode != 3u && mode != 8u && mode != 9u) {
            const auto original = data.layers.front();
            data.layers.front().name += "EDIT";
            if (Access::unchanged(iface)) return fail("layer-only name edit reused source evidence");
            data.layers.front() = original; data.layers.push_back(original);
            if (Access::unchanged(iface)) return fail("duplicate layer reference was guessed");
            data.layers.clear();
            if (Access::unchanged(iface)) return fail("removed layer retained source-name evidence");
            data.layers.push_back(original);
            if (!Access::unchanged(iface)) return fail("restored layer failed corrected admission");
            edits += 3u;
            if (mode != 2u) {
                DRW_Layer replacement; replacement.handle = original.handle; replacement.name = original.name;
                data.layers.front() = replacement;
                if (Access::unchanged(iface)) return fail("authored layer name replaced an actual source field");
                data.layers.front() = original;
                if (!Access::unchanged(iface)) return fail("restored layer proof poisoned import state");
                ++edits;
            }
            data.layers.front().color = 5;
            if (!Access::unchanged(iface)) return fail("name evidence incorrectly claimed complete layer-color semantics");
            data.layers.front() = original;
            if (mode == 0u) {
                DRW_Layer next;
                if (!layer_test::parse(version, modern ? appid_test::unicodeBytes("SECOND") : "SECOND", "ANSI_1252", next)) return false;
                data.importGeneration = 2u;
                iface.addAppId(app); iface.addLayer(next);
                auto nextRecord = parsed; nextRecord.extData[1]->setLayerRefName("SECOND");
                iface.addXRecord(nextRecord); iface.addUnsupportedObject(raw); iface.addDwgFramePublication(publication);
                Access::finish(iface, true); Access::validate(iface, 1u, 1u, 1u);
                if (data.hasStandardDwgObjectCaptureFailure() || data.hasStandardDwgObjectPayloadFailure()
                    || Access::layerSources(data) != 2u || !Access::textObservation(data, parsed.handle, 0u) || Access::unchanged(iface))
                    return fail("reused layer handles escaped their source namespace");
            }
        } else if (mode == 3u) {
            iface.addLayer(layer);
            if (Access::layerSources(data) != 0u || !Access::textObservation(data, parsed.handle, unbound))
                return fail("late layer callback supplied source evidence to a closed generation");
        } else if (mode == 8u) {
            data.layers.front().name = "LOW_WORD_ALIAS";
            if (!Access::unchanged(iface)) return fail("wide raw layer reference bound a truncated low-word alias");
        }
        ++cells;
    }
    for (const bool below : {false, true}) {
        dx_data data; dx_iface iface; iface.cData = &data;
        data.sourceFormat = dx_source_format::DWG; data.importGeneration = 1u;
        DRW_Layer layer; if (!layer_test::parse(DRW::AC1018, "AB", "ANSI_1252", layer)) return false;
        Access::seedBytes(data, dx_iface::StandardDwgObjectCaptureMaxRetainedBytes - sourceBytes + (below ? 1u : 0u));
        iface.addLayer(layer);
        if (data.hasStandardDwgObjectCaptureFailure() != below || Access::layerSources(data) != (below ? 0u : 1u)) return fail("layer snapshot exact/one-below bound failed");
    }
    for (const bool objectCollision : {false, true}) for (const bool layerFirst : {false, true}) {
        dx_data data; dx_iface iface; iface.cData = &data;
        data.sourceFormat = dx_source_format::DWG; data.importGeneration = 1u;
        data.dwgReadOutcome.attempted = true;
        DRW_Layer layer;
        if (!layer_test::parse(DRW::AC1018, "AB", "ANSI_1252", layer, objectCollision ? 0xA620u : 0x123u)) return false;
        const auto other = [&]() {
            if (objectCollision) {
                DRW_UnsupportedObject raw; raw.m_objectType = 79; raw.m_version = DRW::AC1018;
                raw.m_handle = 0xA620u; raw.m_objectOffset = 100u;
                raw.m_rawBytes = xrecord_test::frame(DRW::AC1018, false);
                raw.m_objectSize = static_cast<std::uint32_t>(raw.m_rawBytes.size());
                iface.addUnsupportedObject(raw);
            } else {
                DRW_AppId app; if (!appid_test::parse(DRW::AC1018, "APP", "ANSI_1252", app)) return false;
                iface.addAppId(app);
            }
            return true;
        };
        if (layerFirst) { iface.addLayer(layer); if (!other()) return false; }
        else { if (!other()) return false; iface.addLayer(layer); }
        if (!data.hasStandardDwgObjectCaptureFailure() || Access::layerSources(data) != (layerFirst ? 1u : 0u)
            || Access::frames(data) + Access::appIdSources(data) != (layerFirst ? 0u : 1u))
            return fail("LAYER source handle collided with another source family without refusing capture");
    }
    std::cout << "LAYER dependency cells=" << cells << " edit/restoration controls=" << edits
              << " reused generations=2 budget controls=2 cross-family collisions=4 snapshot bytes=" << sourceBytes << '\n';
    return true;
}

bool standardDwgSourceEedTextObservations() {
    using Access = DxIfaceStandardDwgCaptureTestAccess;
    using Issue = DRW::DxfTextIssue;
    const auto discarded = DRW::dxfTextIssueMask(Issue::UndefinedByteSequence) | DRW::dxfTextIssueMask(Issue::DiscardedSource);
    const auto replaced = DRW::dxfTextIssueMask(Issue::UndefinedByteSequence) | DRW::dxfTextIssueMask(Issue::ReplacedSource);
    const auto unknown = DRW::dxfTextIssueMask(Issue::UnknownCodePage);
    const auto alias = DRW::dxfTextIssueMask(Issue::CompatibilityCodePage);
    struct Cell {
        DRW::Version version;
        std::uint16_t page;
        std::string raw, text;
        std::uint32_t issues;
        bool valid{true};
    };
    const Cell cells[] = {
        {DRW::AC1018, 30u, "L\x81R", "LR", discarded}, {DRW::AC1018, 30u, "LR", "LR", 0u},
        {DRW::AC1018, 39u, "L\x81", "L?", replaced}, {DRW::AC1018, 39u, "L?", "L?", 0u},
        {DRW::AC1018, 999u, "\xE9", "\xC3\xA9", unknown},
        {DRW::AC1018, 30u, "\xE9", "\xC3\xA9", 0u},
        {DRW::AC1018, 31u, "\xD6\xD0", "\xE4\xB8\xAD", alias},
        {DRW::AC1018, 39u, "\xD6\xD0", "\xE4\xB8\xAD", 0u},
        {DRW::AC1018, 0u, "plain", "plain", unknown}, {DRW::AC1018, 255u, "", "", unknown},
        {DRW::AC1018, 30u, "", "", 0u},
        {DRW::AC1021, 0u, std::string("\xFD\xFF", 2), "\xEF\xBF\xBD", 0u},
        {DRW::AC1021, 0u, std::string("\x3D\xD8\0\xDE", 4), "\xF0\x9F\x98\x80", 0u},
        {DRW::AC1021, 0u, std::string(2u, '\0'), std::string(1u, '\0'), 0u},
        {DRW::AC1021, 0u, std::string("\0\xD8", 2), "", 0u, false},
        {DRW::AC1021, 0u, std::string("\0\xDC", 2), "", 0u, false}
    };
    unsigned count = 0u, frames = 0u, rejected = 0u, profileRewrites = 0u;
    for (const auto& cell : cells) {
        dx_data data;
        dx_iface iface;
        iface.cData = &data;
        data.sourceFormat = dx_source_format::DWG;
        data.sourceVersion = cell.version;
        data.importGeneration = 1u;
        data.dwgReadOutcome.attempted = true;
        data.dwgReadOutcome.sourceVersion = cell.version;
        data.dwgReadOutcome.sourceCodePageId = 30u;
        data.dwgReadOutcome.sourceCodePageFieldPresent = true;
        data.dwgReadOutcome.sourceCodePageRecognized = true;
        DRW_AppId app;
        if (!appid_test::parse(cell.version, cell.version > DRW::AC1018
                ? appid_test::unicodeBytes("SOURCE_EED_APP") : "SOURCE_EED_APP", "ANSI_1252", app))
            return fail("source EED APPID name control did not parse");
        iface.addAppId(app);
        for (unsigned recordIndex = 0u; recordIndex < 2u; ++recordIndex) {
            std::string clean;
            for (const char byte : std::string("next")) {
                clean.push_back(byte);
                if (cell.version > DRW::AC1018) clean.push_back('\0');
            }
            const auto& rawText = recordIndex == 0u ? cell.raw : clean;
            dwgBufferW eed;
            eed.putRawChar8(0u);
            if (cell.version > DRW::AC1018) eed.putRawShort16(static_cast<std::uint16_t>(rawText.size() / 2u));
            else {
                const auto page = recordIndex == 0u ? cell.page : 30u;
                eed.putRawChar8(static_cast<std::uint8_t>(rawText.size()));
                eed.putRawChar8(static_cast<std::uint8_t>(page >> 8u));
                eed.putRawChar8(static_cast<std::uint8_t>(page));
            }
            eed.putBytes(reinterpret_cast<const std::uint8_t*>(rawText.data()), rawText.size());
            const auto handle = 0xA620u + recordIndex;
            const auto bytes = xrecord_test::frameWithData(cell.version,
                xrecord_test::data(cell.version, false), eed.data(), handle);
            DRW_TextCodec codec;
            codec.setVersion(cell.version, false);
            codec.setByteCodePage("ANSI_1252");
            if (cell.version <= DRW::AC1018) codec.setCodePage("ANSI_1252", false);
            dwgBuffer body(bytes.data(), bytes.size(), &codec);
            xrecord_test::CodecProbe parsed;
            const bool read = parsed.parseDwg(cell.version, &body);
            if (recordIndex == 0u && !cell.valid) {
                if (read || !parsed.extData.empty() || !parsed.m_dataEntries.empty())
                    return fail("malformed Unicode source EED published a typed replacement");
                ++rejected;
                continue;
            }
            const auto issues = recordIndex == 0u ? cell.issues : 0u;
            if (!read || !body.isGood() || parsed.extData.size() != 2u
                || parsed.extData[1]->code() != 1000 || !parsed.extData[1]->content.s
                || *parsed.extData[1]->content.s != (recordIndex == 0u ? cell.text : "next")
                || codec.accumulatedDecodeIssues() != issues || codec.lastDecodeObservation().issues != 0u)
                return fail("common EED issues disappeared behind later clean application text: " + std::to_string(count));
            parsed.extData[0]->addString(1001, "SOURCE_EED_APP");
            parsed.pendingAppIdResolutions.clear();
            iface.addXRecord(parsed);
            DRW_UnsupportedObject raw;
            raw.m_objectType = 79; raw.m_version = cell.version;
            raw.m_handle = handle; raw.m_objectOffset = 100u + recordIndex;
            raw.m_objectSize = static_cast<std::uint32_t>(bytes.size()); raw.m_rawBytes = bytes;
            if (cell.version > DRW::AC1018) {
                raw.setCommonLinkEvidence(DRW_DwgCommonLinkEvidence::Validated);
                raw.m_parentHandle = parsed.parentHandle;
                raw.m_xDictFlag = parsed.extensionDictionaryFlag();
            }
            DRW_DwgFramePublication publication;
            publication.m_version = cell.version; publication.m_handle = handle;
            publication.m_sourceOffset = raw.m_objectOffset;
            publication.m_sourceMapOrdinal = 7u + recordIndex;
            publication.m_sourceOffsetSpace = DRW_DwgFrameOffsetSpace::DecodedBuffer;
            publication.m_hasSourceLocation = true;
            publication.m_encodedType = publication.m_resolvedType = 79;
            publication.setCommonLinkEvidence(raw.m_commonLinkEvidence);
            publication.m_parentHandle = raw.m_parentHandle;
            publication.m_xDictFlag = parsed.extensionDictionaryFlag();
            publication.m_carrier = DRW_DwgFramePublication::Carrier::TypedAndRaw;
            iface.addUnsupportedObject(raw);
            iface.addDwgFramePublication(publication);
            ++frames;
        }
        Access::finish(iface, true);
        Access::validate(iface);
        const auto verify = [&]() {
            return !data.hasStandardDwgObjectCaptureFailure() && !data.hasStandardDwgObjectPayloadFailure()
                && data.dwgReadOutcome.standardObjectTypedPayloadsMatched == (cell.valid ? 2u : 1u)
                && (!cell.valid || (Access::payloadMatched(data, 1u, 0xA620u, false)
                    && Access::textObservation(data, 0xA620u, cell.issues)))
                && Access::payloadMatched(data, 1u, 0xA621u, false)
                && Access::textObservation(data, 0xA621u, 0u)
                && data.dwgReadOutcome.opaqueFramesRetainedByAdapter == 0u;
        };
        if (!verify()) return fail("raw source EED damage/profile was not frozen or contaminated another frame: " + std::to_string(count));
        const auto retained = Access::bytes(data);
        const auto entries = Access::entries(data);
        data.dwgReadOutcome.sourceCodePageId = 39u; // Not the saved source profile.
        Access::validate(iface);
        if (!verify() || Access::bytes(data) != retained || Access::entries(data) != entries)
            return fail("source-EED revalidation refreshed evidence or double-charged an immutable baseline");
        if (cell.version <= DRW::AC1018 && (cell.issues & (unknown | alias)) != 0u) {
            // Private carrier-tamper control, not an admitted consumer edit:
            // canonicalize only the declared profile, preserving byte count
            // and decoded text. Matching public values must not refresh the
            // original unknown/aliased-source certificate.
            dwgBufferW canonical;
            canonical.putRawChar8(0u);
            canonical.putRawChar8(static_cast<std::uint8_t>(cell.raw.size()));
            canonical.putRawChar8(0u);
            canonical.putRawChar8((cell.issues & alias) != 0u ? 39u : 30u);
            canonical.putBytes(reinterpret_cast<const std::uint8_t*>(cell.raw.data()), cell.raw.size());
            const auto bytes = xrecord_test::frameWithData(cell.version,
                xrecord_test::data(cell.version, false), canonical.data());
            if (!Access::replaceRawBytes(data, 0xA620u, bytes))
                return fail("profile-only tamper control unexpectedly changed its source byte count");
            Access::validate(iface);
            if (!data.hasStandardDwgObjectPayloadFailure()
                || data.dwgReadOutcome.standardObjectTypedPayloadsMatched != 0u
                || !Access::textObservation(data, 0xA620u, cell.issues)
                || Access::bytes(data) != retained || Access::entries(data) != entries)
                return fail("same-value profile repair refreshed a frozen source observation");
            ++profileRewrites;
        }
        ++count;
    }
    std::cout << "Standard DWG source-EED text cells=" << count << " correlated frames=" << frames
              << " malformed source controls=" << rejected << " profile-only rewrite refusals=" << profileRewrites << '\n';
    return true;
}

bool standardDwgObjectPayloadCorrelation() {
    using Access = DxIfaceStandardDwgCaptureTestAccess;
    // Budget the complete owned text, not strlen(), the active union tag, or
    // the current resolved layer spelling. CMC owners are charged as well.
    {
        DRW_Variant value(1003, std::string("source\0suffix", 13));
        value.setDwgRawLayerReference(0x123u, DRW::AC1021);
        DRW_DwgCmColor color;
        color.colorName = std::string("c\0suffix", 8);
        color.bookName = "book";
        value.setDwgCmColor(color);
        const std::size_t colorCost = sizeof(DRW_DwgCmColor) + 2u * sizeof(void*) + 9u + 5u;
        const std::size_t unresolvedCost = 14u + 14u + colorCost;
        std::size_t bytes = 99u;
        if (!value.estimateRetainedPayloadBytes(unresolvedCost, bytes) || bytes != unresolvedCost
            || value.estimateRetainedPayloadBytes(unresolvedCost - 1u, bytes) || bytes != unresolvedCost)
            return fail("unresolved variant baseline budget ignored an owned string/CMC payload");
        value.setLayerRefName("x");
        const std::size_t resolvedCost = 2u + 1u + colorCost;
        if (value.activeDwgLayerReference()
            || !value.estimateRetainedPayloadBytes(resolvedCost, bytes) || bytes != resolvedCost
            || value.estimateRetainedPayloadBytes(resolvedCost - 1u, bytes) || bytes != resolvedCost)
            return fail("resolved variant baseline budget or source replay state is incorrect");
        DRW_Variant dormant(1, std::string("a\0tail", 6));
        dormant.addInt(90, 1);
        if (!dormant.estimateRetainedPayloadBytes(8u, bytes) || bytes != 8u
            || dormant.estimateRetainedPayloadBytes(7u, bytes))
            return fail("inactive owned variant text escaped snapshot budgeting");
    }
    using Mutation = std::function<void(DRW_XRecord&)>;
    const std::vector<Mutation> mutations{
        [](DRW_XRecord&) {},
        [](DRW_XRecord& x) { ++x.handle; },
        [](DRW_XRecord& x) { ++x.parentHandle; },
        [](DRW_XRecord& x) { x.name = "invented"; },
        [](DRW_XRecord& x) { ++x.flags; },
        [](DRW_XRecord& x) { x.xDictHandle = 0x987u; },
        [](DRW_XRecord& x) { x.reactorHandles.push_back(0x987u); },
        [](DRW_XRecord& x) { x.appData.push_back({DRW_Variant(1000, "extra")}); },
        [](DRW_XRecord& x) { x.extData.push_back(new DRW_Variant(1000, "extra")); },
        [](DRW_XRecord& x) { ++x.m_cloning; },
        [](DRW_XRecord& x) { x.m_values.front().addString(1, std::string("seed\0suffix", 11)); },
        [](DRW_XRecord& x) { x.m_dataEntries.front().addString(1, "changed"); },
        [](DRW_XRecord& x) { std::reverse(x.m_dataEntries.begin(), x.m_dataEntries.end()); },
        [](DRW_XRecord& x) { ++x.m_handleValues.front().second; },
        [](DRW_XRecord& x) { x.setDwgCommonLinkTailValidated(!x.hasDwgCommonLinkTail()); },
    };
    for (const auto version : {DRW::AC1018, DRW::AC1021}) {
      for (const bool opaque : {false, true}) {
       std::size_t snapshotBytes = 0u, snapshotItems = 0u;
       for (std::size_t mutation = 0; mutation < mutations.size() + 9u; ++mutation) {
        dx_data data;
        dx_iface iface;
        iface.cData = &data;
        data.sourceFormat = dx_source_format::DWG;
        data.sourceVersion = version;
        data.importGeneration = 1u;
        data.dwgReadOutcome.attempted = true;
        data.dwgReadOutcome.sourceVersion = version;
        data.dwgReadOutcome.sourceCodePageId = 30u;
        data.dwgReadOutcome.sourceCodePageFieldPresent = true;
        data.dwgReadOutcome.sourceCodePageRecognized = true;
        auto bytes = xrecord_test::frame(version, opaque);
        DRW_TextCodec codec;
        codec.setVersion(version, false);
        dwgBuffer body(bytes.data(), bytes.size(), &codec);
        xrecord_test::CodecProbe parsed;
        if (!parsed.parseDwg(version, &body) || !body.isGood())
            return fail("generated XRECORD payload control did not parse");
        DRW_UnsupportedObject raw;
        raw.m_objectType = 79;
        raw.m_version = version;
        raw.m_handle = parsed.handle;
        raw.m_objectOffset = 100u;
        if (version > DRW::AC1018) {
            raw.setCommonLinkEvidence(DRW_DwgCommonLinkEvidence::Validated);
            raw.m_parentHandle = parsed.parentHandle;
            raw.m_xDictFlag = parsed.extensionDictionaryFlag();
        }
        raw.m_rawBytes = bytes;
        if (mutation == mutations.size() + 3u)
            raw.m_rawBytes.pop_back();
        raw.m_objectSize = static_cast<std::uint32_t>(raw.m_rawBytes.size());
        DRW_DwgFramePublication publication;
        publication.m_version = version;
        publication.m_handle = parsed.handle;
        publication.m_sourceOffset = 100u;
        publication.m_sourceMapOrdinal = 7u;
        publication.m_sourceOffsetSpace = DRW_DwgFrameOffsetSpace::DecodedBuffer;
        publication.m_hasSourceLocation = true;
        publication.m_encodedType = publication.m_resolvedType = 79;
        publication.setCommonLinkEvidence(raw.m_commonLinkEvidence);
        publication.m_parentHandle = raw.m_parentHandle;
        publication.m_xDictFlag = parsed.extensionDictionaryFlag();
        publication.m_carrier = DRW_DwgFramePublication::Carrier::TypedAndRaw;
        if (mutation < mutations.size())
            mutations[mutation](parsed);
        if (mutation == mutations.size() && opaque)
            parsed.m_rawDataValid = false; // cannot launder the opaque source
        if (mutation == mutations.size() + 4u)
            parsed.m_values.front().setDwgCmColor({});
        if (mutation != mutations.size() + 1u)
            iface.addXRecord(parsed);
        if (mutation == mutations.size() + 2u)
            iface.addXRecord(parsed);
        iface.addUnsupportedObject(raw);
        iface.addDwgFramePublication(publication);
        Access::finish(iface, true);
        if (mutation == mutations.size() + 5u || mutation == mutations.size() + 6u)
            Access::seedBytes(data, dx_iface::StandardDwgObjectCaptureMaxRetainedBytes
                - snapshotBytes + (mutation == mutations.size() + 6u ? 1u : 0u));
        if (mutation == mutations.size() + 7u || mutation == mutations.size() + 8u)
            Access::seedEntries(data, dx_iface::StandardDwgObjectCaptureMaxEntries
                - snapshotItems + (mutation == mutations.size() + 8u ? 1u : 0u));
        const auto capturedBytes = Access::bytes(data);
        const auto capturedItems = Access::entries(data);
        Access::validate(iface);
        if (mutation == 0u) {
            snapshotBytes = Access::bytes(data) - capturedBytes;
            snapshotItems = Access::entries(data) - capturedItems;
            if (snapshotBytes == 0u || snapshotItems == 0u)
                return fail("canonical source copy was not charged to existing aggregate caps");
        }
        const bool positive = mutation == 0u || (mutation == mutations.size() && !opaque)
            || mutation == mutations.size() + 5u || mutation == mutations.size() + 7u;
        if (data.hasStandardDwgObjectCaptureFailure()
            || data.hasStandardDwgObjectPayloadFailure() == positive
            || data.dwgReadOutcome.standardObjectPayloadValidationFailed == positive
            || data.dwgReadOutcome.opaqueFramesRetainedByAdapter != 0u
            || (positive && (data.dwgReadOutcome.standardObjectTypedPayloadsMatched != (opaque ? 0u : 1u)
                || data.dwgReadOutcome.standardObjectOpaquePayloadsMatched != (opaque ? 1u : 0u)
                || !Access::payloadMatched(data, 1u, raw.m_handle, opaque))))
            return fail("XRECORD raw/typed correlation accepted divergence or promoted opaque retention: "
                        + std::to_string(static_cast<int>(version)) + "/" + std::to_string(mutation));
        if (positive) {
            const auto original = data.xRecords.front();
            const auto bytesBefore = Access::bytes(data);
            const auto itemsBefore = Access::entries(data);
            if (!Access::unchanged(iface))
                return fail("unchanged import-matched XRECORD has no source baseline");
            Access::validate(iface);
            if (data.hasStandardDwgObjectPayloadFailure() || Access::bytes(data) != bytesBefore
                || Access::entries(data) != itemsBefore)
                return fail("revalidation replaced or double-charged an existing baseline");
            for (std::size_t edit = 1u; edit < mutations.size(); ++edit) {
                data.xRecords.front() = original;
                mutations[edit](data.xRecords.front());
                if (Access::unchanged(iface) || data.hasStandardDwgObjectPayloadFailure())
                    return fail("post-import edit reused stale evidence or poisoned corrected retry: "
                                + std::to_string(edit));
            }
            data.xRecords.front() = original;
            data.xRecords.push_back(original);
            if (Access::unchanged(iface))
                return fail("duplicate current XRECORD reused an old source match");
            data.xRecords.pop_front();
            if (!Access::unchanged(iface))
                return fail("source baseline depends on consumer node address rather than owned values");
            data.xRecords.clear();
            if (Access::unchanged(iface))
                return fail("removed source XRECORD reused an old match");
            data.xRecords.push_back(original);
            if (!Access::unchanged(iface) || Access::bytes(data) != bytesBefore)
                return fail("restoring source values did not recover unchanged-source admission");
        }
       }
      }
    }
    // EED APPID/layer resolution is source-generation scoped. The old rows
    // deliberately alias the new handles and must never supply their names.
    for (int mode = 0; mode < 6; ++mode) {
        dx_data data;
        dx_iface iface;
        iface.cData = &data;
        data.sourceFormat = dx_source_format::DWG;
        data.sourceVersion = DRW::AC1021;
        data.importGeneration = 2u;
        data.dwgReadOutcome.attempted = true;
        data.dwgReadOutcome.sourceVersion = DRW::AC1021;
        DRW_AppId oldApp; oldApp.handle = 0x123u; oldApp.name = "OLD_APP";
        DRW_Layer oldLayer; oldLayer.handle = 0x234u; oldLayer.name = "OLD_LAYER";
        data.appIds.push_back(oldApp);
        data.layers.push_back(oldLayer);
        if (mode != 1) {
            DRW_AppId app = oldApp; app.name = "CURRENT_APP";
            data.appIds.push_back(app);
            DRW_Layer layer = oldLayer; layer.name = "CURRENT_LAYER";
            data.layers.push_back(layer);
            if (mode == 2) data.appIds.push_back(app);
            if (mode == 3) data.layers.push_back(layer);
        }
        const auto bytes = xrecord_test::frame(DRW::AC1021, false, 500, false,
            {3u, 0x34u, 0x02u, 0u, 0u, 0u, 0u, 0u, 0u});
        DRW_TextCodec codec; codec.setVersion(DRW::AC1021, false);
        dwgBuffer body(bytes.data(), bytes.size(), &codec);
        xrecord_test::CodecProbe parsed;
        if (!parsed.parseDwg(DRW::AC1021, &body)
            || parsed.extData.size() != 2u)
            return fail("generated EED XRECORD control did not parse");
        parsed.extData[0]->addString(1001, mode == 1 ? "ACAD_123" : "CURRENT_APP");
        if (mode != 1)
            parsed.extData[1]->setLayerRefName("CURRENT_LAYER");
        parsed.pendingAppIdResolutions.clear();
        parsed.pendingLayerRefResolutions.clear();
        if (mode == 4) parsed.extData[0]->addString(1001, "OLD_APP");
        if (mode == 5) parsed.extData[1]->setLayerRefName("OLD_LAYER");
        iface.addXRecord(parsed);
        DRW_UnsupportedObject raw;
        raw.m_objectType = 79; raw.m_version = DRW::AC1021;
        raw.m_handle = parsed.handle; raw.m_parentHandle = parsed.parentHandle;
        raw.m_xDictFlag = 1u; raw.m_objectOffset = 100u;
        raw.setCommonLinkEvidence(DRW_DwgCommonLinkEvidence::Validated);
        raw.m_rawBytes = bytes; raw.m_objectSize = static_cast<std::uint32_t>(bytes.size());
        iface.addUnsupportedObject(raw);
        DRW_DwgFramePublication publication;
        publication.m_version = raw.m_version; publication.m_handle = raw.m_handle;
        publication.m_parentHandle = raw.m_parentHandle; publication.m_xDictFlag = 1u;
        publication.m_sourceOffset = 100u; publication.m_sourceMapOrdinal = 7u;
        publication.m_hasSourceLocation = true;
        publication.m_sourceOffsetSpace = DRW_DwgFrameOffsetSpace::DecodedBuffer;
        publication.m_encodedType = publication.m_resolvedType = 79;
        publication.m_carrier = DRW_DwgFramePublication::Carrier::TypedAndRaw;
        publication.setCommonLinkEvidence(raw.m_commonLinkEvidence);
        iface.addDwgFramePublication(publication);
        Access::finish(iface, true);
        Access::validate(iface, 0u, 1u, 1u);
        if (data.hasStandardDwgObjectCaptureFailure()
            || data.hasStandardDwgObjectPayloadFailure() != (mode >= 2))
            return fail("source-generation EED resolution used an old or ambiguous dependency");
        if (mode == 0) {
            data.appIds.back().name = "EDITED_APP";
            data.layers.back().name = "EDITED_LAYER";
            auto& current = data.xRecords.front();
            current.extData[0]->addString(1001, "EDITED_APP");
            current.extData[1]->setLayerRefName("EDITED_LAYER");
            if (Access::unchanged(iface))
                return fail("changed source dependencies and EED reused an old match");
            Access::validate(iface, 0u, 1u, 1u);
            if (!data.hasStandardDwgObjectPayloadFailure()
                || data.dwgReadOutcome.standardObjectTypedPayloadsMatched != 0u
                || data.dwgReadOutcome.standardObjectOpaquePayloadsMatched != 0u)
                return fail("revalidation refreshed a canonical source from edited dependency names");
        }
    }
    for (const bool clearValidityFlag : {false, true}) {
        dx_data data;
        dx_iface iface;
        const auto bytes = xrecord_test::frame(DRW::AC1021);
        DRW_TextCodec codec; codec.setVersion(DRW::AC1021, false);
        dwgBuffer body(bytes.data(), bytes.size(), &codec);
        xrecord_test::CodecProbe record;
        if (!record.parseDwg(DRW::AC1021, &body))
            return fail("opaque XRECORD graph control did not parse");
        if (clearValidityFlag) record.m_rawDataValid = false;
        data.hasNamedObjectDictionary = true;
        data.namedObjectDictionary.handle = 0xCu;
        data.namedObjectDictionary.m_entries = {{"OPAQUE_CONTROL", record.handle}};
        data.xRecords.push_back(record);
        if (DxIfaceExtensionGraphTestAccess::prepare(iface, data, true))
            return fail("clearing the public raw flag admitted an immutable opaque XRECORD source");
        auto& replacement = data.xRecords.front();
        replacement.reset();
        replacement.handle = 0xA620u;
        replacement.parentHandle = 0xCu;
        replacement.m_values.emplace_back(1, "explicit replacement");
        if (!DxIfaceExtensionGraphTestAccess::prepare(iface, data, true))
            return fail("explicit reset/reconstruction did not recover the authored XRECORD graph");
    }
    // Exercise the public writer too, bypassing the adapter's object graph
    // preflight through an explicit caller-owned writeObjects callback.
    class DirectXRecordWriter final : public dx_iface {
    public:
        DRW_XRecord record;
        bool called{false};
        bool emitted{false};
        void writeObjects() override {
            called = true;
            emitted = dxfW->writeXRecord(&record);
        }
    };
    for (const bool binary : {false, true}) {
      for (const bool clearValidityFlag : {false, true}) {
        DirectXRecordWriter writer;
        dx_data authored;
        const auto bytes = xrecord_test::frame(DRW::AC1021);
        DRW_TextCodec codec; codec.setVersion(DRW::AC1021, false);
        dwgBuffer body(bytes.data(), bytes.size(), &codec);
        xrecord_test::CodecProbe record;
        if (!record.parseDwg(DRW::AC1021, &body))
            return fail("opaque XRECORD direct-writer control did not parse");
        writer.record = record;
        if (clearValidityFlag) writer.record.m_rawDataValid = false;
        const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
        const auto output = std::filesystem::temp_directory_path()
            / ("libdxfrw-opaque-xrecord-writer-" + std::to_string(nonce) + ".dxf");
        if (std::filesystem::exists(output))
            return fail("opaque XRECORD direct-writer output unexpectedly exists");
        const std::string sentinel = "OPAQUE_XRECORD_DIRECT_WRITER_SENTINEL";
        { std::ofstream prior(output, std::ios::binary); prior << sentinel; }
        const bool wrote = writer.fileExport(output.string(), DRW::AC1032,
            binary, &authored, false, true);
        std::string retained;
        { std::ifstream prior(output, std::ios::binary);
          retained.assign(std::istreambuf_iterator<char>(prior), std::istreambuf_iterator<char>()); }
        if (wrote || !writer.called || writer.emitted || retained != sentinel) {
            std::filesystem::remove(output);
            return fail("public DXF writer accepted an opaque source or replaced its destination");
        }
        writer.record.reset();
        writer.record.handle = 0xA620u;
        writer.record.parentHandle = 0xCu;
        writer.record.m_values.emplace_back(1, "explicit replacement");
        writer.called = writer.emitted = false;
        const bool retried = writer.fileExport(output.string(), DRW::AC1032,
            binary, &authored, false, true);
        dx_data roundtrip;
        dx_iface reader;
        const bool read = retried && reader.fileImport(output.string(), &roundtrip, false);
        std::filesystem::remove(output);
        if (!read || !writer.called || !writer.emitted || roundtrip.xRecords.size() != 1u
            || roundtrip.xRecords.front().m_values.size() != 1u
            || *roundtrip.xRecords.front().m_values.front().content.s != "explicit replacement")
            return fail("public XRECORD writer did not recover after explicit reset/reconstruction");
      }
    }
    return true;
}

template<class Setup, class RawFrame, class Publication, class Dictionary>
bool verifyStandardDwgObjectSourceCaptureCases(
        const Setup& setup, const RawFrame& rawFrame,
        const Publication& publication, const Dictionary& dictionary) {
    using Access = DxIfaceStandardDwgCaptureTestAccess;
    for (const int type : {42, 72, 79}) {
        dx_data data;
        dx_iface iface;
        setup(data, iface);
        auto raw = rawFrame(type);
        const auto expectedBytes = raw.m_rawBytes;
        iface.addUnsupportedObject(raw);
        raw.m_rawBytes.front() = 0xFFu;
        auto receipt = publication(raw);
        iface.addDwgFramePublication(receipt);
        receipt.m_reactorHandles.front() = 0xFFFFu;
        if (type == 42) {
            auto membership = dictionary(receipt);
            iface.addDwgDictionaryMembership(membership);
            membership.m_entries.front().m_name = "CHANGED";
            if (Access::dictionary(data, raw.m_handle).m_entries.front().m_name != "NULL_ITEM")
                return fail("standard DWG dictionary source names were borrowed");
        } else if (type == 72) {
            DRW_DwgGroupMembership membership;
            membership.m_version = receipt.m_version;
            membership.m_groupHandle = receipt.m_handle;
            membership.m_sourceOffset = receipt.m_sourceOffset;
            membership.m_sourceMapOrdinal = receipt.m_sourceMapOrdinal;
            membership.m_sourceOffsetSpace = receipt.m_sourceOffsetSpace;
            membership.m_hasSourceLocation = true;
            membership.m_complete = true;
            membership.m_entries = {{0x501u, 0u}, {0x501u, 1u}};
            iface.addDwgGroupMembership(membership);
        }
        Access::finish(iface, true);
        if (data.hasStandardDwgObjectCaptureFailure() || Access::frames(data) != 1u
            || Access::raw(data, raw.m_handle).m_rawBytes != expectedBytes
            || Access::publication(data, raw.m_handle).m_reactorHandles != std::vector<std::uint32_t>{12u}
            || Access::bytes(data) == 0u || Access::bytes(data) > dx_iface::StandardDwgObjectCaptureMaxRetainedBytes
            || data.dwgReadOutcome.standardObjectFramesCaptured != 1u
            || data.dwgReadOutcome.standardObjectSourceReceiptsMatched != 1u
            || Access::codePage(data, 1u, raw.m_handle) != 30u
            || data.dwgReadOutcome.opaqueViewCallbacks != 1u
            || data.dwgReadOutcome.opaqueFramesRetainedByAdapter != 0u)
            return fail("standard DWG capture lost source correlation or altered the opaque-retention policy counter");
    }
    for (const bool recordLimit : {false, true}) {
        dx_data data;
        dx_iface iface;
        setup(data, iface);
        if (recordLimit)
            data.dwgReadOutcome.standardObjectFramesCaptured = dx_iface::StandardDwgObjectCaptureMaxRecords;
        else
            Access::seedBytes(data, dx_iface::StandardDwgObjectCaptureMaxRetainedBytes);
        iface.addUnsupportedObject(rawFrame(42));
        if (!data.hasStandardDwgObjectCaptureFailure() || Access::frames(data) != 0u)
            return fail("standard DWG raw capture crossed its preallocation cap");
    }
    {
        dx_data data;
        dx_iface iface;
        setup(data, iface);
        data.dwgReadOutcome.sourceVersion = data.sourceVersion = DRW::AC1015;
        auto raw = rawFrame(79);
        raw.m_version = DRW::AC1015;
        raw.setCommonLinkEvidence(DRW_DwgCommonLinkEvidence::Unknown);
        raw.m_parentHandle = 0;
        raw.m_numReactors = 0;
        raw.m_reactorHandles.clear();
        raw.m_xDictFlag = 0;
        iface.addUnsupportedObject(raw);
        auto receipt = publication(raw);
        receipt.m_numReactors = 1;
        receipt.m_xDictFlag = 1;
        iface.addDwgFramePublication(receipt);
        Access::finish(iface, true);
        if (data.hasStandardDwgObjectCaptureFailure()
            || data.dwgReadOutcome.standardObjectSourceReceiptsMatched != 1u
            || Access::raw(data, raw.m_handle).m_commonHandleDataValidated
            || Access::publication(data, raw.m_handle).m_commonHandleDataValidated
            || Access::publication(data, raw.m_handle).m_numReactors != 1
            || data.dwgReadOutcome.opaqueFramesRetainedByAdapter != 0u)
            return fail("legacy Unknown common links were rejected or promoted to proven absence");
    }
    for (int fault = 0; fault < 13; ++fault) {
        dx_data data;
        dx_iface iface;
        setup(data, iface);
        auto raw = rawFrame(42);
        switch (fault) {
        case 0: raw.m_handle = 0; break;
        case 1: raw.m_objectSize = 5; break;
        case 2: raw.m_bodyBitSize = 33; break;
        case 3: raw.m_isEntity = true; break;
        case 4: raw.m_hasClassDefinition = true; break;
        case 5: raw.m_numReactors = 2; break;
        case 6: raw.m_xDictFlag = 2; break;
        case 7: raw.setCommonLinkEvidence(DRW_DwgCommonLinkEvidence::Unknown); break;
        case 8: raw.m_version = DRW::UNKNOWNV; break;
        case 9: data.importGeneration = 0; break;
        case 10: data.sourceFormat = dx_source_format::DXF; break;
        case 11: raw.m_recordName = "FORGED"; break;
        default: raw.m_objectOffset = std::uint64_t{1} << 32u; break;
        }
        iface.addUnsupportedObject(raw);
        if (!data.hasStandardDwgObjectCaptureFailure()
            || !data.dwgReadOutcome.standardObjectCaptureFailed || Access::frames(data) != 0u)
            return fail("standard DWG malformed source metadata was admitted: " + std::to_string(fault));
    }
    for (int fault = 0; fault < 17; ++fault) {
        dx_data data;
        dx_iface iface;
        setup(data, iface);
        const auto raw = rawFrame(42);
        iface.addUnsupportedObject(raw);
        auto receipt = publication(raw);
        switch (fault) {
        case 0: receipt.m_sourceOffset++; break;
        case 1: receipt.m_version = DRW::AC1021; break;
        case 2: receipt.m_encodedType = 79; break;
        case 3: receipt.m_resolvedType = 79; break;
        case 4: receipt.m_isEntity = true; break;
        case 5: receipt.m_isCustomClass = true; break;
        case 6: receipt.m_carrier = DRW_DwgFramePublication::Carrier::Raw; break;
        case 7: receipt.m_parentHandle++; break;
        case 8: receipt.m_reactorHandles.front()++; break;
        case 9: receipt.m_sourceOffsetSpace = DRW_DwgFrameOffsetSpace::Unknown; break;
        case 10: receipt.m_hasSourceLocation = false; break;
        case 11: receipt.m_classStreamOrdinal = 0u; break;
        case 12: receipt.m_controlHandles.push_back(1u); break;
        case 13: data.importGeneration++; break;
        case 14: data.dwgReadOutcome.sourceVersion = DRW::AC1021; break;
        case 15: receipt.m_recordName = "WRONG_FIXED_RECORD"; break;
        default: receipt.m_className = "WRONG_FIXED_CLASS"; break;
        }
        iface.addDwgFramePublication(receipt);
        Access::finish(iface, true);
        if (!data.hasStandardDwgObjectCaptureFailure()
            || data.dwgReadOutcome.standardObjectSourceReceiptsMatched != 0u)
            return fail("standard DWG inconsistent publication was admitted: " + std::to_string(fault));
    }
    for (int fault = 0; fault < 8; ++fault) {
        dx_data data;
        dx_iface iface;
        setup(data, iface);
        const auto raw = rawFrame(42);
        iface.addUnsupportedObject(raw);
        const auto receipt = publication(raw);
        iface.addDwgFramePublication(receipt);
        auto membership = dictionary(receipt);
        switch (fault) {
        case 0: membership.m_sourceMapOrdinal++; break;
        case 1: membership.m_sourceOffsetSpace = DRW_DwgFrameOffsetSpace::PhysicalFile; break;
        case 2: membership.m_complete = false; break;
        case 3: membership.m_hasSourceLocation = false; break;
        case 4: membership.m_dictionaryHandle++; break;
        case 5:
            membership.m_entries.front().m_name.clear();
            membership.m_entries.front().m_handle = 0x501u;
            break;
        case 6: Access::seedEntries(data, dx_iface::StandardDwgObjectCaptureMaxEntries); break;
        default: Access::seedBytes(data, dx_iface::StandardDwgObjectCaptureMaxRetainedBytes); break;
        }
        iface.addDwgDictionaryMembership(membership);
        Access::finish(iface, true);
        if (!data.hasStandardDwgObjectCaptureFailure()
            || data.dwgReadOutcome.standardObjectSourceReceiptsMatched != 0u)
            return fail("standard DWG inconsistent membership/cap was admitted: " + std::to_string(fault));
    }
    {
        dx_data data;
        dx_iface iface;
        setup(data, iface);
        const auto raw = rawFrame(42);
        iface.addUnsupportedObject(raw);
        const auto receipt = publication(raw);
        iface.addDwgFramePublication(receipt);
        auto membership = dictionary(receipt);
        membership.m_entries = {{"", 0u}};
        iface.addDwgDictionaryMembership(membership);
        Access::finish(iface, true);
        const auto& retained = Access::dictionary(data, raw.m_handle);
        if (data.hasStandardDwgObjectCaptureFailure()
            || data.dwgReadOutcome.standardObjectSourceReceiptsMatched != 1u
            || retained.m_entries.size() != 1u
            || !retained.m_entries.front().m_name.empty()
            || retained.m_entries.front().m_handle != 0u)
            return fail("complete DWG source membership did not retain its empty-name/null-handle pair");
    }
    for (const bool aliasOrdinal : {false, true}) {
        dx_data data;
        dx_iface iface;
        setup(data, iface);
        const auto first = rawFrame(79);
        const auto second = rawFrame(79, 0x501u, aliasOrdinal ? 200u : 100u);
        iface.addUnsupportedObject(first);
        iface.addDwgFramePublication(publication(first));
        iface.addUnsupportedObject(second);
        iface.addDwgFramePublication(publication(second, aliasOrdinal ? 7u : 8u));
        Access::finish(iface, true);
        if (!data.hasStandardDwgObjectCaptureFailure()
            || Access::frames(data) != 2u)
            return fail("standard DWG source ordinal/location alias was admitted");
    }
    for (int fault = 0; fault < 4; ++fault) {
        dx_data data;
        dx_iface iface;
        setup(data, iface);
        const auto raw = rawFrame(72);
        iface.addUnsupportedObject(raw);
        const auto receipt = publication(raw);
        iface.addDwgFramePublication(receipt);
        DRW_DwgGroupMembership membership;
        membership.m_version = receipt.m_version;
        membership.m_groupHandle = receipt.m_handle;
        membership.m_sourceOffset = receipt.m_sourceOffset;
        membership.m_sourceMapOrdinal = receipt.m_sourceMapOrdinal;
        membership.m_sourceOffsetSpace = receipt.m_sourceOffsetSpace;
        membership.m_hasSourceLocation = true;
        membership.m_complete = true;
        membership.m_entries = {{0x501u, 0u}, {0x502u, 1u}};
        switch (fault) {
        case 0: membership.m_entries.back().m_ordinal = 0u; break;
        case 1: membership.m_entries.front().m_handle = 0u; break;
        case 2: membership.m_sourceOffset++; break;
        default: Access::seedEntries(data, dx_iface::StandardDwgObjectCaptureMaxEntries); break;
        }
        iface.addDwgGroupMembership(membership);
        Access::finish(iface, true);
        if (!data.hasStandardDwgObjectCaptureFailure())
            return fail("standard DWG invalid GROUP membership was admitted");
    }
    for (int fault = 0; fault < 4; ++fault) {
        dx_data data;
        dx_iface iface;
        setup(data, iface);
        const auto raw = rawFrame(42);
        iface.addUnsupportedObject(raw);
        if (fault == 0)
            iface.addUnsupportedObject(raw);
        else if (fault >= 2) {
            const auto receipt = publication(raw);
            iface.addDwgFramePublication(receipt);
            if (fault == 2)
                iface.addDwgFramePublication(receipt);
            else {
                const auto membership = dictionary(receipt);
                iface.addDwgDictionaryMembership(membership);
                iface.addDwgDictionaryMembership(membership);
            }
        }
        Access::finish(iface, true);
        if (!data.hasStandardDwgObjectCaptureFailure())
            return fail("standard DWG duplicate/missing callback was admitted");
    }
    // Exact admission at the raw byte cap, followed by refusal before a
    // publication copy needs any further storage. No large allocation.
    {
        dx_data measured;
        dx_iface measuring;
        setup(measured, measuring);
        measuring.addUnsupportedObject(rawFrame(79));
        const auto charge = Access::bytes(measured);
        dx_data boundary;
        dx_iface iface;
        setup(boundary, iface);
        Access::seedBytes(boundary,
            dx_iface::StandardDwgObjectCaptureMaxRetainedBytes - charge);
        const auto raw = rawFrame(79);
        iface.addUnsupportedObject(raw);
        if (boundary.hasStandardDwgObjectCaptureFailure()
            || Access::bytes(boundary) != dx_iface::StandardDwgObjectCaptureMaxRetainedBytes
            || Access::frames(boundary) != 1u)
            return fail("standard DWG raw frame exact byte-cap admission failed");
        iface.addDwgFramePublication(publication(raw));
        if (!boundary.hasStandardDwgObjectCaptureFailure()
            || boundary.dwgReadOutcome.standardObjectSourceReceiptsMatched != 0u)
            return fail("standard DWG publication crossed its preallocation cap");
    }
    {
        dx_data data;
        dx_iface iface;
        setup(data, iface);
        auto unrelated = rawFrame(42);
        unrelated.m_isCustomClass = true;
        iface.addUnsupportedObject(unrelated);
        unrelated.m_isCustomClass = false;
        unrelated.m_objectType = 999;
        iface.addUnsupportedObject(unrelated);
        if (data.hasStandardDwgObjectCaptureFailure() || Access::frames(data) != 0u
            || data.dwgReadOutcome.standardObjectFramesCaptured != 0u
            || data.dwgReadOutcome.opaqueViewCallbacks != 2u)
            return fail("custom/unrelated raw callbacks entered fixed standard-object storage");
    }
    {
        dx_data data;
        dx_iface iface;
        setup(data, iface);
        const auto raw = rawFrame(79);
        iface.addUnsupportedObject(raw);
        iface.addDwgFramePublication(publication(raw));
        Access::finish(iface, false);
        if (!data.hasStandardDwgObjectCaptureFailure()
            || data.dwgReadOutcome.standardObjectSourceReceiptsMatched != 0u)
            return fail("failed read left a successful standard-object source receipt");
    }
    {
        dx_data data;
        dx_iface iface;
        iface.cData = &data;
        const auto raw = rawFrame(42);
        const auto receipt = publication(raw);
        iface.addUnsupportedObject(raw);
        iface.addDwgFramePublication(receipt);
        iface.addDwgDictionaryMembership(dictionary(receipt));
        iface.addDwgGroupMembership(DRW_DwgGroupMembership{});
        if (data.hasStandardDwgObjectCaptureFailure() || Access::frames(data) != 0u
            || data.dwgReadOutcome.standardObjectSourceReceiptsMatched != 0u)
            return fail("callbacks outside a managed DWG import changed programmatic model provenance");
    }
    {
        dx_data data;
        dx_iface iface;
        setup(data, iface);
        auto raw = rawFrame(79);
        iface.addUnsupportedObject(raw);
        iface.addDwgFramePublication(publication(raw));
        Access::finish(iface, true);
        const auto firstCharge = Access::bytes(data);
        data.importGeneration = 2u;
        data.dwgReadOutcome = {};
        data.dwgReadOutcome.attempted = true;
        data.dwgReadOutcome.sourceVersion = DRW::AC1024;
        data.dwgReadOutcome.sourceCodePageId = 31u;
        data.dwgReadOutcome.sourceCodePageFieldPresent = true;
        data.dwgReadOutcome.sourceCodePageRecognized = true;
        raw.m_rawBytes.front() = 0xFEu;
        iface.addUnsupportedObject(raw);
        iface.addDwgFramePublication(publication(raw));
        Access::finish(iface, true);
        if (data.hasStandardDwgObjectCaptureFailure()
            || Access::frames(data) != 2u || Access::bytes(data) <= firstCharge
            || Access::raw(data, 1u, raw.m_handle).m_rawBytes.front() != 0x10u
            || Access::raw(data, 2u, raw.m_handle).m_rawBytes.front() != 0xFEu
            || Access::codePage(data, 1u, raw.m_handle) != 30u
            || Access::codePage(data, 2u, raw.m_handle) != 31u
            || data.dwgReadOutcome.standardObjectFramesCaptured != 1u
            || data.dwgReadOutcome.standardObjectSourceReceiptsMatched != 1u
            || data.dwgReadOutcome.opaqueFramesRetainedByAdapter != 0u)
            return fail("reused data container mixed source generations or lost cumulative accounting");
        data.importGeneration = 3u;
        data.dwgReadOutcome = {};
        data.dwgReadOutcome.attempted = true;
        Access::finish(iface, false);
        if (data.hasStandardDwgObjectCaptureFailure() || Access::frames(data) != 2u)
            return fail("an empty failed import poisoned earlier complete source-frame captures");
    }
    return true;
}

bool standardDwgObjectSourceCapture() {
    const auto setup = [](dx_data& data, dx_iface& iface) {
        data.sourceFormat = dx_source_format::DWG;
        data.sourceVersion = DRW::AC1024;
        data.importGeneration = 1;
        data.dwgReadOutcome.attempted = true;
        data.dwgReadOutcome.sourceVersion = DRW::AC1024;
        data.dwgReadOutcome.sourceCodePageId = 30u;
        data.dwgReadOutcome.sourceCodePageFieldPresent = true;
        data.dwgReadOutcome.sourceCodePageRecognized = true;
        iface.cData = &data;
    };
    const auto rawFrame = [](int type, std::uint32_t handle = 0x500u,
                             std::uint32_t offset = 100u) {
        DRW_UnsupportedObject raw;
        raw.m_objectType = type;
        raw.m_version = DRW::AC1024;
        raw.m_handle = handle;
        raw.m_parentHandle = 12u;
        raw.setCommonLinkEvidence(DRW_DwgCommonLinkEvidence::Validated);
        raw.m_numReactors = 1;
        raw.m_reactorHandles = {12u};
        raw.m_xDictFlag = 1;
        raw.m_objectOffset = offset;
        // Opaque stub bytes test staging/accounting only, not DWG parsing or
        // semantic/output qualification. No typed model is supplied here.
        raw.m_rawBytes = {0x10u, 0x20u, 0x30u, 0x40u};
        raw.m_objectSize = 4;
        raw.m_bodyBitSize = 8;
        return raw;
    };
    const auto publication = [](const DRW_UnsupportedObject& raw,
                                std::uint64_t ordinal = 7u) {
        DRW_DwgFramePublication receipt;
        receipt.m_version = raw.m_version;
        receipt.m_handle = raw.m_handle;
        receipt.m_sourceOffset = static_cast<std::uint32_t>(raw.m_objectOffset);
        receipt.m_sourceMapOrdinal = ordinal;
        receipt.m_sourceOffsetSpace = DRW_DwgFrameOffsetSpace::DecodedBuffer;
        receipt.m_hasSourceLocation = true;
        receipt.m_encodedType = receipt.m_resolvedType = raw.m_objectType;
        receipt.setCommonLinkEvidence(raw.m_commonLinkEvidence);
        receipt.m_parentHandle = raw.m_parentHandle;
        receipt.m_reactorHandles = raw.m_reactorHandles;
        receipt.m_numReactors = raw.m_numReactors;
        receipt.m_xDictFlag = raw.m_xDictFlag;
        receipt.m_carrier = DRW_DwgFramePublication::Carrier::TypedAndRaw;
        return receipt;
    };
    const auto dictionary = [](const DRW_DwgFramePublication& receipt) {
        DRW_DwgDictionaryMembership membership;
        membership.m_version = receipt.m_version;
        membership.m_dictionaryHandle = receipt.m_handle;
        membership.m_sourceOffset = receipt.m_sourceOffset;
        membership.m_sourceMapOrdinal = receipt.m_sourceMapOrdinal;
        membership.m_sourceOffsetSpace = receipt.m_sourceOffsetSpace;
        membership.m_hasSourceLocation = true;
        membership.m_complete = true;
        membership.m_entries = {{"NULL_ITEM", 0u}, {"CHILD", 0x501u}};
        return membership;
    };

    return verifyStandardDwgObjectSourceCaptureCases(
        setup, rawFrame, publication, dictionary);
}

bool dwgBlockRecordControlMembershipCapture() {
    const auto makeCase = [](const std::vector<std::uint32_t>& controlHandles,
                             std::uint32_t firstRecordOwner,
                             bool duplicateControl,
                             bool mutateGeneration) {
        dx_data data;
        dx_iface iface;
        iface.cData = &data;
        data.sourceFormat = dx_source_format::DWG;
        data.sourceVersion = DRW::AC1024;
        data.importGeneration = 7u;
        data.dwgReadOutcome.attempted = true;
        data.dwgReadOutcome.sourceVersion = DRW::AC1024;
        data.dwgReadOutcome.operationSucceeded = false;

        DRW_Block_Record modelSpace;
        modelSpace.handle = 0x31u;
        modelSpace.parentHandle = firstRecordOwner;
        modelSpace.name = "*Model_Space";
        DRW_Block_Record paperSpace;
        paperSpace.handle = 0x58u;
        paperSpace.parentHandle = 0x10u;
        paperSpace.name = "*Paper_Space";
        data.blockRecords = {modelSpace, paperSpace};

        DRW_DwgFramePublication control;
        control.m_version = DRW::AC1024;
        control.m_handle = 0x10u;
        control.m_sourceOffset = 0x80u;
        control.m_sourceMapOrdinal = 4u;
        control.m_sourceOffsetSpace = DRW_DwgFrameOffsetSpace::PhysicalFile;
        control.m_hasSourceLocation = true;
        control.m_encodedType = DRW::DwgBlockControlObjectType;
        control.m_resolvedType = DRW::DwgBlockControlObjectType;
        control.m_recordName = "BLOCK_CONTROL";
        control.m_commonLinkEvidence =
            DRW_DwgCommonLinkEvidence::NotApplicable;
        control.m_controlHandles = controlHandles;
        control.m_carrier = DRW_DwgFramePublication::Carrier::Control;
        iface.addDwgFramePublication(control);
        if (duplicateControl)
            iface.addDwgFramePublication(control);

        data.dwgReadOutcome.operationSucceeded = true;
        if (mutateGeneration)
            ++data.importGeneration;
        return data.hasCompleteDwgBlockRecordControlMembership();
    };

    if (!makeCase({0x31u, 0x58u}, 0x10u, false, false))
        return fail("source-matched BLOCK_CONTROL membership was not accepted");
    if (makeCase({0x31u, 0x58u}, 0x11u, false, false))
        return fail("BLOCK_RECORD with the wrong common owner was accepted");
    if (makeCase({0x31u, 0x59u}, 0x10u, false, false))
        return fail("BLOCK_CONTROL list with a missing record was accepted");
    if (makeCase({0x31u, 0x58u}, 0x10u, true, false))
        return fail("duplicate BLOCK_CONTROL publication was accepted");
    if (makeCase({0x31u, 0x31u}, 0x10u, false, false))
        return fail("duplicate BLOCK_CONTROL child handle was accepted");
    if (makeCase({0x31u, 0x58u}, 0x10u, false, true))
        return fail("stale BLOCK_CONTROL publication generation was accepted");

    std::vector<std::uint32_t> overLimit(
        100001u, 0x600u);
    dx_data overLimitData;
    dx_iface overLimitIface;
    overLimitIface.cData = &overLimitData;
    overLimitData.sourceFormat = dx_source_format::DWG;
    overLimitData.sourceVersion = DRW::AC1024;
    overLimitData.importGeneration = 9u;
    overLimitData.dwgReadOutcome.attempted = true;
    DRW_DwgFramePublication overLimitControl;
    overLimitControl.m_version = DRW::AC1024;
    overLimitControl.m_handle = 0x10u;
    overLimitControl.m_sourceOffsetSpace =
        DRW_DwgFrameOffsetSpace::PhysicalFile;
    overLimitControl.m_hasSourceLocation = true;
    overLimitControl.m_encodedType = DRW::DwgBlockControlObjectType;
    overLimitControl.m_resolvedType = DRW::DwgBlockControlObjectType;
    overLimitControl.m_recordName = "BLOCK_CONTROL";
    overLimitControl.m_commonLinkEvidence =
        DRW_DwgCommonLinkEvidence::NotApplicable;
    overLimitControl.m_controlHandles = std::move(overLimit);
    overLimitControl.m_carrier = DRW_DwgFramePublication::Carrier::Control;
    overLimitIface.addDwgFramePublication(overLimitControl);
    overLimitData.dwgReadOutcome.operationSucceeded = true;
    if (overLimitData.hasCompleteDwgBlockRecordControlMembership())
        return fail("over-limit BLOCK_CONTROL publication was accepted");
    return true;
}

bool dwgLtypeTableControlMembershipCapture() {
    const auto makeRecords = [](bool wrongOwner = false,
                                bool wrongSpecialName = false,
                                bool duplicateName = false) {
        std::vector<DRW_LType> records(4u);
        records[0].handle = DRW::DwgLtypeContinuousHandle;
        records[0].name = "CONTINUOUS";
        records[1].handle = 0x31u;
        records[1].name = duplicateName ? "CONTINUOUS" : "DASHED";
        records[2].handle = DRW::DwgLtypeByBlockHandle;
        records[2].name = wrongSpecialName ? "CUSTOM" : "BYBLOCK";
        records[3].handle = DRW::DwgLtypeByLayerHandle;
        records[3].name = "BYLAYER";
        for (DRW_LType& record : records)
            record.parentHandle = 0x10u;
        if (wrongOwner)
            records[1].parentHandle = 0x11u;
        return records;
    };
    const auto makeCase = [&](const std::vector<std::uint32_t>& controlHandles,
                              std::vector<DRW_LType> records,
                              bool duplicateControl,
                              bool mutateGeneration) {
        dx_data data;
        dx_iface iface;
        iface.cData = &data;
        data.sourceFormat = dx_source_format::DWG;
        data.sourceVersion = DRW::AC1024;
        data.importGeneration = 7u;
        data.dwgReadOutcome.attempted = true;
        data.dwgReadOutcome.sourceVersion = DRW::AC1024;
        for (const DRW_LType& record : records)
            iface.addLType(record);

        DRW_DwgFramePublication control;
        control.m_version = DRW::AC1024;
        control.m_handle = 0x10u;
        control.m_sourceOffset = 0x80u;
        control.m_sourceMapOrdinal = 4u;
        control.m_sourceOffsetSpace = DRW_DwgFrameOffsetSpace::PhysicalFile;
        control.m_hasSourceLocation = true;
        control.m_encodedType = DRW::DwgLTypeControlObjectType;
        control.m_resolvedType = DRW::DwgLTypeControlObjectType;
        control.m_recordName = "LTYPE_CONTROL";
        control.m_commonLinkEvidence =
            DRW_DwgCommonLinkEvidence::NotApplicable;
        control.m_controlHandles = controlHandles;
        control.m_carrier = DRW_DwgFramePublication::Carrier::Control;
        iface.addDwgFramePublication(control);
        if (duplicateControl)
            iface.addDwgFramePublication(control);

        data.dwgReadOutcome.operationSucceeded = true;
        if (mutateGeneration)
            ++data.importGeneration;
        return data.hasCompleteDwgLineTypeControlMembership();
    };

    const std::vector<std::uint32_t> odaOrder{
        DRW::DwgLtypeContinuousHandle, 0x31u,
        DRW::DwgLtypeByBlockHandle, DRW::DwgLtypeByLayerHandle};
    const auto records = makeRecords();
    if (!makeCase(odaOrder, records, false, false))
        return fail("source-matched LTYPE_CONTROL membership was not accepted");
    if (!makeCase({DRW::DwgLtypeContinuousHandle, 0x31u,
                   DRW::DwgLtypeByLayerHandle,
                   DRW::DwgLtypeByBlockHandle},
                  records, false, false))
        return fail("typed identities were coupled to one producer's phantom order");
    auto noncanonicalHandles = records;
    noncanonicalHandles[0].handle = 0x16u;
    noncanonicalHandles[1].handle = 0x1B1u;
    noncanonicalHandles[2].handle = 0x14u;
    noncanonicalHandles[3].handle = 0x15u;
    if (!makeCase({0x16u, 0x1B1u, 0x14u, 0x15u},
                  noncanonicalHandles, false, false))
        return fail("source LTYPE names were coupled to writer-canonical handles");
    if (!makeCase({0x16u, 0x1B1u, 0x15u, 0x14u},
                  noncanonicalHandles, false, false))
        return fail("noncanonical phantom handles were coupled to one producer order");
    if (makeCase({0x16u, 0x14u, 0x1B1u, 0x15u},
                 noncanonicalHandles, false, false))
        return fail("BYBLOCK phantom outside the final LTYPE_CONTROL slots was accepted");
    if (makeCase(odaOrder, makeRecords(true), false, false))
        return fail("LTYPE row with a different control owner was accepted");
    if (makeCase({DRW::DwgLtypeContinuousHandle, 0x55u,
                  DRW::DwgLtypeByBlockHandle,
                  DRW::DwgLtypeByLayerHandle},
                 records, false, false))
        return fail("LTYPE_CONTROL member without its typed target was accepted");
    if (makeCase(odaOrder, makeRecords(false, true), false, false))
        return fail("LTYPE_CONTROL phantom without a BYBLOCK row name was accepted");
    if (makeCase(odaOrder, makeRecords(false, false, true), false, false))
        return fail("ambiguous duplicate LTYPE names were accepted");
    if (makeCase({DRW::DwgLtypeContinuousHandle, 0x31u, 0u,
                  DRW::DwgLtypeByLayerHandle},
                 records, false, false))
        return fail("null LTYPE_CONTROL member slot was accepted");
    if (makeCase(odaOrder, records, true, false))
        return fail("duplicate LTYPE_CONTROL publication was accepted");
    if (makeCase(odaOrder, records, false, true))
        return fail("stale LTYPE_CONTROL publication generation was accepted");
    return true;
}

bool dwgLayerTableControlDictionaryCapture() {
    const auto makeCase = [](std::uint32_t sourceControlHandle,
                             std::uint32_t dictionaryHandle,
                             std::uint32_t layerOwner,
                             std::vector<std::uint32_t> controlHandles,
                             bool duplicateReceipt,
                             bool mutateGeneration,
                             std::uint32_t& actualControl,
                             std::uint32_t& actualDictionary) {
        dx_data data;
        dx_iface iface;
        iface.cData = &data;
        data.sourceFormat = dx_source_format::DWG;
        data.sourceVersion = DRW::AC1024;
        data.importGeneration = 7u;
        data.dwgReadOutcome.attempted = true;
        data.dwgReadOutcome.sourceVersion = DRW::AC1024;
        DRW_Layer layer;
        layer.handle = 0x10u;
        layer.parentHandle = layerOwner;
        data.layers.push_back(layer);

        DRW_DwgFramePublication control;
        control.m_version = DRW::AC1024;
        control.m_handle = sourceControlHandle;
        control.m_sourceOffset = 0x80u;
        control.m_sourceMapOrdinal = 4u;
        control.m_sourceOffsetSpace =
            DRW_DwgFrameOffsetSpace::PhysicalFile;
        control.m_hasSourceLocation = true;
        control.m_encodedType = DRW::DwgLayerControlObjectType;
        control.m_resolvedType = DRW::DwgLayerControlObjectType;
        control.m_recordName = "LAYER_CONTROL";
        control.m_commonLinkEvidence =
            DRW_DwgCommonLinkEvidence::NotApplicable;
        control.m_controlHandles = std::move(controlHandles);
        control.m_xDictHandle = dictionaryHandle;
        control.m_xDictFlag = dictionaryHandle == DRW::NoHandle ? 1u : 0u;
        control.m_carrier = DRW_DwgFramePublication::Carrier::Control;
        iface.addDwgFramePublication(control);
        if (duplicateReceipt)
            iface.addDwgFramePublication(control);
        if (mutateGeneration)
            ++data.importGeneration;
        return data.getLayerTableControlExtensionDictionary(
            actualControl, actualDictionary);
    };

    std::uint32_t actualControl = 0u;
    std::uint32_t actualDictionary = 0u;
    if (!makeCase(DRW::DwgLayerControlHandle, 0x2A2u,
                  DRW::DwgLayerControlHandle,
                  {0x10u}, false, false, actualControl, actualDictionary)
        || actualControl != DRW::DwgLayerControlHandle
        || actualDictionary != 0x2A2u)
        return fail("source-matched LAYER_CONTROL XDictionary was not captured");
    if (!makeCase(0x10u, 0x2A2u, 0x10u, {0x10u}, false, false,
                  actualControl, actualDictionary)
        || actualControl != 0x10u || actualDictionary != 0x2A2u)
        return fail("noncanonical source LAYER_CONTROL identity was rejected");
    if (makeCase(DRW::DwgLayerControlHandle, 0x2A2u, 0x03u,
                 {0x10u}, false, false,
                 actualControl, actualDictionary))
        return fail("LAYER row with wrong control owner was accepted");
    if (makeCase(DRW::DwgLayerControlHandle, 0x2A2u,
                 DRW::DwgLayerControlHandle,
                 {0x11u}, false, false, actualControl, actualDictionary))
        return fail("LAYER_CONTROL membership with a missing layer was accepted");
    if (makeCase(DRW::DwgLayerControlHandle, 0x2A2u,
                 DRW::DwgLayerControlHandle,
                 {0x10u}, true, false, actualControl, actualDictionary))
        return fail("duplicate LAYER_CONTROL receipt was accepted");
    if (makeCase(DRW::DwgLayerControlHandle, 0x2A2u,
                 DRW::DwgLayerControlHandle,
                 {0x10u}, false, true, actualControl, actualDictionary))
        return fail("stale LAYER_CONTROL receipt generation was accepted");
    if (makeCase(DRW::DwgLayerControlHandle, DRW::DwgLayerControlHandle,
                 DRW::DwgLayerControlHandle, {0x10u}, false, false,
                 actualControl, actualDictionary))
        return fail("LAYER_CONTROL XDictionary aliasing its owner was accepted");

    const auto prepareWithoutControl = [](DRW::Version version,
                                          const char* profile) {
        dx_data data;
        dx_iface iface;
        iface.cData = &data;
        data.sourceFormat = dx_source_format::DWG;
        data.sourceVersion = version;
        data.importGeneration = 7u;
        data.dwgReadOutcome.attempted = true;
        data.dwgReadOutcome.sourceVersion = version;
        data.dwgReadOutcome.operationSucceeded = true;
        if (!DxIfaceExtensionGraphTestAccess::prepare(iface, data, false)) {
            std::cerr << "LAYER_CONTROL " << profile
                      << " graph preparation failed: "
                      << DxIfaceExtensionGraphTestAccess::failureDetail(iface)
                      << '\n';
            return false;
        }
        return true;
    };
    if (!prepareWithoutControl(DRW::AC1024, "AC1024 absent-control"))
        return fail("AC1024 absent-control graph policy changed");
    if (!prepareWithoutControl(DRW::AC1021, "AC1021 non-regression"))
        return fail("AC1021 graph preparation regressed");

    dx_data zeroXDictData;
    dx_iface zeroXDictIface;
    zeroXDictIface.cData = &zeroXDictData;
    zeroXDictData.sourceFormat = dx_source_format::DWG;
    zeroXDictData.sourceVersion = DRW::AC1024;
    zeroXDictData.importGeneration = 7u;
    zeroXDictData.dwgReadOutcome.attempted = true;
    zeroXDictData.dwgReadOutcome.sourceVersion = DRW::AC1024;
    zeroXDictData.dwgReadOutcome.operationSucceeded = true;
    DRW_Layer zeroXDictLayer;
    zeroXDictLayer.handle = 0x10u;
    zeroXDictLayer.parentHandle = DRW::DwgLayerControlHandle;
    zeroXDictData.layers.push_back(zeroXDictLayer);
    DRW_DwgFramePublication zeroXDictControl;
    zeroXDictControl.m_version = DRW::AC1024;
    zeroXDictControl.m_handle = DRW::DwgLayerControlHandle;
    zeroXDictControl.m_sourceOffset = 0x80u;
    zeroXDictControl.m_sourceMapOrdinal = 4u;
    zeroXDictControl.m_sourceOffsetSpace =
        DRW_DwgFrameOffsetSpace::PhysicalFile;
    zeroXDictControl.m_hasSourceLocation = true;
    zeroXDictControl.m_encodedType = DRW::DwgLayerControlObjectType;
    zeroXDictControl.m_resolvedType = DRW::DwgLayerControlObjectType;
    zeroXDictControl.m_recordName = "LAYER_CONTROL";
    zeroXDictControl.m_commonLinkEvidence =
        DRW_DwgCommonLinkEvidence::NotApplicable;
    zeroXDictControl.m_controlHandles = {zeroXDictLayer.handle};
    zeroXDictControl.m_carrier =
        DRW_DwgFramePublication::Carrier::Control;
    zeroXDictIface.addDwgFramePublication(zeroXDictControl);
    zeroXDictData.dwgReadOutcome.operationSucceeded = true;
    if (!zeroXDictData.getLayerTableControlExtensionDictionary(
            actualControl, actualDictionary)
        || actualControl != DRW::DwgLayerControlHandle
        || actualDictionary != 0u
        || !DxIfaceExtensionGraphTestAccess::prepare(
            zeroXDictIface, zeroXDictData, false))
        return fail("valid AC1024 zero-XDictionary graph policy changed: "
            + DxIfaceExtensionGraphTestAccess::failureDetail(zeroXDictIface));

    dx_data nonNullXDictData;
    dx_iface foreignXDictIface;
    foreignXDictIface.cData = &nonNullXDictData;
    nonNullXDictData.sourceFormat = dx_source_format::DWG;
    nonNullXDictData.sourceVersion = DRW::AC1024;
    nonNullXDictData.importGeneration = 7u;
    nonNullXDictData.dwgReadOutcome.attempted = true;
    nonNullXDictData.dwgReadOutcome.sourceVersion = DRW::AC1024;
    nonNullXDictData.dwgReadOutcome.operationSucceeded = true;
    DRW_Layer nonNullXDictLayer;
    nonNullXDictLayer.handle = 0x10u;
    nonNullXDictLayer.parentHandle = DRW::DwgLayerControlHandle;
    nonNullXDictData.layers.push_back(nonNullXDictLayer);
    DRW_DwgFramePublication nonNullXDictControl = zeroXDictControl;
    nonNullXDictControl.m_xDictFlag = 1u;
    nonNullXDictControl.m_xDictHandle = 0x2A2u;
    foreignXDictIface.addDwgFramePublication(nonNullXDictControl);
    nonNullXDictData.dwgReadOutcome.operationSucceeded = true;
    if (DxIfaceExtensionGraphTestAccess::prepare(
            foreignXDictIface, nonNullXDictData, false)
        || DxIfaceExtensionGraphTestAccess::failureDetail(foreignXDictIface)
            .find("AC1024 LAYER_CONTROL XDictionary requires the current adapter-session source-frame proof")
            == std::string::npos)
        return fail("non-null AC1024 LAYER_CONTROL XDictionary lost its adapter-session proof gate");
    return true;
}

bool ac1024LayerControlAdapterSessionProof(const std::string& sourcePath) {
    dx_iface adapter;
    dx_data source;
    if (!adapter.fileImport(sourcePath, &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1024)
        return fail("AC1024 layer-control adapter source could not be imported");

    std::uint32_t controlHandle = 0u;
    std::uint32_t dictionaryHandle = 0u;
    if (!source.getLayerTableControlExtensionDictionary(
            controlHandle, dictionaryHandle)
        || controlHandle == 0u || dictionaryHandle == 0u
        || !DxIfaceStandardDwgCaptureTestAccess::
            hasCurrentDwgLayerControlSourceProof(adapter, source))
        return fail("AC1024 layer-control source proof did not bind to its publication");
    const std::size_t layerMemberCount =
        DxIfaceStandardDwgCaptureTestAccess::
            layerControlPublishedMemberCount(source);
    if (layerMemberCount == 0u || layerMemberCount != source.layers.size())
        return fail("AC1024 layer-control proof did not bind every published layer member");

    const DRW_Dictionary* extension = nullptr;
    for (const DRW_Dictionary& candidate : source.dictionaries) {
        if (candidate.handle != dictionaryHandle)
            continue;
        if (extension != nullptr)
            return fail("AC1024 layer-control extension dictionary is ambiguous");
        extension = &candidate;
    }
    if (extension == nullptr || extension->parentHandle != controlHandle
        || std::count_if(extension->m_entries.begin(), extension->m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_LAYERSTATES"
                    && entry.m_handle != 0u && entry.m_handle != DRW::NoHandle;
            }) != 1)
        return fail("AC1024 layer-control proof did not match its unique ACAD_LAYERSTATES dictionary entry");

    dx_iface otherAdapter;
    if (DxIfaceStandardDwgCaptureTestAccess::
            hasCurrentDwgLayerControlSourceProof(otherAdapter, source))
        return fail("AC1024 layer-control proof escaped its adapter session");

    adapter.cData = &source;
    otherAdapter.cData = &source;
    const bool otherGraphAccepted =
        DxIfaceExtensionGraphTestAccess::prepare(otherAdapter, source, false);
    const std::string requiredProofFailure =
        "AC1024 LAYER_CONTROL XDictionary requires the current adapter-session source-frame proof";
    if (otherGraphAccepted
        || DxIfaceExtensionGraphTestAccess::failureDetail(otherAdapter)
            .find(requiredProofFailure) == std::string::npos)
        return fail("AC1024 LAYER_CONTROL graph admission did not reject a foreign adapter at the hard-owner edge: "
            + DxIfaceExtensionGraphTestAccess::failureDetail(otherAdapter));

    const bool sameGraphAccepted =
        DxIfaceExtensionGraphTestAccess::validateSortEnts(adapter, source)
        && DxIfaceExtensionGraphTestAccess::prepare(adapter, source, true);
    if (!sameGraphAccepted
        && DxIfaceExtensionGraphTestAccess::failureDetail(adapter)
            .find(requiredProofFailure) != std::string::npos)
        return fail("AC1024 LAYER_CONTROL graph admission rejected its source-owning adapter");
    if (sameGraphAccepted
        && !DxIfaceExtensionGraphTestAccess::extensionDictionaryQueued(
            adapter, dictionaryHandle))
        return fail("AC1024 LAYER_CONTROL proof admitted without queuing DICTIONARY 0x107");
    if (!sameGraphAccepted)
        std::cout << "AC1024 LAYER_CONTROL source proof passed graph admission; later blocker: "
                  << DxIfaceExtensionGraphTestAccess::failureDetail(adapter)
                  << '\n';

    const std::uint64_t generation = source.importGeneration;
    ++source.importGeneration;
    const bool staleAccepted = DxIfaceStandardDwgCaptureTestAccess::
        hasCurrentDwgLayerControlSourceProof(adapter, source);
    source.importGeneration = generation;
    if (staleAccepted
        || !DxIfaceStandardDwgCaptureTestAccess::
            hasCurrentDwgLayerControlSourceProof(adapter, source))
        return fail("AC1024 layer-control proof ignored import-generation changes");

    std::cout << "AC1024 LAYER_CONTROL frame proof is bound to the exact adapter session, publication, and dictionary edge ("
              << layerMemberCount << " layer members)\n";
    return true;
}

bool acDsHistoryDwgFrameCaptureLimitsFailClosed() {
    dx_data data;
    dx_iface iface;
    iface.cData = &data;
    data.dwgReadOutcome.attempted = true;

    DRW_UnsupportedObject frame;
    frame.m_handle = 0xACD501u;
    frame.m_recordName = "ACSH_BOX_CLASS";
    frame.m_className = "AcDbShBox";
    frame.m_classAppName = "AcDbShHistory";
    frame.m_reactorHandles = {0xACD502u, 0xACD503u};
    frame.m_rawBytes = {0x10u, 0x20u, 0x30u, 0x40u};
    const std::size_t expectedBytes = sizeof(DRW_UnsupportedObject)
        + frame.m_reactorHandles.size() * sizeof(std::uint32_t)
        + frame.m_recordName.size() + 1u
        + frame.m_className.size() + 1u
        + frame.m_classAppName.size() + 1u
        + frame.m_rawBytes.size();
    iface.addUnsupportedObject(frame);
    if (data.acdsHistoryDwgFrameCaptureFailed
        || data.acdsHistoryDwgFrames.size() != 1u
        || data.acdsHistoryDwgFrames.front().m_handle != frame.m_handle
        || data.acdsHistoryDwgFrames.front().m_rawBytes != frame.m_rawBytes
        || data.acdsHistoryDwgFrameRetainedBytes != expectedBytes
        || data.dwgReadOutcome.opaqueViewCallbacks != 1u
        || data.dwgReadOutcome.opaqueFramesRetainedByAdapter != 1u) {
        return fail("AcDs history DWG frame was not bounded and retained");
    }

    DRW_UnsupportedObject revolveFrame = frame;
    revolveFrame.m_handle = 0xACD506u;
    revolveFrame.m_recordName = "ACSH_REVOLVE_CLASS";
    revolveFrame.m_className = "AcDbShRevolve";
    revolveFrame.m_rawBytes = {0xA5u, 0x5Au};
    iface.addUnsupportedObject(revolveFrame);
    if (data.acdsHistoryDwgFrameCaptureFailed
        || data.acdsHistoryDwgFrames.size() != 2u
        || data.acdsHistoryDwgFrames.back().m_handle != revolveFrame.m_handle
        || data.acdsHistoryDwgFrames.back().m_recordName
               != revolveFrame.m_recordName
        || data.acdsHistoryDwgFrames.back().m_rawBytes
               != revolveFrame.m_rawBytes) {
        return fail("opaque ACSH subclass frame was not retained");
    }

    DRW_UnsupportedObject entity = frame;
    entity.m_handle = 0xACD504u;
    entity.m_isEntity = true;
    iface.addUnsupportedObject(entity);
    DRW_UnsupportedObject unrelated;
    unrelated.m_handle = 0xACD505u;
    unrelated.m_recordName = "UNRELATED_OBJECT";
    iface.addUnsupportedObject(unrelated);
    DRW_UnsupportedObject viewportControl;
    viewportControl.m_version = DRW::AC1015;
    viewportControl.m_objectType =
        DRW_ViewportEntityHeader::kDwgControlType;
    viewportControl.m_recordName =
        DRW_UnsupportedObject::vportEntityHeaderControlRecordName();
    viewportControl.m_rawBytes = {0x01u, 0x02u};
    iface.addUnsupportedObject(viewportControl);
    if (data.acdsHistoryDwgFrames.size() != 2u
        || data.dwgReadOutcome.opaqueViewCallbacks != 4u
        || data.dwgReadOutcome.opaqueFramesRetainedByAdapter != 2u) {
        return fail("non-history opaque callbacks entered the AcDs frame store");
    }

    dx_data rejectedData;
    dx_iface rejectedIface;
    rejectedIface.cData = &rejectedData;
    rejectedData.dwgReadOutcome.attempted = true;
    rejectedData.acdsHistoryDwgFrameRetainedBytes =
        DRW::kMaxDxfBinaryPayloadBytes;
    rejectedIface.addUnsupportedObject(frame);
    if (!rejectedData.acdsHistoryDwgFrameCaptureFailed
        || !rejectedData.acdsHistoryDwgFrames.empty()
        || rejectedData.dwgReadOutcome.opaqueViewCallbacks != 1u
        || rejectedData.dwgReadOutcome.opaqueFramesRetainedByAdapter != 0u) {
        return fail("over-budget AcDs history DWG frame was not rejected");
    }

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::filesystem::path output =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-acds-history-dwg-frame-limit-"
           + std::to_string(nonce) + ".dxf");
    if (std::filesystem::exists(output))
        return fail("AcDs history frame guard output path unexpectedly exists");
    if (rejectedIface.fileExport(output.string(), DRW::AC1027, false,
                                 &rejectedData, true))
        return fail("export passed after rejected AcDs history frame capture");
    if (std::filesystem::exists(output)) {
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("rejected AcDs history frame capture published a DXF");
    }
    return true;
}
}
