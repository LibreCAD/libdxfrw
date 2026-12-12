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
template <typename DictionaryLookup>
bool verifyEmptyLayerStateOutputReadback(
        const std::filesystem::path& outputPath, const dx_data& source,
        bool mechanical, const DictionaryLookup& uniqueDictionary) {
    dx_iface outputReader;
    dx_data output;
    if (!outputReader.fileImport(outputPath.string(), &output, false)
        || output.sourceFormat != dx_source_format::DXF
        || output.sourceVersion != DRW::AC1024)
        return fail("empty LayerStates output did not parse on fresh readback");
    std::uint32_t outputControl = 0u;
    std::uint32_t outputExtensionHandle = 0u;
    if (!output.getLayerTableControlExtensionDictionary(
            outputControl, outputExtensionHandle))
        return fail("fresh output lost the LAYER_CONTROL extension edge");
    const DRW_Dictionary* outputExtension = uniqueDictionary(
        output, outputExtensionHandle);
    if (outputExtension == nullptr
        || outputExtension->m_entries.size() != 1u
        || outputExtension->m_entries.front().m_name != "ACAD_LAYERSTATES")
        return fail("fresh output changed the one-root LayerStates dictionary");
    const DRW_Dictionary* outputStates = uniqueDictionary(
        output, outputExtension->m_entries.front().m_handle);
    if (outputStates == nullptr
        || outputStates->parentHandle != outputExtension->handle
        || !outputStates->m_entries.empty()
        || outputStates->reactorHandles
            != std::vector<std::uint32_t>{outputExtension->handle}
        || std::any_of(output.xRecords.begin(), output.xRecords.end(),
            [outputStates](const DRW_XRecord& record) {
                return record.parentHandle == outputStates->handle;
            }))
        return fail("fresh output changed the empty child owner/reactor graph");
    if (mechanical) {
        const auto nodEntry = std::find_if(output.namedObjectDictionary.m_entries.begin(),
            output.namedObjectDictionary.m_entries.end(), [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_MATERIAL";
            });
        const auto* materialRoot = nodEntry == output.namedObjectDictionary.m_entries.end()
            ? nullptr : uniqueDictionary(output, nodEntry->m_handle);
        const auto global = std::find_if(output.materials.begin(), output.materials.end(),
            [](const DRW_Material& row) { return row.m_name == "Global"; });
        const auto sourceGlobal = std::find_if(source.materials.begin(), source.materials.end(),
            [](const DRW_Material& row) { return row.handle == 0x98u; });
        if (!materialRoot || materialRoot->m_entries.size() != 3u
            || global == output.materials.end() || sourceGlobal == source.materials.end()
            || global->parentHandle != materialRoot->handle
            || !dxfMaterial::sameBodyState(*sourceGlobal, *global)
            || global->extData.size() != 7u || !global->extData[0]
            || !global->extData[0]->stringEquals("ACAD") || !global->extData[1]
            || global->extData[1]->code() != 1070 || global->extData[1]->i_val() != -1
            || std::count_if(output.appIds.begin(), output.appIds.end(),
                [](const DRW_AppId& row) { return row.name == "ACAD"; }) != 1)
            return fail("fresh mechanical MATERIAL body or signed EED changed");
        const auto* materialExtension = uniqueDictionary(output, global->xDictHandle);
        if (!materialExtension || materialExtension->parentHandle != global->handle
            || materialExtension->m_entries.size() != 4u)
            return fail("fresh mechanical MATERIAL extension graph changed");
        for (const auto* name : {"BUMPTILE", "DIFFUSETILE", "OPACITYTILE", "REFLECTIONTILE"}) {
            const auto entry = std::find_if(materialExtension->m_entries.begin(),
                materialExtension->m_entries.end(), [name](const DRW_Dictionary::Entry& value) {
                    return value.m_name == name;
                });
            if (entry == materialExtension->m_entries.end())
                return fail("fresh mechanical MATERIAL TILE entry is missing");
            const auto record = std::find_if(output.xRecords.begin(), output.xRecords.end(),
                [&](const DRW_XRecord& value) { return value.handle == entry->m_handle; });
            if (record == output.xRecords.end() || record->parentHandle != materialExtension->handle
                || record->reactorHandles != std::vector<std::uint32_t>{materialExtension->handle}
                || record->m_dataEntries.size() != 2u
                || record->m_dataEntries[0].code() != 270 || record->m_dataEntries[0].i_val() != 1
                || record->m_dataEntries[1].code() != 271 || record->m_dataEntries[1].i_val() != 1)
                return fail("fresh mechanical MATERIAL TILE payload or links changed");
        }
    }
    return true;
}

bool physicalAc1024EmptyLayerStateRootOutputReadback(
        const std::filesystem::path& sourcePath) {
    dx_iface sourceReader;
    dx_data source;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1024)
        return fail("empty LayerStates witness is not an AC1024 DWG");

    std::uint32_t layerControl = 0u;
    std::uint32_t extensionHandle = 0u;
    if (!source.getLayerTableControlExtensionDictionary(
            layerControl, extensionHandle))
        return fail("empty LayerStates LAYER_CONTROL extension edge is absent");
    const auto uniqueDictionary = [](const dx_data& data,
                                    std::uint32_t handle) {
        const DRW_Dictionary* found = nullptr;
        for (const DRW_Dictionary& row : data.dictionaries) {
            if (row.handle != handle)
                continue;
            if (found != nullptr)
                return static_cast<const DRW_Dictionary*>(nullptr);
            found = &row;
        }
        return found;
    };
    const DRW_Dictionary* extension = uniqueDictionary(source, extensionHandle);
    if (extension == nullptr || extension->parentHandle != layerControl
        || extension->m_entries.size() != 1u
        || extension->m_entries.front().m_name != "ACAD_LAYERSTATES")
        return fail("AC1024 empty LayerStates extension is outside its one-root profile");
    const DRW_Dictionary* states = uniqueDictionary(
        source, extension->m_entries.front().m_handle);
    if (states == nullptr || states->handle == extension->handle
        || states->parentHandle != extension->handle
        || !states->m_entries.empty()
        || states->reactorHandles
            != std::vector<std::uint32_t>{extension->handle})
        return fail("AC1024 LayerStates child is not one empty, source-owned dictionary");
    auto mutableStates = std::find_if(source.dictionaries.begin(),
        source.dictionaries.end(), [states](const DRW_Dictionary& candidate) {
            return candidate.handle == states->handle;
        });
    auto mutableExtension = std::find_if(source.dictionaries.begin(),
        source.dictionaries.end(), [extension](const DRW_Dictionary& candidate) {
            return candidate.handle == extension->handle;
        });
    if (mutableStates == source.dictionaries.end()
        || mutableExtension == source.dictionaries.end()
        || !mutableExtension->hasDwgCommonLinkTail()
        || !mutableStates->hasDwgCommonLinkTail())
        return fail("empty LayerStates source dictionaries lack validated common links");
    const auto* extensionFrame =
        DxIfaceStandardDwgCaptureTestAccess::standardSourceFrame(
            source, source.importGeneration, extension->handle);
    const auto* statesFrame =
        DxIfaceStandardDwgCaptureTestAccess::standardSourceFrame(
            source, source.importGeneration, states->handle);
    if (extensionFrame == nullptr || statesFrame == nullptr
        || extensionFrame->m_objectType != 42u
        || statesFrame->m_objectType != 42u
        || extensionFrame->m_version != DRW::AC1024
        || statesFrame->m_version != DRW::AC1024
        || extensionFrame->m_isEntity || statesFrame->m_isEntity
        || extensionFrame->m_hasDataStorage || statesFrame->m_hasDataStorage)
        return fail("empty LayerStates dictionaries are not bound to exact AC1024 object frames");

    for (const bool binary : {false, true}) {
        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch().count();
        const std::filesystem::path outputPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-layerstates-empty-ac1024-"
               + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{outputPath};
        const std::string sentinel = "empty LayerStates output sentinel\n";
        {
            std::ofstream existing(outputPath,
                                   std::ios::binary | std::ios::trunc);
            if (!existing || !(existing << sentinel))
                return fail("could not seed empty LayerStates destination");
        }
        // The source-frame session belongs to the importing adapter.
        dx_iface& writer = sourceReader;
        writer.cData = &source;
        if (!DxIfaceStandardDwgCaptureTestAccess::prepareLayerStateOutput(
                writer, DRW::AC1024)
            || !DxIfaceStandardDwgCaptureTestAccess::layerStateOutputPrepared(
                writer)
            || DxIfaceStandardDwgCaptureTestAccess::layerStateOutputHasRecord(
                writer)
            || !DxIfaceStandardDwgCaptureTestAccess::layerStateDictionaryQueued(
                writer, extension->handle)
            || !DxIfaceStandardDwgCaptureTestAccess::layerStateDictionaryQueued(
                writer, states->handle))
            return fail("one-root empty AC1024 LayerStates profile was not admitted");

        const bool mechanical = DxIfaceStandardDwgCaptureTestAccess::
            mechanicalMaterialQualified(writer, source);
        if (mechanical) {
            auto material = std::find_if(source.materials.begin(), source.materials.end(),
                [](const DRW_Material& row) { return row.handle == 0x98u; });
            auto root = std::find_if(source.dictionaries.begin(), source.dictionaries.end(),
                [](const DRW_Dictionary& row) { return row.handle == 0x72u; });
            auto tile = std::find_if(source.xRecords.begin(), source.xRecords.end(),
                [](const DRW_XRecord& row) { return row.handle == 0x111u; });
            auto app = std::find_if(source.appIds.begin(), source.appIds.end(),
                [](const DRW_AppId& row) { return row.handle == 0x12u; });
            if (material == source.materials.end() || material->extData.size() < 2u
                || !material->extData[1] || root == source.dictionaries.end()
                || root->m_entries.empty() || tile == source.xRecords.end()
                || tile->m_dataEntries.empty() || app == source.appIds.end())
                return fail("mechanical MATERIAL fault controls lack source records");
            const auto reject = [&](auto& field, const auto& bad) {
                const auto saved = field;
                field = bad;
                const bool wrote = writer.fileExport(
                    outputPath.string(), DRW::AC1024, binary, &source, false, true,
                    dx_dxfSourceTextPolicy::RequireValidSource,
                    DRW::DxfTextWritePolicy::RequireLossless,
                    dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                    dx_dwgReadCompletenessPolicy::RequireComplete);
                field = saved;
                std::ifstream input(outputPath, std::ios::binary);
                const std::string retained{std::istreambuf_iterator<char>(input), {}};
                return !wrote && retained == sentinel
                    && DxIfaceStandardDwgCaptureTestAccess::mechanicalMaterialQualified(writer, source);
            };
            if (!reject(material->m_diffuseMapTransform[0], 1.0)
                || !reject(*material->extData[1], DRW_Variant(1070, std::int32_t{0}))
                || !reject(material->parentHandle, std::uint32_t{0x73u})
                || !reject(root->m_entries[0].m_handle, std::uint32_t{0x98u})
                || !reject(tile->m_dataEntries[0], DRW_Variant(270, 2))
                || !reject(app->name, std::string("OTHER")))
                return fail("mechanical MATERIAL mutation did not refuse atomically");
        }

        // A missing common-link receipt is not an empty tail. Both records
        // must retain their version-qualified source evidence.
        for (DRW_Dictionary* record : {&*mutableExtension, &*mutableStates}) {
            record->setDwgCommonLinkTailValidated(false);
            const bool prepared =
                DxIfaceStandardDwgCaptureTestAccess::prepareLayerStateOutput(
                    writer, DRW::AC1024)
                && DxIfaceStandardDwgCaptureTestAccess::layerStateOutputPrepared(writer);
            const bool wrote = writer.fileExport(
                outputPath.string(), DRW::AC1024, binary, &source, false, true,
                dx_dxfSourceTextPolicy::RequireValidSource,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::RequireComplete);
            record->setDwgCommonLinkTailValidated(true);
            std::ifstream existing(outputPath, std::ios::binary);
            const std::string retained{std::istreambuf_iterator<char>(existing), {}};
            if (prepared || wrote || retained != sentinel)
                return fail("unvalidated LayerStates common links did not refuse atomically");
        }
        // Keep the captured typed markers intact but extend each raw handle
        // stream by a whole byte.  The independent terminal-span observer
        // must reject it rather than treating an unknown byte as padding.
        for (const DRW_UnsupportedObject* captured : {extensionFrame, statesFrame}) {
            auto* raw = const_cast<DRW_UnsupportedObject*>(captured);
            const auto originalSize = raw->m_objectSize;
            const auto originalHandleBits = raw->m_bodyBitSize;
            raw->m_rawBytes.push_back(0u);
            ++raw->m_objectSize;
            raw->m_bodyBitSize += 8u;
            const bool prepared =
                DxIfaceStandardDwgCaptureTestAccess::prepareLayerStateOutput(
                    writer, DRW::AC1024)
                && DxIfaceStandardDwgCaptureTestAccess::layerStateOutputPrepared(writer);
            const bool wrote = writer.fileExport(
                outputPath.string(), DRW::AC1024, binary, &source, false, true,
                dx_dxfSourceTextPolicy::RequireValidSource,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::RequireComplete);
            raw->m_rawBytes.pop_back();
            raw->m_objectSize = originalSize;
            raw->m_bodyBitSize = originalHandleBits;
            std::ifstream existing(outputPath, std::ios::binary);
            const std::string retained{std::istreambuf_iterator<char>(existing), {}};
            if (prepared || wrote || retained != sentinel)
                return fail("unmodeled LayerStates handle tail did not refuse atomically");
        }

        // Bit offsets below are bound to the independently traced physical
        // AC1024 witness: root body 0..67, key 67..333, footer 333..350,
        // handles 350..390; child body 0..67, footer 67..68, handles 68..100.
        if (extensionFrame->m_handle != 0x2A2u || statesFrame->m_handle != 0x2A3u
            || extensionFrame->m_rawBytes.size() != 49u || extensionFrame->m_bodyBitSize != 42u
            || statesFrame->m_rawBytes.size() != 13u || statesFrame->m_bodyBitSize != 36u)
            return fail("LayerStates physical source no longer matches the witnessed bit spans");
        const auto setBits = [](std::vector<std::uint8_t>& bytes, std::size_t bit,
                                unsigned count, std::uint32_t value) {
            for (unsigned i = 0; i < count; ++i) {
                const auto position = bit + i;
                const auto mask = static_cast<std::uint8_t>(1u << (7u - position % 8u));
                auto& byte = bytes.at(position / 8u);
                byte = static_cast<std::uint8_t>((byte & ~mask)
                    | (((value >> (count - i - 1u)) & 1u) ? mask : 0u));
            }
        };
        const auto insertByte = [](const std::vector<std::uint8_t>& original,
                                   std::size_t at) {
            std::vector<std::uint8_t> result(original.size() + 1u, 0u);
            for (std::size_t bit = 0; bit < original.size() * 8u; ++bit) {
                const auto outputBit = bit < at ? bit : bit + 8u;
                if ((original[bit / 8u] & (1u << (7u - bit % 8u))) != 0u)
                    result[outputBit / 8u] |= static_cast<std::uint8_t>(
                        1u << (7u - outputBit % 8u));
            }
            return result;
        };
        const auto rejectRaw = [&](const DRW_UnsupportedObject* captured,
                                   const std::vector<std::uint8_t>& altered) {
            auto* raw = const_cast<DRW_UnsupportedObject*>(captured);
            const auto original = raw->m_rawBytes;
            const auto originalSize = raw->m_objectSize;
            raw->m_rawBytes = altered;
            raw->m_objectSize = static_cast<std::uint32_t>(altered.size());
            const bool prepared =
                DxIfaceStandardDwgCaptureTestAccess::prepareLayerStateOutput(
                    writer, DRW::AC1024)
                && DxIfaceStandardDwgCaptureTestAccess::layerStateOutputPrepared(writer);
            const bool wrote = writer.fileExport(
                outputPath.string(), DRW::AC1024, binary, &source, false, true,
                dx_dxfSourceTextPolicy::RequireValidSource,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::RequireComplete);
            raw->m_rawBytes = original;
            raw->m_objectSize = originalSize;
            std::ifstream previous(outputPath, std::ios::binary);
            const std::string retained{std::istreambuf_iterator<char>(previous), {}};
            return !prepared && !wrote && retained == sentinel;
        };
        // Simulate an originally captured unsupported source, not merely an
        // edit to an immutable baseline. The raw body, typed dictionary, and
        // its test-only baseline are changed together before preflight.
        const auto rejectOriginalCandidate = [&](DRW_Dictionary& record,
                const DRW_UnsupportedObject* captured,
                const DRW_Dictionary& changed,
                const std::vector<std::uint8_t>& altered) {
            auto* raw = const_cast<DRW_UnsupportedObject*>(captured);
            const auto originalRecord = record;
            const auto originalRaw = raw->m_rawBytes;
            std::shared_ptr<const DRW_TableEntry> previousBaseline;
            record = changed;
            raw->m_rawBytes = altered;
            if (!DxIfaceStandardDwgCaptureTestAccess::replaceStandardDictionaryBaseline(
                    source, record.handle,
                    std::make_shared<DRW_Dictionary>(record), previousBaseline)) {
                record = originalRecord;
                raw->m_rawBytes = originalRaw;
                return false;
            }
            const bool accepted =
                DxIfaceStandardDwgCaptureTestAccess::prepareLayerStateOutput(
                    writer, DRW::AC1024);
            const bool wrote = writer.fileExport(
                outputPath.string(), DRW::AC1024, binary, &source, false, true,
                dx_dxfSourceTextPolicy::RequireValidSource,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::RequireComplete);
            std::shared_ptr<const DRW_TableEntry> replacedBaseline;
            const bool restored = DxIfaceStandardDwgCaptureTestAccess::
                replaceStandardDictionaryBaseline(source, originalRecord.handle,
                    previousBaseline, replacedBaseline);
            record = originalRecord;
            raw->m_rawBytes = originalRaw;
            std::ifstream previous(outputPath, std::ios::binary);
            const std::string retained{std::istreambuf_iterator<char>(previous), {}};
            return restored && !accepted && !wrote && retained == sentinel;
        };
        for (const std::string& name : {std::string("acad_layerstates"),
                                        std::string("AcAd_LaYeRsTaTeS")}) {
            auto changed = *mutableExtension;
            changed.m_entries.front().m_name = name;
            auto altered = extensionFrame->m_rawBytes;
            for (std::size_t i = 0; i < name.size(); ++i)
                setBits(altered, 77u + i * 16u, 8u,
                        static_cast<unsigned char>(name[i]));
            if (!rejectOriginalCandidate(*mutableExtension, extensionFrame,
                                         changed, altered))
                return fail("case-variant LayerStates root fell through to generic output");
        }
        auto* const mutableExtensionRecord = &*mutableExtension;
        auto* const mutableStatesRecord = &*mutableStates;
        for (auto pair : {std::make_pair(mutableExtensionRecord, extensionFrame),
                          std::make_pair(mutableStatesRecord, statesFrame)}) {
            for (unsigned field = 0u; field != 2u; ++field) {
                auto changed = *pair.first;
                auto altered = pair.second->m_rawBytes;
                if (field == 0u) {
                    changed.hardOwner = changed.hardOwner == 0 ? 1 : 0;
                    setBits(altered, 59u, 8u, static_cast<std::uint32_t>(changed.hardOwner));
                } else {
                    changed.cloning = 2;
                    setBits(altered, 51u, 8u, 2u);
                }
                if (!rejectOriginalCandidate(*pair.first, pair.second,
                                             changed, altered))
                    return fail("unsupported original LayerStates dictionary fell through to generic output");
            }
        }
        struct WireFault {
            const DRW_UnsupportedObject* frame;
            std::size_t bit;
            unsigned width;
            std::uint32_t value;
        };
        const std::vector<WireFault> faults{
            {extensionFrame, 350u, 4u, 2u}, {extensionFrame, 358u, 8u, 3u},
            {extensionFrame, 366u, 4u, 3u}, {extensionFrame, 382u, 8u, 0xA4u},
            {statesFrame, 68u, 4u, 3u}, {statesFrame, 68u, 4u, 6u},
            {statesFrame, 76u, 4u, 2u}, {statesFrame, 92u, 8u, 0xA3u}
        };
        for (const auto& fault : faults) {
            auto altered = fault.frame->m_rawBytes;
            setBits(altered, fault.bit, fault.width, fault.value);
            if (!rejectRaw(fault.frame, altered))
                return fail("LayerStates owner/reactor/item wire corruption was accepted");
        }
        // Extra body bytes and an enlarged detached string stream must not be
        // mistaken for modeled fields even while the handle stream is intact.
        if (!rejectRaw(extensionFrame, insertByte(extensionFrame->m_rawBytes, 67u))
            || !rejectRaw(statesFrame, insertByte(statesFrame->m_rawBytes, 67u)))
            return fail("LayerStates unmodeled body gap was accepted");
        auto stringGap = insertByte(extensionFrame->m_rawBytes, 333u);
        setBits(stringGap, 341u, 8u, 0x12u); // 274-bit little-endian size
        setBits(stringGap, 349u, 8u, 0x01u);
        if (!rejectRaw(extensionFrame, stringGap))
            return fail("LayerStates unmodeled string gap was accepted");
        auto badFooter = extensionFrame->m_rawBytes;
        setBits(badFooter, 333u, 8u, 0x0Bu); // 267 instead of 266 bits
        if (!rejectRaw(extensionFrame, badFooter))
            return fail("LayerStates mismatched string footer was accepted");

        if (!DxIfaceStandardDwgCaptureTestAccess::prepareLayerStateOutput(
                writer, DRW::AC1024)
            || !DxIfaceStandardDwgCaptureTestAccess::layerStateOutputPrepared(writer))
            return fail("LayerStates source did not restore after raw mutation controls");

        auto* lateFrame = const_cast<DRW_UnsupportedObject*>(extensionFrame);
        const auto originalWire = lateFrame->m_rawBytes;
        setBits(lateFrame->m_rawBytes, 366u, 4u, 3u);
        const bool unchangedWithCorruption =
            DxIfaceStandardDwgCaptureTestAccess::layerStateSourceUnchanged(writer);
        lateFrame->m_rawBytes = originalWire;
        if (unchangedWithCorruption
            || !DxIfaceStandardDwgCaptureTestAccess::layerStateSourceUnchanged(writer))
            return fail("LayerStates post-prepare source recheck missed raw mutation or restoration");

        const std::uint32_t originalParent = mutableStates->parentHandle;
        mutableStates->parentHandle = DRW::NoHandle;
        const bool invalidWrote = writer.fileExport(
            outputPath.string(), DRW::AC1024, binary, &source, false, true,
            dx_dxfSourceTextPolicy::RequireValidSource,
            DRW::DxfTextWritePolicy::RequireLossless,
            dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
            dx_dwgReadCompletenessPolicy::RequireComplete);
        mutableStates->parentHandle = originalParent;
        if (invalidWrote)
            return fail("invalid empty LayerStates owner was emitted");
        {
            std::ifstream input(outputPath, std::ios::binary);
            const std::string retained{
                std::istreambuf_iterator<char>(input), {}};
            if (retained != sentinel)
                return fail("invalid empty LayerStates graph changed the destination");
        }
        if (!writer.fileExport(outputPath.string(), DRW::AC1024, binary,
                &source, false, true,
                dx_dxfSourceTextPolicy::RequireValidSource,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::RequireComplete))
            return fail("corrected empty LayerStates graph failed same-writer retry");

        if (!verifyEmptyLayerStateOutputReadback(
                outputPath, source, mechanical, uniqueDictionary))
            return false;
    }
    std::cerr << "Physical AC1024 empty LayerStates root passed: ASCII/Binary "
                 "source-frame admission, owner refusal, same-writer retry, "
                 "and fresh typed readback.\n";
    return true;
}

bool physicalAc1021EmptyLayerStateRootAdmission(
        const std::filesystem::path& sourcePath) {
    dx_iface sourceReader;
    dx_data source;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1021)
        return fail("empty LayerStates witness is not an AC1021 DWG");

    std::uint32_t layerControl = 0u;
    std::uint32_t extensionHandle = 0u;
    if (!source.getLayerTableControlExtensionDictionary(
            layerControl, extensionHandle))
        return fail("AC1021 LayerStates LAYER_CONTROL extension edge is absent");
    const auto uniqueDictionary = [](const dx_data& data,
                                    std::uint32_t handle) {
        const DRW_Dictionary* found = nullptr;
        for (const DRW_Dictionary& row : data.dictionaries) {
            if (row.handle != handle)
                continue;
            if (found != nullptr)
                return static_cast<const DRW_Dictionary*>(nullptr);
            found = &row;
        }
        return found;
    };
    const DRW_Dictionary* extension = uniqueDictionary(source, extensionHandle);
    const std::set<std::string> expectedRootNames =
        extension != nullptr && extension->m_entries.size() == 1u
        ? std::set<std::string>{"ACAD_LAYERSTATES"}
        : std::set<std::string>{"ACAD_LAYERFILTERS",
                                "ACAD_LAYERSTATES",
                                "ACLYDICTIONARY"};
    std::set<std::string> rootNames;
    if (extension == nullptr || extension->handle != extensionHandle
        || extension->parentHandle != layerControl
        || (extension->m_entries.size() != 1u
            && extension->m_entries.size() != 3u)
        || extension->m_entries.size() != expectedRootNames.size())
        return fail("AC1021 LayerStates extension is outside its one- or three-root profile");
    for (const DRW_Dictionary::Entry& entry : extension->m_entries)
        if (!rootNames.insert(entry.m_name).second)
            return fail("AC1021 LayerStates extension has a duplicate root key");
    if (rootNames != expectedRootNames)
        return fail("AC1021 LayerStates extension root set changed");
    const auto stateRoot = std::find_if(
        extension->m_entries.begin(), extension->m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_LAYERSTATES";
        });
    if (stateRoot == extension->m_entries.end())
        return fail("AC1021 ACAD_LAYERSTATES root is absent");
    const DRW_Dictionary* states = uniqueDictionary(source, stateRoot->m_handle);
    if (states == nullptr || states->handle == extension->handle
        || states->parentHandle != extension->handle
        || !states->m_entries.empty()
        || states->reactorHandles
            != std::vector<std::uint32_t>{extension->handle})
        return fail("AC1021 LayerStates child is not one empty owned dictionary");

    const auto hasSourceFrame = [&source](const DRW_Dictionary& dictionary) {
        const auto* frame =
            DxIfaceStandardDwgCaptureTestAccess::standardSourceFrame(
                source, source.importGeneration, dictionary.handle);
        return frame != nullptr && frame->m_objectType == 42u
            && frame->m_handle == dictionary.handle
            && frame->m_version == DRW::AC1021 && !frame->m_isEntity
            && !frame->m_hasDataStorage;
    };
    if (!hasSourceFrame(*extension) || !hasSourceFrame(*states))
        return fail("AC1021 LayerStates dictionaries are not source-frame bound");
    for (const DRW_Dictionary::Entry& entry : extension->m_entries) {
        if (entry.m_name == "ACAD_LAYERSTATES")
            continue;
        const DRW_Dictionary* companion = uniqueDictionary(source, entry.m_handle);
        if (companion == nullptr || companion->parentHandle != extension->handle
            || !companion->m_entries.empty()
            || companion->reactorHandles
                != std::vector<std::uint32_t>{extension->handle}
            || !hasSourceFrame(*companion))
            return fail("AC1021 LayerStates companion is not an empty source-bound dictionary");
    }

    dx_iface writer;
    writer.cData = &source;
    if (!DxIfaceStandardDwgCaptureTestAccess::prepareLayerStateOutput(
            writer, DRW::AC1024)
        || !DxIfaceStandardDwgCaptureTestAccess::layerStateOutputPrepared(
            writer)
        || DxIfaceStandardDwgCaptureTestAccess::layerStateOutputHasRecord(
            writer)
        || !DxIfaceStandardDwgCaptureTestAccess::layerStateSourceUnchanged(
            writer))
        return fail("source-qualified AC1021 empty LayerStates root was not admitted");
    for (const DRW_Dictionary& dictionary : source.dictionaries) {
        if (dictionary.handle == extension->handle
            || dictionary.handle == states->handle
            || dictionary.parentHandle == extension->handle) {
            if (!DxIfaceStandardDwgCaptureTestAccess::layerStateDictionaryQueued(
                    writer, dictionary.handle))
                return fail("AC1021 LayerStates admission omitted a rooted dictionary");
        }
    }

    DRW_Dictionary* mutableStates = nullptr;
    for (DRW_Dictionary& dictionary : source.dictionaries)
        if (dictionary.handle == states->handle)
            mutableStates = &dictionary;
    if (mutableStates == nullptr)
        return fail("AC1021 LayerStates child disappeared before mutation check");
    const std::uint32_t originalParent = mutableStates->parentHandle;
    mutableStates->parentHandle = DRW::NoHandle;
    const bool changedSourceRejected =
        !DxIfaceStandardDwgCaptureTestAccess::layerStateSourceUnchanged(writer);
    mutableStates->parentHandle = originalParent;
    if (!changedSourceRejected
        || !DxIfaceStandardDwgCaptureTestAccess::layerStateSourceUnchanged(
            writer))
        return fail("AC1021 LayerStates source mutation guard did not recover");

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch().count();
    const std::filesystem::path outputPath =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-layerstates-ac1021-strict-refusal-"
           + std::to_string(nonce) + ".dxf");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    } cleanup{outputPath};
    const std::string sentinel = "AC1021 strict-output sentinel\n";
    {
        std::ofstream existing(outputPath,
                               std::ios::binary | std::ios::trunc);
        if (!existing || !(existing << sentinel))
            return fail("could not seed AC1021 strict-output destination");
    }
    if (writer.fileExport(outputPath.string(), DRW::AC1024, false, &source,
            false, true, dx_dxfSourceTextPolicy::RequireValidSource,
            DRW::DxfTextWritePolicy::RequireLossless,
            dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
            dx_dwgReadCompletenessPolicy::RequireComplete))
        return fail("AC1021 whole-source output passed with unpreserved proxy caches");
    std::ifstream input(outputPath, std::ios::binary);
    const std::string retained{
        std::istreambuf_iterator<char>(input),
        std::istreambuf_iterator<char>()};
    if (retained != sentinel)
        return fail("AC1021 whole-source refusal replaced its destination");
    std::cerr << "Physical AC1021 empty LayerStates graph admission passed; "
                 "whole-source strict refusal remains atomic.\n";
    return true;
}

bool physicalAc1021LayerStateWireControls(const std::filesystem::path& sourcePath) {
    dx_iface reader;
    dx_data source;
    if (!reader.fileImport(sourcePath.string(), &source, false)
        || !DxIfaceStandardDwgCaptureTestAccess::ac1021LayerStateWireControls(reader, source))
        return fail("AC1021 LayerStates wire boundary controls failed");
    std::cout << "AC1021 LayerStates complete wire and correction controls passed.\n";
    return true;
}

bool physicalAc1024LayerStatesDependencyViews(const std::filesystem::path& sourcePath) {
    dx_iface reader;
    dx_data source;
    if (!reader.fileImport(sourcePath.string(), &source, false))
        return fail("LayerStates dependency-view source import failed");
    const auto scale = std::find_if(source.scales.begin(), source.scales.end(),
        [](const DRW_Scale& row) { return row.handle == 0x127u; });
    if (scale == source.scales.end()) return fail("source SCALE missing");
    const auto buildTables = [](bool binary, int fault) {
        std::ostringstream stream(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
        writer->setVersion("AC1024", true);
        writer->writeString(0, "TABLE"); writer->writeString(2, "APPID");
        writer->writeString(5, "9"); writer->writeString(330, "0");
        writer->writeString(100, "AcDbSymbolTable"); writer->writeInt16(70, 2);
        const auto row = [&](const char* handle, const char* name, const char* owner) {
            writer->writeString(0, "APPID"); writer->writeString(5, handle);
            writer->writeString(330, owner); writer->writeString(100, "AcDbSymbolTableRecord");
            writer->writeString(100, "AcDbRegAppTableRecord"); writer->writeString(2, name);
            writer->writeInt16(70, 0);
        };
        row(fault == 2 ? "13" : "12", fault == 1 ? "acad" : "ACAD", fault == 3 ? "A" : "9");
        if (fault == 4) row("13", "ACAD", "9");
        if (fault == 5) row("12", "OTHER", "9");
        writer->writeString(0, "ENDTAB");
        return stream.str();
    };
    const auto buildObjects = [&](bool binary, int fault) {
        std::ostringstream stream(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
        writer->setVersion("AC1024", true);
        const auto writeCompanion = [&]() {
            writer->writeString(0, "DICTIONARY"); writer->writeString(5, "ED");
            writer->writeString(102, "{ACAD_REACTORS"); writer->writeString(330, "D5");
            writer->writeString(102, "}"); writer->writeString(330, "D5");
            writer->writeString(100, "AcDbDictionary"); writer->writeInt16(280, 0);
            writer->writeInt16(281, 1); writer->writeString(1001, fault == 8 ? "OTHER" : "ACAD");
            writer->writeString(1000, fault == 9 ? "wrong" : "<All");
        };
        if (fault != 11) writeCompanion();
        if (fault == 10) writeCompanion();
        writer->writeString(0, "DICTIONARY"); writer->writeString(5, "24A");
        writer->writeString(330, "249"); writer->writeString(100, "AcDbDictionary");
        writer->writeInt16(280, 1); writer->writeInt16(281, 1);
        writer->writeString(3, "AcadLayerStateAnnoScale");
        writer->writeString(fault == 1 ? 350 : 360, "24B");
        const auto writeNested = [&]() {
            writer->writeString(0, "XRECORD"); writer->writeString(5, "24B");
            writer->writeString(102, "{ACAD_REACTORS"); writer->writeString(330, "24A");
            writer->writeString(102, "}"); writer->writeString(330, fault == 2 ? "249" : "24A");
            writer->writeString(100, "AcDbXrecord"); writer->writeInt16(280, 1);
            writer->writeString(330, fault == 3 ? "128" : "127");
        };
        writeNested();
        if (fault == 6) writeNested();
        if (fault != 7) {
            writer->writeString(0, "SCALE"); writer->writeString(5, "127");
            writer->writeString(102, "{ACAD_REACTORS");
            writer->writeString(330, fault == 5 ? "125" : "126");
            writer->writeString(102, "}"); writer->writeString(330, "126");
            writer->writeString(100, "AcDbScale"); writer->writeInt16(70, scale->flag);
            writer->writeString(300, fault == 4 ? "wrong" : scale->name);
            writer->writeDouble(140, scale->paperUnits); writer->writeDouble(141, scale->drawingUnits);
            writer->writeBool(290, scale->isUnitScale);
        }
        return stream.str();
    };
    for (bool binary : {false, true}) {
        const auto tables = buildTables(binary, 0);
        const auto objects = buildObjects(binary, 0);
        const auto inspect = [&](const std::string& tableBytes, const std::string& objectBytes) {
            const dxfRW::DxfTablesWriteView tableView{tableBytes, DRW::AC1024, binary,
                "UTF-8", dxfRW::DxfCompatibilityProfile::StandaloneSafe};
            const dxfRW::DxfObjectsWriteView objectView{objectBytes, DRW::AC1024, binary,
                "UTF-8", dxfRW::DxfCompatibilityProfile::StandaloneSafe};
            return DxIfaceStandardDwgCaptureTestAccess::inspectLayerStateDependencyViews(
                reader, source, tableView, objectView);
        };
        if (!inspect(tables, objects)) return fail("valid LayerStates dependency views refused");
        for (int fault = 1; fault <= 5; ++fault)
            if (inspect(buildTables(binary, fault), objects) || !inspect(tables, objects))
                return fail("APPID staged-view fault/retry failed");
        for (int fault = 1; fault <= 11; ++fault)
            if (inspect(tables, buildObjects(binary, fault)) || !inspect(tables, objects))
                return fail("nested LayerStates staged-view fault/retry failed");
        if (inspect(tables, objects.substr(0, objects.size() - 1u)) || !inspect(tables, objects))
            return fail("truncated LayerStates dependency view passed");
    }
    std::cerr << "AC1024 LayerStates staged dependency-view controls passed (ASCII/Binary).\n";
    return true;
}

bool physicalAc1024LayerStatesSourceGraphContext(const std::filesystem::path& sourcePath) {
    dx_iface reader;
    dx_data source;
    if (!reader.fileImport(sourcePath.string(), &source, false))
        return fail("LayerStates source graph witness import failed");
    if (!DxIfaceStandardDwgCaptureTestAccess::layerStateSourceGraphControls(reader, source))
        return fail("LayerStates source graph controls failed");
    std::cerr << "AC1024 LayerStates source graph mutation and retry controls passed.\n";
    return true;
}

bool physicalAc1024LayerStatesSourceAdmission(const std::filesystem::path& sourcePath) {
    dx_iface reader;
    dx_data source;
    if (!reader.fileImport(sourcePath.string(), &source, false)
        || !DxIfaceStandardDwgCaptureTestAccess::ac1024LayerStateAdmissionControls(
            reader, source))
        return fail("AC1024 LayerStates same-import admission controls failed");
    std::cerr << "AC1024 LayerStates same-import admission and retry controls passed.\n";
    return true;
}

bool physicalAc1024MechanicalGlobalMaterialEedWire(
        const std::filesystem::path& sourcePath) {
    dx_iface reader;
    dx_data source;
    if (!reader.fileImport(sourcePath.string(), &source, false)
        || !DxIfaceStandardDwgCaptureTestAccess::mechanicalGlobalMaterialEedWireControls(
            reader, source)
        || !DxIfaceStandardDwgCaptureTestAccess::mechanicalGlobalTileSourceControls(
            reader, source))
        return fail("AC1024 mechanical Global MATERIAL EED/TILE source controls failed");
    std::cerr << "AC1024 mechanical Global MATERIAL EED/TILE source controls passed.\n";
    return true;
}

#include "../p4_layerstates_real_writer_controls.h"

bool sameVariantValue(const DRW_Variant& left,
                      const DRW_Variant& right) {
    if (left.code() != right.code() || left.type() != right.type())
        return false;
    switch (left.type()) {
    case DRW_Variant::INTEGER: return left.i_val() == right.i_val();
    case DRW_Variant::INTEGER64: return left.i64_val() == right.i64_val();
    case DRW_Variant::DOUBLE: return left.d_val() == right.d_val();
    case DRW_Variant::STRING:
        return left.content.s != nullptr && right.content.s != nullptr
            && *left.content.s == *right.content.s;
    case DRW_Variant::BINARY:
        return left.binary() != nullptr && right.binary() != nullptr
            && *left.binary() == *right.binary();
    case DRW_Variant::COORD: {
        const auto* a = left.coord();
        const auto* b = right.coord();
        return a != nullptr && b != nullptr && a->x == b->x
            && a->y == b->y && a->z == b->z;
    }
    default: return false;
    }
}

#include "../p4_advmaterial_writer_controls.h"
#include "../p4_layout_output_controls.h"

bool physicalAc1024LayerStatesAppIdContext(
        const std::filesystem::path& sourcePath) {
    dx_iface reader;
    dx_data source;
    if (!reader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1024)
        return fail("LayerStates APPID context witness is not an AC1024 DWG");
    if (!DxIfaceStandardDwgCaptureTestAccess::layerStateAppIdContextControls(
            reader, source))
        return fail("LayerStates APPID same-import context controls failed");
    std::cerr << "AC1024 LayerStates APPID same-import controls passed.\n";
    return true;
}

bool physicalAc1024MaterialAppIdSourceCapture(
        const std::filesystem::path& sourcePath) {
    dx_iface reader;
    dx_data source;
    if (!reader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1024)
        return fail("MATERIAL APPID source witness is not an AC1024 DWG");
    if (!DxIfaceStandardDwgCaptureTestAccess::aerialMaterialAppIdSourceControls(
            reader, source)
        || !DxIfaceStandardDwgCaptureTestAccess::aerialGlobalMaterialEedSourceControls(
            reader, source))
        return fail("MATERIAL APPID/EED same-import source capture controls failed");
    for (std::size_t index = 1u;
         index < dx_ac1024_material_eed_wire::profiles.size(); ++index) {
        const auto handle = dx_ac1024_material_eed_wire::profiles[index].handle;
        if (!DxIfaceStandardDwgCaptureTestAccess::
                aerialOtherMaterialEedSourceControls(reader, source, handle))
            return fail("a non-Global MATERIAL EED source profile failed");
    }
    if (!DxIfaceStandardDwgCaptureTestAccess::aerialTileSourceControls(
            reader, source)
        || !DxIfaceStandardDwgCaptureTestAccess::aerialFbxAssetSourceControls(
            reader, source)
        || !DxIfaceStandardDwgCaptureTestAccess::aerialAdvMaterialSourceControls(
            reader, source))
        return fail("MATERIAL TILE/FBXASSET/ADVMATERIAL same-import source binding controls failed");
    if (!DxIfaceStandardDwgCaptureTestAccess::writeAerialMaterialAppIdSourceFrames(
            reader)
        || !DxIfaceStandardDwgCaptureTestAccess::
            writeAerialAdvMaterialSourceFrames(source))
        return fail("MATERIAL APPID raw frame capture failed");
    std::cerr << "AC1024 APPID, all seven MATERIAL EED, 36 TILE, six FBXASSET and "
                 "all six compact ADVMATERIAL "
                 "source-frame identity, span, graph, mutation, and retry controls passed.\n";
    return true;
}

bool physicalAc1024LayerStatesScaleClassContext(
        const std::filesystem::path& sourcePath) {
    dx_iface reader;
    dx_data source;
    if (!reader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1024)
        return fail("LayerStates SCALE class witness is not an AC1024 DWG");
    if (!DxIfaceStandardDwgCaptureTestAccess::layerStateScaleClassContextControls(
            reader, source))
        return fail("same-import SCALE class source context was not qualified");
    if (!DxIfaceStandardDwgCaptureTestAccess::layerStateScaleClassResetControls(
            reader, source))
        return fail("SCALE class source receipts survived a new import attempt");
    std::cerr << "AC1024 LayerStates SCALE class same-import controls passed.\n";
    return true;
}

bool physicalAc1024LayerStatesFallbackRefusal(
        const std::filesystem::path& sourcePath) {
    dx_iface reader;
    dx_data source;
    if (!reader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1024)
        return fail("LayerStates fallback witness is not an AC1024 DWG");
    std::uint32_t control = 0u, extensionHandle = 0u;
    if (!source.getLayerTableControlExtensionDictionary(control, extensionHandle))
        return fail("LayerStates fallback witness lacks its control edge");
    DRW_Dictionary* extension = nullptr;
    for (DRW_Dictionary& row : source.dictionaries) {
        if (row.handle != extensionHandle)
            continue;
        if (extension != nullptr)
            return fail("LayerStates fallback witness has duplicate roots");
        extension = &row;
    }
    if (extension == nullptr || extension->m_entries.size() != 3u)
        return fail("LayerStates fallback witness lacks its three roots");
    const auto original = extension->m_entries;
    const auto root = std::find_if(original.begin(), original.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_LAYERSTATES";
        });
    if (root == original.end())
        return fail("LayerStates fallback witness lacks its named root");
    const auto rootIndex = static_cast<std::size_t>(root - original.begin());
    dx_iface preflight;
    preflight.cData = &source;
    const auto refused = [&]() {
        return !DxIfaceStandardDwgCaptureTestAccess::prepareLayerStateOutput(
            preflight, DRW::AC1024);
    };
    if (!refused())
        return fail("unqualified three-root LayerStates source fell through");
    for (const std::string& name : {std::string("acad_layerstates"),
                                   std::string("AcAd_LayerStates")}) {
        extension->m_entries = original;
        extension->m_entries[rootIndex].m_name = name;
        if (!refused())
            return fail("case variant LayerStates source fell through");
    }
    extension->m_entries = original;
    extension->m_entries.push_back(original.front());
    if (!refused())
        return fail("expanded LayerStates source fell through");
    extension->m_entries = original;
    extension->m_entries.erase(extension->m_entries.begin()
        + static_cast<std::ptrdiff_t>((rootIndex + 1u) % original.size()));
    if (!refused())
        return fail("reduced LayerStates source fell through");
    extension->m_entries = original;
    extension->m_entries[rootIndex].m_name = "UNRELATED_ROOT";
    if (!refused())
        return fail("renamed source LayerStates root fell through");
    if (!DxIfaceStandardDwgCaptureTestAccess::unrelatedLayerStateBaselineSkips(
            preflight, source, extensionHandle) || !refused())
        return fail("unrelated baseline classification or restoration failed");
    extension->m_entries = original;
    extension->m_entries.erase(extension->m_entries.begin()
        + static_cast<std::ptrdiff_t>(rootIndex));
    if (!refused())
        return fail("removed source LayerStates root fell through");
    extension->m_entries = original;
    if (!refused())
        return fail("restored unqualified LayerStates source fell through");
    if (!DxIfaceStandardDwgCaptureTestAccess::prepareLayerStateOutput(
            preflight, DRW::AC1027))
        return fail("cross-version preflight was affected by the AC1024 target guard");
    const auto format = source.sourceFormat;
    source.sourceFormat = dx_source_format::DXF;
    if (!DxIfaceStandardDwgCaptureTestAccess::prepareLayerStateOutput(
            preflight, DRW::AC1024))
        return fail("DXF input was affected by the DWG fallback guard");
    source.sourceFormat = format;
    for (const bool binary : {false, true}) {
        const auto output = std::filesystem::temp_directory_path()
            / (std::string("libdxfrw-layerstates-fallback-refusal-")
                + std::to_string(std::chrono::steady_clock::now()
                    .time_since_epoch().count())
                + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() { std::error_code ignored; std::filesystem::remove(path, ignored); }
        } cleanup{output};
        const std::string sentinel = "LayerStates fallback destination sentinel\n";
        { std::ofstream existing(output, std::ios::binary | std::ios::trunc);
          if (!existing || !(existing << sentinel))
              return fail("could not seed LayerStates fallback destination"); }
        const auto exportSource = [&]() {
            return reader.fileExport(output.string(), DRW::AC1024, binary,
                &source, false, false, dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::RequireComplete);
        };
        const auto unchanged = [&]() {
            std::ifstream input(output, std::ios::binary);
            return std::string{std::istreambuf_iterator<char>(input), {}} == sentinel;
        };
        const auto ownerMode = extension->hardOwner;
        extension->hardOwner = 0;
        const bool invalidWrote = exportSource();
        extension->hardOwner = ownerMode;
        if (invalidWrote || !unchanged())
            return fail("invalid LayerStates export did not preserve the destination");
        if (exportSource() || !unchanged())
            return fail("unqualified LayerStates retry did not preserve the destination");
    }
    const DRW_Dictionary duplicateExtension = *extension;
    source.dictionaries.push_back(duplicateExtension);
    const bool duplicateRejected = refused();
    source.dictionaries.pop_back();
    if (!duplicateRejected || !refused())
        return fail("ambiguous LayerStates extension did not fail closed and retry");
    std::cerr << "AC1024 LayerStates fallback classification controls passed.\n";
    return true;
}

bool physicalLayerStateXrecordSourceAdmission(
        const std::filesystem::path& sourcePath) {
    dx_iface sourceReader;
    dx_data source;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1024)
        return fail("LayerStates XRECORD witness is not an AC1024 DWG");

    const auto uniqueDictionary = [](const dx_data& data,
                                     std::uint32_t handle) {
        const DRW_Dictionary* found = nullptr;
        for (const DRW_Dictionary& row : data.dictionaries) {
            if (row.handle != handle)
                continue;
            if (found != nullptr)
                return static_cast<const DRW_Dictionary*>(nullptr);
            found = &row;
        }
        return found;
    };
    const auto uniqueXRecord = [](const dx_data& data,
                                  std::uint32_t handle) {
        const DRW_XRecord* found = nullptr;
        for (const DRW_XRecord& row : data.xRecords) {
            if (row.handle != handle)
                continue;
            if (found != nullptr)
                return static_cast<const DRW_XRecord*>(nullptr);
            found = &row;
        }
        return found;
    };
    std::uint32_t layerControl = 0u;
    std::uint32_t extensionHandle = 0u;
    if (!source.getLayerTableControlExtensionDictionary(
            layerControl, extensionHandle))
        return fail("LayerStates LAYER_CONTROL extension edge is absent");
    const DRW_Dictionary* extension = uniqueDictionary(source, extensionHandle);
    if (extension == nullptr || extension->parentHandle != layerControl
        || extension->m_entries.size() != 3u)
        return fail("LayerStates extension dictionary is outside the three-root AC1024 source profile");
    const auto layerStatesRoot = std::find_if(
        extension->m_entries.begin(), extension->m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_LAYERSTATES";
        });
    if (layerStatesRoot == extension->m_entries.end()
        || std::count_if(extension->m_entries.begin(), extension->m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_LAYERSTATES";
            }) != 1u)
        return fail("LayerStates extension root key is absent or ambiguous");
    std::set<std::string> companionNames;
    std::vector<const DRW_Dictionary*> companions;
    for (const DRW_Dictionary::Entry& entry : extension->m_entries) {
        if (entry.m_name == "ACAD_LAYERSTATES")
            continue;
        if ((entry.m_name != "ACAD_LAYERFILTERS"
                && entry.m_name != "ACLYDICTIONARY")
            || !companionNames.insert(entry.m_name).second)
            return fail("LayerStates extension has an unadmitted companion key");
        const DRW_Dictionary* companion = uniqueDictionary(source, entry.m_handle);
        const DRW_UnsupportedObject* frame =
            DxIfaceStandardDwgCaptureTestAccess::standardSourceFrame(
                source, source.importGeneration, entry.m_handle);
        if (companion == nullptr || companion->parentHandle != extension->handle
            || !companion->m_entries.empty()
            || companion->reactorHandles
                != std::vector<std::uint32_t>{extension->handle}
            || frame == nullptr || frame->m_objectType != 42
            || frame->m_version != DRW::AC1024 || frame->m_isEntity
            || frame->m_hasDataStorage)
            return fail("LayerStates companion root is not one source-bound empty dictionary");
        companions.push_back(companion);
    }
    if (companionNames.size() != 2u)
        return fail("LayerStates companion-root set is incomplete");

    const DRW_Dictionary* states = uniqueDictionary(
        source, layerStatesRoot->m_handle);
    if (states == nullptr || states->parentHandle != extension->handle
        || states->m_entries.size() != 1u
        || states->reactorHandles
            != std::vector<std::uint32_t>{extension->handle})
        return fail("ACAD_LAYERSTATES child is outside the one-XRECORD source profile");
    const DRW_Dictionary::Entry& stateEntry = states->m_entries.front();
    const DRW_XRecord* stateRecord = uniqueXRecord(source, stateEntry.m_handle);
    const DRW_UnsupportedObject* recordFrame =
        DxIfaceStandardDwgCaptureTestAccess::standardSourceFrame(
            source, source.importGeneration, stateEntry.m_handle);
    if (stateRecord == nullptr || stateRecord->tType != DRW::XRECORD
        || stateRecord->parentHandle != states->handle
        || stateRecord->m_rawDataValid
        || stateRecord->hasDwgRawDataSourceRecord()
        || !stateRecord->hasDwgCommonLinkTail()
        || stateRecord->m_dataEntries.empty()
        || recordFrame == nullptr || recordFrame->m_objectType != 79
        || recordFrame->m_handle != stateRecord->handle
        || recordFrame->m_version != DRW::AC1024
        || recordFrame->m_isEntity || recordFrame->m_hasDataStorage)
        return fail("LayerStates XRECORD lacks a typed body or source-bound frame");
    const DRW_Dictionary* stateRecordExtension =
        stateRecord->xDictHandle == 0u ? nullptr
            : uniqueDictionary(source, stateRecord->xDictHandle);
    if (stateRecord->xDictHandle == DRW::NoHandle
        || (stateRecord->xDictHandle != 0u
            && (stateRecordExtension == nullptr
                || stateRecordExtension->parentHandle
                    != stateRecord->handle)))
        return fail("LayerStates XRECORD extension dictionary is absent or has the wrong owner");
    const DRW_XRecord* nestedLayerStateRecord = nullptr;
    const DRW_Scale* nestedScaleReference = nullptr;
    const DRW_Dictionary* scaleDictionary = nullptr;
    const auto nestedScaleReferenceValue =
        stateRecordExtension == nullptr
        ? std::vector<std::pair<int, std::uint32_t>>{}
        : [&]() {
            if (stateRecordExtension->m_entries.size() != 1u)
                return std::vector<std::pair<int, std::uint32_t>>{};
            const DRW_XRecord* nested = uniqueXRecord(
                source, stateRecordExtension->m_entries.front().m_handle);
            if (nested == nullptr
                || nested->parentHandle != stateRecordExtension->handle)
                return std::vector<std::pair<int, std::uint32_t>>{};
            nestedLayerStateRecord = nested;
            std::vector<std::pair<int, std::uint32_t>> references;
            for (const auto& reference : nested->m_handleValues)
                if (reference.first == 330)
                    references.push_back(reference);
            return references;
        }();
    const DRW_Dictionary::Entry* scaleRootEntry = nullptr;
    std::size_t scaleRootMatches = 0u;
    for (const DRW_Dictionary::Entry& entry :
         source.namedObjectDictionary.m_entries) {
        if (entry.m_name != "ACAD_SCALELIST")
            continue;
        scaleRootEntry = &entry;
        ++scaleRootMatches;
    }
    if (nestedLayerStateRecord == nullptr
        || nestedScaleReferenceValue.size() != 1u
        || nestedScaleReferenceValue.front().first != 330
        || scaleRootMatches != 1u || scaleRootEntry == nullptr)
        return fail("physical LayerStates XRECORD extension does not have one typed SCALE dependency and rooted scale list");
    for (const DRW_Scale& scale : source.scales)
        if (scale.handle == nestedScaleReferenceValue.front().second) {
            if (nestedScaleReference != nullptr)
                return fail("LayerStates SCALE target handle is ambiguous");
            nestedScaleReference = &scale;
        }
    scaleDictionary = uniqueDictionary(source, scaleRootEntry->m_handle);
    const DRW_UnsupportedObject* scaleFrame =
        nestedScaleReference == nullptr ? nullptr
            : DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrame(
                source, source.importGeneration,
                nestedScaleReference->handle);
    if (nestedScaleReference == nullptr || scaleFrame == nullptr
        || scaleFrame->m_recordName != "SCALE"
        || scaleFrame->m_className != "AcDbScale"
        || scaleFrame->m_handle != nestedScaleReference->handle
        || scaleFrame->m_version != DRW::AC1024 || scaleFrame->m_isEntity
        || scaleDictionary == nullptr
        || scaleDictionary->parentHandle
            != source.namedObjectDictionary.handle
        || nestedScaleReference->parentHandle != scaleDictionary->handle
        || scaleDictionary->m_entries.size() != source.scales.size())
        return fail("physical LayerStates nested SCALE dependency is not source-bound to the complete ACAD_SCALELIST owner graph");
    const auto group370 = std::find_if(
        stateRecord->m_dataEntries.begin(), stateRecord->m_dataEntries.end(),
        [](const DRW_Variant& value) { return value.code() == 370; });
    const auto group370Count = std::count_if(
        stateRecord->m_dataEntries.begin(), stateRecord->m_dataEntries.end(),
        [](const DRW_Variant& value) { return value.code() == 370; });
    if (group370 == stateRecord->m_dataEntries.end()
        || group370Count != 1u
        || group370->type() != DRW_Variant::INTEGER
        || group370->i_val() != -3) {
        std::cerr << "LayerStates group-370 witness: count=" << group370Count;
        if (group370 != stateRecord->m_dataEntries.end()) {
            std::cerr << " type=" << static_cast<int>(group370->type());
            if (group370->type() == DRW_Variant::INTEGER)
                std::cerr << " int=" << group370->i_val();
        }
        std::cerr << '\n';
        return fail("physical LayerStates XRECORD group 370 is not the witnessed Int16 value -3");
    }
    const auto layerReference = std::find_if(
        stateRecord->m_handleValues.begin(),
        stateRecord->m_handleValues.end(),
        [](const auto& reference) { return reference.first == 330; });
    const auto lineTypeReference = std::find_if(
        stateRecord->m_handleValues.begin(),
        stateRecord->m_handleValues.end(),
        [](const auto& reference) { return reference.first == 331; });
    const auto sourceLayer = layerReference
            == stateRecord->m_handleValues.end()
        ? source.layers.end()
        : std::find_if(source.layers.begin(), source.layers.end(),
            [&layerReference](const DRW_Layer& layer) {
                return layer.handle == layerReference->second;
            });
    const auto sourceLineType = lineTypeReference
            == stateRecord->m_handleValues.end()
        ? source.lineTypes.end()
        : std::find_if(source.lineTypes.begin(), source.lineTypes.end(),
            [&lineTypeReference](const DRW_LType& lineType) {
                return lineType.handle == lineTypeReference->second;
            });
    if (stateRecord->m_handleValues.size() != 2u
        || layerReference == stateRecord->m_handleValues.end()
        || lineTypeReference == stateRecord->m_handleValues.end()
        || layerReference->second != 16u || sourceLayer == source.layers.end()
        || sourceLayer->name != "0" || sourceLayer->parentHandle != layerControl
        || std::count_if(source.layers.begin(), source.layers.end(),
            [&layerReference](const DRW_Layer& layer) {
                return layer.handle == layerReference->second;
            }) != 1
        || lineTypeReference->second != 22u
        || sourceLineType == source.lineTypes.end()
        || sourceLineType->name != "Continuous"
        || std::count_if(source.lineTypes.begin(), source.lineTypes.end(),
            [&lineTypeReference](const DRW_LType& lineType) {
                return lineType.handle == lineTypeReference->second;
            }) != 1)
        return fail("physical LayerStates XRECORD group 330/331 dependencies are not the witnessed unique LAYER 0 and LTYPE Continuous records");

    dx_iface preflight;
    preflight.cData = &source;
    if (!DxIfaceStandardDwgCaptureTestAccess::prepareLayerStateOutput(
            preflight, DRW::AC1024)
        || !DxIfaceStandardDwgCaptureTestAccess::layerStateOutputPrepared(preflight)
        || !DxIfaceStandardDwgCaptureTestAccess::layerStateOutputHasRecord(preflight)
        || !DxIfaceStandardDwgCaptureTestAccess::layerStateDictionaryQueued(
            preflight, extension->handle)
        || !DxIfaceStandardDwgCaptureTestAccess::layerStateDictionaryQueued(
            preflight, states->handle)
        || !DxIfaceStandardDwgCaptureTestAccess::layerStateXRecordQueued(
            preflight, stateRecord->handle))
        return fail("source-qualified AC1024 LayerStates group-370 profile was not queued for output");
    for (const DRW_Dictionary* companion : companions)
        if (!DxIfaceStandardDwgCaptureTestAccess::layerStateDictionaryQueued(
                preflight, companion->handle))
            return fail("source-qualified LayerStates graph omitted a companion dictionary");

    class XRecordCodeDomainExporter final : public dx_iface {
    public:
        DRW_XRecord* record{nullptr};
        bool recordRefused{false};
        bool useLayerStateCompatibility{false};
        bool forceLayerStateCompatibility{false};
        bool layerStateCompatibilitySelected{false};
        unsigned objectAttempts{0u};
        std::string refusalCode;
        void writeHeader(DRW_Header&) override {}
        void writeBlocks() override {}
        void writeBlockRecords() override {}
        void writeEntities() override {}
        void writeLTypes() override {}
        void writeLayers() override {}
        void writeTextstyles() override {}
        void writeVports() override {}
        void writeViews() override {}
        void writeUCSs() override {}
        void writeDimstyles() override {}
        void writeAppId() override {}
        bool wantsDxfLayerTableControl() const override { return false; }
        void writeObjects() override {
            ++objectAttempts;
            layerStateCompatibilitySelected =
                record != nullptr
                && DxIfaceStandardDwgCaptureTestAccess::
                    layerStateCompatibilityRecord(*this, *record);
            const bool written = useLayerStateCompatibility
                    && (forceLayerStateCompatibility
                        || layerStateCompatibilitySelected)
                ? dxfW->writeXRecordLayerStateCompatibility(record)
                : dxfW->writeXRecord(record);
            recordRefused = !written;
            if (recordRefused)
                refusalCode = dxfW->getLastDiagnostic().code;
        }
        bool finalizeDxfWrite() override { return true; }
    } exporter;
    exporter.cData = &source;
    for (DRW_XRecord& record : source.xRecords)
        if (record.handle == stateRecord->handle)
            exporter.record = &record;
    if (exporter.record == nullptr)
        return fail("LayerStates XRECORD disappeared before DXF producer-profile test");
    if (!DxIfaceStandardDwgCaptureTestAccess::prepareLayerStateOutput(
            exporter, DRW::AC1024))
        return fail("source-bound LayerStates XRECORD did not prepare its adapter compatibility profile");
    const std::vector<DRW_Variant> sourceDataEntries =
        exporter.record->m_dataEntries;
    const std::vector<DRW_Variant> sourceValues = exporter.record->m_values;
    const auto sourceHandleValues = exporter.record->m_handleValues;
    const auto variantsUnchanged = [](const auto& expected,
                                      const auto& actual) {
        if (expected.size() != actual.size())
            return false;
        auto identity = [](std::uint32_t source, std::uint32_t& mapped) {
            mapped = source;
            return true;
        };
        std::vector<std::uint32_t> references;
        for (std::size_t index = 0u; index < expected.size(); ++index)
            if (!dx_standard_output::valueEqual(
                    expected[index], actual[index], identity, references))
                return false;
        return true;
    };

    for (const bool binary : {false, true}) {
        exporter.useLayerStateCompatibility = false;
        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        const std::filesystem::path outputPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-layerstates-group370-"
               + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{outputPath};
        const std::string sentinel =
            "LayerStates group-370 destination sentinel\n";
        {
            std::ofstream existing(outputPath,
                                   std::ios::binary | std::ios::trunc);
            if (!existing || !(existing << sentinel))
                return fail("could not seed LayerStates group-370 sentinel");
        }
        dxfRW codec(outputPath.string().c_str());
        DxIfaceStandardDwgCaptureTestAccess::attachDxfWriter(exporter, &codec);
        unsigned previousObjectAttempts = exporter.objectAttempts;
        for (unsigned attempt = 0u; attempt < 2u; ++attempt) {
            exporter.recordRefused = false;
            exporter.refusalCode.clear();
            const bool wrote = codec.write(&exporter, DRW::AC1024, binary);
            if (wrote || !exporter.recordRefused
                || exporter.refusalCode != "xrecord-application-code-domain"
                || exporter.objectAttempts <= previousObjectAttempts) {
                const DRW_OperationDiagnostic diagnostic =
                    codec.getLastDiagnostic();
                std::cerr << "LayerStates group-370 writer detail: wrote="
                          << wrote << " refused=" << exporter.recordRefused
                          << " code=" << exporter.refusalCode
                          << " objects=" << exporter.objectAttempts
                          << " diagnostic=" << diagnostic.code << ':'
                          << diagnostic.message << '\n';
                return fail("ordinary DXF XRECORD writer accepted the producer-compatibility group 370");
            }
            previousObjectAttempts = exporter.objectAttempts;
            std::ifstream input(outputPath, std::ios::binary);
            const std::string retained{
                std::istreambuf_iterator<char>(input), {}};
            if (retained != sentinel)
                return fail("group-370 refusal changed the existing DXF destination");
            if (!variantsUnchanged(sourceDataEntries,
                                   exporter.record->m_dataEntries)
                || !variantsUnchanged(sourceValues,
                                      exporter.record->m_values)
                || sourceHandleValues != exporter.record->m_handleValues)
                return fail("group-370 refusal changed retained source XRECORD fields");
        }

        exporter.useLayerStateCompatibility = true;
        exporter.recordRefused = false;
        exporter.refusalCode.clear();
        const bool oldTargetWrote = codec.write(
            &exporter, DRW::AC1021, binary);
        if (oldTargetWrote || !exporter.recordRefused
            || exporter.refusalCode != "xrecord-application-code-domain")
            return fail("LayerStates compatibility writer accepted group 370 for an AC1021 target");
        {
            std::ifstream input(outputPath, std::ios::binary);
            const std::string retained{
                std::istreambuf_iterator<char>(input), {}};
            if (retained != sentinel)
                return fail("old-target group-370 refusal changed the destination");
        }
        std::vector<DRW_Variant> invalidGroup370 = sourceDataEntries;
        auto invalid370 = std::find_if(invalidGroup370.begin(),
            invalidGroup370.end(), [](const DRW_Variant& value) {
                return value.code() == 370;
            });
        if (invalid370 == invalidGroup370.end())
            return fail("group-370 range control lost its source value");
        *invalid370 = DRW_Variant(370,
            static_cast<std::int32_t>(std::numeric_limits<std::int16_t>::max())
                + 1);
        exporter.record->m_dataEntries = invalidGroup370;
        exporter.forceLayerStateCompatibility = true;
        exporter.recordRefused = false;
        exporter.refusalCode.clear();
        const bool invalidWrote = codec.write(&exporter, DRW::AC1024, binary);
        if (invalidWrote || !exporter.recordRefused
            || exporter.layerStateCompatibilitySelected
            || exporter.refusalCode
                != "xrecord-layerstate-compatibility-value-kind")
            return fail("LayerStates group-370 compatibility failed to reject a stale source and out-of-range Int16");
        {
            std::ifstream input(outputPath, std::ios::binary);
            const std::string retained{
                std::istreambuf_iterator<char>(input), {}};
            if (retained != sentinel)
                return fail("invalid group-370 compatibility attempt changed the destination");
        }
        exporter.record->m_dataEntries = sourceDataEntries;
        exporter.forceLayerStateCompatibility = false;
        exporter.recordRefused = false;
        exporter.refusalCode.clear();
        if (!codec.write(&exporter, DRW::AC1024, binary)
            || exporter.recordRefused
            || !exporter.layerStateCompatibilitySelected)
            return fail("corrected LayerStates group-370 source did not retry successfully");
        {
            std::ifstream input(outputPath, std::ios::binary);
            const std::string emitted{
                std::istreambuf_iterator<char>(input), {}};
            if (emitted == sentinel || emitted.empty())
                return fail("successful LayerStates compatibility retry did not publish DXF bytes");
        }
        dx_iface outputReader;
        dx_data output;
        if (!outputReader.fileImport(outputPath.string(), &output, false))
            return fail("LayerStates compatibility output did not parse on fresh readback");
        const DRW_XRecord* actualRecord = nullptr;
        for (const DRW_XRecord& candidate : output.xRecords) {
            if (candidate.handle != stateRecord->handle)
                continue;
            if (actualRecord != nullptr)
                return fail("LayerStates compatibility readback duplicated the XRECORD identity");
            actualRecord = &candidate;
        }
        if (actualRecord == nullptr)
            return fail("LayerStates compatibility readback lost its XRECORD");
        auto identity = [](std::uint32_t sourceHandle,
                           std::uint32_t& emittedHandle) {
            emittedHandle = sourceHandle;
            return true;
        };
        std::vector<std::uint32_t> references;
        if (!dx_standard_output::equal(*exporter.record, *actualRecord,
                identity, references,
                dx_standard_output::NoLayerReferences{}, true)
            || !variantsUnchanged(sourceDataEntries,
                                  actualRecord->m_dataEntries)
            || !variantsUnchanged(sourceValues, actualRecord->m_values)
            || sourceHandleValues != actualRecord->m_handleValues)
            return fail("LayerStates compatibility output changed typed values, order, references or common fields");
    }

    std::vector<std::uint32_t> layerStateDictionaryHandles{
        extension->handle, states->handle,
        companions[0]->handle, companions[1]->handle};
    if (stateRecordExtension != nullptr)
        layerStateDictionaryHandles.push_back(stateRecordExtension->handle);
    dx_data graphProjection;
    if (!DxIfaceStandardDwgCaptureTestAccess::
            makeLayerStateOutputProjection(source, graphProjection,
                layerStateDictionaryHandles, stateRecord->handle))
        return fail("physical LayerStates graph could not form its test-only source projection");
    for (const bool binary : {false, true}) {
        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch().count();
        const std::filesystem::path outputPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-layerstates-production-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{outputPath};

        dx_iface writer;
        DRW_XRecord* projectionNestedRecord = nullptr;
        for (DRW_XRecord& candidate : graphProjection.xRecords)
            if (candidate.handle == nestedLayerStateRecord->handle) {
                if (projectionNestedRecord != nullptr)
                    return fail("LayerStates projection duplicated the nested XRECORD");
                projectionNestedRecord = &candidate;
            }
        if (projectionNestedRecord == nullptr
            || projectionNestedRecord->m_handleValues.empty())
            return fail("LayerStates projection lost the nested SCALE reference");
        const auto nestedHandleValues = projectionNestedRecord->m_handleValues;
        const std::string graphSentinel =
            "LayerStates graph destination sentinel\n";
        {
            std::ofstream existing(outputPath,
                                   std::ios::binary | std::ios::trunc);
            if (!existing || !(existing << graphSentinel))
                return fail("could not seed LayerStates graph destination sentinel");
        }
        projectionNestedRecord->m_handleValues.front().second = 0xdeadbeefu;
        const bool invalidGraphWrote = writer.fileExport(
            outputPath.string(), DRW::AC1024, binary,
            &graphProjection, false, false,
            dx_dxfSourceTextPolicy::Compatible,
            DRW::DxfTextWritePolicy::Compatible,
            dx_dxfProxyGraphicsPolicy::Compatible,
            dx_dwgReadCompletenessPolicy::AllowPartial);
        if (invalidGraphWrote
            || projectionNestedRecord->m_handleValues.front().second
                != 0xdeadbeefu)
            return fail("invalid LayerStates graph did not fail while preserving caller-owned source fields");
        {
            std::ifstream input(outputPath, std::ios::binary);
            const std::string retained{
                std::istreambuf_iterator<char>(input), {}};
            if (retained != graphSentinel)
                return fail("invalid LayerStates graph changed the existing destination");
        }
        projectionNestedRecord->m_handleValues = nestedHandleValues;
        if (!writer.fileExport(outputPath.string(), DRW::AC1024, binary,
                &graphProjection, false, false,
                dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::AllowPartial)) {
            std::cerr << "LayerStates production writer detail: "
                      << writer.extensionGraphFailureDetail() << '\n';
            return fail("physical LayerStates projected graph was refused by production fileExport");
        }
        for (const std::uint32_t handle : layerStateDictionaryHandles)
            if (!DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                    graphProjection, graphProjection.importGeneration, handle))
                return fail("production fileExport did not qualify a physical LayerStates dictionary identity");
        if (!DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                graphProjection, graphProjection.importGeneration,
                stateRecord->handle))
            return fail("production fileExport did not qualify the physical LayerStates XRECORD identity");

        dx_iface outputReader;
        dx_data output;
        if (!outputReader.fileImport(outputPath.string(), &output, false)
            || output.sourceFormat != dx_source_format::DXF
            || output.sourceVersion != DRW::AC1024)
            return fail("physical LayerStates production output did not freshly reimport as AC1024 DXF");

        std::uint32_t outputControl = 0u;
        std::uint32_t outputExtensionHandle = 0u;
        if (!output.getLayerTableControlExtensionDictionary(
                outputControl, outputExtensionHandle)
            || outputControl != layerControl
            || outputExtensionHandle != extension->handle)
            return fail("production LayerStates readback changed the LAYER_CONTROL extension edge");
        const DRW_Dictionary* outputExtension = uniqueDictionary(
            output, outputExtensionHandle);
        const DRW_Dictionary* outputStates = uniqueDictionary(
            output, states->handle);
        if (outputExtension == nullptr || outputStates == nullptr
            || outputExtension->parentHandle != outputControl
            || outputExtension->hardOwner != extension->hardOwner
            || outputExtension->cloning != extension->cloning
            || outputExtension->m_entries.size() != 3u
            || outputStates->parentHandle != outputExtension->handle
            || outputStates->m_entries.size() != 1u)
            return fail("production LayerStates graph changed root/control ownership or dictionary cardinality on readback");
        for (const DRW_Dictionary::Entry& sourceEntry : extension->m_entries) {
            const auto outputEntry = std::find_if(
                outputExtension->m_entries.begin(),
                outputExtension->m_entries.end(),
                [&sourceEntry](const DRW_Dictionary::Entry& candidate) {
                    return candidate.m_name == sourceEntry.m_name;
                });
            if (outputEntry == outputExtension->m_entries.end()
                || outputEntry->m_handle != sourceEntry.m_handle
                || outputEntry->m_dxfHandleCode
                    != DRW_Dictionary::Entry::DxfHandleCode::HardOwner)
                return fail("production LayerStates root key, identity, or hard-owner role changed on readback");
            const DRW_Dictionary* target = uniqueDictionary(
                output, outputEntry->m_handle);
            if (target == nullptr || target->parentHandle != outputExtension->handle
                || target->reactorHandles
                    != std::vector<std::uint32_t>{outputExtension->handle})
                return fail("production LayerStates root target owner/reactor closure changed on readback");
            if (sourceEntry.m_name != "ACAD_LAYERSTATES"
                && !target->m_entries.empty())
                return fail("production LayerStates companion dictionary is no longer empty on readback");
        }
        const DRW_Dictionary::Entry& sourceStateEntry = states->m_entries.front();
        const auto outputStateEntry = std::find_if(
            outputStates->m_entries.begin(), outputStates->m_entries.end(),
            [&sourceStateEntry](const DRW_Dictionary::Entry& candidate) {
                return candidate.m_name == sourceStateEntry.m_name;
            });
        const DRW_XRecord* outputRecord = uniqueXRecord(
            output, sourceStateEntry.m_handle);
        if (outputStateEntry == outputStates->m_entries.end()
            || outputStateEntry->m_handle != stateRecord->handle
            || outputRecord == nullptr
            || outputRecord->parentHandle != outputStates->handle
            || outputRecord->reactorHandles
                != std::vector<std::uint32_t>{outputStates->handle})
            return fail("production LayerStates XRECORD owner/reference closure changed on readback");
        auto graphIdentity = [](std::uint32_t sourceHandle,
                                std::uint32_t& emittedHandle) {
            emittedHandle = sourceHandle;
            return true;
        };
        std::vector<std::uint32_t> graphReferences;
        if (!dx_standard_output::equal(*stateRecord, *outputRecord,
                graphIdentity, graphReferences,
                dx_standard_output::NoLayerReferences{}, true)
            || !variantsUnchanged(stateRecord->m_dataEntries,
                                  outputRecord->m_dataEntries)
            || !variantsUnchanged(stateRecord->m_values,
                                  outputRecord->m_values)
            || stateRecord->m_handleValues != outputRecord->m_handleValues)
            return fail("production LayerStates graph output changed XRECORD fields, value order, or reference roles on readback");
        const auto outputLayer = std::find_if(
            output.layers.begin(), output.layers.end(),
            [&layerReference](const DRW_Layer& layer) {
                return layer.handle == layerReference->second;
            });
        const auto outputLineType = std::find_if(
            output.lineTypes.begin(), output.lineTypes.end(),
            [&lineTypeReference](const DRW_LType& lineType) {
                return lineType.handle == lineTypeReference->second;
            });
        if (outputLayer == output.layers.end()
            || outputLayer->name != sourceLayer->name
            || outputLineType == output.lineTypes.end()
            || outputLineType->name != sourceLineType->name)
            return fail("production LayerStates XRECORD handle payloads did not resolve to their exact LAYER/LTYPE identities on readback");
        if (stateRecordExtension != nullptr) {
            const DRW_Dictionary* outputRecordExtension = uniqueDictionary(
                output, stateRecordExtension->handle);
            auto dictionaryIdentity = [](std::uint32_t sourceHandle,
                                         std::uint32_t& emittedHandle) {
                emittedHandle = sourceHandle;
                return true;
            };
            std::vector<std::uint32_t> dictionaryReferences;
            if (outputRecordExtension == nullptr
                || outputRecordExtension->parentHandle != outputRecord->handle
                || !dx_standard_output::equal(*stateRecordExtension,
                    *outputRecordExtension, dictionaryIdentity,
                    dictionaryReferences))
                return fail("production LayerStates XRECORD extension dictionary did not preserve its exact owner/body on readback");
        }
        const DRW_XRecord* outputNestedLayerStateRecord = uniqueXRecord(
            output, nestedLayerStateRecord->handle);
        if (outputNestedLayerStateRecord == nullptr
            || outputNestedLayerStateRecord->parentHandle
                != stateRecordExtension->handle
            || outputNestedLayerStateRecord->m_handleValues
                != nestedLayerStateRecord->m_handleValues
            || !variantsUnchanged(nestedLayerStateRecord->m_dataEntries,
                outputNestedLayerStateRecord->m_dataEntries))
            return fail("production LayerStates nested XRECORD changed identity, owner, payload or handle references on readback");
        const auto outputScaleRootEntry = std::find_if(
            output.namedObjectDictionary.m_entries.begin(),
            output.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_SCALELIST";
            });
        const DRW_Dictionary* outputScaleDictionary =
            outputScaleRootEntry == output.namedObjectDictionary.m_entries.end()
            ? nullptr
            : uniqueDictionary(output, outputScaleRootEntry->m_handle);
        auto scaleDictionaryIdentity = [](
                std::uint32_t sourceHandle,
                std::uint32_t& emittedHandle) {
            emittedHandle = sourceHandle;
            return true;
        };
        std::vector<std::uint32_t> scaleDictionaryReferences;
        if (outputScaleRootEntry
                == output.namedObjectDictionary.m_entries.end()
            || outputScaleRootEntry->m_handle != scaleDictionary->handle
            || std::count_if(
                output.namedObjectDictionary.m_entries.begin(),
                output.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_SCALELIST";
                }) != 1u
            || outputScaleDictionary == nullptr
            || outputScaleDictionary->parentHandle
                != output.namedObjectDictionary.handle
            || outputScaleDictionary->m_entries.size()
                != scaleDictionary->m_entries.size()
            || output.scales.size() != source.scales.size()
            || !dx_standard_output::equal(*scaleDictionary,
                *outputScaleDictionary, scaleDictionaryIdentity,
                scaleDictionaryReferences))
            return fail("production LayerStates SCALE dependency did not retain its complete ACAD_SCALELIST root and owner closure");
        for (const DRW_Scale& expected : source.scales) {
            const auto actual = std::find_if(
                output.scales.begin(), output.scales.end(),
                [&expected](const DRW_Scale& candidate) {
                    return candidate.handle == expected.handle;
                });
            if (actual == output.scales.end()
                || actual->parentHandle != expected.parentHandle
                || actual->name != expected.name
                || actual->flag != expected.flag
                || actual->isUnitScale != expected.isUnitScale
                || actual->paperUnits != expected.paperUnits
                || actual->drawingUnits != expected.drawingUnits)
                return fail("production LayerStates output did not preserve every source SCALE identity and field");
        }
        std::cout << "Physical AC1024 LayerStates production "
                  << (binary ? "Binary" : "ASCII")
                  << " output/readback passed for the source-projected graph: LAYER_CONTROL, three LayerStates roots, nested XRECORD/SCALE dependency and complete ACAD_SCALELIST closure. The unrelated SUN owner outlier remains excluded and fail-closed.\n";
    }

    std::cout << "Physical AC1024 LayerStates group 370 is admitted only through the source-qualified producer-compatibility route; ordinary output remains fail-closed, and ASCII/Binary output roundtrips the exact XRECORD with destination preservation and corrected retry.\n";
    return true;
}

bool physicalAc1021LayerStateViewXrecordOutputReadback(
        const std::filesystem::path& sourcePath) {
    dx_iface sourceReader;
    dx_data source;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1021)
        return fail("LayerStates view XRECORD source is not an AC1021 DWG");
    std::uint32_t control = 0u, extensionHandle = 0u;
    if (!source.getLayerTableControlExtensionDictionary(
            control, extensionHandle))
        return fail("AC1021 LAYER_CONTROL extension edge is absent");
    const auto uniqueDictionary = [](const dx_data& data,
                                    std::uint32_t handle) {
        const DRW_Dictionary* result = nullptr;
        for (const DRW_Dictionary& row : data.dictionaries) {
            if (row.handle != handle)
                continue;
            if (result != nullptr)
                return static_cast<const DRW_Dictionary*>(nullptr);
            result = &row;
        }
        return result;
    };
    const auto uniqueXRecord = [](const dx_data& data,
                                  std::uint32_t handle) {
        const DRW_XRecord* result = nullptr;
        for (const DRW_XRecord& row : data.xRecords) {
            if (row.handle != handle)
                continue;
            if (result != nullptr)
                return static_cast<const DRW_XRecord*>(nullptr);
            result = &row;
        }
        return result;
    };
    const DRW_Dictionary* extension = uniqueDictionary(source, extensionHandle);
    if (extension == nullptr || extension->parentHandle != control
        || extension->m_entries.size() != 2u
        || !extension->hasCompleteDwgEntries())
        return fail("AC1021 LayerStates extension root is not the two-entry source profile");
    const auto root = std::find_if(extension->m_entries.begin(),
        extension->m_entries.end(), [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_LAYERSTATES";
        });
    const auto companionEntry = std::find_if(extension->m_entries.begin(),
        extension->m_entries.end(), [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_LAYERFILTERS";
        });
    if (root == extension->m_entries.end()
        || companionEntry == extension->m_entries.end())
        return fail("AC1021 LayerStates/LayerFilters root keys are incomplete");
    const DRW_Dictionary* states = uniqueDictionary(source, root->m_handle);
    const DRW_Dictionary* filters = uniqueDictionary(
        source, companionEntry->m_handle);
    if (states == nullptr || filters == nullptr
        || states->parentHandle != extensionHandle
        || states->reactorHandles != std::vector<std::uint32_t>{extensionHandle}
        || states->hardOwner != 0 || states->m_entries.size() != 1u
        || filters->parentHandle != extensionHandle
        || filters->reactorHandles
            != std::vector<std::uint32_t>{extensionHandle}
        || filters->hardOwner != 0 || !filters->m_entries.empty())
        return fail("AC1021 LayerStates child/companion dictionary roles are incomplete");
    const DRW_Dictionary::Entry& viewEntry = states->m_entries.front();
    const DRW_XRecord* record = uniqueXRecord(source, viewEntry.m_handle);
    const DRW_UnsupportedObject* frame =
        DxIfaceStandardDwgCaptureTestAccess::standardSourceFrame(
            source, source.importGeneration, viewEntry.m_handle);
    if (viewEntry.m_name != "ACAD_VIEWS_default"
        || record == nullptr || record->tType != DRW::XRECORD
        || record->parentHandle != states->handle || record->m_rawDataValid
        || record->hasDwgRawDataSourceRecord()
        || !record->hasDwgCommonLinkTail()
        || record->m_dataEntries.size() != 27u
        || record->m_handleValues.size() != 8u
        || frame == nullptr || frame->m_objectType != 79u
        || frame->m_handle != record->handle
        || frame->m_version != DRW::AC1021 || frame->m_isEntity
        || frame->m_hasDataStorage)
        return fail("AC1021 ACAD_VIEWS_default XRECORD is not one exact typed source frame");

    const auto referencedLayer = [&source, control](std::uint32_t handle) {
        const DRW_Layer* found = nullptr;
        for (const DRW_Layer& row : source.layers) {
            if (row.handle != handle)
                continue;
            if (found != nullptr || row.parentHandle != control)
                return static_cast<const DRW_Layer*>(nullptr);
            found = &row;
        }
        return found;
    };
    const auto referencedLType = [&source](std::uint32_t handle) {
        const DRW_LType* found = nullptr;
        for (const DRW_LType& row : source.lineTypes) {
            if (row.handle != handle)
                continue;
            if (found != nullptr)
                return static_cast<const DRW_LType*>(nullptr);
            found = &row;
        }
        return found;
    };
    std::size_t layerRefs = 0u, ltypeRefs = 0u;
    for (const auto& reference : record->m_handleValues) {
        if (reference.first == 330) {
            if (referencedLayer(reference.second) == nullptr)
                return fail("AC1021 LayerStates group 330 does not resolve uniquely to LAYER");
            ++layerRefs;
        } else if (reference.first == 331) {
            if (referencedLType(reference.second) == nullptr)
                return fail("AC1021 LayerStates group 331 does not resolve uniquely to LTYPE");
            ++ltypeRefs;
        } else {
            return fail("AC1021 LayerStates XRECORD contains an unsupported handle role");
        }
    }
    if (layerRefs != 4u || ltypeRefs != 4u)
        return fail("AC1021 LayerStates XRECORD handle-role census differs from 4 LAYER/4 LTYPE");

    class LateLayerStateMutation final : public dx_iface {
    public:
        bool mutateAfterObjects{false};
        std::uint32_t recordHandle{0u};
        int originalCloning{0};
        void writeObjects() override {
            dx_iface::writeObjects();
            if (!mutateAfterObjects || cData == nullptr)
                return;
            for (DRW_XRecord& row : cData->xRecords) {
                if (row.handle != recordHandle)
                    continue;
                row.m_cloning = originalCloning == 5 ? 4 : originalCloning + 1;
                return;
            }
        }
    } writer;
    writer.recordHandle = record->handle;
    writer.originalCloning = record->m_cloning;

    const auto verifyOutput = [&uniqueDictionary, &uniqueXRecord,
            &referencedLayer, &referencedLType, control, extensionHandle,
            extension, states, filters, record](
                const std::filesystem::path& path) {
        dx_iface reader;
        dx_data output;
        if (!reader.fileImport(path.string(), &output, false)
            || output.sourceFormat != dx_source_format::DXF
            || output.sourceVersion != DRW::AC1021)
            return fail("AC1021 LayerStates output failed fresh typed DXF import");
        std::uint32_t outputControl = 0u, outputExtensionHandle = 0u;
        if (!output.getLayerTableControlExtensionDictionary(
                outputControl, outputExtensionHandle)
            || outputControl != control
            || outputExtensionHandle != extensionHandle)
            return fail("AC1021 LayerStates output changed the LAYER_CONTROL extension link");
        const DRW_Dictionary* outputExtension = uniqueDictionary(
            output, outputExtensionHandle);
        const DRW_Dictionary* outputStates = uniqueDictionary(
            output, states->handle);
        const DRW_Dictionary* outputFilters = uniqueDictionary(
            output, filters->handle);
        if (outputExtension == nullptr || outputStates == nullptr
            || outputFilters == nullptr
            || outputExtension->m_entries.size() != 2u
            || outputStates->parentHandle != outputExtensionHandle
            || outputFilters->parentHandle != outputExtensionHandle
            || !outputFilters->m_entries.empty()
            || outputStates->m_entries.size() != 1u
            || outputStates->m_entries.front().m_name
                != "ACAD_VIEWS_default")
            return fail("AC1021 LayerStates output changed its root/dictionary graph");
        for (const DRW_Dictionary::Entry& expected : extension->m_entries) {
            const auto actual = std::find_if(outputExtension->m_entries.begin(),
                outputExtension->m_entries.end(), [&expected](
                    const DRW_Dictionary::Entry& entry) {
                        return entry.m_name == expected.m_name;
                    });
            if (actual == outputExtension->m_entries.end()
                || actual->m_handle != expected.m_handle
                || actual->m_dxfHandleCode
                    != DRW_Dictionary::Entry::DxfHandleCode::HardOwner)
                return fail("AC1021 LayerStates extension root key/role changed on readback");
        }
        const DRW_XRecord* outputRecord = uniqueXRecord(
            output, outputStates->m_entries.front().m_handle);
        if (outputRecord == nullptr
            || outputRecord->parentHandle != outputStates->handle
            || outputRecord->m_dataEntries.size()
                != record->m_dataEntries.size()
            || outputRecord->m_handleValues.size()
                != record->m_handleValues.size())
            return fail("AC1021 LayerStates XRECORD output body or owner is incomplete");
        for (std::size_t index = 0u; index < record->m_dataEntries.size();
             ++index) {
            const DRW_Variant& expected = record->m_dataEntries[index];
            const DRW_Variant& actual = outputRecord->m_dataEntries[index];
            if (expected.code() != actual.code())
                return fail("AC1021 LayerStates XRECORD payload order changed");
            if (expected.code() == 330 || expected.code() == 331) {
                const auto readHandle = [](const DRW_Variant& value,
                                           std::uint32_t& handle) {
                    if (value.type() == DRW_Variant::INTEGER64
                        && value.i64_val() >= 0
                        && static_cast<std::uint64_t>(value.i64_val())
                            <= std::numeric_limits<std::uint32_t>::max()) {
                        handle = static_cast<std::uint32_t>(value.i64_val());
                        return true;
                    }
                    if (value.type() == DRW_Variant::INTEGER
                        && value.i_val() >= 0) {
                        handle = static_cast<std::uint32_t>(value.i_val());
                        return true;
                    }
                    return false;
                };
                std::uint32_t expectedHandle = 0u, actualHandle = 0u;
                if (!readHandle(expected, expectedHandle)
                    || !readHandle(actual, actualHandle))
                    return fail("AC1021 LayerStates XRECORD handle value has an invalid type");
                const DRW_Layer* layer = expected.code() == 330
                    ? referencedLayer(expectedHandle) : nullptr;
                const DRW_LType* lineType = expected.code() == 331
                    ? referencedLType(expectedHandle) : nullptr;
                const bool matched = layer != nullptr
                    ? std::count_if(output.layers.begin(), output.layers.end(),
                        [layer, actualHandle](const DRW_Layer& candidate) {
                            return candidate.handle == actualHandle
                                && candidate.name == layer->name;
                        }) == 1u
                    : lineType != nullptr
                        && std::count_if(output.lineTypes.begin(),
                            output.lineTypes.end(), [lineType, actualHandle](
                                const DRW_LType& candidate) {
                                return candidate.handle == actualHandle
                                    && candidate.name == lineType->name;
                            }) == 1u;
                if (!matched)
                    return fail("AC1021 LayerStates XRECORD handle target did not resolve to the matching output table row");
            } else {
                auto identity = [](std::uint32_t input,
                                   std::uint32_t& mapped) {
                    mapped = input;
                    return true;
                };
                std::vector<std::uint32_t> references;
                if (!dx_standard_output::valueEqual(
                        expected, actual, identity, references))
                    return fail("AC1021 LayerStates XRECORD scalar payload changed on readback");
            }
        }
        if (outputRecord->reactorHandles.size() != 1u
            || outputRecord->reactorHandles.front() != outputStates->handle
            || outputStates->reactorHandles
                != std::vector<std::uint32_t>{outputExtension->handle})
            return fail("AC1021 LayerStates XRECORD dictionary/reactor roles changed on readback");
        for (std::size_t index = 0u;
             index < record->m_handleValues.size(); ++index) {
            const auto& expected = record->m_handleValues[index];
            const auto& actual = outputRecord->m_handleValues[index];
            if (expected.first != actual.first)
                return fail("AC1021 LayerStates XRECORD compatibility handle view changed order");
            if (expected.first == 330) {
                const DRW_Layer* layer = referencedLayer(expected.second);
                if (layer == nullptr
                    || std::count_if(output.layers.begin(), output.layers.end(),
                        [layer, &actual](const DRW_Layer& candidate) {
                            return candidate.handle == actual.second
                                && candidate.name == layer->name;
                        }) != 1u)
                    return fail("AC1021 LayerStates compatibility view lost a LAYER target");
            } else if (expected.first == 331) {
                const DRW_LType* lineType = referencedLType(expected.second);
                if (lineType == nullptr
                    || std::count_if(output.lineTypes.begin(),
                        output.lineTypes.end(), [lineType, &actual](
                            const DRW_LType& candidate) {
                            return candidate.handle == actual.second
                                && candidate.name == lineType->name;
                        }) != 1u)
                    return fail("AC1021 LayerStates compatibility view lost an LTYPE target");
            } else {
                return fail("AC1021 LayerStates compatibility view has an unsupported handle role");
            }
        }
        return true;
    };

    for (const bool binary : {false, true}) {
        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch().count();
        const std::filesystem::path outputPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-layerstate-view-ac1021-"
                + std::to_string(nonce)
                + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{outputPath};
        const std::string sentinel =
            "AC1021 LayerStates XRECORD sentinel\n";
        { std::ofstream existing(outputPath,
                std::ios::binary | std::ios::trunc);
          if (!existing || !(existing << sentinel))
              return fail("could not seed AC1021 LayerStates XRECORD sentinel"); }
        writer.mutateAfterObjects = true;
        const auto exportSource = [&]() {
            return writer.fileExport(outputPath.string(), DRW::AC1021,
                binary, &source, false, true,
                dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::AllowPartial);
        };
        if (exportSource())
            return fail("late AC1021 LayerStates XRECORD mutation was emitted");
        { std::ifstream input(outputPath, std::ios::binary);
          const std::string retained{
              std::istreambuf_iterator<char>(input), {}};
          if (retained != sentinel)
              return fail("rejected AC1021 LayerStates XRECORD changed the destination"); }
        auto mutableRecord = std::find_if(source.xRecords.begin(),
            source.xRecords.end(), [record](const DRW_XRecord& candidate) {
                return candidate.handle == record->handle;
            });
        if (mutableRecord == source.xRecords.end())
            return fail("AC1021 LayerStates XRECORD mutation target disappeared");
        mutableRecord->m_cloning = writer.originalCloning;
        writer.mutateAfterObjects = false;
        if (!exportSource() || !verifyOutput(outputPath)) {
            std::cerr << "AC1021 LayerStates XRECORD output detail: "
                      << writer.extensionGraphFailureDetail() << '\n';
            return fail("AC1021 LayerStates XRECORD correction/retry or readback failed");
        }
        auto mutableRoot = std::find_if(source.dictionaries.begin(), source.dictionaries.end(),
            [extensionHandle](const DRW_Dictionary& row) { return row.handle == extensionHandle; });
        if (mutableRoot == source.dictionaries.end() || mutableRoot->m_entries.size() != 2u)
            return fail("AC1021 LayerStates root disappeared before fallback control");
        auto target = std::find_if(mutableRoot->m_entries.begin(), mutableRoot->m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) { return entry.m_name == "ACAD_LAYERSTATES"; });
        if (target == mutableRoot->m_entries.end()) return fail("AC1021 LayerStates key missing");
        { std::ofstream existing(outputPath, std::ios::binary | std::ios::trunc); existing << sentinel; }
        const auto savedName = target->m_name;
        target->m_name = "OTHER";
        const bool rootRefused = !exportSource();
        target->m_name = savedName;
        std::ifstream retainedInput(outputPath, std::ios::binary);
        const std::string retained{std::istreambuf_iterator<char>(retainedInput), {}};
        retainedInput.close();
        if (!rootRefused || retained != sentinel || !exportSource() || !verifyOutput(outputPath))
            return fail("AC1021 changed LayerStates root did not preserve destination and retry");
    }
    std::cout << "Physical AC1021 LayerStates ACAD_VIEWS_default output/readback "
              << "PASS encodings=ASCII,Binary handles=4xLAYER,4xLTYPE "
              << "rollback=pass sameAdapterRetry=pass\n";
    return true;
}

bool physicalAc1021CurrentTableStyleStrict(
        const std::filesystem::path& sourcePath,
        const std::filesystem::path& outputDirectory) {
    std::filesystem::create_directories(outputDirectory);
    for (const bool binary : {false, true}) {
        dx_iface reader;
        dx_data source;
        if (!reader.fileImport(sourcePath.string(), &source, false))
            return fail("CTABLESTYLE witness import failed");
        auto variable = std::find_if(source.dictionaryVars.begin(), source.dictionaryVars.end(),
            [](const DRW_DictionaryVar& value) { return value.handle == 0x5acu; });
        auto dictionary = std::find_if(source.dictionaries.begin(), source.dictionaries.end(),
            [](const DRW_Dictionary& value) { return value.handle == 0x567u; });
        if (variable == source.dictionaryVars.end() || dictionary == source.dictionaries.end()
            || variable->m_value != "STANDARD" || dictionary->m_entries.size() != 1u
            || dictionary->m_entries.front().m_name != "Standard")
            return fail("CTABLESTYLE witness source graph changed");
        class LateCurrentStyleEdit final : public dx_iface {
        public:
            bool mutate{false};
            void writeObjects() override {
                dx_iface::writeObjects();
                if (!mutate || !cData) return;
                for (auto& value : cData->dictionaryVars)
                    if (value.handle == 0x5acu) value.m_value = "NO_SUCH_STYLE";
            }
        } writer;
        const auto output = outputDirectory / (binary ? "current-style-binary.dxf"
                                                       : "current-style-ascii.dxf");
        const std::string sentinel = "preserve CTABLESTYLE destination\n";
        const auto seed = [&]() {
            std::ofstream out(output, std::ios::binary | std::ios::trunc);
            out << sentinel;
            return static_cast<bool>(out);
        };
        const auto preserved = [&]() {
            std::ifstream in(output, std::ios::binary);
            return std::string(std::istreambuf_iterator<char>(in), {}) == sentinel;
        };
        const auto save = [&]() {
            return writer.fileExport(output.string(), DRW::AC1021, binary,
                &source, false, false, dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible, dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::RequireComplete);
        };
        variable->m_value = "NO_SUCH_STYLE";
        if (!seed() || save() || !preserved())
            return fail("unresolved CTABLESTYLE was not refused atomically");
        variable->m_value = "sTaNdArD";
        if (!save()) return fail("case-insensitive CTABLESTYLE retry failed");
        dx_iface outputReader;
        dx_data readback;
        if (!outputReader.fileImport(output.string(), &readback, false)
            || std::count_if(readback.dictionaryVars.begin(), readback.dictionaryVars.end(),
                [](const DRW_DictionaryVar& value) { return value.m_value == "sTaNdArD"; }) != 1)
            return fail("valid edited CTABLESTYLE value was not read back");
        const auto styleRoot = std::find_if(readback.namedObjectDictionary.m_entries.begin(),
            readback.namedObjectDictionary.m_entries.end(), [](const auto& entry) {
                return entry.m_name == "ACAD_TABLESTYLE";
            });
        if (styleRoot == readback.namedObjectDictionary.m_entries.end())
            return fail("readback TABLESTYLE root missing");
        const auto emittedDictionary = std::find_if(readback.dictionaries.begin(),
            readback.dictionaries.end(), [&](const DRW_Dictionary& value) {
                return value.handle == styleRoot->m_handle;
            });
        if (emittedDictionary == readback.dictionaries.end()
            || emittedDictionary->m_entries.size() != 1u
            || emittedDictionary->m_entries.front().m_name != "Standard")
            return fail("readback TABLESTYLE dictionary changed");
        const auto emittedStyle = std::find_if(readback.tableStyles.begin(),
            readback.tableStyles.end(), [&](const DRW_TableStyle& value) {
                return value.handle == emittedDictionary->m_entries.front().m_handle;
            });
        if (emittedStyle == readback.tableStyles.end()
            || emittedStyle->parentHandle != emittedDictionary->handle
            || emittedStyle->m_name != "Standard")
            return fail("readback CTABLESTYLE target identity or owner changed");
        auto alias = dictionary->m_entries.front();
        alias.m_name = "sTaNdArD";
        dictionary->m_entries.push_back(alias);
        if (!seed() || save() || !preserved())
            return fail("ambiguous TABLESTYLE key was not refused atomically");
        dictionary->m_entries.pop_back();
        if (!save()) return fail("TABLESTYLE alias correction did not retry");
        writer.mutate = true;
        if (!seed() || save() || !preserved())
            return fail("late CTABLESTYLE mutation was not refused atomically");
        writer.mutate = false;
        variable->m_value = "sTaNdArD";
        if (!save()) return fail("late CTABLESTYLE correction did not retry");
    }
    std::cout << "AC1021 strict CTABLESTYLE closure PASS ASCII,Binary rollback,retry\n";
    return true;
}
}
