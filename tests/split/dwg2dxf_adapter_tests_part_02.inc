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
bool DxIfaceStandardDwgCaptureTestAccess::makeAc1021EmptyLayerExtensionProjection(
            dx_data& data,  std::uint32_t layerHandle,
            std::uint32_t dictionaryHandle) {
        if (data.sourceFormat != dx_source_format::DWG
            || data.sourceVersion != DRW::AC1021
            || data.importGeneration == 0u)
            return false;
        auto layer = std::find_if(data.layers.begin(), data.layers.end(),
            [layerHandle](const DRW_Layer& candidate) {
                return candidate.handle == layerHandle;
            });
        const auto dictionary = std::find_if(data.dictionaries.begin(),
            data.dictionaries.end(), [dictionaryHandle](
                const DRW_Dictionary& candidate) {
                return candidate.handle == dictionaryHandle;
            });
        const dx_data::StandardDwgFrameKey key{
            data.importGeneration, dictionaryHandle};
        const auto frame = data.m_standardDwgObjectFrames.find(key);
        if (layer == data.layers.end() || layer->xDictHandle != dictionaryHandle
            || dictionary == data.dictionaries.end()
            || dictionary->parentHandle != layerHandle
            || !dictionary->m_entries.empty()
            || frame == data.m_standardDwgObjectFrames.end()
            || frame->second.raw.m_objectType != 42u
            || !frame->second.payloadMatched || frame->second.opaquePayload)
            return false;
        const DRW_Dictionary savedDictionary = *dictionary;
        const dx_data::StandardDwgObjectFrame savedFrame = frame->second;
        const bool hasIdentity =
            data.m_opaqueDwgSourceFrameIdentities.count(key) == 1u;
        std::vector<decltype(data.m_standardDwgObjectOrdinals)::value_type>
            savedOrdinals;
        for (const auto& ordinal : data.m_standardDwgObjectOrdinals)
            if (ordinal.second == dictionaryHandle)
                savedOrdinals.push_back(ordinal);

        std::uint32_t layerControl = 0u, layerExtension = 0u;
        if (!makeEmptyAc1021LayerStateProjection(
                data, layerControl, layerExtension))
            return false;
        layer = std::find_if(data.layers.begin(), data.layers.end(),
            [layerHandle](const DRW_Layer& candidate) {
                return candidate.handle == layerHandle;
            });
        if (layer == data.layers.end())
            return false;
        layer->xDictHandle = dictionaryHandle;
        data.dictionaries.push_back(savedDictionary);
        data.m_standardDwgObjectFrames.emplace(key, savedFrame);
        if (hasIdentity)
            data.m_opaqueDwgSourceFrameIdentities.insert(key);
        for (const auto& ordinal : savedOrdinals)
            data.m_standardDwgObjectOrdinals.emplace(ordinal);
        return true;
    }

bool DxIfaceStandardDwgCaptureTestAccess::ac1021LayerStateWireControls(dx_iface& iface,  dx_data& data) {
        iface.cData = &data;
        const auto prepare = [&]() {
            return iface.prepareDwgLayerStateOutput(DRW::AC1021, false)
                && iface.m_dwgLayerStateOutputPrepared;
        };
        if (!prepare()) return false;
        const auto mutateBit = [&](std::uint32_t handle, std::size_t bit) {
            const auto at = data.m_standardDwgObjectFrames.find({data.importGeneration, handle});
            if (at == data.m_standardDwgObjectFrames.end()
                || bit / 8u >= at->second.raw.m_rawBytes.size()) return false;
            auto& byte = at->second.raw.m_rawBytes[bit / 8u];
            const auto saved = byte;
            byte ^= static_cast<std::uint8_t>(0x80u >> (bit % 8u));
            const bool lateRefused = !iface.hasUnchangedDwgLayerStateOutputSource();
            const bool refused = !iface.prepareDwgLayerStateOutput(DRW::AC1021, false);
            byte = saved;
            return lateRefused && refused && prepare();
        };
        const std::pair<std::uint32_t, std::size_t> faults[] = {
            {0x59bu, 0u}, {0x59bu, 10u}, {0x59bu, 61u}, {0x59bu, 99u},
            {0x59bu, 647u}, {0x59bu, 664u}, {0x59bu, 680u}, {0x59bu, 704u},
            {0x59cu, 422u}, {0x59cu, 430u}, {0x59cu, 454u},
            {0x5e5u, 99u}, {0x5e5u, 100u}, {0x5e5u, 116u},
            {0x5e3u, 100u}, {0x5e3u, 1868u}, {0x5e3u, 1884u}};
        for (const auto& fault : faults)
            if (!mutateBit(fault.first, fault.second)) {
                std::cerr << "AC1021 wire fault was not refused: " << std::hex
                          << fault.first << std::dec << ":" << fault.second << '\n';
                return false;
            }
        for (const auto handle : {0x59bu, 0x59cu, 0x5e5u, 0x5e3u}) {
            const auto at = data.m_standardDwgObjectFrames.find({data.importGeneration, handle});
            if (at == data.m_standardDwgObjectFrames.end()) return false;
            auto& raw = at->second.raw;
            const auto originalSize = raw.m_objectSize;
            raw.m_rawBytes.push_back(0u); ++raw.m_objectSize;
            const bool extraRejected = !iface.prepareDwgLayerStateOutput(DRW::AC1021, false);
            raw.m_rawBytes.pop_back(); raw.m_objectSize = originalSize;
            if (!extraRejected || !prepare()) return false;
            const auto last = raw.m_rawBytes.back();
            raw.m_rawBytes.pop_back(); --raw.m_objectSize;
            const bool truncatedRejected = !iface.prepareDwgLayerStateOutput(DRW::AC1021, false);
            raw.m_rawBytes.push_back(last); raw.m_objectSize = originalSize;
            if (!truncatedRejected || !prepare()) return false;
        }
        auto root = std::find_if(data.dictionaries.begin(), data.dictionaries.end(),
            [](const DRW_Dictionary& dictionary) { return dictionary.handle == 0x59bu; });
        if (root == data.dictionaries.end() || root->m_entries.size() != 2u) return false;
        const auto entries = root->m_entries;
        for (int fault = 0; fault < 3; ++fault) {
            if (fault == 0) root->m_entries.pop_back();
            else if (fault == 1) root->m_entries[1].m_name = "OTHER";
            else root->m_entries.push_back({"OTHER", 0x1234u});
            const bool refused = !iface.prepareDwgLayerStateOutput(DRW::AC1021, false);
            root->m_entries = entries;
            if (!refused || !prepare()) return false;
        }
        const auto originalDictionaries = data.dictionaries;
        data.dictionaries.erase(root);
        const bool missingRefused = !iface.prepareDwgLayerStateOutput(DRW::AC1021, false);
        data.dictionaries = originalDictionaries;
        if (!missingRefused || !prepare()) return false;
        auto frame = data.m_standardDwgObjectFrames.find({data.importGeneration, 0x59bu});
        if (frame == data.m_standardDwgObjectFrames.end()) return false;
        auto& pub = frame->second.publication.m_sourceMapOrdinal;
        auto& membership = frame->second.dictionaryMembership.m_sourceMapOrdinal;
        const auto oldPub = pub, oldMembership = membership;
        ++pub; ++membership;
        const bool staleRefused = !iface.prepareDwgLayerStateOutput(DRW::AC1021, false);
        pub = oldPub; membership = oldMembership;
        return staleRefused && prepare();
    }

bool DxIfaceStandardDwgCaptureTestAccess::layerStateSourceGraphControls(dx_iface& iface,  dx_data& data) {
        iface.cData = &data;
        const auto qualified = [&]() { return iface.hasConsistentAc1024LayerStateSourceGraph(); };
        if (!qualified()) { std::cerr << "source graph baseline failed\n"; return false; }
        dx_iface other; other.cData = &data;
        if (other.hasConsistentAc1024LayerStateSourceGraph()) return false;
        const auto rejectAndRestore = [&](auto& field, const auto& bad) {
            const auto saved = field;
            field = bad;
            const bool rejected = !qualified();
            field = saved;
            return rejected && qualified();
        };
        auto root = std::find_if(data.dictionaries.begin(), data.dictionaries.end(),
            [](const DRW_Dictionary& d) { return d.handle == 0xd5u; });
        auto state = std::find_if(data.dictionaries.begin(), data.dictionaries.end(),
            [](const DRW_Dictionary& d) { return d.handle == 0x1b8u; });
        auto record = std::find_if(data.xRecords.begin(), data.xRecords.end(),
            [](const DRW_XRecord& r) { return r.handle == 0x249u; });
        auto scale = std::find_if(data.scales.begin(), data.scales.end(),
            [](const DRW_Scale& row) { return row.handle == 0x127u; });
        auto app = std::find_if(data.appIds.begin(), data.appIds.end(),
            [](const DRW_AppId& row) { return row.handle == 0x12u; });
        if (root == data.dictionaries.end() || state == data.dictionaries.end()
            || record == data.xRecords.end() || scale == data.scales.end()
            || app == data.appIds.end() || root->m_entries.size() != 3u
            || state->m_entries.empty() || record->m_handleValues.size() != 2u) return false;
        if (!rejectAndRestore(root->m_entries[1].m_name, std::string("acad_layerstates"))
            || !rejectAndRestore(root->m_entries[1].m_handle, std::uint32_t{0xedu})
            || !rejectAndRestore(state->parentHandle, std::uint32_t{0xeeu})
            || !rejectAndRestore(record->m_handleValues[0].second, std::uint32_t{0x11u})
            || !rejectAndRestore(record->xDictHandle, std::uint32_t{0x24bu})
            || !rejectAndRestore(scale->parentHandle, std::uint32_t{0x127u})
            || !rejectAndRestore(app->name, std::string("OTHER"))
            || !rejectAndRestore(app->parentHandle, std::uint32_t{0x0au})) return false;
        auto& appIdBytes = iface.m_dwgAerialMaterialAppId.raw.m_rawBytes;
        auto& controlBytes = iface.m_dwgAerialMaterialAppIdControl.raw.m_rawBytes;
        auto& controlMembers = iface.m_dwgAerialMaterialAppIdControl.publication.m_controlHandles;
        if (appIdBytes.empty() || controlBytes.empty() || controlMembers.empty()
            || !rejectAndRestore(appIdBytes.front(),
                                 static_cast<std::uint8_t>(appIdBytes.front() ^ 1u))
            || !rejectAndRestore(controlBytes.front(),
                                 static_cast<std::uint8_t>(controlBytes.front() ^ 1u))
            || !rejectAndRestore(controlMembers.front(), std::uint32_t{0x13u}))
            return false;
        const auto badWire = [&](std::uint32_t handle, std::size_t bit, bool opaque) {
            auto key = dx_data::StandardDwgFrameKey{data.importGeneration, handle};
            auto standard = data.m_standardDwgObjectFrames.find(key);
            auto scaleFrame = data.m_opaqueDwgSourceFrames.find(key);
            DRW_UnsupportedObject* raw = opaque
                ? (scaleFrame == data.m_opaqueDwgSourceFrames.end() ? nullptr : &scaleFrame->second)
                : (standard == data.m_standardDwgObjectFrames.end() ? nullptr : &standard->second.raw);
            if (!raw || bit / 8u >= raw->m_rawBytes.size()) return false;
            auto& byte = raw->m_rawBytes[bit / 8u];
            return rejectAndRestore(byte, static_cast<std::uint8_t>(byte ^ (0x80u >> (bit % 8u))));
        };
        if (!badWire(0xd5u, 859u, false) || !badWire(0xcu, 4597u, false)
            || !badWire(0x249u, 248u, false) || !badWire(0x24bu, 80u, false)
            || !badWire(0x127u, 49u, true)) return false;
        auto captured = data.m_standardDwgObjectFrames.find({data.importGeneration, 0xd5u});
        auto publication = iface.m_dwgLayerStateScalePublications.find(0x127u);
        if (captured == data.m_standardDwgObjectFrames.end()
            || publication == iface.m_dwgLayerStateScalePublications.end()) return false;
        if (!rejectAndRestore(captured->second.sourceProfileBound, false)
            || !rejectAndRestore(captured->second.publicationSeen, false)
            || !rejectAndRestore(captured->second.publication.m_sourceMapOrdinal,
                                 captured->second.publication.m_sourceMapOrdinal + 1u)
            || !rejectAndRestore(captured->second.dictionaryMembership.m_complete, false)
            || !rejectAndRestore(captured->second.textDecodeIssues, std::uint32_t{1u})
            || !rejectAndRestore(publication->second.generation, data.importGeneration + 1u))
            return false;
        auto& pubOrdinal = captured->second.publication.m_sourceMapOrdinal;
        auto& membershipOrdinal = captured->second.dictionaryMembership.m_sourceMapOrdinal;
        const auto oldPubOrdinal = pubOrdinal;
        const auto oldMembershipOrdinal = membershipOrdinal;
        ++pubOrdinal;
        ++membershipOrdinal;
        const bool coupledOrdinalsRejected = !qualified();
        pubOrdinal = oldPubOrdinal;
        membershipOrdinal = oldMembershipOrdinal;
        if (!coupledOrdinalsRejected || !qualified()) return false;
        const auto duplicateScale = *scale;
        data.scales.push_back(duplicateScale);
        const bool duplicateScaleRejected = !qualified();
        data.scales.pop_back();
        if (!duplicateScaleRejected || !qualified()) return false;
        auto layer = std::find_if(data.layers.begin(), data.layers.end(),
            [](const DRW_Layer& row) { return row.handle == 0x10u; });
        if (layer == data.layers.end()) return false;
        auto duplicateLayer = *layer;
        duplicateLayer.name = "other";
        data.layers.push_back(duplicateLayer);
        const bool duplicateLayerRejected = !qualified();
        data.layers.pop_back();
        if (!duplicateLayerRejected || !qualified()) return false;
        data.dictionaries.push_back(*root);
        const bool duplicateRejected = !qualified();
        data.dictionaries.pop_back();
        return duplicateRejected && qualified();
    }

bool DxIfaceStandardDwgCaptureTestAccess::layerStateScaleClassContextControls(dx_iface& iface,  dx_data& data) {
        iface.cData = &data;
        const auto key = dx_data::StandardDwgFrameKey{data.importGeneration, 0x127u};
        const auto rawAt = data.m_opaqueDwgSourceFrames.find(key);
        const auto pubAt = iface.m_dwgLayerStateScalePublications.find(0x127u);
        const auto classAt = data.m_classEvidenceImports.find(data.importGeneration);
        if (rawAt == data.m_opaqueDwgSourceFrames.end()
            || pubAt == iface.m_dwgLayerStateScalePublications.end()
            || classAt == data.m_classEvidenceImports.end()) return false;
        const auto qualified = [&]() {
            return iface.hasQualifiedDwgLayerStateScaleClass(rawAt->second);
        };
        if (!qualified()) return false;
        for (std::uint32_t handle = 0x127u; handle <= 0x146u; ++handle) {
            const auto found = data.m_opaqueDwgSourceFrames.find({data.importGeneration, handle});
            if (found == data.m_opaqueDwgSourceFrames.end()
                || !iface.hasQualifiedDwgLayerStateScaleClass(found->second)) return false;
        }
        dx_iface other; other.cData = &data;
        auto copied = rawAt->second;
        if (other.hasQualifiedDwgLayerStateScaleClass(rawAt->second)
            || iface.hasQualifiedDwgLayerStateScaleClass(copied)) return false;
        const auto rejectAndRestore = [&](auto& field, const auto& bad) {
            const auto saved = field; field = bad;
            const bool rejected = !qualified(); field = saved;
            return rejected && qualified();
        };
        auto& receipt = pubAt->second;
        auto& pub = receipt.publication;
        if (!rejectAndRestore(iface.m_dwgLayerStateScaleCaptureFailed, true)
            || !rejectAndRestore(receipt.generation, receipt.generation + 1u)
            || !rejectAndRestore(receipt.attempt, receipt.attempt + 1u)
            || !rejectAndRestore(pub.m_encodedType, pub.m_encodedType + 1)
            || !rejectAndRestore(pub.m_sourceOffset, pub.m_sourceOffset + 1u)
            || !rejectAndRestore(pub.m_sourceOffsetSpace, DRW_DwgFrameOffsetSpace::Unknown)
            || !rejectAndRestore(pub.m_numReactors, pub.m_numReactors + 1)
            || !rejectAndRestore(pub.m_classStreamOrdinal,
                                 std::optional<std::uint64_t>{999999u})
            || !rejectAndRestore(pub.m_isEntity, true)
            || !rejectAndRestore(rawAt->second.m_className, std::string("OtherClass"))
            || !rejectAndRestore(rawAt->second.m_classAppName, std::string("OtherApp"))
            || !rejectAndRestore(rawAt->second.m_classProxyFlag,
                                 rawAt->second.m_classProxyFlag + 1)
            || !rejectAndRestore(rawAt->second.m_classDwgVersion,
                                 rawAt->second.m_classDwgVersion + 1)
            || !rejectAndRestore(rawAt->second.m_classWasProxy,
                                 !rawAt->second.m_classWasProxy)
            || !rejectAndRestore(classAt->second.closed, false)
            || !rejectAndRestore(classAt->second.result.attempt,
                                 classAt->second.result.attempt + 1u)
            || !rejectAndRestore(classAt->second.result.state,
                                 dx_class_evidence::State::CaptureFailed)) return false;
        auto rows = classAt->second.rows;
        classAt->second.rows.reset();
        const bool missingRowsRejected = !qualified();
        classAt->second.rows = std::move(rows);
        if (!missingRowsRejected || !qualified()) return false;
        const auto originalRows = classAt->second.rows;
        if (!originalRows || !pub.m_classStreamOrdinal
            || *pub.m_classStreamOrdinal >= originalRows->entries.size()) return false;
        auto badRows = std::make_shared<dx_class_evidence::Rows>(*originalRows);
        badRows->entries[static_cast<std::size_t>(*pub.m_classStreamOrdinal)].names[0].offset
            = badRows->text.size() + 1u;
        classAt->second.rows = badRows;
        const bool badNameSpanRejected = !qualified();
        classAt->second.rows = originalRows;
        if (!badNameSpanRejected || !qualified()) return false;
        auto duplicate = receipt;
        const auto inserted = iface.m_dwgLayerStateScalePublications.emplace(0xdeadbeefu, duplicate);
        if (!inserted.second) return false;
        const bool duplicateOrdinalRejected = !qualified();
        iface.m_dwgLayerStateScalePublications.erase(inserted.first);
        return duplicateOrdinalRejected && qualified();
    }

bool DxIfaceStandardDwgCaptureTestAccess::layerStateAppIdContextControls(dx_iface& iface,  dx_data& data) {
        iface.cData = &data;
        const auto qualified = [&]() {
            return iface.hasQualifiedDwgLayerStateAppId(0x12u, "ACAD");
        };
        if (!qualified()
            || iface.hasQualifiedDwgLayerStateAppId(0x13u, "ACAD")
            || iface.hasQualifiedDwgLayerStateAppId(0x12u, "acad"))
            return false;
        dx_iface other;
        other.cData = &data;
        if (other.hasQualifiedDwgLayerStateAppId(0x12u, "ACAD"))
            return false;
        const auto readAt = data.m_rasterDwgNameImports.find(data.importGeneration);
        const auto classAt = data.m_classEvidenceImports.find(data.importGeneration);
        const auto appAt = data.m_standardDwgAppIdSources.find(
            {data.importGeneration, 0x12u});
        if (readAt == data.m_rasterDwgNameImports.end() || !readAt->second
            || classAt == data.m_classEvidenceImports.end()
            || appAt == data.m_standardDwgAppIdSources.end() || !appAt->second)
            return false;
        auto& read = *readAt->second;
        const auto eventAt = read.apps.find(0x12u);
        if (eventAt == read.apps.end())
            return false;
        auto& event = eventAt->second;
        const auto rejectAndRestore = [&](auto& field, const auto& bad) {
            const auto saved = field;
            field = bad;
            const bool rejected = !qualified();
            field = saved;
            return rejected && qualified();
        };
        if (!rejectAndRestore(read.closed, false)
            || !rejectAndRestore(read.valid, false)
            || !rejectAndRestore(read.generation, read.generation + 1u)
            || !rejectAndRestore(read.attempt, read.attempt + 1u)
            || !rejectAndRestore(event.duplicate, true)
            || !rejectAndRestore(event.name, std::string("WRONG"))
            || !rejectAndRestore(classAt->second.closed, false)
            || !rejectAndRestore(classAt->second.result.state,
                                 dx_class_evidence::State::CaptureFailed)
            || !rejectAndRestore(classAt->second.result.attempt,
                                 classAt->second.result.attempt + 1u)
            || !rejectAndRestore(classAt->second.codePage,
                                 static_cast<std::uint16_t>(read.codePage + 1u)))
            return false;
        auto sourceName = event.source;
        event.source.reset();
        const bool missingEventRejected = !qualified();
        event.source = std::move(sourceName);
        if (!missingEventRejected || !qualified())
            return false;
        auto snapshot = appAt->second;
        appAt->second.reset();
        const bool missingSnapshotRejected = !qualified();
        appAt->second = std::move(snapshot);
        if (!missingSnapshotRejected || !qualified())
            return false;
        auto current = std::find_if(data.appIds.begin(), data.appIds.end(),
            [](const DRW_AppId& row) { return row.handle == 0x12u; });
        if (current == data.appIds.end())
            return false;
        if (!rejectAndRestore(current->name, std::string("WRONG"))
            || !rejectAndRestore(current->handle, 0x13u))
            return false;
        const auto duplicate = *current;
        data.appIds.push_back(duplicate);
        const bool duplicateHandleRejected = !qualified();
        data.appIds.pop_back();
        if (!duplicateHandleRejected || !qualified())
            return false;
        auto duplicateName = duplicate;
        duplicateName.handle = 0xdeadbeefu;
        duplicateName.name = "acad";
        data.appIds.push_back(std::move(duplicateName));
        const bool duplicateNameRejected = !qualified();
        data.appIds.pop_back();
        return duplicateNameRejected && qualified();
    }

bool DxIfaceStandardDwgCaptureTestAccess::aerialMaterialAppIdSourceControls(dx_iface& iface,
                                                  dx_data& data) {
        iface.cData = &data;
        const auto qualified = [&]() {
            return iface.hasQualifiedAerialMaterialAppIdSource();
        };
        if (!qualified()) {
            const auto dump = [](const char* label,
                                 const dx_iface::DwgAerialMaterialAppIdFrame& proof) {
                std::cerr << label << " rawSeen=" << proof.rawSeen
                          << " publicationSeen=" << proof.publicationSeen
                          << " failed=" << proof.failed
                          << " owner=" << (proof.owner != nullptr)
                          << " generation=" << proof.generation
                          << " attempt=" << proof.attempt
                          << " source=" << proof.sourceOffset << '/'
                          << proof.sourceMapOrdinal << '/'
                          << static_cast<unsigned>(proof.sourceOffsetSpace)
                          << " raw=" << proof.raw.m_handle << '/'
                          << proof.raw.m_objectType << '/'
                          << proof.raw.m_recordName << '/'
                          << proof.raw.m_rawBytes.size()
                          << " event=" << proof.publication.m_handle << '/'
                          << proof.publication.m_encodedType << '/'
                          << proof.publication.m_recordName << '/'
                          << static_cast<unsigned>(proof.publication.m_carrier)
                          << '/' << proof.publication.m_sourceOffset << '/'
                          << proof.publication.m_sourceMapOrdinal << '\n';
            };
            std::cerr << "APPID source generic="
                      << iface.hasQualifiedDwgStandardAppIdSource(0x12u, "ACAD")
                      << " classAttempt=" << iface.aerialMaterialAppIdClassAttempt()
                      << " import=" << data.importGeneration << '\n';
            dump("APPID", iface.m_dwgAerialMaterialAppId);
            dump("APPID_CONTROL", iface.m_dwgAerialMaterialAppIdControl);
            return false;
        }
        if (!qualified()
            || !iface.hasQualifiedDwgStandardAppIdSource(0x12u, "ACAD")
            || iface.m_dwgAerialMaterialAppId.raw.m_rawBytes.empty()
            || iface.m_dwgAerialMaterialAppIdControl.raw.m_rawBytes.empty()
            || iface.m_dwgAerialMaterialAppId.raw.m_handle != 0x12u
            || iface.m_dwgAerialMaterialAppIdControl.raw.m_handle != 0x09u
            || iface.m_dwgAerialMaterialAppId.publication.m_recordName != "AppId"
            || iface.m_dwgAerialMaterialAppIdControl.publication.m_recordName
                != "APPID_CONTROL") {
            std::cerr << "APPID capture boundary generic="
                      << iface.hasQualifiedDwgStandardAppIdSource(0x12u, "ACAD")
                      << " appBytes="
                      << iface.m_dwgAerialMaterialAppId.raw.m_rawBytes.size()
                      << " controlBytes="
                      << iface.m_dwgAerialMaterialAppIdControl.raw.m_rawBytes.size()
                      << " appHandle=" << iface.m_dwgAerialMaterialAppId.raw.m_handle
                      << " controlHandle="
                      << iface.m_dwgAerialMaterialAppIdControl.raw.m_handle
                      << " appEvent="
                      << iface.m_dwgAerialMaterialAppId.publication.m_recordName
                      << " controlEvent="
                      << iface.m_dwgAerialMaterialAppIdControl.publication.m_recordName
                      << '\n';
            return false;
        }
        dx_iface other;
        other.cData = &data;
        if (other.hasQualifiedAerialMaterialAppIdSource()) return false;

        const auto rejectAndRestore = [&](auto& field, const auto& bad) {
            const auto saved = field;
            field = bad;
            const bool rejected = !qualified();
            field = saved;
            return rejected && qualified();
        };
        auto& appId = iface.m_dwgAerialMaterialAppId;
        auto& control = iface.m_dwgAerialMaterialAppIdControl;
        if (!rejectAndRestore(appId.attempt, appId.attempt + 1u)
            || !rejectAndRestore(appId.owner,
                                 static_cast<const dx_data*>(nullptr))
            || !rejectAndRestore(appId.publication.m_sourceMapOrdinal,
                              appId.publication.m_sourceMapOrdinal + 1u)
            || !rejectAndRestore(appId.raw.m_objectSize,
                                 appId.raw.m_objectSize + 1u)
            || !rejectAndRestore(control.publication.m_sourceOffset,
                                 control.publication.m_sourceOffset + 1u)
            || !rejectAndRestore(control.publication.m_controlHandles,
                                 std::vector<std::uint32_t>{}))
            return false;
        const auto oldFailed = appId.failed;
        appId.failed = true;
        const bool failedStateRejected = !qualified();
        appId.failed = oldFailed;
        if (!failedStateRejected || !qualified()) return false;
        auto row = std::find_if(data.appIds.begin(), data.appIds.end(),
            [](const DRW_AppId& value) { return value.handle == 0x12u; });
        if (row == data.appIds.end()) return false;
        if (!rejectAndRestore(row->name, std::string("WRONG"))
            || !rejectAndRestore(row->parentHandle, 0x0au))
            return false;
        // Every source bit is significant to this exact bounded profile;
        // stale frame bytes must never continue to qualify its output.
        for (auto* bytes : {&appId.raw.m_rawBytes, &control.raw.m_rawBytes}) {
            for (std::size_t bit = 0u; bit < bytes->size() * 8u; ++bit) {
                const auto mask = static_cast<std::uint8_t>(1u << (bit % 8u));
                (*bytes)[bit / 8u] ^= mask;
                const bool rejected = !qualified();
                (*bytes)[bit / 8u] ^= mask;
                if (!rejected || !qualified()) return false;
            }
        }
        for (auto* bytes : {&appId.raw.m_rawBytes, &control.raw.m_rawBytes}) {
            const auto saved = bytes->back();
            bytes->pop_back();
            const bool truncatedRejected = !qualified();
            bytes->push_back(saved);
            bytes->push_back(0u);
            const bool extendedRejected = !qualified();
            bytes->pop_back();
            if (!truncatedRejected || !extendedRejected || !qualified()) return false;
        }
        if (control.publication.m_controlHandles.size() < 2u) return false;
        std::swap(control.publication.m_controlHandles[0],
                  control.publication.m_controlHandles[1]);
        const bool reorderedMembershipRejected = !qualified();
        std::swap(control.publication.m_controlHandles[0],
                  control.publication.m_controlHandles[1]);
        if (!reorderedMembershipRejected || !qualified()) return false;
        const auto rawParent = appId.raw.m_parentHandle;
        const auto publicationParent = appId.publication.m_parentHandle;
        appId.raw.m_parentHandle = 0x0au;
        appId.publication.m_parentHandle = 0x0au;
        const bool wrongCommonParentRejected = !qualified();
        appId.raw.m_parentHandle = rawParent;
        appId.publication.m_parentHandle = publicationParent;
        return wrongCommonParentRejected && qualified();
    }

bool DxIfaceStandardDwgCaptureTestAccess::mechanicalGlobalMaterialEedWireControls(dx_iface& iface,
                                                         dx_data& data) {
        iface.cData = &data;
        const auto key = dx_data::StandardDwgFrameKey{data.importGeneration, 0x98u};
        const auto rawAt = data.m_opaqueDwgSourceFrames.find(key);
        auto material = std::find_if(data.materials.begin(), data.materials.end(),
            [](const DRW_Material& value) { return value.handle == 0x98u; });
        const auto& captured = iface.m_dwgAerialGlobalMaterialEed;
        if (rawAt == data.m_opaqueDwgSourceFrames.end()
            || data.m_opaqueDwgSourceFrameIdentities.count(key) != 1u
            || material == data.materials.end() || material->m_name != "Global"
            || material->parentHandle != 0x72u || material->xDictHandle != 0x110u
            || captured.owner != &data || captured.captureFailed
            || captured.frame.generation != data.importGeneration
            || captured.frame.attempt == 0u
            || captured.frame.attempt != iface.aerialMaterialAppIdClassAttempt()
            || !captured.material || captured.body != rawAt->second.m_rawBytes
            || !dxfMaterial::sameState(*captured.material, *material)
            || captured.frame.publication.m_handle != rawAt->second.m_handle
            || captured.frame.publication.m_sourceOffset != rawAt->second.m_objectOffset
            || captured.frame.publication.m_recordName != rawAt->second.m_recordName
            || !iface.hasQualifiedDwgStandardAppIdSource(0x12u, "ACAD")
            || iface.hasQualifiedAc1024AerialGlobalMaterialEed(data)) return false;
        auto& raw = rawAt->second;
        const auto app = [&iface](std::uint32_t handle, std::string_view name) noexcept {
            return iface.hasQualifiedDwgStandardAppIdSource(handle, name);
        };
        const auto qualified = [&]() {
            return dx_ac1024_material_eed_wire::observeMechanicalGlobal(raw, *material, app);
        };
        if (!qualified() || dx_ac1024_material_eed_wire::observeGlobal(raw, *material, app))
            return false;
        for (std::uint32_t bit = 26u; bit < 214u; ++bit) {
            auto& byte = raw.m_rawBytes[bit / 8u];
            const auto original = byte;
            byte ^= static_cast<std::uint8_t>(1u << (7u - bit % 8u));
            const bool refused = !qualified();
            byte = original;
            if (!refused || !qualified()) return false;
        }
        DRW_Variant saved = *material->extData[1];
        *material->extData[1] = DRW_Variant(1070, std::int32_t{0});
        const bool changedValueRefused = !qualified();
        *material->extData[1] = saved;
        return changedValueRefused && qualified();
    }

bool DxIfaceStandardDwgCaptureTestAccess::mechanicalGlobalTileSourceControls(dx_iface& iface,  dx_data& data) {
        iface.cData = &data;
        const auto qualified = [&]() {
            return iface.hasQualifiedAc1024MechanicalGlobalTileSources(data);
        };
        if (!qualified()) return false;
        dx_iface other;
        other.cData = &data;
        if (other.hasQualifiedAc1024MechanicalGlobalTileSources(data)) return false;
        const auto rejectAndRestore = [&](auto& field, const auto& bad) {
            const auto saved = field;
            field = bad;
            const bool refused = !qualified();
            field = saved;
            return refused && qualified();
        };
        auto global = std::find_if(data.materials.begin(), data.materials.end(),
            [](const DRW_Material& row) { return row.handle == 0x98u; });
        auto globalRaw = data.m_opaqueDwgSourceFrames.find({data.importGeneration, 0x98u});
        if (global == data.materials.end() || globalRaw == data.m_opaqueDwgSourceFrames.end()
            || !dx_ac1024_byblock_material_wire::observeMechanicalGlobalBody(globalRaw->second, *global)
            || !rejectAndRestore(global->m_diffuseMapProjection, std::uint8_t{1u})
            || !rejectAndRestore(global->m_diffuseMapTransform[0], 1.0)
            || !rejectAndRestore(global->parentHandle, std::uint32_t{0x73u})) return false;
        for (std::size_t bit = 0u; bit < globalRaw->second.m_rawBytes.size() * 8u; ++bit) {
            if (bit >= 26u && bit < 214u) continue; // checked separately by the EED observer
            auto& byte = globalRaw->second.m_rawBytes[bit / 8u];
            byte ^= static_cast<std::uint8_t>(0x80u >> (bit % 8u));
            const bool refused = !dx_ac1024_byblock_material_wire::observeMechanicalGlobalBody(
                globalRaw->second, *global);
            byte ^= static_cast<std::uint8_t>(0x80u >> (bit % 8u));
            if (!refused || !dx_ac1024_byblock_material_wire::observeMechanicalGlobalBody(
                    globalRaw->second, *global)) return false;
        }
        for (const auto bit : {std::size_t{225u}, std::size_t{700u}, std::size_t{1253u},
                               std::size_t{1388u}, std::size_t{1420u}}) {
            auto& byte = globalRaw->second.m_rawBytes[bit / 8u];
            if (!rejectAndRestore(byte, static_cast<std::uint8_t>(
                    byte ^ (0x80u >> (bit % 8u))))) return false;
        }
        for (const auto handle : {0x96u, 0x97u}) {
            auto raw = data.m_opaqueDwgSourceFrames.find({data.importGeneration, handle});
            auto material = std::find_if(data.materials.begin(), data.materials.end(),
                [handle](const DRW_Material& row) { return row.handle == handle; });
            auto& proof = iface.m_dwgMechanicalBasicMaterials[handle == 0x96u ? 0u : 1u];
            if (raw == data.m_opaqueDwgSourceFrames.end() || material == data.materials.end()
                || !iface.hasQualifiedMechanicalBasicMaterialSource(data, handle)
                || dx_ac1024_byblock_material_wire::observeMaterial(raw->second, *material)
                || !rejectAndRestore(material->m_name, std::string("OTHER"))
                || !rejectAndRestore(material->m_diffuseMapProjection, std::uint8_t{1u})
                || !rejectAndRestore(material->parentHandle, std::uint32_t{0x73u})
                || !rejectAndRestore(proof.frame.attempt, proof.frame.attempt + 1u)
                || !rejectAndRestore(proof.owner, static_cast<const dx_data*>(nullptr))
                || !rejectAndRestore(raw->second.m_rawBytes.front(),
                    static_cast<std::uint8_t>(raw->second.m_rawBytes.front() ^ 1u))) return false;
            for (const auto bit : {std::size_t{39u}, std::size_t{555u}, std::size_t{706u}, std::size_t{722u}}) {
                auto& byte = raw->second.m_rawBytes[bit / 8u];
                if (!rejectAndRestore(byte, static_cast<std::uint8_t>(
                        byte ^ (0x80u >> (bit % 8u))))) return false;
            }
            const auto last = raw->second.m_rawBytes.back();
            raw->second.m_rawBytes.pop_back();
            --raw->second.m_objectSize;
            const bool truncatedRefused = !qualified();
            raw->second.m_rawBytes.push_back(last);
            ++raw->second.m_objectSize;
            if (!truncatedRefused || !qualified()) return false;
        }
        auto& app = iface.m_dwgAerialMaterialAppId;
        auto& control = iface.m_dwgAerialMaterialAppIdControl;
        if (!iface.hasQualifiedMechanicalMaterialAppIdSource()
            || iface.hasQualifiedAerialMaterialAppIdSource()
            || !rejectAndRestore(app.attempt, app.attempt + 1u)
            || !rejectAndRestore(app.owner, static_cast<const dx_data*>(nullptr))
            || !rejectAndRestore(control.publication.m_sourceMapOrdinal,
                                 control.publication.m_sourceMapOrdinal + 1u)
            || !rejectAndRestore(control.publication.m_controlHandles,
                                 std::vector<std::uint32_t>{})) return false;
        for (auto* bytes : {&app.raw.m_rawBytes, &control.raw.m_rawBytes}) {
            for (std::size_t bit = 0u; bit < bytes->size() * 8u; ++bit) {
                auto& byte = (*bytes)[bit / 8u];
                if (!rejectAndRestore(byte, static_cast<std::uint8_t>(
                        byte ^ (0x80u >> (bit % 8u))))) return false;
            }
        }
        auto extension = std::find_if(data.dictionaries.begin(), data.dictionaries.end(),
            [](const DRW_Dictionary& row) { return row.handle == 0x110u; });
        auto root = std::find_if(data.dictionaries.begin(), data.dictionaries.end(),
            [](const DRW_Dictionary& row) { return row.handle == 0x72u; });
        auto record = std::find_if(data.xRecords.begin(), data.xRecords.end(),
            [](const DRW_XRecord& row) { return row.handle == 0x111u; });
        auto nodEntry = std::find_if(data.namedObjectDictionary.m_entries.begin(),
            data.namedObjectDictionary.m_entries.end(), [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_MATERIAL";
            });
        if (root == data.dictionaries.end() || root->m_entries.size() != 3u
            || extension == data.dictionaries.end() || extension->m_entries.size() != 4u
            || record == data.xRecords.end() || record->m_dataEntries.size() != 2u
            || nodEntry == data.namedObjectDictionary.m_entries.end())
            return false;
        if (!rejectAndRestore(root->parentHandle, std::uint32_t{0xdu})
            || !rejectAndRestore(nodEntry->m_name, std::string("OTHER"))
            || !rejectAndRestore(nodEntry->m_handle, std::uint32_t{0x73u})
            || !rejectAndRestore(extension->parentHandle, std::uint32_t{0x99u})
            || !rejectAndRestore(extension->m_entries[0].m_name, std::string("OTHER"))
            || !rejectAndRestore(extension->m_entries[0].m_handle, std::uint32_t{0x111u})
            || !rejectAndRestore(record->parentHandle, std::uint32_t{0x111u})
            || !rejectAndRestore(record->m_dataEntries[0], DRW_Variant(270, 2))) return false;
        for (auto& entry : root->m_entries)
            if (!rejectAndRestore(entry.m_name, std::string("OTHER"))
                || !rejectAndRestore(entry.m_handle, entry.m_handle ^ 1u)) return false;
        for (const auto handle : {0x0cu, 0x72u, 0x110u, 0x111u, 0x112u, 0x113u, 0x114u}) {
            auto at = data.m_standardDwgObjectFrames.find({data.importGeneration, handle});
            if (at == data.m_standardDwgObjectFrames.end() || at->second.raw.m_rawBytes.empty())
                return false;
            auto& byte = at->second.raw.m_rawBytes.front();
            if (!rejectAndRestore(byte, static_cast<std::uint8_t>(byte ^ 1u))
                || !rejectAndRestore(at->second.sourceProfileBound, false)) return false;
            auto& raw = at->second.raw;
            const auto linkStart = raw.m_rawBytes.size() * 8u - raw.m_bodyBitSize;
            for (const auto bit : {std::size_t{50u}, linkStart, linkStart + 4u, linkStart + 8u}) {
                if (bit >= raw.m_rawBytes.size() * 8u) return false;
                auto& changed = raw.m_rawBytes[bit / 8u];
                if (!rejectAndRestore(changed, static_cast<std::uint8_t>(
                        changed ^ (0x80u >> (bit % 8u))))) return false;
            }
            const auto last = raw.m_rawBytes.back();
            raw.m_rawBytes.pop_back();
            --raw.m_objectSize;
            const bool truncatedRefused = !qualified();
            raw.m_rawBytes.push_back(last);
            ++raw.m_objectSize;
            if (!truncatedRefused || !qualified()) return false;
        }
        return qualified();
    }

bool DxIfaceStandardDwgCaptureTestAccess::aerialGlobalMaterialEedSourceControls(dx_iface& iface,
                                                       dx_data& data) {
        iface.cData = &data;
        const auto qualified = [&]() {
            return iface.hasQualifiedAc1024AerialGlobalMaterialEed(data);
        };
        if (!qualified()) {
            const auto& proof = iface.m_dwgAerialGlobalMaterialEed;
            const auto material = std::find_if(data.materials.begin(),
                data.materials.end(), [](const DRW_Material& row) {
                    return row.handle == 0x98u;
                });
            const auto raw = data.m_opaqueDwgSourceFrames.find(
                {data.importGeneration, 0x98u});
            std::cerr << "Global MATERIAL EED source failed: owner="
                      << (proof.owner == &data) << " generation="
                      << proof.frame.generation << '/' << data.importGeneration
                      << " attempt=" << proof.frame.attempt
                      << " failed=" << proof.captureFailed
                      << " material=" << (material != data.materials.end())
                      << " eed=" << (material == data.materials.end()
                          ? 0u : material->extData.size())
                      << " raw=" << (raw != data.m_opaqueDwgSourceFrames.end())
                      << " appid=" << iface.hasQualifiedAerialMaterialAppIdSource()
                      << " standardAppid="
                      << iface.hasQualifiedDwgStandardAppIdSource(0x12u, "ACAD")
                      << '\n';
            return false;
        }
        dx_iface other;
        other.cData = &data;
        if (other.hasQualifiedAc1024AerialGlobalMaterialEed(data))
            return false;

        const auto key = dx_data::StandardDwgFrameKey{
            data.importGeneration, 0x98u};
        const auto rawAt = data.m_opaqueDwgSourceFrames.find(key);
        auto material = std::find_if(data.materials.begin(), data.materials.end(),
            [](const DRW_Material& row) { return row.handle == 0x98u; });
        if (rawAt == data.m_opaqueDwgSourceFrames.end()
            || material == data.materials.end() || material->extData.size() != 7u)
            return false;

        auto& raw = rawAt->second;
        if (dx_ac1024_material_eed_wire::observeMechanicalGlobal(
                raw, *material,
                [&iface](std::uint32_t handle, std::string_view name) noexcept {
                    return iface.hasQualifiedDwgStandardAppIdSource(handle, name);
                }))
            return false;
        for (std::uint32_t bit = 26u; bit < 214u; ++bit) {
            raw.m_rawBytes[bit / 8u] ^= static_cast<std::uint8_t>(
                1u << (7u - bit % 8u));
            const bool rejected = !qualified();
            raw.m_rawBytes[bit / 8u] ^= static_cast<std::uint8_t>(
                1u << (7u - bit % 8u));
            if (!rejected || !qualified()) {
                std::cerr << "Global MATERIAL EED bit control failed at bit "
                          << bit << " rejected=" << rejected << '\n';
                return false;
            }
        }

        DRW_Variant savedValue = *material->extData[1];
        *material->extData[1] = DRW_Variant(1070, std::int32_t{9});
        const bool typedValueRejected = !qualified();
        *material->extData[1] = savedValue;
        if (!typedValueRejected || !qualified()) {
            std::cerr << "Global MATERIAL typed EED control failed: rejected="
                      << typedValueRejected << '\n';
            return false;
        }

        const auto appId = std::find_if(data.appIds.begin(), data.appIds.end(),
            [](const DRW_AppId& row) { return row.handle == 0x12u; });
        if (appId == data.appIds.end())
            return false;
        const std::string originalName = appId->name;
        appId->name = "BROKEN";
        const bool appIdNameRejected = !qualified();
        appId->name = originalName;
        if (!appIdNameRejected || !qualified()) {
            std::cerr << "Global MATERIAL APPID name control failed: rejected="
                      << appIdNameRejected << '\n';
            return false;
        }

        auto& receipt = iface.m_dwgAerialGlobalMaterialEed;
        const auto originalOffset = receipt.frame.publication.m_sourceOffset;
        ++receipt.frame.publication.m_sourceOffset;
        const bool publicationRejected = !qualified();
        receipt.frame.publication.m_sourceOffset = originalOffset;
        if (!publicationRejected || !qualified()) {
            std::cerr << "Global MATERIAL publication control failed: rejected="
                      << publicationRejected << '\n';
            return false;
        }

        const bool oldFailed = receipt.captureFailed;
        receipt.captureFailed = true;
        const bool failedReceiptRejected = !qualified();
        receipt.captureFailed = oldFailed;
        return failedReceiptRejected && qualified();
    }

bool DxIfaceStandardDwgCaptureTestAccess::aerialOtherMaterialEedSourceControls(
            dx_iface& iface,  dx_data& data,  std::uint32_t handle) {
        iface.cData = &data;
        const auto qualified = [&]() {
            return iface.hasQualifiedAc1024AerialOtherMaterialEed(
                data, handle);
        };
        const std::size_t profileIndex =
            dx_ac1024_material_eed_wire::otherProfileIndex(handle);
        if (profileIndex >= iface.m_dwgAerialOtherMaterialEed.size()
            || !qualified()) {
            std::cerr << "MATERIAL EED source was not qualified for handle 0x"
                      << std::hex << handle << std::dec << '\n';
            return false;
        }
        dx_iface other;
        other.cData = &data;
        if (other.hasQualifiedAc1024AerialOtherMaterialEed(data, handle))
            return false;
        const auto& profile =
            dx_ac1024_material_eed_wire::profiles[profileIndex + 1u];
        const auto rawAt = data.m_opaqueDwgSourceFrames.find(
            {data.importGeneration, handle});
        const auto material = std::find_if(data.materials.begin(),
            data.materials.end(), [handle](const DRW_Material& row) {
                return row.handle == handle;
            });
        if (rawAt == data.m_opaqueDwgSourceFrames.end()
            || material == data.materials.end()
            || material->extData.size() != 7u)
            return false;
        auto& raw = rawAt->second;
        for (std::uint32_t bit = profile.eedBegin;
             bit < profile.eedEnd; ++bit) {
            raw.m_rawBytes[bit / 8u] ^= static_cast<std::uint8_t>(
                1u << (7u - bit % 8u));
            const bool rejected = !qualified();
            raw.m_rawBytes[bit / 8u] ^= static_cast<std::uint8_t>(
                1u << (7u - bit % 8u));
            if (!rejected || !qualified()) {
                std::cerr << "MATERIAL EED bit control failed for 0x"
                          << std::hex << handle << std::dec << " at bit "
                          << bit << " rejected=" << rejected << '\n';
                return false;
            }
        }
        DRW_Variant savedValue = *material->extData[1];
        *material->extData[1] = DRW_Variant(1070, std::int32_t{9});
        const bool typedValueRejected = !qualified();
        *material->extData[1] = savedValue;
        if (!typedValueRejected || !qualified()) return false;

        auto appId = std::find_if(data.appIds.begin(), data.appIds.end(),
            [](const DRW_AppId& row) { return row.handle == 0x12u; });
        if (appId == data.appIds.end()) return false;
        const auto originalName = appId->name;
        appId->name = "BROKEN";
        const bool appIdRejected = !qualified();
        appId->name = originalName;
        if (!appIdRejected || !qualified()) return false;

        auto& receipt = iface.m_dwgAerialOtherMaterialEed[profileIndex];
        const auto sourceOffset = receipt.frame.publication.m_sourceOffset;
        ++receipt.frame.publication.m_sourceOffset;
        const bool publicationRejected = !qualified();
        receipt.frame.publication.m_sourceOffset = sourceOffset;
        if (!publicationRejected || !qualified()) return false;
        const bool oldFailed = receipt.captureFailed;
        receipt.captureFailed = true;
        const bool failedReceiptRejected = !qualified();
        receipt.captureFailed = oldFailed;
        return failedReceiptRejected && qualified();
    }

bool DxIfaceStandardDwgCaptureTestAccess::aerialTileSourceControls(dx_iface& iface,  dx_data& data) {
        iface.cData = &data;
        const auto qualified = [&]() {
            return iface.hasQualifiedAc1024AerialTileFrames(data);
        };
        if (!qualified()) {
            std::cerr << "MATERIAL TILE source graph was not qualified\n";
            return false;
        }
        dx_iface other;
        other.cData = &data;
        if (other.hasQualifiedAc1024AerialTileFrames(data))
            return false;

        for (const auto& material : dx_ac1024_aerial_tile_wire::materials) {
            auto& dictionaryFrame = data.m_standardDwgObjectFrames.at(
                {data.importGeneration, material.extensionHandle});
            dictionaryFrame.raw.m_rawBytes[0] ^= 0x80u;
            const bool dictionaryBodyRejected = !qualified();
            dictionaryFrame.raw.m_rawBytes[0] ^= 0x80u;
            if (!dictionaryBodyRejected || !qualified())
                return false;
            const auto oldDictionaryOffset =
                dictionaryFrame.publication.m_sourceOffset;
            ++dictionaryFrame.publication.m_sourceOffset;
            const bool dictionaryPublicationRejected = !qualified();
            dictionaryFrame.publication.m_sourceOffset = oldDictionaryOffset;
            if (!dictionaryPublicationRejected || !qualified())
                return false;
            for (const auto handle : material.tileHandles) {
                auto& frame = data.m_standardDwgObjectFrames.at(
                    {data.importGeneration, handle});
                for (std::uint32_t bit = 0u; bit < 176u; ++bit) {
                    frame.raw.m_rawBytes[bit / 8u] ^= static_cast<std::uint8_t>(
                        1u << (7u - bit % 8u));
                    const bool rejected = !qualified();
                    frame.raw.m_rawBytes[bit / 8u] ^= static_cast<std::uint8_t>(
                        1u << (7u - bit % 8u));
                    if (!rejected || !qualified()) {
                        std::cerr << "TILE source bit control failed for 0x"
                                  << std::hex << handle << std::dec
                                  << " at bit " << bit << '\n';
                        return false;
                    }
                }
                const auto sourceOffset = frame.publication.m_sourceOffset;
                ++frame.publication.m_sourceOffset;
                const bool publicationRejected = !qualified();
                frame.publication.m_sourceOffset = sourceOffset;
                if (!publicationRejected || !qualified())
                    return false;
                const bool oldPayloadMatched = frame.payloadMatched;
                frame.payloadMatched = false;
                const bool failedCaptureRejected = !qualified();
                frame.payloadMatched = oldPayloadMatched;
                if (!failedCaptureRejected || !qualified())
                    return false;
            }
        }

        auto recordAt = std::find_if(data.xRecords.begin(), data.xRecords.end(),
            [](const DRW_XRecord& item) { return item.handle == 0x2C6u; });
        if (recordAt == data.xRecords.end())
            return false;
        auto& record = *recordAt;
        const auto originalHandle = record.handle;
        record.handle = 0u;
        const bool typedRecordRejected = !qualified();
        record.handle = originalHandle;
        if (!typedRecordRejected || !qualified())
            return false;
        auto dictionaryAt = std::find_if(data.dictionaries.begin(),
            data.dictionaries.end(), [](const DRW_Dictionary& item) {
                return item.handle == 0x2C3u;
            });
        if (dictionaryAt == data.dictionaries.end())
            return false;
        auto& dictionary = *dictionaryAt;
        const auto originalParent = dictionary.parentHandle;
        dictionary.parentHandle ^= 1u;
        const bool typedDictionaryRejected = !qualified();
        dictionary.parentHandle = originalParent;
        return typedDictionaryRejected && qualified();
    }

bool DxIfaceStandardDwgCaptureTestAccess::aerialFbxAssetSourceControls(dx_iface& iface,  dx_data& data) {
        iface.cData = &data;
        const auto qualified = [&]() {
            return iface.hasQualifiedAc1024AerialFbxAssetFrames(data);
        };
        if (!qualified()) {
            std::cerr << "MATERIAL FBXASSET source graph was not qualified\n";
            return false;
        }
        dx_iface other;
        other.cData = &data;
        if (other.hasQualifiedAc1024AerialFbxAssetFrames(data))
            return false;

        for (const auto& profile : dx_ac1024_aerial_fbxasset_wire::profiles) {
            auto& frame = data.m_standardDwgObjectFrames.at(
                {data.importGeneration, profile.recordHandle});
            auto recordAt = std::find_if(data.xRecords.begin(), data.xRecords.end(),
                [&profile](const DRW_XRecord& item) {
                    return item.handle == profile.recordHandle;
                });
            if (recordAt == data.xRecords.end())
                return false;
            auto& record = *recordAt;
            const std::array<std::uint32_t, 5> bitOffsets{{
                0u, 81u, 81u + profile.payloadBytes * 4u,
                81u + profile.payloadBytes * 8u - 1u,
                profile.frameBytes * 8u - 44u
            }};
            for (const auto bit : bitOffsets) {
                frame.raw.m_rawBytes[bit / 8u] ^= static_cast<std::uint8_t>(
                    1u << (7u - bit % 8u));
                const bool rejected = !dx_ac1024_aerial_fbxasset_wire::
                    observeRecord(frame.raw, record, profile);
                frame.raw.m_rawBytes[bit / 8u] ^= static_cast<std::uint8_t>(
                    1u << (7u - bit % 8u));
                if (!rejected || !dx_ac1024_aerial_fbxasset_wire::
                        observeRecord(frame.raw, record, profile)) {
                    std::cerr << "FBXASSET frame mutation control failed for 0x"
                              << std::hex << profile.recordHandle << std::dec
                              << " at bit " << bit << '\n';
                    return false;
                }
            }

            const auto sourceOffset = frame.publication.m_sourceOffset;
            ++frame.publication.m_sourceOffset;
            const bool publicationRejected = !qualified();
            frame.publication.m_sourceOffset = sourceOffset;
            if (!publicationRejected || !qualified())
                return false;
            const bool payloadMatched = frame.payloadMatched;
            frame.payloadMatched = false;
            const bool failedCaptureRejected = !qualified();
            frame.payloadMatched = payloadMatched;
            if (!failedCaptureRejected || !qualified())
                return false;

            const auto originalParent = record.parentHandle;
            record.parentHandle ^= 1u;
            const bool typedParentRejected = !qualified();
            record.parentHandle = originalParent;
            if (!typedParentRejected || !qualified())
                return false;

            if (record.m_values.size() < 5u)
                return false;
            const auto originalValue = record.m_values[4u];
            record.m_values[4u] = DRW_Variant(310,
                std::vector<std::uint8_t>{0u});
            const bool typedPayloadRejected = !qualified();
            record.m_values[4u] = originalValue;
            if (!typedPayloadRejected || !qualified())
                return false;
        }
        return qualified();
    }

bool DxIfaceStandardDwgCaptureTestAccess::aerialAdvMaterialSourceControls(dx_iface& iface,
                                                dx_data& data) {
        iface.cData = &data;
        dx_iface other;
        other.cData = &data;
        for (const auto& profile :
                dx_ac1024_aerial_advmaterial_wire::profiles) {
            const auto qualified = [&]() {
                return iface.hasQualifiedAc1024AerialAdvMaterial(
                    data, profile);
            };
            if (!qualified()
                || other.hasQualifiedAc1024AerialAdvMaterial(data, profile)) {
                std::cerr << "MATERIAL ADVMATERIAL source was not qualified: 0x"
                          << std::hex << profile.recordHandle << std::dec << '\n';
                return false;
            }
            auto& frame = data.m_standardDwgObjectFrames.at(
                {data.importGeneration, profile.recordHandle});
            auto recordAt = std::find_if(data.xRecords.begin(),
                data.xRecords.end(), [&profile](const DRW_XRecord& item) {
                    return item.handle == profile.recordHandle;
                });
            auto extensionAt = std::find_if(data.dictionaries.begin(),
                data.dictionaries.end(), [&profile](const DRW_Dictionary& item) {
                    return item.handle == profile.extensionHandle;
                });
            if (recordAt == data.xRecords.end()
                || extensionAt == data.dictionaries.end())
                return false;
            auto& record = *recordAt;
            for (const std::uint32_t bit : {0u, 57u, 64u, 600u, 612u}) {
                frame.raw.m_rawBytes[bit / 8u] ^= static_cast<std::uint8_t>(
                    1u << (7u - bit % 8u));
                const bool rejected = !dx_ac1024_aerial_advmaterial_wire::observe(
                    frame.raw, record, profile);
                frame.raw.m_rawBytes[bit / 8u] ^= static_cast<std::uint8_t>(
                    1u << (7u - bit % 8u));
                if (!rejected || !dx_ac1024_aerial_advmaterial_wire::observe(
                        frame.raw, record, profile))
                    return false;
            }

            const auto sourceOffset = frame.publication.m_sourceOffset;
            ++frame.publication.m_sourceOffset;
            const bool publicationRejected = !qualified();
            frame.publication.m_sourceOffset = sourceOffset;
            if (!publicationRejected || !qualified())
                return false;
            const bool payloadMatched = frame.payloadMatched;
            frame.payloadMatched = false;
            const bool failedCaptureRejected = !qualified();
            frame.payloadMatched = payloadMatched;
            if (!failedCaptureRejected || !qualified())
                return false;

            const auto originalValue = record.m_values.front();
            record.m_values.front() = DRW_Variant(460, 99.0);
            const bool typedValueRejected = !qualified();
            record.m_values.front() = originalValue;
            if (!typedValueRejected || !qualified())
                return false;
            const auto originalParent = record.parentHandle;
            record.parentHandle ^= 1u;
            const bool parentRejected = !qualified();
            record.parentHandle = originalParent;
            if (!parentRejected || !qualified())
                return false;

            auto entry = std::find_if(extensionAt->m_entries.begin(),
                extensionAt->m_entries.end(), [&profile](
                        const DRW_Dictionary::Entry& row) {
                    return row.m_name == "ADVMATERIAL"
                        && row.m_handle == profile.recordHandle;
                });
            if (entry == extensionAt->m_entries.end())
                return false;
            const auto target = entry->m_handle;
            entry->m_handle ^= 1u;
            const bool graphTargetRejected = !qualified();
            entry->m_handle = target;
            if (!graphTargetRejected || !qualified())
                return false;
        }
        return true;
    }

bool DxIfaceStandardDwgCaptureTestAccess::writeAerialAdvMaterialSourceFrames(
            const dx_data& data) {
        const char* prefix = std::getenv(
            "LIBDXFRW_ADVMATERIAL_RESEARCH_CAPTURE");
        if (prefix == nullptr || *prefix == '\0') return true;
        for (const auto& profile :
                dx_ac1024_aerial_advmaterial_wire::profiles) {
            const auto found = data.m_standardDwgObjectFrames.find(
                {data.importGeneration, profile.recordHandle});
            if (found == data.m_standardDwgObjectFrames.end()
                || found->second.raw.m_rawBytes.empty())
                return false;
            std::ostringstream handle;
            handle << std::hex << profile.recordHandle;
            const std::string path = std::string(prefix)
                + "-advmaterial-" + handle.str() + ".raw";
            std::error_code error;
            if (std::filesystem::exists(path, error) || error) return false;
            std::ofstream file(path,
                std::ios::binary | std::ios::out | std::ios::trunc);
            if (!file) return false;
            const auto& bytes = found->second.raw.m_rawBytes;
            file.write(reinterpret_cast<const char*>(bytes.data()),
                       static_cast<std::streamsize>(bytes.size()));
            if (!file) return false;
        }
        return true;
    }

bool DxIfaceStandardDwgCaptureTestAccess::ac1024LayerStateAdmissionControls(dx_iface& iface,  dx_data& data) {
        iface.cData = &data;
        const auto prepare = [&]() {
            return iface.prepareDwgLayerStateOutput(DRW::AC1024, true)
                && iface.m_dwgLayerStateOutputPrepared
                && iface.hasUnchangedDwgLayerStateOutputSource();
        };
        if (!prepare()) return false;
        const auto& snapshot = iface.m_dwgLayerStateOutputSource;
        if (!snapshot.nestedDictionary || !snapshot.nestedRecord
            || !snapshot.nestedScaleHandle
            || snapshot.layerStateRecord.xDictHandle != snapshot.nestedDictionary->handle
            || snapshot.nestedDictionary->m_entries.size() != 1u
            || snapshot.nestedDictionary->m_entries.front().m_handle != snapshot.nestedRecord->handle
            || std::count(iface.m_extensionDictionaryHandles.begin(), iface.m_extensionDictionaryHandles.end(),
                          snapshot.nestedDictionary->handle) != 1
            || std::count(iface.m_extensionXRecordHandles.begin(), iface.m_extensionXRecordHandles.end(),
                          snapshot.nestedRecord->handle) != 1) return false;
        auto savedNested = std::move(iface.m_dwgLayerStateOutputSource.nestedDictionary);
        iface.m_dwgLayerStateOutputSource.nestedDictionary.reset();
        const bool missingSnapshotRefused = !iface.hasUnchangedDwgLayerStateOutputSource();
        iface.m_dwgLayerStateOutputSource.nestedDictionary = std::move(savedNested);
        if (!missingSnapshotRefused || !iface.hasUnchangedDwgLayerStateOutputSource()) return false;
        const std::string empty;
        const dxfRW::DxfObjectsWriteView view{empty, DRW::AC1024, false,
            "UTF-8", dxfRW::DxfCompatibilityProfile::StandaloneSafe};
        std::ostringstream diagnostics;
        auto* savedCerr = std::cerr.rdbuf(diagnostics.rdbuf());
        const bool stagedAccepted = iface.inspectDwgLayerStateOutput(view, true);
        std::cerr.rdbuf(savedCerr);
        if (stagedAccepted) return false;
        dx_iface other;
        other.cData = &data;
        if (other.prepareDwgLayerStateOutput(DRW::AC1024, false)) return false;
        const auto rejectAndRestore = [&](auto& field, const auto& bad) {
            const auto saved = field;
            field = bad;
            const bool lateRefused = !iface.hasUnchangedDwgLayerStateOutputSource();
            const bool refused = !iface.prepareDwgLayerStateOutput(DRW::AC1024, false);
            field = saved;
            return lateRefused && refused && prepare();
        };
        auto root = std::find_if(data.dictionaries.begin(), data.dictionaries.end(),
            [](const DRW_Dictionary& value) { return value.handle == 0xd5u; });
        auto app = std::find_if(data.appIds.begin(), data.appIds.end(),
            [](const DRW_AppId& value) { return value.handle == 0x12u; });
        auto scale = std::find_if(data.scales.begin(), data.scales.end(),
            [](const DRW_Scale& value) { return value.handle == 0x127u; });
        auto companion = std::find_if(data.dictionaries.begin(), data.dictionaries.end(),
            [](const DRW_Dictionary& value) { return value.handle == 0xedu; });
        auto record = std::find_if(data.xRecords.begin(), data.xRecords.end(),
            [](const DRW_XRecord& value) { return value.handle == 0x249u; });
        auto nested = std::find_if(data.xRecords.begin(), data.xRecords.end(),
            [&snapshot](const DRW_XRecord& value) { return value.handle == snapshot.nestedRecord->handle; });
        auto nestedDictionary = std::find_if(data.dictionaries.begin(), data.dictionaries.end(),
            [&snapshot](const DRW_Dictionary& value) { return value.handle == snapshot.nestedDictionary->handle; });
        if (root == data.dictionaries.end() || root->m_entries.size() != 3u
            || app == data.appIds.end() || scale == data.scales.end()
            || companion == data.dictionaries.end() || companion->extData.size() != 2u
            || !companion->extData[1] || !companion->extData[1]->content.s
            || record == data.xRecords.end() || record->m_handleValues.empty()
            || nested == data.xRecords.end() || nested->m_handleValues.size() != 1u
            || nestedDictionary == data.dictionaries.end() || nestedDictionary->m_entries.size() != 1u) return false;
        if (!rejectAndRestore(root->m_entries[1].m_name, std::string("UNRELATED_ROOT"))
            || !rejectAndRestore(root->m_entries[1].m_handle, std::uint32_t{0xedu})
            || !rejectAndRestore(app->name, std::string("OTHER"))
            || !rejectAndRestore(app->parentHandle, std::uint32_t{0xau})
            || !rejectAndRestore(*companion->extData[1]->content.s, std::string("OTHER"))
            || !rejectAndRestore(record->m_handleValues[0].second, std::uint32_t{0x11u})
            || !rejectAndRestore(nested->m_handleValues[0].second, std::uint32_t{0x11u})
            || !rejectAndRestore(nestedDictionary->m_entries[0].m_name, std::string("OTHER"))
            || !rejectAndRestore(scale->parentHandle, std::uint32_t{0x127u})) return false;
        auto frame = data.m_standardDwgObjectFrames.find({data.importGeneration, 0xd5u});
        if (frame == data.m_standardDwgObjectFrames.end()
            || frame->second.raw.m_rawBytes.empty()) return false;
        auto& byte = frame->second.raw.m_rawBytes.front();
        return rejectAndRestore(byte, static_cast<std::uint8_t>(byte ^ 1u));
    }

void DxIfaceStandardDwgCaptureTestAccess::printOpaqueSourceFrames(const dx_data& data,
                                        std::uint64_t generation) {
        for (const auto& entry : data.m_opaqueDwgSourceFrames) {
            if (entry.first.first != generation)
                continue;
            const DRW_UnsupportedObject& frame = entry.second;
            std::cerr << " opaque handle=" << frame.m_handle
                      << " type=" << frame.m_objectType
                      << " record=" << frame.m_recordName
                      << " class=" << frame.m_className
                      << " custom=" << frame.m_isCustomClass
                      << " owner=" << frame.m_parentHandle
                      << " blockOwner=" << frame.m_blockOwnerHandle
                      << " xdict=" << frame.m_xDictHandle
                      << " reactors=";
            for (std::size_t index = 0u;
                 index < frame.m_reactorHandles.size(); ++index)
                std::cerr << (index == 0u ? "" : ",")
                          << frame.m_reactorHandles[index];
            std::cerr << " commonEvidence="
                      << static_cast<unsigned>(frame.m_commonLinkEvidence)
                      << " offset=" << frame.m_objectOffset
                      << " size=" << frame.m_objectSize
                      << " dataStorage=" << frame.m_hasDataStorage
                      << " rawBodyBytes=" << frame.m_rawBytes.size()
                      << '\n';
        }
    }

void DxIfaceStandardDwgCaptureTestAccess::printStandardSourceFrames(const dx_data& data,
                                         std::uint64_t generation) {
        for (const auto& entry : data.m_standardDwgObjectFrames) {
            if (entry.first.first != generation)
                continue;
            const DRW_UnsupportedObject& frame = entry.second.raw;
            std::cerr << " standard handle=" << frame.m_handle
                      << " type=" << frame.m_objectType
                      << " record=" << frame.m_recordName
                      << " class=" << frame.m_className
                      << " custom=" << frame.m_isCustomClass
                      << " payloadMatched=" << entry.second.payloadMatched
                      << " opaquePayload=" << entry.second.opaquePayload
                      << " owner=" << frame.m_parentHandle
                      << " blockOwner=" << frame.m_blockOwnerHandle
                      << " xdict=" << frame.m_xDictHandle
                      << " reactors=";
            for (std::size_t index = 0u;
                 index < frame.m_reactorHandles.size(); ++index)
                std::cerr << (index == 0u ? "" : ",")
                          << frame.m_reactorHandles[index];
            std::cerr << " commonEvidence="
                      << static_cast<unsigned>(frame.m_commonLinkEvidence)
                      << " offset=" << frame.m_objectOffset
                      << " size=" << frame.m_objectSize
                      << " dataStorage=" << frame.m_hasDataStorage
                      << " rawBodyBytes=" << frame.m_rawBytes.size()
                      << '\n';
        }
    }

void DxIfaceStandardDwgCaptureTestAccess::printStandardObjectPayloadSummaries(
            const dx_data& data,  std::uint64_t generation) {
        for (const auto& source : data.m_standardDwgObjectFrames) {
            if (source.first.first != generation)
                continue;
            const std::uint32_t handle = source.first.second;
            const DRW_UnsupportedObject& frame = source.second.raw;
            if (frame.m_objectType == 42) {
                const auto dictionary = std::find_if(
                    data.dictionaries.begin(), data.dictionaries.end(),
                    [handle](const DRW_Dictionary& value) {
                        return value.handle == handle;
                    });
                if (dictionary != data.dictionaries.end()) {
                    std::cout << " standardDictionary handle=" << handle
                              << " owner=" << dictionary->parentHandle
                              << " entries=" << dictionary->m_entries.size()
                              << " reactors="
                              << dictionary->reactorHandles.size()
                              << " xdict=" << dictionary->xDictHandle << '\n';
                    for (const DRW_Dictionary::Entry& entry :
                            dictionary->m_entries) {
                        std::cout << "  dictionaryEntry owner=" << handle
                                  << " key=" << entry.m_name
                                  << " target=" << entry.m_handle << '\n';
                    }
                }
            } else if (frame.m_objectType == 79) {
                const auto record = std::find_if(
                    data.xRecords.begin(), data.xRecords.end(),
                    [handle](const DRW_XRecord& value) {
                        return value.handle == handle;
                    });
                if (record != data.xRecords.end()) {
                    std::cout << " standardXRecord handle=" << handle
                              << " owner=" << record->parentHandle
                              << " values=" << record->m_values.size()
                              << " dataEntries="
                              << record->m_dataEntries.size()
                              << " reactors="
                              << record->reactorHandles.size()
                              << " xdict=" << record->xDictHandle << '\n';
                }
            }
        }
    }

void DxIfaceStandardDwgCaptureTestAccess::reportOpaqueOutputGaps(const dx_data& data) {
        for (const auto& key : data.m_opaqueDwgSourceFrameIdentities) {
            if (key.first != data.importGeneration
                || data.m_opaqueDwgOutputQualifiedFrameIdentities.count(key)
                    != 0u)
                continue;
            const DRW_UnsupportedObject* frame =
                opaqueSourceFrame(data, key.first, key.second);
            const bool standard = frame == nullptr;
            if (standard)
                frame = standardSourceFrame(data, key.first, key.second);
            if (frame == nullptr) {
                std::cerr << "unqualified handle=" << key.second
                          << " frame=missing\n";
                continue;
            }
            std::cerr << "unqualified handle=0x" << std::hex
                      << frame->m_handle << std::dec
                      << " frame=" << (standard ? "standard" : "opaque")
                      << " type=" << frame->m_objectType
                      << " record=" << frame->m_recordName
                      << " class=" << frame->m_className
                      << " custom=" << frame->m_isCustomClass
                      << " common=" << static_cast<unsigned>(
                            frame->m_commonLinkEvidence) << '\n';
        }
    }

bool DxIfaceStandardDwgCaptureTestAccess::rebindScratchDefinitionEed(DRW_UnsupportedObject& raw,  std::uint32_t app,  std::uint32_t layer) {
        unsigned revision = 0u, apps = 0u, layers = 0u;
        switch (raw.m_version) {
        case DRW::AC1015: revision = 2000u; break;
        case DRW::AC1018: revision = 2004u; break;
        case DRW::AC1021: revision = 2007u; break;
        case DRW::AC1024: revision = 2010u; break;
        case DRW::AC1027: revision = 2013u; break;
        case DRW::AC1032: revision = 2018u; break;
        default: return false;
        }
        if (!app || !layer) return false;
        // Scratch authoring only. ODA v5.4.1 ch28 p269: APPID is role5 H;
        // LAYER is eight bytes. Keep the existing local LE producer profile
        // (the independent byte-order disagreement remains unqualified).
        // Replace only observed value bits of identical width, never a length,
        // role, object identity, boundary or a private import/source receipt.
        const auto patch = [&](const dx_raster_wire::EedToken& token) noexcept {
            if (token.code != 1001u && token.code != 1003u) return true;
            const bool application = token.code == 1001u;
            const auto width = token.valueSpan.width();
            if (!token.valueSpan.present || token.valueSpan.end > raw.m_rawBytes.size() * 8u
                || (application ? token.role != 5u || width <= 8u || width > 40u : width != 64u)) return false;
            const auto bits = application ? width - 8u : 64u;
            const std::uint64_t value = application ? app : layer;
            if (bits < 64u && (value >> bits) != 0u) return false;
            const auto begin = token.valueSpan.begin + (application ? 8u : 0u);
            for (std::uint32_t n = 0u; n < bits; ++n) {
                const auto shift = application ? bits - 1u - n : 8u * (n / 8u) + 7u - n % 8u;
                const auto bit = begin + n;
                const auto mask = static_cast<std::uint8_t>(1u << (7u - bit % 8u));
                auto& byte = raw.m_rawBytes[bit / 8u];
                byte = static_cast<std::uint8_t>((byte & ~mask) | (((value >> shift) & 1u) ? mask : 0u));
            }
            if (application) ++apps; else ++layers;
            return true;
        };
        const auto proof = dx_raster_wire::observe(raw.m_rawBytes.data(), raw.m_rawBytes.size(), revision,
            dx_raster_wire::Kind::Definition, raw.m_bodyBitSize, dx_raster_wire::detail::Ignore{}, patch,
            static_cast<std::uint32_t>(raw.m_objectType));
        return proof.status == dx_raster_wire::Status::Proven && apps == 1u && layers == 1u;
    }

bool DxIfaceStandardDwgCaptureTestAccess::physicalDirectRaster1032Wire(
            const dx_data& data,  std::int32_t expectedFrame) {
        const auto frame = data.m_opaqueDwgSourceFrames.find({data.importGeneration, 0x2Fu});
        if (frame == data.m_opaqueDwgSourceFrames.end()
            || data.namedObjectDictionary.handle != 0xAu) return false;
        const auto& raw = frame->second;
        const std::uint32_t handleStart = expectedFrame == 1 ? 73u : 65u;
        const std::uint32_t scalarEnd = expectedFrame == 1 ? 72u : 64u;
        if (raw.m_version != DRW::AC1032
            || raw.m_rawBytes.size() != (expectedFrame == 1 ? 14u : 13u)
            || raw.m_bodyBitSize != 39u) return false;
        using namespace dx_raster_wire;
        detail::Bits body{raw.m_rawBytes.data(), 0u, scalarEnd + 1u};
        if (body.take(2u) != 1u || body.take(8u) + 0x1F0u != 512u
            || detail::handle(body, 0u, 0u, true).value != 0x2Fu
            || body.shortValue() != 0u || body.longValue() != 1u
            || body.take(1u) != 1u || body.take(1u) != 0u
            || body.longValue() != 0u || body.pos != 42u) return false;
        const auto frameBitStart = body.pos;
        if (body.shortValue() != static_cast<std::uint32_t>(expectedFrame)
            || body.pos - frameBitStart != (expectedFrame == 1 ? 10u : 2u)
            || body.shortValue() != 1u || body.shortValue() != 3u
            || body.pos != scalarEnd || body.take(1u) != 0u || !body.good)
            return false;
        detail::Bits handles{raw.m_rawBytes.data(), handleStart,
                              static_cast<std::uint32_t>(raw.m_rawBytes.size() * 8u)};
        const auto owner = detail::handle(handles, 4u, 0x2Fu);
        const auto reactor = detail::handle(handles, 4u, 0x2Fu);
        if (!handles.good || owner.role != 4u || reactor.role != 4u
            || owner.value != 0xAu || reactor.value != 0xAu
            || handles.pos != handleStart + 32u) return false;
        while (handles.pos < handles.end) if (handles.take(1u) != 0u) return false;
        return true;
    }

bool DxIfaceStandardDwgCaptureTestAccess::physicalDirectRaster1024Wire(
            const dx_data& data,  std::int32_t expectedFrame) {
        const auto frame = data.m_opaqueDwgSourceFrames.find(
            {data.importGeneration, 0x2Fu});
        if (frame == data.m_opaqueDwgSourceFrames.end()
            || data.namedObjectDictionary.handle != 0x0Au)
            return false;
        const auto& raw = frame->second;
        const std::uint32_t scalarEnd = expectedFrame == 1 ? 71u : 63u;
        if (raw.m_version != DRW::AC1024
            || raw.m_rawBytes.size() != (expectedFrame == 1 ? 13u : 12u)
            || raw.m_objectType != 512u || raw.m_handle != 0x2Fu
            || !raw.m_isCustomClass)
            return false;
        DRW_TextCodec text;
        text.setVersion(DRW::AC1024, false);
        dwgBuffer body(raw.m_rawBytes.data(), raw.m_rawBytes.size(), &text);
        if (body.getObjType(DRW::AC1024) != 512u
            || body.getHandle().ref != 0x2Fu
            || body.getBitShort() != 0u || body.getBitLong() != 1
            || body.getBit() != 1u || body.getBitLong() != 0
            || !body.isGood())
            return false;
        const auto frameStart = body.getPosition() * 8u + body.getBitPos();
        if (body.getBitShort() != expectedFrame || !body.isGood())
            return false;
        const auto frameEnd = body.getPosition() * 8u + body.getBitPos();
        if (frameEnd - frameStart != (expectedFrame == 1 ? 10u : 2u)
            || body.getBitShort() != 1u || body.getBitShort() != 3u
            || body.getPosition() * 8u + body.getBitPos() != scalarEnd
            || body.getBit() != 0u)
            return false;
        const auto ownerStart = body.getPosition() * 8u + body.getBitPos();
        const auto owner = body.getHandle();
        const auto ownerEnd = body.getPosition() * 8u + body.getBitPos();
        const auto reactor = body.getHandle();
        const auto reactorEnd = body.getPosition() * 8u + body.getBitPos();
        return body.isGood() && ownerStart == scalarEnd + 1u
            && ownerEnd - ownerStart == 16u
            && reactorEnd - ownerEnd == 16u && owner.code == 4u
            && owner.ref == 0x0Au && reactor.code == 4u
            && reactor.ref == 0x0Au;
    }

bool DxIfaceStandardDwgCaptureTestAccess::physicalDirectRaster1018Wire(
            const dx_data& data,  std::int32_t expectedFrame) {
        const auto frame = data.m_opaqueDwgSourceFrames.find(
            {data.importGeneration, 0x2Fu});
        if (frame == data.m_opaqueDwgSourceFrames.end()
            || data.namedObjectDictionary.handle != 0x0Au)
            return false;
        const auto& raw = frame->second;
        const std::uint32_t scalarEnd = expectedFrame == 1 ? 111u : 103u;
        const std::uint32_t rawBits = expectedFrame == 1 ? 144u : 136u;
        if (raw.m_version != DRW::AC1018
            || raw.m_rawBytes.size() != (expectedFrame == 1 ? 18u : 17u)
            || raw.m_bodyBitSize != 0u || raw.m_objectType != 512u
            || raw.m_handle != 0x2Fu || !raw.m_isCustomClass
            || raw.m_commonLinkEvidence != DRW_DwgCommonLinkEvidence::Unknown)
            return false;
        using namespace dx_raster_wire::detail;
        Bits body{raw.m_rawBytes.data(), 0u, rawBits};
        if (body.shortValue() != 512u || body.little(4u) != scalarEnd
            || handle(body, 0u, 0u, true).value != 0x2Fu
            || body.shortValue() != 0u || body.longValue() != 1u
            || body.take(1u) != 1u || body.longValue() != 0u
            || !body.good || body.pos != 81u)
            return false;
        const auto frameStart = body.pos;
        if (body.shortValue() != static_cast<std::uint32_t>(expectedFrame)
            || body.pos - frameStart != (expectedFrame == 1 ? 10u : 2u)
            || body.shortValue() != 1u || body.shortValue() != 3u
            || !body.good || body.pos != scalarEnd)
            return false;
        const auto owner = handle(body, 4u, 0x2Fu);
        const auto reactor = handle(body, 4u, 0x2Fu);
        return body.good && owner.role == 4u && owner.value == 0x0Au
            && reactor.role == 4u && reactor.value == 0x0Au
            && body.pos == scalarEnd + 32u
            && body.take(rawBits - body.pos) == 0u && body.good
            && body.pos == rawBits;
    }

bool DxIfaceStandardDwgCaptureTestAccess::physicalDirectWipeoutWire(
            const dx_data& data,  std::uint8_t expectedFrame) {
        const auto frame = data.m_opaqueDwgSourceFrames.find({data.importGeneration, 0x30u});
        const auto typed = data.dwgWipeoutVariables.find({data.importGeneration, 0x30u});
        if (frame == data.m_opaqueDwgSourceFrames.end() || typed == data.dwgWipeoutVariables.end()
            || data.namedObjectDictionary.handle != 0xAu || typed->second.parentHandle != 0xAu
            || typed->second.m_displayFrame != expectedFrame
            || typed->second.reactorHandles != std::vector<std::uint32_t>{0xAu}
            || typed->second.extensionDictionaryFlag() != 1u) return false;
        const auto& raw = frame->second;
        if (raw.m_version == DRW::AC1018) {
            const std::uint32_t scalarEnd = expectedFrame == 1u ? 89u : 81u;
            const std::uint32_t rawBits = expectedFrame == 1u ? 128u : 120u;
            if (raw.m_rawBytes.size() != (expectedFrame == 1u ? 16u : 15u)
                || raw.m_bodyBitSize != 0u
                || raw.m_objectType != (expectedFrame == 1u ? 516 : 513)
                || !raw.m_isCustomClass
                || raw.m_commonLinkEvidence
                    != DRW_DwgCommonLinkEvidence::Unknown)
                return false;
            using namespace dx_raster_wire::detail;
            Bits body{raw.m_rawBytes.data(), 0u, rawBits};
            if (body.shortValue() != (expectedFrame == 1u ? 516u : 513u)
                || body.little(4u) != scalarEnd
                || handle(body, 0u, 0u, true).value != 0x30u
                || body.shortValue() != 0u || body.longValue() != 1u
                || body.take(1u) != 1u || !body.good || body.pos != 79u)
                return false;
            const auto frameStart = body.pos;
            if (body.shortValue() != expectedFrame
                || body.pos - frameStart != (expectedFrame == 1u ? 10u : 2u)
                || body.pos != scalarEnd)
                return false;
            const auto owner = handle(body, 4u, 0x30u);
            if (!body.good || owner.role != 4u || owner.value != 0xAu
                || body.pos != scalarEnd + 16u)
                return false;
            const auto reactor = handle(body, 4u, 0x30u);
            if (!body.good || reactor.role != 4u || reactor.value != 0xAu
                || body.pos != scalarEnd + 32u)
                return false;
            while (body.pos < rawBits)
                if (body.take(1u) != 0u) return false;
            if (!body.good || body.pos != rawBits) return false;
            return std::count_if(data.namedObjectDictionary.m_entries.begin(),
                data.namedObjectDictionary.m_entries.end(), [](const DRW_Dictionary::Entry& e) {
                    return e.m_name == "ACAD_WIPEOUT_VARS" && e.m_handle == 0x30u;
                }) == 1;
        }
        using namespace dx_raster_wire;
        if (raw.m_version == DRW::AC1024) {
            const std::array<std::uint8_t, 10> expected{{
                0x44u, 0x40u, 0x4Cu, 0x24u, 0x07u,
                0x10u, 0x42u, 0x90u, 0x42u, 0x80u}};
            const std::uint32_t handleStart = expectedFrame == 1u ? 50u : 42u;
            if (raw.m_rawBytes.size() != (expectedFrame == 1u ? 11u : 10u)
                || raw.m_objectType != (expectedFrame == 1u ? 516 : 513)
                || raw.m_bodyBitSize != 38u
                || (expectedFrame == 0u
                    && !std::equal(expected.begin(), expected.end(),
                                   raw.m_rawBytes.begin())))
                return false;
            detail::Bits body{raw.m_rawBytes.data(), 0u, handleStart};
            if (body.take(2u) != 1u
                || body.take(8u) + 0x1F0u
                    != (expectedFrame == 1u ? 516u : 513u)
                || detail::handle(body, 0u, 0u, true).value != 0x30u
                || body.shortValue() != 0u || body.longValue() != 1u
                || body.take(1u) != 1u)
                return false;
            const auto frameStart = body.pos;
            if (body.shortValue() != expectedFrame
                || body.pos - frameStart != (expectedFrame == 1u ? 10u : 2u)
                || body.pos + 1u != handleStart || body.take(1u) != 0u
                || !body.good)
                return false;
            detail::Bits handles{raw.m_rawBytes.data(), handleStart,
                static_cast<std::uint32_t>(raw.m_rawBytes.size() * 8u)};
            const auto owner = detail::handle(handles, 4u, 0x30u);
            const auto reactor = detail::handle(handles, 4u, 0x30u);
            if (!handles.good || owner.role != 4u || reactor.role != 4u
                || owner.value != 0xAu || reactor.value != 0xAu
                || handles.pos != handleStart + 32u)
                return false;
            while (handles.pos < handles.end)
                if (handles.take(1u) != 0u) return false;
            return std::count_if(data.namedObjectDictionary.m_entries.begin(),
                data.namedObjectDictionary.m_entries.end(), [](const DRW_Dictionary::Entry& e) {
                    return e.m_name == "ACAD_WIPEOUT_VARS" && e.m_handle == 0x30u;
                }) == 1;
        }
        if ((raw.m_version != DRW::AC1027
                && raw.m_version != DRW::AC1032)
            || raw.m_bodyBitSize != 37u)
            return false;
        const std::uint32_t expectedClass = expectedFrame == 1u ? 516u
            : raw.m_version == DRW::AC1027 ? 516u : 514u;
        if (raw.m_version == DRW::AC1032) {
            const std::array<std::uint8_t, 10> expected{{
                0x44u, 0x80u, 0x4Cu, 0x24u, 0x06u,
                0x88u, 0x21u, 0x48u, 0x21u, 0x40u}};
            if (raw.m_hasDataStorage
                || (expectedFrame == 0u
                    && !std::equal(expected.begin(), expected.end(),
                                   raw.m_rawBytes.begin())))
                return false;
        }
        const std::uint32_t handleStart = expectedFrame == 1u ? 51u : 43u;
        if (raw.m_rawBytes.size() != (expectedFrame == 1u ? 11u : 10u))
            return false;
        detail::Bits body{raw.m_rawBytes.data(), 0u, handleStart};
        if (body.take(2u) != 1u || body.take(8u) + 0x1F0u != expectedClass
            || detail::handle(body, 0u, 0u, true).value != 0x30u
            || body.shortValue() != 0u || body.longValue() != 1u
            || body.take(1u) != 1u || body.take(1u) != 0u)
            return false;
        const auto frameStart = body.pos;
        if (body.shortValue() != expectedFrame
            || body.pos - frameStart != (expectedFrame == 1u ? 10u : 2u)
            || body.pos + 1u != handleStart || body.take(1u) != 0u
            || !body.good)
            return false;
        detail::Bits handles{raw.m_rawBytes.data(), handleStart,
            static_cast<std::uint32_t>(raw.m_rawBytes.size() * 8u)};
        const auto parent = detail::handle(handles, 4u, 0x30u);
        const auto reactor = detail::handle(handles, 4u, 0x30u);
        if (!handles.good || parent.role != 4u || reactor.role != 4u
            || parent.value != 0xAu || reactor.value != 0xAu
            || handles.pos != handleStart + 32u) return false;
        while (handles.pos < handles.end)
            if (handles.take(1u) != 0u) return false;
        return std::count_if(data.namedObjectDictionary.m_entries.begin(),
            data.namedObjectDictionary.m_entries.end(), [](const DRW_Dictionary::Entry& e) {
                return e.m_name == "ACAD_WIPEOUT_VARS" && e.m_handle == 0x30u;
            }) == 1;
    }

bool DxIfaceStandardDwgCaptureTestAccess::toggleWipeoutFrameOneWireValue(dx_data& data,  std::uint32_t handle) {
        const auto found = data.m_opaqueDwgSourceFrames.find({data.importGeneration, handle});
        if (found == data.m_opaqueDwgSourceFrames.end()) return false;
        auto& raw = found->second;
        const auto total = static_cast<std::uint32_t>(raw.m_rawBytes.size() * 8u);
        const bool inline2004 = raw.m_version == DRW::AC1018;
        if ((!inline2004 && raw.m_version != DRW::AC1024 && raw.m_version != DRW::AC1027
             && raw.m_version != DRW::AC1032)
            || (!inline2004 && (!raw.m_bodyBitSize || raw.m_bodyBitSize >= total)))
            return false;
        dx_raster_wire::detail::Bits body{raw.m_rawBytes.data(), 0u,
            inline2004 ? total : total - raw.m_bodyBitSize};
        const auto tag = inline2004 ? 0u : body.take(2u);
        const auto type = inline2004 ? body.shortValue() : tag == 0u ? body.take(8u)
            : tag == 1u ? body.take(8u) + 0x1F0u : body.little(2u);
        if (inline2004) {
            const auto end = static_cast<std::uint32_t>(body.little(4u));
            if (!body.good || end > total || end <= body.pos) return false;
            body.end = end;
        }
        if (tag == 3u || type != static_cast<std::uint32_t>(raw.m_objectType)
            || dx_raster_wire::detail::handle(body, 0u, 0u, true).value != handle
            || body.shortValue() != 0u || body.longValue() != 1u || body.take(1u) != 1u
            || (raw.m_version >= DRW::AC1027 && body.take(1u) != 0u))
            return false;
        const auto start = body.pos;
        if (body.take(2u) != 1u || body.end - body.pos < 8u) return false;
        const auto bit = start + 9u;
        raw.m_rawBytes[bit / 8u] ^= static_cast<std::uint8_t>(1u << (7u - bit % 8u));
        return true;
    }

bool DxIfaceStandardDwgCaptureTestAccess::makeWipeoutFrameOneLongBitShort(dx_data& data,  std::uint32_t handle) {
        const auto found = data.m_opaqueDwgSourceFrames.find({data.importGeneration, handle});
        if (found == data.m_opaqueDwgSourceFrames.end()) return false;
        auto& raw = found->second;
        const auto total = static_cast<std::uint32_t>(raw.m_rawBytes.size() * 8u);
        const bool inline2004 = raw.m_version == DRW::AC1018;
        if ((!inline2004 && raw.m_version != DRW::AC1024 && raw.m_version != DRW::AC1027
             && raw.m_version != DRW::AC1032)
            || (!inline2004 && (!raw.m_bodyBitSize || raw.m_bodyBitSize >= total)))
            return false;
        dx_raster_wire::detail::Bits body{raw.m_rawBytes.data(), 0u,
            inline2004 ? total : total - raw.m_bodyBitSize};
        const auto tag = inline2004 ? 0u : body.take(2u);
        const auto type = inline2004 ? body.shortValue() : tag == 0u ? body.take(8u)
            : tag == 1u ? body.take(8u) + 0x1F0u : body.little(2u);
        const auto lengthStart = body.pos;
        if (inline2004) {
            const auto end = static_cast<std::uint32_t>(body.little(4u));
            if (!body.good || end > total || end <= body.pos) return false;
            body.end = end;
        }
        if (tag == 3u || type != static_cast<std::uint32_t>(raw.m_objectType)
            || dx_raster_wire::detail::handle(body, 0u, 0u, true).value != handle
            || body.shortValue() != 0u || body.longValue() != 1u || body.take(1u) != 1u
            || (raw.m_version >= DRW::AC1027 && body.take(1u) != 0u))
            return false;
        const auto start = body.pos;
        if (body.take(2u) != 1u || body.take(8u) != 1u || !body.good) return false;
        std::vector<std::uint8_t> result(raw.m_rawBytes.size() + 1u, 0u);
        std::uint32_t output = 0u;
        const auto put = [&result, &output](std::uint32_t bit) {
            if (bit != 0u) result[output / 8u] |= static_cast<std::uint8_t>(1u << (7u - output % 8u));
            ++output;
        };
        const auto copy = [&raw, &put](std::uint32_t first, std::uint32_t last) {
            for (auto bit = first; bit < last; ++bit)
                put((raw.m_rawBytes[bit / 8u] >> (7u - bit % 8u)) & 1u);
        };
        copy(0u, start);
        put(0u); put(0u); // BS tag 00: 16-bit little-endian payload
        copy(start + 2u, start + 10u); // low byte is 1
        for (unsigned bit = 0; bit != 8u; ++bit) put(0u);
        copy(start + 10u, total);
        if (output != total + 8u) return false;
        const auto handleStart = inline2004 ? body.end + 8u : total + 8u - raw.m_bodyBitSize;
        if (inline2004) {
            for (unsigned byte = 0; byte != 4u; ++byte)
                for (unsigned bit = 0; bit != 8u; ++bit) {
                    const auto position = lengthStart + byte * 8u + bit;
                    const auto mask = static_cast<std::uint8_t>(1u << (7u - position % 8u));
                    if ((handleStart >> (byte * 8u + 7u - bit)) & 1u) result[position / 8u] |= mask;
                    else result[position / 8u] &= static_cast<std::uint8_t>(~mask);
                }
        }
        dx_raster_wire::detail::Bits scalar{result.data(), start, handleStart};
        if (scalar.shortValue() != 1u || !scalar.good || scalar.pos != start + 18u
            || (inline2004 ? scalar.pos != handleStart : scalar.pos >= handleStart)) return false;
        while (scalar.pos < handleStart) if (scalar.take(1u) != 0u) return false;
        dx_raster_wire::detail::Bits handles{result.data(), handleStart, total + 8u};
        const auto owner = dx_raster_wire::detail::handle(handles, 4u, handle);
        const auto reactor = dx_raster_wire::detail::handle(handles, 4u, handle);
        const auto expectedParent = inline2004 ? data.namedObjectDictionary.handle : raw.m_parentHandle;
        if (!handles.good || owner.role != 4u || reactor.role != 4u
            || owner.value != expectedParent || reactor.value != expectedParent
            || handles.end - handles.pos > 7u) return false;
        while (handles.pos < handles.end) if (handles.take(1u) != 0u) return false;
        raw.m_rawBytes.swap(result);
        return true;
    }

bool DxIfaceStandardDwgCaptureTestAccess::makeRasterFrameOneLongBitShort(dx_data& data,  std::uint32_t handle) {
        const auto found = data.m_opaqueDwgSourceFrames.find({data.importGeneration, handle});
        if (found == data.m_opaqueDwgSourceFrames.end()) return false;
        auto& raw = found->second;
        const auto total = static_cast<std::uint32_t>(raw.m_rawBytes.size() * 8u);
        const bool inline2004 = raw.m_version == DRW::AC1018;
        if ((!inline2004 && raw.m_version != DRW::AC1024 && raw.m_version != DRW::AC1027
             && raw.m_version != DRW::AC1032)
            || (!inline2004 && (!raw.m_bodyBitSize || raw.m_bodyBitSize >= total)))
            return false;
        dx_raster_wire::detail::Bits body{raw.m_rawBytes.data(), 0u,
            inline2004 ? total : total - raw.m_bodyBitSize};
        const auto tag = inline2004 ? 0u : body.take(2u);
        const auto type = inline2004 ? body.shortValue() : tag == 0u ? body.take(8u)
            : tag == 1u ? body.take(8u) + 0x1F0u : body.little(2u);
        const auto lengthStart = body.pos;
        if (inline2004) {
            const auto end = static_cast<std::uint32_t>(body.little(4u));
            if (!body.good || end > total || end <= body.pos) return false;
            body.end = end;
        }
        if (tag == 3u || type != static_cast<std::uint32_t>(raw.m_objectType)
            || dx_raster_wire::detail::handle(body, 0u, 0u, true).value != handle
            || body.shortValue() != 0u || body.longValue() != 1u || body.take(1u) != 1u
            || (raw.m_version >= DRW::AC1027 && body.take(1u) != 0u)
            || body.longValue() != 0u)
            return false;
        const auto start = body.pos;
        if (body.take(2u) != 1u || body.take(8u) != 1u || !body.good) return false;
        std::vector<std::uint8_t> result(raw.m_rawBytes.size() + 1u, 0u);
        std::uint32_t output = 0u;
        const auto put = [&result, &output](std::uint32_t bit) {
            if (bit != 0u) result[output / 8u] |= static_cast<std::uint8_t>(1u << (7u - output % 8u));
            ++output;
        };
        const auto copy = [&raw, &put](std::uint32_t first, std::uint32_t last) {
            for (auto bit = first; bit < last; ++bit)
                put((raw.m_rawBytes[bit / 8u] >> (7u - bit % 8u)) & 1u);
        };
        copy(0u, start);
        put(0u); put(0u); // BS tag 00: 16-bit little-endian payload
        copy(start + 2u, start + 10u); // low byte is 1
        for (unsigned bit = 0; bit != 8u; ++bit) put(0u);
        copy(start + 10u, total);
        if (output != total + 8u) return false;
        const auto handleStart = inline2004 ? body.end + 8u : total + 8u - raw.m_bodyBitSize;
        if (inline2004) {
            for (unsigned byte = 0; byte != 4u; ++byte)
                for (unsigned bit = 0; bit != 8u; ++bit) {
                    const auto position = lengthStart + byte * 8u + bit;
                    const auto mask = static_cast<std::uint8_t>(1u << (7u - position % 8u));
                    if ((handleStart >> (byte * 8u + 7u - bit)) & 1u) result[position / 8u] |= mask;
                    else result[position / 8u] &= static_cast<std::uint8_t>(~mask);
                }
        }
        dx_raster_wire::detail::Bits scalar{result.data(), start, handleStart};
        if (scalar.shortValue() != 1u || !scalar.good || scalar.pos != start + 18u
            || scalar.shortValue() != 1u || scalar.shortValue() != 3u
            || (inline2004 ? scalar.pos != handleStart : scalar.pos >= handleStart)) return false;
        while (scalar.pos < handleStart) if (scalar.take(1u) != 0u) return false;
        dx_raster_wire::detail::Bits handles{result.data(), handleStart, total + 8u};
        const auto owner = dx_raster_wire::detail::handle(handles, 4u, handle);
        const auto reactor = dx_raster_wire::detail::handle(handles, 4u, handle);
        const auto expectedParent = inline2004 ? data.namedObjectDictionary.handle : raw.m_parentHandle;
        if (!handles.good || owner.role != 4u || reactor.role != 4u
            || owner.value != expectedParent || reactor.value != expectedParent
            || handles.end - handles.pos > 7u) return false;
        while (handles.pos < handles.end) if (handles.take(1u) != 0u) return false;
        raw.m_rawBytes.swap(result);
        return true;
    }

bool DxIfaceStandardDwgCaptureTestAccess::rootedCustomDefinitionReady(const dx_data& data,  bool alias,  bool missingRows) {
        using State = dx_class_evidence::RasterState;
        if (!rasterReady(data, 2u) || !rasterWireReady(data)
            || data.dwgClassEvidence().state != (missingRows ? dx_class_evidence::State::MissingRows : dx_class_evidence::State::Joined)) {
            std::cerr << "rooted source frames=" << data.m_rasterDwgSources.size() << " captureFailed=" << data.m_rasterDwgSourceFailed
                      << " ready=" << rasterReady(data, 2u) << " wire=" << rasterWireReady(data)
                      << " table=" << static_cast<unsigned>(data.dwgClassEvidence().state) << '\n';
            return false;
        }
        unsigned definitions = 0u, reactors = 0u, dependencies = 0u;
        for (const auto& entry : data.m_rasterDwgSources) {
            const auto& frame = entry.second;
            const bool definition = definitionSource(frame.raw);
            const auto state = missingRows ? State::TableUnavailable : definition && alias ? State::AliasedIdentity : State::Joined;
            std::cout << "Rooted custom raster version=" << frame.raw.m_version << " type=" << frame.raw.m_objectType
                << " resolved=" << frame.publication.m_resolvedType << " class=" << static_cast<unsigned>(frame.classBinding.state)
                << " expected=" << static_cast<unsigned>(state) << " profileIssues=" << frame.profileIssues
                << " dependencies=" << frame.eedDependencies.size() << '\n';
            if (!frame.raw.m_isCustomClass || !frame.raw.m_hasClassDefinition || frame.raw.m_objectType < 500
                || frame.publication.m_encodedType != frame.raw.m_objectType || !frame.publication.m_classStreamOrdinal
                || frame.publication.m_resolvedType != (definition ? dwgObjType::IMAGEDEF : frame.raw.m_objectType)
                || !frame.classBindingObserved || frame.classBinding.state != state
                || (missingRows ? static_cast<bool>(frame.classBinding.rows) : !frame.classBinding.rows)
                || (!missingRows && (frame.classBinding.ordinal != *frame.publication.m_classStreamOrdinal
                    || frame.classBinding.number != frame.raw.m_objectType))
                || !frame.classReadAttempt || frame.classReadAttempt != frame.classPublicationAttempt
                || frame.classBinding.attempt != frame.classReadAttempt
                || !(frame.profileIssues & dx_raster_wire::ClassEnvelope)
                || !(frame.profileIssues & dx_raster_wire::TextSemanticsNotIndependent)) return false;
            for (const auto& dep : frame.eedDependencies) {
                if (!dep.event || !dep.read || dep.read != frame.nameImport || dep.read->attempt != frame.classReadAttempt
                    || dep.binding != dx_data::RasterDwgDependency::Binding::SourceName) return false;
                ++dependencies;
            }
            if (definition) ++definitions; else ++reactors;
        }
        return definitions == 1u && reactors == 1u && dependencies == 2u;
    }

bool DxIfaceStandardDwgCaptureTestAccess::rasterEedHistoryControls(dx_data& data,  const dx_data& foreign) {
        dx_iface checker; checker.cData = &data;
        const auto nameBytes = data.m_rasterDwgNameBytes, rasterBytes = data.m_rasterDwgSourceBytes;
        const auto exercise = [&](auto& rows, const auto& outside, const std::string& name) {
            const auto original = rows;
            std::vector<decltype(rows.begin())> selected;
            for (auto at = rows.begin(); at != rows.end(); ++at) if (at->name == name) selected.push_back(at);
            if (selected.size() != 2u || !selected[0]->sameDwgNameSource(*selected[1])
                || !selected[0]->dwgNameSource() || selected[0]->dwgNameSource() == selected[1]->dwgNameSource()) return false;
            const auto other = std::find_if(outside.begin(), outside.end(), [&](const auto& row) { return row.name == name; });
            if (other == outside.end() || !selected[0]->sameDwgNameSource(*other)
                || selected[0]->dwgNameSource() == other->dwgNameSource()) return false;
            for (unsigned import = 0u; import < 2u; ++import) for (unsigned fault = 0u; fault < 7u; ++fault) {
                selected.clear();
                for (auto at = rows.begin(); at != rows.end(); ++at) if (at->name == name) selected.push_back(at);
                auto at = selected[import];
                if (fault == 0u) at->name += "_EDIT";
                if (fault == 1u) at->handle ^= 1u;
                if (fault == 2u) rows.erase(at);
                if (fault == 3u) rows.push_back(*at); // Duplicate owner, not merely equal bytes.
                if (fault == 4u) { const auto handle = at->handle; at->reset(); at->handle = handle; at->name = name; }
                if (fault == 5u) *at = *selected[1u - import]; // Foreign historical owner cannot replace this one.
                if (fault == 6u) rows.push_back(*other); // Equal bytes from a read outside this dataset's receipt ledger.
                const bool refused = !checker.hasUnchangedRasterDwgSources();
                rows = original;
                if (!refused || !checker.hasUnchangedRasterDwgSources()) return false;
            }
            return true;
        };
        if (!exercise(data.appIds, foreign.appIds, "RASTER_EED_APP")
            || !exercise(data.layers, foreign.layers, "RASTER_EED_LAYER")) return false;
        checker.finishRasterDwgSources(true);
        return checker.hasUnchangedRasterDwgSources() && nameBytes == data.m_rasterDwgNameBytes
            && rasterBytes == data.m_rasterDwgSourceBytes;
    }

bool DxIfaceStandardDwgCaptureTestAccess::rasterClassBindingControls(dx_data& data,  dx_iface& iface) {
        using State = dx_class_evidence::RasterState;
        for (const auto& source : data.m_rasterDwgSources) {
            const auto& original = source.second;
            const auto binding = iface.rasterClassBinding(original);
            if (!dx_class_evidence::sameRasterBinding(binding, original.classBinding)) return false;
            for (unsigned fault = 0; fault != 5u; ++fault) {
                auto bad = original;
                if (fault == 0u) ++bad.classReadAttempt;
                if (fault == 1u) ++bad.classPublicationAttempt;
                if (fault == 2u) ++bad.publication.m_encodedType;
                if (fault == 3u) ++bad.publication.m_resolvedType;
                if (fault == 4u) bad.publication.m_isEntity = true;
                if (iface.rasterClassBinding(bad).state != State::Contradiction) return false;
            }
            if (!original.raw.m_isCustomClass) {
                auto bad = original; bad.publication.m_classStreamOrdinal = 0u;
                if (iface.rasterClassBinding(bad).state != State::Contradiction) return false;
                continue;
            }
            auto manual = original; manual.classReadAttempt = manual.classPublicationAttempt = 0u;
            if (iface.rasterClassBinding(manual).state != State::NoReadContext) return false; // No borrowing by public label.
            if (binding.state != State::Joined) continue;
            for (unsigned fault = 0; fault != 11u; ++fault) {
                auto bad = original;
                switch (fault) {
                case 0: bad.publication.m_classStreamOrdinal.reset(); break;
                case 1: bad.publication.m_classStreamOrdinal = binding.rows->entries.size(); break;
                case 2: ++bad.raw.m_classProxyFlag; break;
                case 3: bad.raw.m_classWasProxy = !bad.raw.m_classWasProxy; break;
                case 4: ++bad.raw.m_classEntityFlagRaw; break;
                case 5: ++bad.raw.m_classDwgVersion; break;
                case 6: ++bad.raw.m_classMaintenanceVersion; break;
                case 7: ++bad.raw.m_classUnknown1; break;
                case 8: ++bad.raw.m_classUnknown2; break;
                case 9: bad.raw.m_classAppName += "_EDIT"; break;
                case 10: bad.sourceCodePageId ^= 1u; break;
                }
                if (iface.rasterClassBinding(bad).state != State::Contradiction) return false;
            }
            auto& table = data.m_classEvidenceImports.at(original.generation);
            const auto state = table.result.state;
            table.result.state = dx_class_evidence::State::LateCallback;
            const bool refused = iface.rasterClassBinding(original).state == State::TableUnavailable
                && !iface.hasUnchangedRasterDwgSources();
            table.result.state = state;
            if (!refused || !iface.hasUnchangedRasterDwgSources()) return false;
            const auto rows = table.rows;
            table.rows = std::make_shared<const dx_class_evidence::Rows>(*rows);
            const bool replaced = !iface.hasUnchangedRasterDwgSources();
            table.rows = rows;
            if (!replaced || !iface.hasUnchangedRasterDwgSources()) return false;
        }
        const auto coverage = data.dwgClassCoverage;
        data.dwgClassCoverage.m_entries.clear();
        const bool publicAdvisory = iface.hasUnchangedRasterDwgSources();
        data.dwgClassCoverage = coverage;
        if (!publicAdvisory) return false; // Private source authority is not rebuilt from this public copy.
        const auto bytes = data.m_rasterDwgSourceBytes;
        iface.finishRasterDwgSources(true);
        return bytes == data.m_rasterDwgSourceBytes && iface.hasUnchangedRasterDwgSources();
    }

bool DxIfaceStandardDwgCaptureTestAccess::rasterEedProfileControls(const dx_data& source) {
        for (const auto& original : source.m_rasterDwgSources) {
            if (original.second.eedDependencies.empty()) continue;
            for (unsigned mode = 0; mode != 7u; ++mode) {
                const bool definition = definitionSource(original.second.raw);
                dx_data data; dx_iface receiver; receiver.cData = &data; receiver.currentBlock = data.mBlock;
                data.sourceFormat = dx_source_format::DWG; data.importGeneration = original.first.first;
                data.dwgReadOutcome = source.dwgReadOutcome; data.appIds = source.appIds; data.layers = source.layers;
                if (mode != 1u) {
                    data.m_standardDwgAppIdSources = source.m_standardDwgAppIdSources;
                    data.m_standardDwgLayerSources = source.m_standardDwgLayerSources;
                }
                auto raw = original.second.raw;
                if (mode == 2u) { data.dwgReadOutcome.sourceCodePageFieldPresent = false; data.dwgReadOutcome.sourceCodePageRecognized = false; }
                if (mode == 3u && !definition) raw.m_classWasProxy = true;
                if (mode == 4u && !definition) raw.m_classEntityFlagRaw = 0x1F2u;
                DRW_TableEntry* typed = nullptr;
                if (definition) {
                    auto at = data.imageDefinitions.emplace(original.first,
                        dynamic_cast<const DRW_ImageDef&>(*original.second.typedBaseline)); typed = &at.first->second;
                } else {
                    auto at = data.imageDefinitionReactors.emplace(original.first,
                        dynamic_cast<const DRW_ImageDefinitionReactor&>(*original.second.typedBaseline)); typed = &at.first->second;
                }
                if (mode == 5u) for (const auto& dep : original.second.eedDependencies) if (dep.wire.code == 1003u) {
                    const auto wide = dep.wire.value | UINT64_C(0x100000000);
                    for (unsigned n = 0; n < 64u; ++n) {
                        const auto bit = dep.wire.valueSpan.begin + n;
                        const auto value = (wide >> (8u * (n / 8u) + 7u - n % 8u)) & 1u;
                        auto& byte = raw.m_rawBytes.at(bit / 8u); const auto mask = static_cast<std::uint8_t>(1u << (7u - bit % 8u));
                        byte = static_cast<std::uint8_t>((byte & ~mask) | (value ? mask : 0u));
                    }
                    std::ostringstream text; text << std::uppercase << std::hex << wide;
                    typed->extData.at(dep.wire.index)->addString(1003, text.str());
                    typed->extData.at(dep.wire.index)->setLayerRefName(text.str());
                    typed->extData.at(dep.wire.index)->setDwgRawLayerReference(wide, raw.m_version);
                }
                if (mode == 6u) for (const auto& dep : original.second.eedDependencies) if (dep.wire.code == 1001u) {
                    for (auto bit = dep.wire.valueSpan.begin + 8u; bit < dep.wire.valueSpan.end; ++bit)
                        raw.m_rawBytes.at(bit / 8u) &= static_cast<std::uint8_t>(~(1u << (7u - bit % 8u)));
                    typed->extData.at(dep.wire.index)->addString(1001, "ACAD_0");
                }
                receiver.retainRasterDwgSource(raw); receiver.retainRasterDwgPublication(original.second.publication);
                receiver.finishRasterDwgSources(true);
                if (data.m_rasterDwgSourceFailed || !receiver.hasUnchangedRasterDwgSources()) {
                    std::cerr << "raster profile mode=" << mode << " definition=" << definition << " failed capture\n"; return false;
                }
                const auto& frame = data.m_rasterDwgSources.at(original.first);
                if (!frame.dependenciesObserved || frame.eedStrings.size() != 1u) return false;
                if (mode == 1u && !(frame.profileIssues & dx_raster_wire::UnboundDependency)) return false;
                if (mode == 6u) {
                    const auto found = std::find_if(frame.eedDependencies.begin(), frame.eedDependencies.end(),
                        [](const auto& dep) { return dep.wire.code == 1001u; });
                    if (found == frame.eedDependencies.end() || found->wire.value != 0u || found->source
                        || found->binding != dx_data::RasterDwgDependency::Binding::MissingSource
                        || !(frame.profileIssues & dx_raster_wire::UnboundDependency)) return false;
                }
                if (mode == 2u && !(frame.profileIssues & dx_raster_wire::UnboundCodepage)) return false;
                if (mode == 3u && !definition && !(frame.profileIssues & dx_raster_wire::ProxyOrUnknownClassMetadata)) return false;
                if (mode == 4u && !definition && !(frame.profileIssues & dx_raster_wire::ClassEnvelope)) return false;
                if (mode == 5u) {
                    const auto found = std::find_if(frame.eedDependencies.begin(), frame.eedDependencies.end(),
                        [](const auto& dep) { return dep.wire.code == 1003u; });
                    if (found == frame.eedDependencies.end() || found->source
                        || found->binding != dx_data::RasterDwgDependency::Binding::WideLayer) return false;
                }
                const auto bytes = data.m_rasterDwgSourceBytes;
                receiver.finishRasterDwgSources(true);
                if (data.m_rasterDwgSourceFailed || data.m_rasterDwgSourceBytes != bytes) return false;
                if (mode == 1u) {
                    data.m_standardDwgAppIdSources = source.m_standardDwgAppIdSources;
                    data.m_standardDwgLayerSources = source.m_standardDwgLayerSources;
                    receiver.finishRasterDwgSources(true);
                    if (!data.m_rasterDwgSourceFailed) return false; // Unqualified observations cannot be refreshed.
                }
            }
        }
        return true;
    }

bool DxIfaceStandardDwgCaptureTestAccess::rasterCaptureControls(const dx_data& source) {
        for (const auto& entry : source.m_rasterDwgSources) {
            const auto& original = entry.second;
            const auto& raw = original.raw;
            const auto prepare = [&](dx_data& data, dx_iface& receiver) {
                data.importGeneration = 41u;
                data.sourceFormat = dx_source_format::DWG;
                data.dwgReadOutcome = source.dwgReadOutcome;
                data.appIds = source.appIds; data.layers = source.layers;
                for (const auto& item : source.m_standardDwgAppIdSources)
                    data.m_standardDwgAppIdSources.emplace(dx_data::StandardDwgFrameKey{41u, item.first.second}, item.second);
                for (const auto& item : source.m_standardDwgLayerSources)
                    data.m_standardDwgLayerSources.emplace(dx_data::StandardDwgFrameKey{41u, item.first.second}, item.second);
                receiver.cData = &data;
            };
            dx_data measured; dx_iface receiver;
            prepare(measured, receiver);
            receiver.retainRasterDwgSource(raw);
            const auto rawCharge = measured.m_rasterDwgSourceBytes;
            receiver.retainRasterDwgPublication(original.publication);
            const auto publishedCharge = measured.m_rasterDwgSourceBytes;
            if (rawCharge == 0u || measured.m_rasterDwgSourceFailed || publishedCharge <= rawCharge) return false;
            const auto key = dx_data::ImageDefinitionKey{41u, raw.m_handle};
            if (definitionSource(raw))
                measured.imageDefinitions.emplace(key, dynamic_cast<const DRW_ImageDef&>(*original.typedBaseline));
            else measured.imageDefinitionReactors.emplace(key,
                dynamic_cast<const DRW_ImageDefinitionReactor&>(*original.typedBaseline));
            receiver.finishRasterDwgSources(true);
            const auto totalCharge = measured.m_rasterDwgSourceBytes;
            if (!rasterReady(measured, 1u) || totalCharge <= publishedCharge) return false;
            receiver.finishRasterDwgSources(true);
            if (measured.m_rasterDwgSourceBytes != totalCharge) return false;
            for (unsigned phase = 0; phase != 3; ++phase) for (const bool below : {false, true}) {
                dx_data bounded; dx_iface boundedReceiver;
                prepare(bounded, boundedReceiver);
                const auto charge = phase == 0 ? rawCharge : phase == 1 ? publishedCharge : totalCharge;
                bounded.m_rasterDwgSourceBytes = dx_iface::ImageDefinitionCaptureMaxRetainedBytes - charge + (below ? 1u : 0u);
                boundedReceiver.retainRasterDwgSource(raw);
                if (phase >= 1) boundedReceiver.retainRasterDwgPublication(original.publication);
                if (phase == 2) {
                    if (definitionSource(raw))
                        bounded.imageDefinitions.emplace(key, dynamic_cast<const DRW_ImageDef&>(*original.typedBaseline));
                    else bounded.imageDefinitionReactors.emplace(key,
                        dynamic_cast<const DRW_ImageDefinitionReactor&>(*original.typedBaseline));
                    boundedReceiver.finishRasterDwgSources(true);
                }
                if (bounded.m_rasterDwgSourceFailed != below
                    || (!below && bounded.m_rasterDwgSourceBytes != dx_iface::ImageDefinitionCaptureMaxRetainedBytes)) return false;
            }
            for (unsigned fault = 0; fault != 8; ++fault) {
                dx_data data; dx_iface capture;
                prepare(data, capture);
                auto malformed = raw;
                auto publication = original.publication;
                if (fault == 0) malformed.m_rawBytes.pop_back();
                if (fault == 1) malformed.m_handle = 0u;
                if (fault == 2) malformed.m_bodyBitSize = malformed.m_objectSize * 8u + 1u;
                if (fault == 3) { malformed.m_isCustomClass = !malformed.m_isCustomClass; }
                capture.retainRasterDwgSource(malformed);
                if (fault == 4) publication.m_sourceOffset++;
                if (fault == 5) publication.m_className += "WRONG";
                if (fault == 6) publication.m_carrier = DRW_DwgFramePublication::Carrier::Raw;
                if (fault == 7) capture.retainRasterDwgSource(raw); // duplicate identity
                if (fault >= 4) capture.retainRasterDwgPublication(publication);
                if (!data.m_rasterDwgSourceFailed) return false;
            }
            // An incomplete import and any post-close source callback are
            // non-waivable. A new generation owns a separate physical key.
            dx_data generations; dx_iface capture;
            prepare(generations, capture);
            capture.retainRasterDwgSource(raw);
            ++generations.importGeneration;
            capture.retainRasterDwgSource(raw);
            if (generations.m_rasterDwgSources.size() != 2u || generations.m_rasterDwgSourceFailed) return false;
            capture.finishRasterDwgSources(false);
            if (!generations.m_rasterDwgSourceFailed) return false;
            dx_data orphan; dx_iface orphanReceiver;
            prepare(orphan, orphanReceiver);
            if (definitionSource(raw))
                orphan.imageDefinitions.emplace(key, dynamic_cast<const DRW_ImageDef&>(*original.typedBaseline));
            else orphan.imageDefinitionReactors.emplace(key,
                dynamic_cast<const DRW_ImageDefinitionReactor&>(*original.typedBaseline));
            orphanReceiver.finishRasterDwgSources(true);
            if (!orphan.m_rasterDwgSourceFailed) return false;
            receiver.retainRasterDwgSource(raw);
            if (!measured.m_rasterDwgSourceFailed) return false;
        }
        return true;
    }

bool DxIfaceStandardDwgCaptureTestAccess::proxySourceNamespaceCollisionControls(dx_data& data,
            std::uint32_t handle,
            const std::function<bool()>& refusesAtomically) {
        const dx_data::StandardDwgFrameKey frameKey{
            data.importGeneration, handle};
        const auto mapCollision = [&](auto& records, const auto& key,
                                      const auto& value) {
            const auto inserted = records.emplace(key, value);
            if (!inserted.second)
                return false;
            const bool refused = refusesAtomically();
            records.erase(inserted.first);
            return refused;
        };
        const auto setCollision = [&](auto& records, const auto& key) {
            const auto inserted = records.insert(key);
            if (!inserted.second)
                return false;
            const bool refused = refusesAtomically();
            records.erase(inserted.first);
            return refused;
        };
        if (!mapCollision(data.m_standardDwgObjectFrames, frameKey,
                          dx_data::StandardDwgObjectFrame{})
            || !mapCollision(data.m_standardDwgAppIdSources, frameKey,
                             std::shared_ptr<const DRW_AppId>{})
            || !mapCollision(data.m_standardDwgLayerSources, frameKey,
                             std::shared_ptr<const DRW_Layer>{})
            || !mapCollision(data.m_dwgPlotSettingsSources, frameKey,
                             dx_data::DwgPlotSettingsSourceFrame{})
            || !mapCollision(data.m_rasterDwgSources, frameKey,
                             dx_data::RasterDwgObjectFrame{})
            || !mapCollision(data.m_opaqueDwgSourceFrames, frameKey,
                             DRW_UnsupportedObject{})
            || !setCollision(data.m_opaqueDwgSourceFrameIdentities,
                             frameKey)
            || !setCollision(
                data.m_opaqueDwgOutputQualifiedFrameIdentities, frameKey))
            return false;

        const dx_data::StandardDwgOrdinalKey rasterOrdinalKey{
            data.importGeneration, 0xA11u};
        const dx_data::StandardDwgOrdinalKey objectOrdinalKey{
            data.importGeneration, 0xA12u};
        const dx_data::StandardDwgLocationKey rasterLocationKey{
            data.importGeneration,
            {DRW_DwgFrameOffsetSpace::DecodedBuffer, 0xA13u}};
        const dx_data::StandardDwgLocationKey objectLocationKey{
            data.importGeneration,
            {DRW_DwgFrameOffsetSpace::DecodedBuffer, 0xA14u}};
        return mapCollision(data.m_rasterDwgOrdinals, rasterOrdinalKey,
                            handle)
            && mapCollision(data.m_rasterDwgLocations,
                            rasterLocationKey, handle)
            && mapCollision(data.m_standardDwgObjectOrdinals,
                            objectOrdinalKey, handle)
            && mapCollision(data.m_standardDwgObjectLocations,
                            objectLocationKey, handle);
    }


namespace {

constexpr const char* kImagePath = "assets/adapter-image-control.png";

struct ImageGraphRecord {
    std::string kind;
    std::string section;
    std::vector<std::pair<int, std::string>> groups;
};
}
