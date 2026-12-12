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
bool ac1024AcdsOpaqueProxyMatchesOda(const std::string& sourcePath,
                                    const std::string& odaDxfPath) {
    const auto fail = [](const std::string& reason) {
        std::cerr << reason << '\n';
        return false;
    };
    dx_data source;
    dx_iface sourceReader;
    if (!sourceReader.fileImport(sourcePath, &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1024
        || source.acdsHistoryDwgFrames.empty())
        return fail("AC1024 ACSH source import/capture failed");

    std::map<std::uint32_t, std::vector<std::pair<int, std::string>>>
        odaByHandle;
    std::ifstream odaFile(odaDxfPath, std::ios::binary);
    if (!odaFile)
        return fail("ODA DXF could not be opened");
    std::string codeLine;
    std::string valueLine;
    std::string recordName;
    std::vector<std::pair<int, std::string>> currentGroups;
    using OdaClassKey = std::tuple<std::string, std::string, std::string>;
    std::map<OdaClassKey, int> odaClassOutputIds;
    std::map<OdaClassKey, int> odaClassInstanceCounts;
    std::size_t odaClassOrdinal = 0u;
    const auto finishOdaRecord = [&]() {
        if (recordName == "CLASS") {
            std::string classRecordName;
            std::string className;
            std::string classAppName;
            int instanceCount = -1;
            for (const auto& group : currentGroups) {
                if (group.first == 1) {
                    if (!classRecordName.empty())
                        return false;
                    classRecordName = group.second;
                } else if (group.first == 2) {
                    if (!className.empty())
                        return false;
                    className = group.second;
                } else if (group.first == 3) {
                    if (!classAppName.empty())
                        return false;
                    classAppName = group.second;
                } else if (group.first == 91) {
                    if (instanceCount != -1)
                        return false;
                    try {
                        std::size_t consumed = 0u;
                        instanceCount = std::stoi(group.second, &consumed, 10);
                        if (consumed != group.second.size())
                            return false;
                    } catch (...) {
                        return false;
                    }
                }
            }
            if (classRecordName.empty() || className.empty()
                || classAppName.empty() || instanceCount < 0
                || odaClassOrdinal
                    > static_cast<std::size_t>(
                        std::numeric_limits<int>::max() - 500))
                return false;
            const OdaClassKey key{classRecordName, className, classAppName};
            const int outputId = static_cast<int>(500u + odaClassOrdinal++);
            return odaClassOutputIds.emplace(key, outputId).second
                && odaClassInstanceCounts.emplace(key, instanceCount).second;
        }
        if (recordName != "ACAD_PROXY_OBJECT")
            return true;
        std::uint32_t handle = 0u;
        std::size_t handles = 0u;
        for (const auto& group : currentGroups) {
            if (group.first != 5)
                continue;
            if (++handles != 1u || group.second.empty())
                return false;
            try {
                std::size_t consumed = 0u;
                const unsigned long long value =
                    std::stoull(group.second, &consumed, 16);
                if (consumed != group.second.size()
                    || value > std::numeric_limits<std::uint32_t>::max())
                    return false;
                handle = static_cast<std::uint32_t>(value);
            } catch (...) {
                return false;
            }
        }
        return handles == 1u
            && odaByHandle.emplace(handle, currentGroups).second;
    };
    while (std::getline(odaFile, codeLine)) {
        if (!std::getline(odaFile, valueLine))
            return fail("ODA DXF ended between a group code and value");
        if (!codeLine.empty() && codeLine.back() == '\r')
            codeLine.pop_back();
        if (!valueLine.empty() && valueLine.back() == '\r')
            valueLine.pop_back();
        int code = 0;
        try {
            std::size_t consumed = 0u;
            code = std::stoi(codeLine, &consumed, 10);
            if (consumed != codeLine.size())
                return fail("ODA DXF contains an invalid group code");
        } catch (...) {
            return fail("ODA DXF contains an invalid group code");
        }
        if (code == 0) {
            if (!finishOdaRecord())
                return fail("ODA DXF proxy identity is invalid or duplicated");
            recordName = valueLine;
            currentGroups.clear();
        } else if (recordName == "ACAD_PROXY_OBJECT"
                   || recordName == "CLASS") {
            currentGroups.emplace_back(code, valueLine);
        }
    }
    if (odaFile.bad() || !finishOdaRecord()
        || odaByHandle.size() < source.acdsHistoryDwgFrames.size())
        return fail("ODA DXF proxy census does not match source frames: ODA="
            + std::to_string(odaByHandle.size()) + " source="
            + std::to_string(source.acdsHistoryDwgFrames.size()));

    std::unordered_map<std::uint32_t, const DRW_UnsupportedObject*> sourceByHandle;
    for (const DRW_UnsupportedObject& frame : source.acdsHistoryDwgFrames) {
        if (!sourceByHandle.emplace(frame.m_handle, &frame).second)
            return fail("source ACSH inventory contains a duplicate handle");
    }
    std::size_t assocPersistentSubentManagers = 0u;
    std::size_t barePersistentSubentManagers = 0u;
    for (const DRW_AssociativeObject& object : source.dwgAssociativeObjects) {
        const bool assocManager =
            object.m_recordName == "ACDBASSOCPERSSUBENTMANAGER";
        const bool bareManager =
            object.m_recordName == "ACDBPERSSUBENTMANAGER";
        if (!assocManager && !bareManager)
            continue;
        const DRW_UnsupportedObject* raw = nullptr;
        try {
            raw = &DxIfaceStandardDwgCaptureTestAccess::opaqueRaw(
                source, object.handle);
        } catch (...) {
            return fail("persistent subentity manager source frame is missing");
        }
        if (object.handle == 0u || object.handle == DRW::NoHandle
            || raw->m_recordName != object.m_recordName
            || raw->m_className != (assocManager
                ? "AcDbAssocPersSubentManager" : "AcDbPersSubentManager")
            || raw->m_parentHandle != object.parentHandle
            || raw->m_reactorHandles != object.reactorHandles
            || raw->m_xDictHandle != object.xDictHandle
            || !sourceByHandle.emplace(object.handle, raw).second) {
            std::cerr << "persistent source binding: record="
                      << object.m_recordName << " handle=" << std::hex
                      << object.handle << std::dec << " rawRecord="
                      << raw->m_recordName << " rawClass=" << raw->m_className
                      << " type=" << raw->m_objectType << " owner="
                      << std::hex << raw->m_parentHandle << " typedOwner="
                      << object.parentHandle << " reactors=";
            for (std::uint32_t reactor : raw->m_reactorHandles)
                std::cerr << std::hex << reactor << ',';
            std::cerr << " typedReactors=";
            for (std::uint32_t reactor : object.reactorHandles)
                std::cerr << std::hex << reactor << ',';
            std::cerr << " xdict=" << raw->m_xDictHandle << " typedXdict="
                      << object.xDictHandle << std::dec << " type="
                      << raw->m_objectType << '\n';
            return fail("persistent subentity manager typed/raw source binding is incomplete");
        }
        const auto sourceClass = std::find_if(
            source.dwgClassCoverage.m_entries.begin(),
            source.dwgClassCoverage.m_entries.end(),
            [raw](const DRW_DwgClassCoverageEntry& entry) {
                return entry.m_classNumber == raw->m_objectType
                    && entry.m_recordName == raw->m_recordName
                    && entry.m_className == raw->m_className;
            });
        if (sourceClass == source.dwgClassCoverage.m_entries.end()
            || std::count_if(source.dwgClassCoverage.m_entries.begin(),
                source.dwgClassCoverage.m_entries.end(), [raw] (
                    const DRW_DwgClassCoverageEntry& entry) {
                    return entry.m_classNumber == raw->m_objectType;
                }) != 1)
            return fail("persistent manager class ordinal lacks unique source class metadata");
        if (assocManager)
            ++assocPersistentSubentManagers;
        else
            ++barePersistentSubentManagers;
    }
    if (assocPersistentSubentManagers != 1u
        || barePersistentSubentManagers != 1u
        || odaByHandle.size() != sourceByHandle.size())
        return fail("ODA proxy census includes an unexpected or unbound record: ODA="
            + std::to_string(odaByHandle.size()) + " source="
            + std::to_string(sourceByHandle.size()) + " persistent-subentity="
            + std::to_string(assocPersistentSubentManagers)
            + "; bare-persistent-subentity="
            + std::to_string(barePersistentSubentManagers));

    std::vector<DRW_RawDxfObject> projected;
    std::vector<std::uint32_t> materials;
    if (!DxIfaceStandardDwgCaptureTestAccess::
            collectAc1024AcdsOpaqueProxyObjects(
                source, projected, materials, true)
        || projected.size() != sourceByHandle.size())
        return fail("AC1024 ACSH opaque-proxy collector refused the source");

    const auto valueEqual = [](const DRW_Variant& expected,
                               const std::pair<int, std::string>& actual) {
        if (expected.code() != actual.first)
            return false;
        switch (expected.type()) {
        case DRW_Variant::INTEGER:
        case DRW_Variant::INTEGER64: {
            try {
                std::size_t consumed = 0u;
                const long long value = std::stoll(actual.second, &consumed, 10);
                return consumed == actual.second.size()
                    && value == (expected.type() == DRW_Variant::INTEGER
                        ? static_cast<long long>(expected.i_val())
                        : static_cast<long long>(expected.i64_val()));
            } catch (...) {
                return false;
            }
        }
        case DRW_Variant::DOUBLE: {
            try {
                std::size_t consumed = 0u;
                const double value = std::stod(actual.second, &consumed);
                const double target = expected.d_val();
                const double tolerance = 3.0e-14
                    * std::max({1.0, std::abs(value), std::abs(target)});
                return consumed == actual.second.size()
                    && std::isfinite(value) && std::isfinite(target)
                    && std::abs(value - target) <= tolerance;
            } catch (...) {
                return false;
            }
        }
        case DRW_Variant::STRING:
            return expected.c_str() != nullptr
                && std::string(expected.c_str()) == actual.second;
        case DRW_Variant::BINARY: {
            if (expected.binary() == nullptr)
                return false;
            static constexpr char hex[] = "0123456789ABCDEF";
            std::string encoded;
            encoded.reserve(expected.binary()->size() * 2u);
            for (std::uint8_t byte : *expected.binary()) {
                encoded.push_back(hex[byte >> 4u]);
                encoded.push_back(hex[byte & 0x0Fu]);
            }
            std::string actualHex = actual.second;
            std::transform(actualHex.begin(), actualHex.end(),
                           actualHex.begin(), [](unsigned char ch) {
                return static_cast<char>(std::toupper(ch));
            });
            return encoded == actualHex;
        }
        case DRW_Variant::COORD:
        case DRW_Variant::INVALID:
            return false;
        }
        return false;
    };
    std::size_t eedGroups = 0u;
    std::size_t matched = 0u;
    std::size_t sizeMismatches = 0u;
    std::size_t groupMismatches = 0u;
    std::size_t commonReactorLinks = 0u;
    std::size_t commonXDictionaryLinks = 0u;
    for (const DRW_UnsupportedObject& frame : source.acdsHistoryDwgFrames) {
        commonReactorLinks += frame.m_reactorHandles.size();
        if (frame.m_xDictHandle != 0u)
            ++commonXDictionaryLinks;
    }
    if (commonReactorLinks != 0u || commonXDictionaryLinks != 0u)
        return fail("captured ACSH common links differ from the retained ODA profile");
    const auto odaClassIdForSourceClass = [&](std::uint32_t sourceClassId,
                                              int& outputClassId) {
        const DRW_DwgClassCoverageEntry* sourceClass = nullptr;
        for (const DRW_DwgClassCoverageEntry& entry :
             source.dwgClassCoverage.m_entries) {
            if (entry.m_classNumber != sourceClassId)
                continue;
            if (sourceClass != nullptr)
                return false;
            sourceClass = &entry;
        }
        if (sourceClass == nullptr)
            return false;
        const OdaClassKey key{sourceClass->m_recordName,
                              sourceClass->m_className,
                              sourceClass->m_appName};
        const auto outputId = odaClassOutputIds.find(key);
        const auto instanceCount = odaClassInstanceCounts.find(key);
        const bool persistentManagerClass =
            sourceClass->m_recordName == "ACDBASSOCPERSSUBENTMANAGER"
            || sourceClass->m_recordName == "ACDBPERSSUBENTMANAGER";
        const int expectedOdaInstanceCount =
            persistentManagerClass && sourceClass->m_instanceCount == 1
                ? 2 : sourceClass->m_instanceCount;
        if (outputId == odaClassOutputIds.end()
            || instanceCount == odaClassInstanceCounts.end()
            || (persistentManagerClass
                && instanceCount->second != expectedOdaInstanceCount)) {
            std::cerr << "proxy class binding: sourceId=" << sourceClassId
                      << " sourceRecord=" << sourceClass->m_recordName
                      << " sourceClass=" << sourceClass->m_className
                      << " sourceApp=" << sourceClass->m_appName
                      << " sourceInstances=" << sourceClass->m_instanceCount
                      << " odaClassRows=" << odaClassOutputIds.size();
            if (outputId != odaClassOutputIds.end())
                std::cerr << " odaOutputId=" << outputId->second;
            if (instanceCount != odaClassInstanceCounts.end())
                std::cerr << " odaInstances=" << instanceCount->second;
            std::cerr << '\n';
            return false;
        }
        outputClassId = outputId->second;
        return true;
    };
    for (const DRW_RawDxfObject& raw : projected) {
        const auto sourceFrame = sourceByHandle.find(raw.handle);
        const auto odaObject = odaByHandle.find(raw.handle);
        if (sourceFrame == sourceByHandle.end()
            || odaObject == odaByHandle.end()
            || raw.name != "ACAD_PROXY_OBJECT"
            || raw.parentHandle != sourceFrame->second->m_parentHandle)
            return fail("projected ACSH identity/owner does not match both inputs");
        const auto& odaGroups = odaObject->second;
        std::vector<DRW_Variant> expectedGroups;
        try {
            expectedGroups.reserve(raw.groups.size());
            for (const DRW_Variant& group : raw.groups) {
                if (group.code() == 91) {
                    if (group.type() != DRW_Variant::INTEGER
                        || group.i_val() < 0)
                        return fail("projected proxy has an invalid source class ID");
                    int outputClassId = 0;
                    if (!odaClassIdForSourceClass(
                            static_cast<std::uint32_t>(group.i_val()),
                            outputClassId))
                        return fail("source proxy class does not bind to the ODA CLASS row");
                    expectedGroups.emplace_back(91, outputClassId);
                    continue;
                }
                if (group.type() != DRW_Variant::COORD) {
                    expectedGroups.push_back(group);
                    continue;
                }
                const DRW_Coord* coordinate = group.coord();
                if (coordinate == nullptr || group.code() < 1010
                    || group.code() > 1013)
                    return fail("projected EED coordinate has an invalid group code");
                expectedGroups.emplace_back(group.code(), coordinate->x);
                expectedGroups.emplace_back(group.code() + 10, coordinate->y);
                expectedGroups.emplace_back(group.code() + 20, coordinate->z);
            }
        } catch (...) {
            return fail("unable to normalize projected EED coordinate groups");
        }
        if (expectedGroups.size() != odaGroups.size()) {
            ++groupMismatches;
            std::cerr << "ACSH/ODA group count mismatch: handle=" << std::hex
                      << raw.handle << std::dec << " class="
                      << sourceFrame->second->m_recordName << " projected="
                      << expectedGroups.size() << " ODA=" << odaGroups.size()
                      << '\n';
        }
        const std::size_t comparableGroups =
            std::min(expectedGroups.size(), odaGroups.size());
        for (std::size_t index = 0u; index < comparableGroups; ++index) {
            if (!valueEqual(expectedGroups[index], odaGroups[index])) {
                ++groupMismatches;
                const DRW_Variant& expected = expectedGroups[index];
                std::cerr << "ACSH/ODA group mismatch: handle=" << std::hex
                          << raw.handle << std::dec << " index=" << index
                          << " expectedCode=" << expected.code()
                          << " actualCode=" << odaGroups[index].first
                          << " expectedType="
                          << static_cast<unsigned>(expected.type())
                          << " actualText=\"" << odaGroups[index].second
                          << "\"";
                if (expected.type() == DRW_Variant::STRING
                    && expected.c_str() != nullptr)
                    std::cerr << " expectedText=\"" << expected.c_str()
                              << "\"";
                else if (expected.type() == DRW_Variant::INTEGER)
                    std::cerr << " expectedInteger=" << expected.i_val();
                else if (expected.type() == DRW_Variant::INTEGER64)
                    std::cerr << " expectedInteger=" << expected.i64_val();
                else if (expected.type() == DRW_Variant::DOUBLE)
                    std::cerr << " expectedDouble=" << expected.d_val();
                if (expected.code() == 161) {
                    for (const DRW_Variant& body : raw.groups)
                        if (body.code() == 310 && body.type() == DRW_Variant::STRING)
                            std::cerr << " projectedBody=" << body.c_str();
                    for (const auto& body : odaGroups)
                        if (body.first == 310)
                            std::cerr << " odaBody=" << body.second;
                }
                std::cerr << '\n';
            }
            if (expectedGroups[index].code() == 161
                && ((expectedGroups[index].type() == DRW_Variant::INTEGER
                         && expectedGroups[index].i_val() == 0)
                    || (expectedGroups[index].type() == DRW_Variant::INTEGER64
                        && expectedGroups[index].i64_val() == 0)))
                return fail("ACSH significant object-data bit span is zero");
            if (expectedGroups[index].code() == 161) {
                try {
                    const long long expectedBits =
                        expectedGroups[index].type() == DRW_Variant::INTEGER
                            ? expectedGroups[index].i_val()
                            : expectedGroups[index].i64_val();
                    std::size_t consumed = 0u;
                    const long long actualBits = std::stoll(
                        odaGroups[index].second, &consumed, 10);
                    if (consumed != odaGroups[index].second.size())
                        return fail("ODA proxy bit span is not an integer");
                    if (expectedBits != actualBits) {
                        ++sizeMismatches;
                        std::cerr << "ACSH proxy bit span delta: handle="
                                  << std::hex << raw.handle << std::dec
                                  << " class=" << sourceFrame->second->m_recordName
                                  << " projected=" << expectedBits
                                  << " ODA=" << actualBits << '\n';
                    }
                } catch (...) {
                    return fail("ODA proxy bit span is invalid");
                }
            }
            if (raw.groups[index].code() >= 1000
                && raw.groups[index].code() <= 1071
                && raw.groups[index].code() != 1005)
                ++eedGroups;
        }
        ++matched;
    }

    if (matched != sourceByHandle.size()
        || sizeMismatches != 0u
        || groupMismatches != 0u
        || source.dwgReadOutcome.observations.objectParseFailures == 0u
        || materials.size() > source.materials.size())
        return fail("projection changed source parse disposition or census");

    DRW_RawDxfObject sentinel;
    sentinel.name = "KEEP";
    sentinel.handle = 0x7F001u;
    std::vector<DRW_RawDxfObject> retained{sentinel};
    std::vector<std::uint32_t> retainedMaterials{0x7F002u};
    DRW_UnsupportedObject& first = source.acdsHistoryDwgFrames.front();
    const std::uint32_t savedOwner = first.m_parentHandle;
    first.m_parentHandle = 0u;
    const bool rejected = !DxIfaceStandardDwgCaptureTestAccess::
        collectAc1024AcdsOpaqueProxyObjects(
            source, retained, retainedMaterials, false);
    first.m_parentHandle = savedOwner;
    if (!rejected || retained.size() != 1u
        || retained.front().name != "KEEP"
        || retained.front().handle != sentinel.handle
        || retainedMaterials != std::vector<std::uint32_t>{0x7F002u})
        return fail("invalid source owner did not refuse atomically");

    std::vector<DRW_RawDxfObject> retried;
    std::vector<std::uint32_t> retriedMaterials;
    if (!DxIfaceStandardDwgCaptureTestAccess::
            collectAc1024AcdsOpaqueProxyObjects(
                source, retried, retriedMaterials, false)
        || retried.size() != projected.size()
        || retriedMaterials != materials)
        return fail("valid source owner did not recover on a fresh retry");

    const auto sourceEntityForHandle = [&source](std::uint32_t handle) {
        const auto findInBlock = [handle](const dx_ifaceBlock* block)
                -> DRW_Entity* {
            if (block == nullptr)
                return nullptr;
            for (DRW_Entity* entity : block->ent)
                if (entity != nullptr && entity->handle == handle)
                    return entity;
            return nullptr;
        };
        if (DRW_Entity* entity = findInBlock(source.mBlock))
            return entity;
        for (dx_ifaceBlock* block : source.blocks)
            if (DRW_Entity* entity = findInBlock(block))
                return entity;
        return static_cast<DRW_Entity*>(nullptr);
    };
    const auto expectAtomicRefusal = [&](const char* reason) {
        DRW_RawDxfObject prior;
        prior.name = "KEEP";
        prior.handle = 0x7F101u;
        std::vector<DRW_RawDxfObject> retained{prior};
        std::vector<std::uint32_t> retainedMaterials{0x7F102u};
        const bool accepted = DxIfaceStandardDwgCaptureTestAccess::
            collectAc1024AcdsOpaqueProxyObjects(
                source, retained, retainedMaterials, false);
        if (accepted || retained.size() != 1u
            || retained.front().name != "KEEP"
            || retained.front().handle != prior.handle
            || retainedMaterials != std::vector<std::uint32_t>{0x7F102u})
            return fail(std::string(reason)
                        + " did not refuse atomically");
        return true;
    };

    const auto solidOwnedFrame = std::find_if(
        source.acdsHistoryDwgFrames.begin(),
        source.acdsHistoryDwgFrames.end(), [&](const DRW_UnsupportedObject& frame) {
            DRW_Entity* owner = sourceEntityForHandle(frame.m_parentHandle);
            return owner != nullptr && owner->eType == DRW::E3DSOLID;
        });
    if (solidOwnedFrame == source.acdsHistoryDwgFrames.end())
        return fail("ODA-backed source has no ACSH object owned by 3DSOLID");
    DRW_Entity* solidOwner = sourceEntityForHandle(
        solidOwnedFrame->m_parentHandle);
    const DRW::ETYPE savedOwnerType = solidOwner->eType;
    solidOwner->eType = DRW::LINE;
    const bool wrongOwnerRefused = expectAtomicRefusal(
        "existing handle with a non-3DSOLID owner kind");
    solidOwner->eType = savedOwnerType;
    if (!wrongOwnerRefused)
        return false;

    const auto mutateMaterialTargetForCode = [&](int code) {
        std::uint32_t targetHandle = 0u;
        for (const DRW_RawDxfObject& raw : projected) {
            bool inProxyBody = false;
            for (const DRW_Variant& group : raw.groups) {
                if (group.code() == 100 && group.type() == DRW_Variant::STRING
                    && group.c_str() != nullptr
                    && std::string(group.c_str()) == "AcDbProxyObject") {
                    inProxyBody = true;
                    continue;
                }
                if (!inProxyBody || group.code() != code
                    || group.type() != DRW_Variant::STRING
                    || group.c_str() == nullptr)
                    continue;
                try {
                    std::size_t consumed = 0u;
                    const unsigned long long parsed = std::stoull(
                        group.c_str(), &consumed, 16);
                    if (consumed == std::string(group.c_str()).size()
                        && parsed != 0u
                        && parsed <= std::numeric_limits<std::uint32_t>::max())
                        targetHandle = static_cast<std::uint32_t>(parsed);
                } catch (...) {
                    return false;
                }
                if (targetHandle != 0u)
                    break;
            }
            if (targetHandle != 0u)
                break;
        }
        if (targetHandle == 0u)
            return false;
        auto material = std::find_if(source.materials.begin(),
            source.materials.end(), [targetHandle](const DRW_Material& value) {
                return value.handle == targetHandle;
            });
        if (material == source.materials.end())
            return false;
        const std::uint32_t savedHandle = material->handle;
        material->handle = DRW::NoHandle;
        const bool refused = expectAtomicRefusal(
            code == 330
                ? "group-330 reference to a handle without a MATERIAL"
                : "group-340 reference to a handle without a MATERIAL");
        material->handle = savedHandle;
        return refused;
    };
    if (!mutateMaterialTargetForCode(330)
        || !mutateMaterialTargetForCode(340))
        return fail("proxy material reference target-kind mutation was accepted");

    const auto dictionary = std::find_if(source.dictionaries.begin(),
        source.dictionaries.end(), [](const DRW_Dictionary& value) {
            return value.handle != 0u && value.handle != DRW::NoHandle;
        });
    if (dictionary == source.dictionaries.end())
        return fail("ODA-backed source has no typed reactor dictionary");
    DRW_UnsupportedObject& xdictCandidate =
        source.acdsHistoryDwgFrames.front();
    const std::uint32_t savedXdict = xdictCandidate.m_xDictHandle;
    xdictCandidate.m_xDictHandle = dictionary->handle;
    const bool xdictRefused = expectAtomicRefusal(
        "unobserved non-null proxy xDictionary link");
    xdictCandidate.m_xDictHandle = savedXdict;
    if (!xdictRefused)
        return false;

    DRW_UnsupportedObject& reactorCandidate =
        source.acdsHistoryDwgFrames.front();
    reactorCandidate.m_reactorHandles.push_back(dictionary->handle);
    const bool reactorRefused = expectAtomicRefusal(
        "unobserved reactor link on a captured ACSH frame");
    reactorCandidate.m_reactorHandles.clear();
    if (!reactorRefused)
        return false;

    auto manager = std::find_if(source.dwgAssociativeObjects.begin(),
        source.dwgAssociativeObjects.end(), [](const DRW_AssociativeObject& value) {
            return value.m_recordName == "ACDBASSOCPERSSUBENTMANAGER";
        });
    if (manager == source.dwgAssociativeObjects.end()
        || source.materials.empty())
        return fail("ODA-backed source lacks manager or MATERIAL for owner-role mutation");
    const DRW_Material& material = source.materials.front();
    DRW_UnsupportedObject& managerFrame =
        DxIfaceStandardDwgCaptureTestAccess::mutableOpaqueRaw(
            source, manager->handle);
    const std::uint64_t savedManagerOwner = manager->parentHandle;
    const std::vector<std::uint32_t> savedManagerReactors =
        manager->reactorHandles;
    const std::uint32_t savedManagerRawOwner = managerFrame.m_parentHandle;
    const std::vector<std::uint32_t> savedManagerRawReactors =
        managerFrame.m_reactorHandles;
    manager->parentHandle = material.handle;
    manager->reactorHandles = {material.handle};
    managerFrame.m_parentHandle = material.handle;
    managerFrame.m_reactorHandles = {material.handle};
    const bool managerWrongKindRefused = expectAtomicRefusal(
        "persistent manager owner/reactor aliased to a MATERIAL");
    manager->parentHandle = savedManagerOwner;
    manager->reactorHandles = savedManagerReactors;
    managerFrame.m_parentHandle = savedManagerRawOwner;
    managerFrame.m_reactorHandles = savedManagerRawReactors;
    if (!managerWrongKindRefused)
        return false;

    std::cout << "AC1024 ACSH proxy projection matched ODA groups: "
              << matched << " proxy objects; ordered EED groups=" << eedGroups
              << "; persistent subentity managers="
              << assocPersistentSubentManagers
              << "; bare persistent subentity managers="
              << barePersistentSubentManagers
              << "; common reactor links=" << commonReactorLinks
              << "; non-null xDictionary links=" << commonXDictionaryLinks
              << "; source parser failures retained="
              << source.dwgReadOutcome.observations.objectParseFailures
              << "; wrong owner/reference target kinds refused atomically"
              << '\n';
    return true;
}

bool acdsOpaqueProxyCodecReadback() {
    const auto fail = [](const std::string& reason) {
        std::cerr << reason << '\n';
        return false;
    };
    class DirectWriter final : public dx_iface {
    public:
        void writeEntities() override {}
        void writeObjects() override {
            wroteProxy = dxfW->writeRawDxfObject(&proxy);
        }
        DRW_RawDxfObject proxy;
        bool wroteProxy {false};
    };
    class Readback final : public dx_iface {
    public:
        void addDxfClass(const DRW_Class& record) override {
            classes.push_back(record);
        }
        void addProxyObject(const DRW_ProxyObject& object) override {
            proxies.push_back(object);
        }
        void addRawDxfObject(const DRW_RawDxfObject& object) override {
            if (object.name == "ACAD_PROXY_OBJECT")
                rawProxies.push_back(object);
        }
        std::vector<DRW_Class> classes;
        std::vector<DRW_ProxyObject> proxies;
        std::vector<DRW_RawDxfObject> rawProxies;
    };

    for (const bool binary : {false, true}) {
        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        const std::filesystem::path path =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-acds-proxy-codec-readback-"
               + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{path};

        DRW_Class sourceClass;
        sourceClass.recName = "ACSH_GENERATED_PROXY_CLASS";
        sourceClass.className = "AcDbGeneratedAcShHistory";
        sourceClass.appName = "ObjectDBX Classes";
        sourceClass.proxyFlag = 0x401;
        sourceClass.instanceCount = 1;
        sourceClass.wasaProxyFlag = 1;
        sourceClass.entityFlag = 0;

        dx_data data;
        DirectWriter writerAdapter;
        writerAdapter.cData = &data;
        writerAdapter.currentBlock = data.mBlock;
        writerAdapter.proxy.name = "ACAD_PROXY_OBJECT";
        writerAdapter.proxy.handle = 0xA501u;
        writerAdapter.proxy.m_version = DRW::AC1027;
        writerAdapter.proxy.groups.emplace_back(5, UTF8STRING("A501"));
        writerAdapter.proxy.groups.emplace_back(330, UTF8STRING("0"));
        writerAdapter.proxy.groups.emplace_back(
            100, UTF8STRING("AcDbProxyObject"));
        writerAdapter.proxy.groups.emplace_back(90, std::int32_t{1});
        writerAdapter.proxy.groups.emplace_back(91, std::int32_t{0});
        writerAdapter.proxy.groups.emplace_back(161, std::int64_t{16});
        writerAdapter.proxy.groups.emplace_back(
            310, UTF8STRING("DEAD"));

        dxfRW output(path.string().c_str());
        writerAdapter.dxfW = &output;
        output.setDxfClasses(std::vector<DRW_Class>{sourceClass});
        if (!output.reserveHandle(writerAdapter.proxy.handle))
            return fail("generated ACDS proxy handle reservation failed");
        if (!output.write(&writerAdapter, DRW::AC1027, binary)) {
            const DRW_OperationDiagnostic diagnostic = output.getLastDiagnostic();
            return fail("generated ACDS proxy/class document write failed: "
                + diagnostic.code + " " + diagnostic.message);
        }
        if (!writerAdapter.wroteProxy)
            return fail("generated ACDS raw proxy callback failed");

        dxfRW input(path.string().c_str());
        dx_data readData;
        Readback readback;
        readback.cData = &readData;
        readback.currentBlock = readData.mBlock;
        const bool readSucceeded = input.read(&readback, false);
        const auto classRecord = std::find_if(
            readback.classes.begin(), readback.classes.end(),
            [&sourceClass](const DRW_Class& candidate) {
                return candidate.recName == sourceClass.recName;
            });
        const auto matchingClassCount = std::count_if(
            readback.classes.begin(), readback.classes.end(),
            [&sourceClass](const DRW_Class& candidate) {
                return candidate.recName == sourceClass.recName;
            });
        if (!readSucceeded
            || matchingClassCount != 1u
            || readback.proxies.size() != 1u
            || readback.rawProxies.size() != 1u)
            return fail("generated ACDS proxy/class readback lost its records");
        if (classRecord->className != sourceClass.className
            || classRecord->appName != sourceClass.appName
            || classRecord->instanceCount != 1)
            return fail("generated ACDS proxy class metadata changed on readback");

        const DRW_RawDxfObject& actual = readback.rawProxies.front();
        const DRW_RawDxfObject& expected = writerAdapter.proxy;
        if (actual.handle != expected.handle
            || actual.name != expected.name
            || actual.groups.size() != expected.groups.size())
            return fail("generated ACDS proxy readback changed identity or groups");
        for (std::size_t index = 0u; index < expected.groups.size(); ++index) {
            const DRW_Variant& before = expected.groups[index];
            const DRW_Variant& after = actual.groups[index];
            if (before.code() != after.code() || before.type() != after.type())
                return fail("generated ACDS proxy readback changed group ordering");
            if (before.type() == DRW_Variant::STRING) {
                if (before.c_str() == nullptr || after.c_str() == nullptr
                    || std::string(before.c_str()) != after.c_str())
                    return fail("generated ACDS proxy readback changed a string group");
            } else if (before.type() == DRW_Variant::INTEGER) {
                if (before.i_val() != after.i_val())
                    return fail("generated ACDS proxy readback changed an integer group");
            } else if (before.type() == DRW_Variant::INTEGER64) {
                if (before.i64_val() != after.i64_val())
                    return fail("generated ACDS proxy readback changed a 64-bit integer group");
            } else {
                return fail("generated ACDS proxy control used an unexpected group type");
            }
        }
        if (readback.proxies.front().handle != expected.handle
            || readback.proxies.front().m_objectData
                != std::vector<std::uint8_t>{0xDEu, 0xADu})
            return fail("generated ACDS proxy typed payload readback failed");
    }

    for (const bool binary : {false, true}) {
        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        const std::filesystem::path path =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-persistent-subentity-proxy-readback-"
               + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{path};

        DRW_Class sourceClass;
        sourceClass.recName = "ACDBASSOCPERSSUBENTMANAGER";
        sourceClass.className = "AcDbAssocPersSubentManager";
        sourceClass.appName = "ObjectDBX Classes";
        sourceClass.proxyFlag = 1024;
        sourceClass.instanceCount = 2;
        sourceClass.wasaProxyFlag = 1;
        sourceClass.entityFlag = 0;
        sourceClass.classNum = 500;

        dx_data data;
        DirectWriter writerAdapter;
        writerAdapter.cData = &data;
        writerAdapter.currentBlock = data.mBlock;
        writerAdapter.proxy.name = "ACAD_PROXY_OBJECT";
        writerAdapter.proxy.handle = 0xA502u;
        writerAdapter.proxy.m_version = DRW::AC1027;
        writerAdapter.proxy.groups.emplace_back(5, UTF8STRING("A502"));
        writerAdapter.proxy.groups.emplace_back(
            102, UTF8STRING("{ACAD_REACTORS"));
        writerAdapter.proxy.groups.emplace_back(330, UTF8STRING("C"));
        writerAdapter.proxy.groups.emplace_back(102, UTF8STRING("}"));
        writerAdapter.proxy.groups.emplace_back(330, UTF8STRING("C"));
        writerAdapter.proxy.groups.emplace_back(
            100, UTF8STRING("AcDbProxyObject"));
        writerAdapter.proxy.groups.emplace_back(90, std::int32_t{499});
        writerAdapter.proxy.groups.emplace_back(91, std::int32_t{500});
        writerAdapter.proxy.groups.emplace_back(95, std::int32_t{2424861});
        writerAdapter.proxy.groups.emplace_back(70, std::int32_t{0});
        writerAdapter.proxy.groups.emplace_back(161, std::int64_t{16});
        writerAdapter.proxy.groups.emplace_back(310, UTF8STRING("DEAD"));

        dxfRW output(path.string().c_str());
        writerAdapter.dxfW = &output;
        output.setDxfClasses(std::vector<DRW_Class>{sourceClass});
        if (!output.reserveHandle(writerAdapter.proxy.handle)
            || !output.write(&writerAdapter, DRW::AC1027, binary)
            || !writerAdapter.wroteProxy)
            return fail("generated persistent-subentity proxy write failed");

        dxfRW input(path.string().c_str());
        dx_data readData;
        Readback readback;
        readback.cData = &readData;
        readback.currentBlock = readData.mBlock;
        const bool readSucceeded = input.read(&readback, false);
        const auto classRecord = std::find_if(
            readback.classes.begin(), readback.classes.end(),
            [&sourceClass](const DRW_Class& candidate) {
                return candidate.recName == sourceClass.recName;
            });
        const auto matchingClassCount = std::count_if(
            readback.classes.begin(), readback.classes.end(),
            [&sourceClass](const DRW_Class& candidate) {
                return candidate.recName == sourceClass.recName;
            });
        if (!readSucceeded
            || matchingClassCount != 1u
            || readback.proxies.size() != 1u
            || readback.rawProxies.size() != 1u)
            return fail("generated persistent-subentity class/proxy readback failed");
        if (classRecord->className != sourceClass.className
            || classRecord->instanceCount != 2)
            return fail("generated persistent-subentity class metadata changed");

        const DRW_RawDxfObject& actual = readback.rawProxies.front();
        if (actual.handle != writerAdapter.proxy.handle
            || actual.groups.size() != writerAdapter.proxy.groups.size()
            || readback.proxies.front().parentHandle != 0xCu
            || readback.proxies.front().reactorHandles
                != std::vector<std::uint32_t>{0xCu})
            return fail("generated persistent-subentity owner/reactor readback changed");
        for (std::size_t index = 0u;
             index < writerAdapter.proxy.groups.size(); ++index) {
            const DRW_Variant& expected = writerAdapter.proxy.groups[index];
            const DRW_Variant& received = actual.groups[index];
            if (expected.code() != received.code()
                || expected.type() != received.type())
                return fail("generated persistent-subentity proxy field order changed");
            if (expected.type() == DRW_Variant::STRING) {
                if (expected.c_str() == nullptr || received.c_str() == nullptr
                    || std::string(expected.c_str()) != received.c_str())
                    return fail("generated persistent-subentity string field changed");
            } else if (expected.type() == DRW_Variant::INTEGER) {
                if (expected.i_val() != received.i_val())
                    return fail("generated persistent-subentity integer field changed");
            } else if (expected.type() == DRW_Variant::INTEGER64) {
                if (expected.i64_val() != received.i64_val())
                    return fail("generated persistent-subentity bit span changed");
            } else {
                return fail("generated persistent-subentity test used an unsupported group type");
            }
        }
    }

    for (const bool binary : {false, true}) {
        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        const std::filesystem::path path =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-acds-proxy-adapter-readback-"
               + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{path};

        DRW_Class sourceClass;
        sourceClass.recName = "ACSH_GENERATED_PROXY_CLASS";
        sourceClass.className = "AcDbGeneratedAcShHistory";
        sourceClass.appName = "ObjectDBX Classes";
        sourceClass.proxyFlag = 0x401;
        sourceClass.instanceCount = 1;
        sourceClass.wasaProxyFlag = 1;
        sourceClass.entityFlag = 0;

        DRW_RawDxfObject rawProxy;
        rawProxy.name = "ACAD_PROXY_OBJECT";
        rawProxy.handle = 0xA501u;
        rawProxy.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        rawProxy.m_version = DRW::AC1027;
        rawProxy.groups.emplace_back(5, UTF8STRING("A501"));
        rawProxy.groups.emplace_back(
            330, UTF8STRING("C"));
        rawProxy.groups.emplace_back(
            100, UTF8STRING("AcDbProxyObject"));
        rawProxy.groups.emplace_back(90, std::int32_t{1});
        rawProxy.groups.emplace_back(91, std::int32_t{0});
        rawProxy.groups.emplace_back(161, std::int64_t{16});
        rawProxy.groups.emplace_back(
            310, UTF8STRING("DEAD"));

        dx_data sourceData;
        sourceData.sourceFormat = dx_source_format::DXF;
        sourceData.sourceVersion = DRW::AC1027;
        sourceData.dxfClasses.push_back(sourceClass);
        sourceData.rawProxyObjects.push_back(rawProxy);
        dx_iface exporter;
        const std::string sentinel =
            "generated proxy adapter retry sentinel\n";
        {
            std::ofstream existing(path, std::ios::binary);
            if (!existing || !(existing << sentinel))
                return fail("could not seed generated proxy adapter destination");
        }
        sourceData.rawProxyObjects.front().m_version = DRW::AC1024;
        const bool refused = !exporter.fileExport(
            path.string(), DRW::AC1027, binary, &sourceData, false, true);
        std::ifstream refusedOutput(path, std::ios::binary);
        const std::string refusedBytes(
            (std::istreambuf_iterator<char>(refusedOutput)),
            std::istreambuf_iterator<char>());
        sourceData.rawProxyObjects.front().m_version = DRW::AC1027;
        if (!refused || refusedBytes != sentinel)
            return fail("invalid generated proxy source revision replaced the adapter destination");

        if (!exporter.fileExport(
                path.string(), DRW::AC1027, binary, &sourceData, false, true))
            return fail("corrected generated proxy graph did not retry through the same adapter");
        dx_data readData;
        dx_iface reader;
        if (!reader.fileImport(path.string(), &readData, false))
            return fail("generated proxy adapter output could not be imported");
        const auto classRecord = std::find_if(
            readData.dxfClasses.begin(), readData.dxfClasses.end(),
            [&sourceClass](const DRW_Class& candidate) {
                return candidate.recName == sourceClass.recName;
            });
        const auto matchingClassCount = std::count_if(
            readData.dxfClasses.begin(), readData.dxfClasses.end(),
            [&sourceClass](const DRW_Class& candidate) {
                return candidate.recName == sourceClass.recName;
            });
        if (matchingClassCount != 1u
            || classRecord->className != sourceClass.className
            || classRecord->instanceCount != 1
            || readData.rawProxyObjects.size() != 1u
            || readData.rawProxyObjects.front().handle != rawProxy.handle
            || readData.rawProxyObjects.front().groups.size()
                != rawProxy.groups.size())
            return fail("generated proxy adapter output failed fresh class/raw readback");
        const DRW_RawDxfObject& actual = readData.rawProxyObjects.front();
        for (std::size_t index = 0u; index < rawProxy.groups.size(); ++index) {
            const DRW_Variant& expected = rawProxy.groups[index];
            const DRW_Variant& observed = actual.groups[index];
            if (expected.code() != observed.code()
                || expected.type() != observed.type())
                return fail("generated proxy adapter readback changed ordered group types");
            if (expected.type() == DRW_Variant::STRING) {
                if (expected.c_str() == nullptr || observed.c_str() == nullptr
                    || std::string(expected.c_str()) != observed.c_str())
                    return fail("generated proxy adapter readback changed a string value");
            } else if (expected.type() == DRW_Variant::INTEGER
                       && expected.i_val() != observed.i_val()) {
                return fail("generated proxy adapter readback changed an integer value");
            } else if (expected.type() == DRW_Variant::INTEGER64
                       && expected.i64_val() != observed.i64_val()) {
                return fail("generated proxy adapter readback changed the body bit span");
            }
        }
    }

    std::cout << "Generated ACDS proxy/class DXF codec readback passed in ASCII and binary; "
                 "the graph-closed adapter path retries and reads back in both encodings; "
                 "this generated control makes no physical-source or semantic claim.\n";
    return true;
}

bool reportOpaqueScaleAndDictionaryInventory(dx_data& data) {
  const DRW_Dictionary* scaleList = nullptr;
  std::size_t scaleListRoots = 0u;
  for (const DRW_Dictionary::Entry& entry :
       data.namedObjectDictionary.m_entries) {
    if (entry.m_name != "ACAD_SCALELIST")
      continue;
    ++scaleListRoots;
    for (const DRW_Dictionary& dictionary : data.dictionaries) {
      if (dictionary.handle != entry.m_handle)
        continue;
      ++scaleListRoots;
      scaleList = &dictionary;
    }
  }
  if (!data.scales.empty()
      && (scaleListRoots != 2u || scaleList == nullptr
          || !scaleList->hasCompleteDwgEntries())) {
    std::cerr << "SCALE source inventory lacks one complete ACAD_SCALELIST root\n";
    return false;
  }
  std::set<std::uint32_t> scaleHandles;
  std::set<UTF8STRING> scaleNames;
  std::set<UTF8STRING> scaleDictionaryKeys;
  for (const DRW_Scale& scale : data.scales) {
    const DRW_UnsupportedObject* rawFrame =
        DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrame(
            data, data.importGeneration, scale.handle);
    const DRW_Dictionary::Entry* membership = nullptr;
    std::size_t membershipMatches = 0u;
    if (scaleList != nullptr) {
      for (const DRW_Dictionary::Entry& entry : scaleList->m_entries) {
        if (entry.m_handle != scale.handle)
          continue;
        membership = &entry;
        ++membershipMatches;
      }
    }
    if (rawFrame == nullptr || rawFrame->m_version != data.sourceVersion
        || rawFrame->m_objectType != 503
        || !drwDwgCommonLinkEvidenceValidated(rawFrame->m_commonLinkEvidence)
        || !scaleHandles.insert(scale.handle).second
        || scaleList == nullptr || membershipMatches != 1u
        || membership == nullptr
        || !scaleDictionaryKeys.insert(membership->m_name).second
        || !scaleNames.insert(scale.name).second
        || scale.parentHandle != scaleList->handle
        || scale.reactorHandles.size() != 1u
        || scale.reactorHandles.front() != scaleList->handle
        || scale.xDictHandle != 0u) {
      std::cerr << "SCALE source inventory identity or ACAD_SCALELIST edge mismatch at handle "
                << scale.handle
                << " raw=" << (rawFrame != nullptr)
                << " rawVersion="
                << (rawFrame == nullptr ? -1
                    : static_cast<int>(rawFrame->m_version))
                << " rawType="
                << (rawFrame == nullptr ? -1 : rawFrame->m_objectType)
                << " common="
                << (rawFrame != nullptr
                    && drwDwgCommonLinkEvidenceValidated(
                        rawFrame->m_commonLinkEvidence))
                << " uniqueHandle=" << scaleHandles.count(scale.handle)
                << " rootCount=" << scaleListRoots
                << " membershipMatches=" << membershipMatches
                << " scaleName=" << scale.name
                << " key=" << (membership == nullptr ? "<none>"
                                                       : membership->m_name)
                << " uniqueName=" << scaleNames.count(scale.name)
                << " owner=" << scale.parentHandle
                << " scaleList=" << (scaleList == nullptr
                    ? 0u : scaleList->handle)
                << " reactors=" << scale.reactorHandles.size()
                << " xdict=" << scale.xDictHandle << '\n';
      return false;
    }
    std::cout << " typedBodyFrame type=SCALE handle=" << scale.handle
              << " name=" << scale.name
              << " parent=" << scale.parentHandle
              << " reactor=" << scale.reactorHandles.front()
              << " xdict=" << scale.xDictHandle
              << " paperUnits=" << scale.paperUnits
              << " drawingUnits=" << scale.drawingUnits
              << " unitScale=" << scale.isUnitScale
              << " dictionaryOwner=" << scaleList->handle
              << " dictionaryKey=" << membership->m_name
              << " bodyHandleFields=0 bodyReferenceRule=ODA-20.4.92\n";
  }
  if (scaleList != nullptr
      && scaleList->m_entries.size() != data.scales.size()) {
    std::cerr << "SCALE source inventory found unmodeled ACAD_SCALELIST members\n";
    return false;
  }
  const DRW_Dictionary* variableDictionary = nullptr;
  std::size_t variableDictionaryRoots = 0u;
  for (const DRW_Dictionary::Entry& entry :
       data.namedObjectDictionary.m_entries) {
    if (entry.m_name != "AcDbVariableDictionary")
      continue;
    ++variableDictionaryRoots;
    for (const DRW_Dictionary& dictionary : data.dictionaries) {
      if (dictionary.handle != entry.m_handle)
        continue;
      ++variableDictionaryRoots;
      variableDictionary = &dictionary;
    }
  }
  if (!data.dictionaryVars.empty()
      && (variableDictionaryRoots != 2u || variableDictionary == nullptr
          || !variableDictionary->hasCompleteDwgEntries())) {
    std::cerr << "DICTIONARYVAR source inventory lacks one complete variable dictionary root\n";
    return false;
  }
  std::set<std::uint32_t> variableHandles;
  std::set<UTF8STRING> variableDictionaryKeys;
  for (const DRW_DictionaryVar& variable : data.dictionaryVars) {
    const DRW_UnsupportedObject* rawFrame =
        DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrame(
            data, data.importGeneration, variable.handle);
    const DRW_Dictionary::Entry* membership = nullptr;
    std::size_t membershipMatches = 0u;
    if (variableDictionary != nullptr) {
      for (const DRW_Dictionary::Entry& entry :
           variableDictionary->m_entries) {
        if (entry.m_handle == variable.handle) {
          membership = &entry;
          ++membershipMatches;
        }
      }
    }
    if (rawFrame == nullptr || rawFrame->m_version != data.sourceVersion
        || rawFrame->m_recordName != "DICTIONARYVAR"
        || rawFrame->m_className != "AcDbDictionaryVar"
        || !drwDwgCommonLinkEvidenceValidated(rawFrame->m_commonLinkEvidence)
        || !variableHandles.insert(variable.handle).second
        || variableDictionary == nullptr || membershipMatches != 1u
        || membership == nullptr
        || !variableDictionaryKeys.insert(membership->m_name).second
        || variable.parentHandle != variableDictionary->handle
        || variable.reactorHandles.size() != 1u
        || variable.reactorHandles.front() != variableDictionary->handle
        || variable.xDictHandle != 0u) {
      std::cerr << "DICTIONARYVAR source inventory identity or root edge mismatch at handle "
                << variable.handle << '\n';
      return false;
    }
    std::cout << " typedBodyFrame type=DICTIONARYVAR handle="
              << variable.handle << " schema=" << variable.m_schema
              << " owner=" << variable.parentHandle
              << " reactor=" << variable.reactorHandles.front()
              << " xdict=" << variable.xDictHandle
              << " dictionaryOwner=" << variableDictionary->handle
              << " dictionaryKey=" << membership->m_name
              << " value=" << variable.m_value
              << " bodyHandleFields=0 bodyReferenceRule=ODA-20.4.74\n";
  }
  if (variableDictionary != nullptr
      && variableDictionary->m_entries.size() != data.dictionaryVars.size()) {
    std::cerr << "DICTIONARYVAR source inventory found unmodeled dictionary members\n";
    return false;
  }
  std::set<std::uint32_t> reportedDictionaryHandles;
  const auto reportDictionary = [&](const DRW_Dictionary& dictionary,
                                    const char *role) {
    const DRW_UnsupportedObject* rawFrame =
        DxIfaceStandardDwgCaptureTestAccess::standardSourceFrame(
            data, data.importGeneration, dictionary.handle);
    if (rawFrame == nullptr || rawFrame->m_version != data.sourceVersion
        || rawFrame->m_objectType != 42
        || !drwDwgCommonLinkEvidenceValidated(rawFrame->m_commonLinkEvidence)
        || !dictionary.hasCompleteDwgEntries()
        || !reportedDictionaryHandles.insert(dictionary.handle).second
        || dictionary.handle != rawFrame->m_handle
        || dictionary.parentHandle != rawFrame->m_parentHandle
        || dictionary.reactorHandles != rawFrame->m_reactorHandles
        || dictionary.xDictHandle != rawFrame->m_xDictHandle) {
      std::cerr << "DICTIONARY source inventory frame or common-link mismatch for "
                << role << " handle " << dictionary.handle << '\n';
      return false;
    }
    for (const DRW_Dictionary::Entry& entry : dictionary.m_entries) {
      std::cout << " typedBodyReference owner=" << dictionary.handle
                << " role=" << role << ".entry[" << entry.m_name
                << "] target=" << entry.m_handle << '\n';
    }
    std::cout << " typedBodyFrame type=DICTIONARY handle="
              << dictionary.handle << " role=" << role
              << " entries=" << dictionary.m_entries.size()
              << " owner=" << dictionary.parentHandle
              << " reactors=" << dictionary.reactorHandles.size()
              << " xdict=" << dictionary.xDictHandle
              << " bodyHandleFields=" << dictionary.m_entries.size()
              << " bodyReferenceRule=ODA-20.4.44\n";
    return true;
  };
  if (data.hasNamedObjectDictionary
      && !reportDictionary(data.namedObjectDictionary, "NOD"))
    return false;
  for (const DRW_Dictionary& dictionary : data.dictionaries)
    if (!reportDictionary(dictionary, "dictionary"))
      return false;
  const auto expectedDictionaryHandleRows =
      DxIfaceStandardDwgCaptureTestAccess::standardDictionarySourceHandles(
          data, data.importGeneration);
  const std::set<std::uint32_t> expectedDictionaryHandles(
      expectedDictionaryHandleRows.begin(), expectedDictionaryHandleRows.end());
  if (expectedDictionaryHandles != reportedDictionaryHandles) {
    std::cerr << "DICTIONARY source inventory did not report every captured type-42 frame\n";
    return false;
  }
  for (const DRW_DictionaryWithDefault &dictionary :
       data.dictionaryWithDefaults) {
    const DRW_UnsupportedObject* rawFrame =
        DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrame(
            data, data.importGeneration, dictionary.handle);
    const auto nodMatches = data.hasNamedObjectDictionary
        ? static_cast<std::size_t>(std::count_if(
            data.namedObjectDictionary.m_entries.begin(),
            data.namedObjectDictionary.m_entries.end(),
            [&dictionary](const DRW_Dictionary::Entry& entry) {
              return entry.m_handle == dictionary.handle;
            }))
        : 0u;
    const auto defaultMatches = static_cast<std::size_t>(std::count_if(
        dictionary.m_entries.begin(), dictionary.m_entries.end(),
        [&dictionary](const DRW_Dictionary::Entry& entry) {
          return entry.m_handle == dictionary.m_defaultEntryHandle;
        }));
    if (rawFrame == nullptr || rawFrame->m_version != data.sourceVersion
        || rawFrame->m_objectType != 500 || !rawFrame->m_isCustomClass
        || rawFrame->m_recordName != "ACDBDICTIONARYWDFLT"
        || rawFrame->m_className != "AcDbDictionaryWithDefault"
        || rawFrame->m_isEntity
        || !drwDwgCommonLinkEvidenceValidated(
            rawFrame->m_commonLinkEvidence)
        || rawFrame->m_handle != dictionary.handle
        || rawFrame->m_parentHandle != dictionary.parentHandle
        || rawFrame->m_reactorHandles != dictionary.reactorHandles
        || rawFrame->m_xDictHandle != dictionary.xDictHandle
        || !dictionary.hasCompleteDwgEntries()
        || dictionary.m_defaultEntryHandle == 0u
        || dictionary.m_defaultEntryHandle == DRW::NoHandle
        || defaultMatches != 1u
        || (data.sourceVersion == DRW::AC1027
            && (!data.hasNamedObjectDictionary || nodMatches != 1u
                || dictionary.parentHandle
                    != data.namedObjectDictionary.handle
                || dictionary.reactorHandles
                    != std::vector<std::uint32_t>{
                        data.namedObjectDictionary.handle}))) {
      std::cerr << "AC1027 DICTIONARYWDFLT source/default role mismatch at handle "
                << dictionary.handle << '\n';
      return false;
    }
    std::cout << " typedBodyFrame type=DICTIONARYWDFLT"
              << " handle=" << dictionary.handle
              << " default=" << dictionary.m_defaultEntryHandle
              << " entries=" << dictionary.m_entries.size()
              << " owner=" << dictionary.parentHandle
              << " reactors=" << dictionary.reactorHandles.size()
              << " xdict=" << dictionary.xDictHandle
              << " bodyHandleFields=" << dictionary.m_entries.size() + 1u
              << " bodyReferenceRule=ODA-20.4.45"
              << " defaultEntryRole=hard-pointer\n";
    for (const DRW_Dictionary::Entry &entry : dictionary.m_entries)
      std::cout << " typedBodyReference owner=" << dictionary.handle
                << " role=dictionary-entry key=" << entry.m_name
                << " target=" << entry.m_handle << '\n';
    if (dictionary.m_defaultEntryHandle != 0u)
      std::cout << " typedBodyReference owner=" << dictionary.handle
                << " role=default-entry target="
                << dictionary.m_defaultEntryHandle << '\n';
  }
  return true;
}

bool reportOpaqueLayoutRasterAndMlineInventory(dx_data& data) {
  std::set<std::uint32_t> layoutHandles;
  for (const DRW_Layout &layout : data.layouts) {
    const DRW_UnsupportedObject* rawFrame =
        DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrame(
            data, data.importGeneration, layout.handle);
    if (rawFrame == nullptr || rawFrame->m_version != data.sourceVersion
        || rawFrame->m_objectType != 82
        || !drwDwgCommonLinkEvidenceValidated(rawFrame->m_commonLinkEvidence)
        || !layoutHandles.insert(layout.handle).second
        || layout.viewportCount < 0
        || static_cast<std::size_t>(layout.viewportCount)
            != layout.viewportHandles.size()
        || layout.parentHandle != rawFrame->m_parentHandle
        || layout.reactorHandles != rawFrame->m_reactorHandles
        || layout.xDictHandle != rawFrame->m_xDictHandle) {
      std::cerr << "LAYOUT source inventory identity, common links, or viewport count mismatch at handle "
                << layout.handle << '\n';
      return false;
    }
    std::size_t bodyHandleFields = 0u;
    const auto reportLayoutReference = [&](const char *role,
                                           std::uint32_t target) {
      std::cout << " typedBodyReference owner=" << layout.handle
                << " role=" << role << " target=" << target << '\n';
      ++bodyHandleFields;
    };
    if (data.sourceVersion >= DRW::AC1018)
      reportLayoutReference("plotView", layout.plotViewHandle.ref);
    if (data.sourceVersion > DRW::AC1018)
      reportLayoutReference("shadePlot", layout.shadePlotHandle.ref);
    reportLayoutReference("paperSpaceBlockRecord",
                          layout.paperSpaceBlockRecordHandle.ref);
    reportLayoutReference("lastActiveViewport",
                          layout.lastActiveViewportHandle.ref);
    reportLayoutReference("baseUcs", layout.baseUcsHandle.ref);
    reportLayoutReference("namedUcs", layout.namedUcsHandle.ref);
    if (data.sourceVersion >= DRW::AC1018) {
      for (std::size_t index = 0u; index < layout.viewportHandles.size(); ++index)
        reportLayoutReference(
            ("viewport[" + std::to_string(index) + "]").c_str(),
            layout.viewportHandles[index]);
    }
    std::cout << " typedBodyFrame type=LAYOUT handle=" << layout.handle
              << " name=" << layout.name
              << " blockHeader=" << layout.paperSpaceBlockRecordHandle.ref
              << " owner=" << layout.parentHandle
              << " bodyHandleFields=" << bodyHandleFields
              << " bodyReferenceRule=ODA-20.4.84\n";
  }
  for (const auto& source : data.dwgRasterVariables) {
    if (source.first.first != data.importGeneration)
      continue;
    const DRW_RasterVariables& variables = source.second;
    const DRW_UnsupportedObject* rawFrame =
        DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrame(
            data, data.importGeneration, variables.handle);
    std::size_t rootMatches = 0u;
    for (const DRW_Dictionary::Entry& entry :
         data.namedObjectDictionary.m_entries)
      if (entry.m_name == "ACAD_IMAGE_VARS"
          && entry.m_handle == variables.handle)
        ++rootMatches;
    if (rawFrame == nullptr || rawFrame->m_version != data.sourceVersion
        || rawFrame->m_objectType != 507
        || rawFrame->m_recordName != "RASTERVARIABLES"
        || rawFrame->m_className != "AcDbRasterVariables"
        || !drwDwgCommonLinkEvidenceValidated(rawFrame->m_commonLinkEvidence)
        || source.first.second != variables.handle
        || rootMatches != 1u
        || variables.parentHandle != data.namedObjectDictionary.handle
        || variables.reactorHandles.size() != 1u
        || variables.reactorHandles.front()
            != data.namedObjectDictionary.handle
        || variables.xDictHandle != 0u) {
      std::cerr << "RASTERVARIABLES source inventory identity or NOD edge mismatch at handle "
                << variables.handle << '\n';
      return false;
    }
    std::cout << " typedBodyFrame type=RASTERVARIABLES handle="
              << variables.handle
              << " classVersion=" << variables.m_classVersion
              << " imageFrame=" << variables.m_imageFrame
              << " imageQuality=" << variables.m_imageQuality
              << " units=" << variables.m_units
              << " owner=" << variables.parentHandle
              << " reactor=" << variables.reactorHandles.front()
              << " xdict=" << variables.xDictHandle
              << " dictionaryOwner=" << data.namedObjectDictionary.handle
              << " dictionaryKey=ACAD_IMAGE_VARS bodyHandleFields=0"
                 " bodyReferenceRule=ODA-20.4.91\n";
  }
  if (!data.mLineStyles.empty()) {
    if (data.sourceVersion >= DRW::AC1032
        || !data.namedObjectDictionary.hasCompleteDwgEntries()) {
      std::cerr << "pre-R2018 MLINESTYLE profile has an unsupported source version or incomplete NOD\n";
      return false;
    }
    const DRW_Dictionary* mlineStyleDictionary = nullptr;
    std::size_t nodRootMatches = 0u;
    for (const DRW_Dictionary::Entry& entry :
         data.namedObjectDictionary.m_entries) {
      if (entry.m_name != "ACAD_MLINESTYLE")
        continue;
      ++nodRootMatches;
      for (const DRW_Dictionary& dictionary : data.dictionaries) {
        if (dictionary.handle != entry.m_handle)
          continue;
        if (mlineStyleDictionary != nullptr) {
          std::cerr << "MLINESTYLE source inventory has duplicate root dictionaries\n";
          return false;
        }
        mlineStyleDictionary = &dictionary;
      }
    }
    if (nodRootMatches != 1u || mlineStyleDictionary == nullptr
        || !mlineStyleDictionary->hasCompleteDwgEntries()) {
      std::cerr << "MLINESTYLE source inventory lacks one complete ACAD_MLINESTYLE dictionary\n";
      return false;
    }
    std::set<std::uint32_t> reportedMlineStyleHandles;
    for (const DRW_MLineStyle& style : data.mLineStyles) {
      const DRW_UnsupportedObject* rawFrame =
          DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrame(
              data, data.importGeneration, style.handle);
      const DRW_Dictionary::Entry* membership = nullptr;
      std::size_t membershipMatches = 0u;
      for (const DRW_Dictionary::Entry& entry :
           mlineStyleDictionary->m_entries) {
        if (entry.m_handle == style.handle) {
          membership = &entry;
          ++membershipMatches;
        }
      }
      if (rawFrame == nullptr || rawFrame->m_version != data.sourceVersion
          || rawFrame->m_objectType != 73 || rawFrame->m_isEntity
          || !drwDwgCommonLinkEvidenceValidated(
              rawFrame->m_commonLinkEvidence)
          || rawFrame->m_handle != style.handle
          || rawFrame->m_parentHandle != style.parentHandle
          || rawFrame->m_reactorHandles != style.reactorHandles
          || rawFrame->m_xDictHandle != style.xDictHandle
          || style.tType != DRW::MLINESTYLE
          || style.parentHandle != mlineStyleDictionary->handle
          || membershipMatches != 1u || membership == nullptr
          || !reportedMlineStyleHandles.insert(style.handle).second) {
        std::cerr << "MLINESTYLE source identity, common links, or dictionary membership mismatch at handle "
                  << style.handle << '\n';
        return false;
      }
      for (std::size_t index = 0u; index < style.elements.size(); ++index) {
        if (style.elements[index].linetypeHandle != 0u) {
          std::cerr << "pre-R2018 MLINESTYLE contains an unexpected body linetype handle at "
                    << style.handle << '[' << index << "]\n";
          return false;
        }
      }
      std::cout << " typedBodyFrame type=MLINESTYLE handle=" << style.handle
                << " elements=" << style.elements.size()
                << " owner=" << style.parentHandle
                << " reactors=" << style.reactorHandles.size()
                << " xdict=" << style.xDictHandle
                << " dictionaryOwner=" << mlineStyleDictionary->handle
                << " dictionaryKey=" << membership->m_name
                << " bodyHandleFields=0 bodyReferenceRule=ODA-20.4.73\n";
      const auto encodeHex = [](const UTF8STRING& value) {
        std::ostringstream encoded;
        encoded << std::hex << std::setfill('0');
        for (unsigned char byte : value)
          encoded << std::setw(2) << static_cast<unsigned int>(byte);
        return encoded.str();
      };
      std::cout << std::setprecision(17)
                << " typedMLineStyleFields handle=" << style.handle
                << " nameHex=" << encodeHex(style.name)
                << " descriptionHex=" << encodeHex(style.description)
                << " flags=" << style.flags
                << " fillColor=" << style.fillColor
                << " fillColor24=" << style.fillColor24
                << " startAngleDegrees=" << style.startAngle
                << " endAngleDegrees=" << style.endAngle
                << " elementCount=" << style.elements.size() << '\n';
      for (std::size_t index = 0u; index < style.elements.size(); ++index) {
        const DRW_MLineElement& element = style.elements[index];
        std::cout << std::setprecision(17)
                  << " typedMLineStyleElement handle=" << style.handle
                  << " index=" << index << " offset=" << element.offset
                  << " color=" << element.color
                  << " color24=" << element.color24
                  << " linetypeIndex=" << element.linetypeIndex << '\n';
      }
    }
    if (reportedMlineStyleHandles.size() != mlineStyleDictionary->m_entries.size()) {
      std::cerr << "MLINESTYLE source inventory found unmodeled ACAD_MLINESTYLE members\n";
      return false;
    }
  }
  return true;
}
}
