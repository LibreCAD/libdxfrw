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
bool dwgProxyEntityOutputGate() {
    struct CerrRedirect {
        std::streambuf* previous;
        explicit CerrRedirect(std::ostream& output)
            : previous(std::cerr.rdbuf(output.rdbuf())) {}
        ~CerrRedirect() { std::cerr.rdbuf(previous); }
    };
    class ProxyReadback final : public dx_iface {
    public:
        void addProxyEntity(const DRW_ProxyEntity& value) override {
            proxies.push_back(value);
        }
        void addDxfClass(const DRW_Class& value) override {
            classes.push_back(value);
        }
        void addLine(const DRW_Line& value) override {
            lines.push_back(value);
        }
        std::vector<DRW_ProxyEntity> proxies;
        std::vector<DRW_Class> classes;
        std::vector<DRW_Line> lines;
    };
    const auto seedClassCoverage = [](dx_data& data) {
        data.dwgClassCoverage.m_status =
            DRW_DwgClassCoverageStatus::FinalizedComplete;
        data.dwgClassCoverage.m_complete = true;
        DRW_DwgClassCoverageEntry unusedClass;
        unusedClass.m_streamOrdinal = 0u;
        unusedClass.m_classNumber = 500u;
        unusedClass.m_recordName = "UNUSED_PROXY_RECORD";
        unusedClass.m_className = "AcDbUnusedProxyEntity";
        unusedClass.m_appName = "TEST_APPLICATION";
        unusedClass.m_entityFlag = 1;
        unusedClass.m_instanceCount = 0;
        unusedClass.m_state = DRW_DwgClassCoverageState::Published;
        unusedClass.m_reason = DRW_DwgClassCoverageReason::None;
        data.dwgClassCoverage.m_entries.push_back(std::move(unusedClass));
        DRW_DwgClassCoverageEntry sourceClass;
        sourceClass.m_streamOrdinal = 1u;
        sourceClass.m_classNumber = 501u;
        sourceClass.m_recordName = "TEST_PROXY_RECORD";
        sourceClass.m_className = "AcDbTestProxyEntity";
        sourceClass.m_appName = "TEST_APPLICATION";
        sourceClass.m_proxyFlag = 0x401;
        sourceClass.m_wasAProxyFlag = 1;
        sourceClass.m_entityFlag = 1;
        sourceClass.m_instanceCount = 1;
        sourceClass.m_state = DRW_DwgClassCoverageState::Published;
        sourceClass.m_reason = DRW_DwgClassCoverageReason::None;
        data.dwgClassCoverage.m_entries.push_back(std::move(sourceClass));
    };
    const auto makeProxy = []() {
        DRW_ProxyEntity proxy;
        proxy.handle = 0x123u;
        proxy.m_hasProxyClassId = true;
        proxy.m_proxyClassId = 501;
        proxy.m_hasProxyCarrierId = true;
        proxy.m_proxyCarrierId = DRW_ProxyEntity::kDwgType;
        proxy.m_proxySubclass = "AcDbProxyEntity";
        proxy.m_hasProxyDrawingFormat = true;
        proxy.m_proxyDrawingFormat = 0x00001024u;
        proxy.m_hasFromDxf = true;
        proxy.m_fromDxf = false;
        proxy.m_entityData = {0x31u, 0x32u, 0x33u};
        proxy.m_hasEntityDataBitSize = true;
        proxy.m_entityDataBitSize = 19u;
        return proxy;
    };

    for (const bool binary : {false, true}) {
        dx_data data;
        data.sourceFormat = dx_source_format::DWG;
        data.sourceVersion = DRW::AC1024;
        seedClassCoverage(data);
        dx_iface adapter;
        adapter.cData = &data;
        adapter.currentBlock = data.mBlock;

        DRW_ProxyEntity proxy = makeProxy();
        adapter.addProxyEntity(proxy);
        if (!data.dwgProxyEntityPresent
            || data.mBlock->ent.size() != 1u
            || dynamic_cast<DRW_ProxyEntity*>(
                   data.mBlock->ent.front()) == nullptr)
            return fail("DWG proxy callback did not retain its bounded typed payload");

        const auto path = std::filesystem::temp_directory_path()
            / ("libdxfrw-dwg-proxy-output-gate-"
               + std::to_string(std::chrono::steady_clock::now()
                                    .time_since_epoch().count())
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        if (std::filesystem::exists(path))
            return fail("DWG proxy output path unexpectedly exists");
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{path};

        // An unresolved optional object-ID list must refuse atomically. The
        // retained typed object remains editable, and a corrected retry on
        // the same adapter must succeed.
        auto* retained = static_cast<DRW_ProxyEntity*>(data.mBlock->ent.front());
        DRW_ProxyObjectIdRef unresolvedReference;
        unresolvedReference.m_dxfCode = 340;
        unresolvedReference.m_handleCode = 5u;
        unresolvedReference.m_handle = 0x456u;
        unresolvedReference.m_rawHandle = 0x456u;
        retained->m_objectIdRefs.push_back(unresolvedReference);
        const std::string sentinel = "DWG_PROXY_ENTITY_DESTINATION\n";
        {
            std::ofstream existing(path, std::ios::binary);
            existing << sentinel;
            if (!existing)
                return fail("could not create DWG proxy destination sentinel");
        }
        std::ostringstream diagnostics;
        bool exported = false;
        {
            CerrRedirect redirect(diagnostics);
            exported = adapter.fileExport(
                path.string(), DRW::AC1024, binary, &data, false, true);
        }
        if (exported)
            return fail("proxy object-ID references escaped fail-closed output validation");
        if (diagnostics.str().find(
                "proxy entity object-ID graph has a missing")
            == std::string::npos)
            return fail("proxy graph preflight did not identify its unresolved target");
        {
            std::ifstream previous(path, std::ios::binary);
            const std::string bytes{
                std::istreambuf_iterator<char>(previous), {}};
            if (bytes != sentinel)
                return fail("unresolved DWG proxy changed the destination");
        }
        retained->m_objectIdRefs.clear();
        if (!adapter.fileExport(path.string(), DRW::AC1024, binary,
                                &data, false, true))
            return fail("corrected DWG proxy failed same-adapter export retry");

        dx_data readData;
        ProxyReadback readback;
        const bool imported = readback.fileImport(path.string(), &readData, false);
        readback.classes.erase(std::remove_if(readback.classes.begin(), readback.classes.end(),
            [](const DRW_Class& row) { return row.recName != "TEST_PROXY_RECORD"; }),
            readback.classes.end());
        if (!imported || readback.proxies.size() != 1u
            || readback.classes.size() != 1u)
            return fail("serialized DWG proxy or its CLASSES row failed readback: proxies="
                        + std::to_string(readback.proxies.size()) + " classes="
                        + std::to_string(readback.classes.size()));
        const DRW_ProxyEntity& actual = readback.proxies.front();
        const DRW_Class& actualClass = readback.classes.front();
        if (actual.handle == 0u || !actual.m_hasProxyClassId
            || actual.m_proxyClassId != 500
            || actual.m_proxyCarrierId != DRW_ProxyEntity::kDwgType
            || actual.m_entityDataBitSize != 19u
            || actual.m_entityData != std::vector<std::uint8_t>{0x31u, 0x32u, 0x33u}
            || actual.m_proxyDrawingFormat != 0x00001024u
            || actual.m_fromDxf
            || actualClass.recName != "TEST_PROXY_RECORD"
            || actualClass.className != "AcDbTestProxyEntity"
            || actualClass.appName != "TEST_APPLICATION"
            || actualClass.instanceCount != 1
            || actualClass.entityFlag != 1)
            return fail("proxy fields or remapped class metadata changed on readback");

        DRW_Line firstTarget;
        firstTarget.handle = 0x456u;
        firstTarget.basePoint = DRW_Coord(1.0, 2.0, 3.0);
        firstTarget.secPoint = DRW_Coord(4.0, 5.0, 6.0);
        DRW_Line secondTarget;
        secondTarget.handle = 0x457u;
        secondTarget.basePoint = DRW_Coord(7.0, 8.0, 9.0);
        secondTarget.secPoint = DRW_Coord(10.0, 11.0, 12.0);
        DRW_Line nextHandleTarget;
        nextHandleTarget.handle = proxy.handle + 1u;
        nextHandleTarget.basePoint = DRW_Coord(13.0, 14.0, 15.0);
        nextHandleTarget.secPoint = DRW_Coord(16.0, 17.0, 18.0);
        DRW_Line previousHandleTarget;
        previousHandleTarget.handle = proxy.handle - 1u;
        previousHandleTarget.basePoint = DRW_Coord(19.0, 20.0, 21.0);
        previousHandleTarget.secPoint = DRW_Coord(22.0, 23.0, 24.0);
        DRW_Line lowerHandleTarget;
        lowerHandleTarget.handle = 0x100u;
        lowerHandleTarget.basePoint = DRW_Coord(25.0, 26.0, 27.0);
        lowerHandleTarget.secPoint = DRW_Coord(28.0, 29.0, 30.0);
        adapter.addLine(firstTarget);
        adapter.addLine(secondTarget);
        adapter.addLine(nextHandleTarget);
        adapter.addLine(previousHandleTarget);
        adapter.addLine(lowerHandleTarget);
        DRW_ProxyObjectIdRef softPointer;
        softPointer.m_handleCode = 4u;
        softPointer.m_dxfCode = 330;
        softPointer.m_handle = firstTarget.handle;
        softPointer.m_rawHandle = firstTarget.handle;
        DRW_ProxyObjectIdRef hardPointer;
        hardPointer.m_handleCode = 5u;
        hardPointer.m_dxfCode = 340;
        hardPointer.m_handle = secondTarget.handle;
        hardPointer.m_rawHandle = secondTarget.handle;
        std::vector<DRW_ProxyObjectIdRef> proxyReferences{
            softPointer, hardPointer};
        const std::array<std::tuple<std::uint8_t, std::uint32_t,
                                    std::uint64_t>, 4>
            offsetPointerAliases{{{6u, nextHandleTarget.handle, 0u},
                                  {8u, previousHandleTarget.handle, 0u},
                                  {10u, firstTarget.handle,
                                   firstTarget.handle - proxy.handle},
                                  {12u, lowerHandleTarget.handle,
                                   proxy.handle - lowerHandleTarget.handle}}};
        for (const auto& alias : offsetPointerAliases) {
            dwgHandle encodedReference;
            encodedReference.code = std::get<0>(alias);
            encodedReference.ref = static_cast<std::uint32_t>(
                std::get<2>(alias));
            dwgBufferW encodedHandle;
            encodedHandle.putHandle(encodedReference);
            const std::vector<std::uint8_t> handleBytes =
                encodedHandle.data();
            dwgBuffer rawHandleBuffer(handleBytes.data(), handleBytes.size());
            const dwgHandle rawHandle = rawHandleBuffer.getHandle();
            dwgBuffer resolvedHandleBuffer(handleBytes.data(),
                                           handleBytes.size());
            const dwgHandle resolvedHandle =
                resolvedHandleBuffer.getOffsetHandle(proxy.handle);
            if (!rawHandleBuffer.isGood()
                || !resolvedHandleBuffer.isGood()
                || rawHandle.code != std::get<0>(alias)
                || rawHandle.ref64 != std::get<2>(alias)
                || resolvedHandle.ref64 != std::get<1>(alias))
                return fail("proxy offset-pointer fixture did not encode its ODA handle relation");

            DRW_ProxyObjectIdRef reference;
            reference.m_handleCode = std::get<0>(alias);
            reference.m_dxfCode = 330;
            reference.m_handle = std::get<1>(alias);
            reference.m_rawHandle = std::get<2>(alias);
            proxyReferences.push_back(reference);
        }
        retained->m_objectIdRefs = proxyReferences;

        const std::string graphSentinel = "PROXY_GRAPH_DESTINATION\n";
        const auto writeSentinel = [&path](const std::string& value) {
            std::ofstream existing(path, std::ios::binary | std::ios::trunc);
            existing << value;
            return static_cast<bool>(existing);
        };
        const auto pathContains = [&path](const std::string& expected) {
            std::ifstream previous(path, std::ios::binary);
            return std::string{std::istreambuf_iterator<char>(previous), {}}
                == expected;
        };
        const auto refusesAtomically = [&]() {
            return writeSentinel(graphSentinel)
                && !adapter.fileExport(path.string(), DRW::AC1024, binary,
                                       &data, false, true)
                && pathContains(graphSentinel);
        };
        retained->m_objectIdRefs[0].m_handleCode = 2u;
        retained->m_objectIdRefs[0].m_dxfCode = 350;
        if (!refusesAtomically())
            return fail("proxy adapter admitted an unsupported owner-role target");
        retained->m_objectIdRefs[0] = softPointer;
        retained->m_objectIdRefs[0].m_handleCode = 3u;
        retained->m_objectIdRefs[0].m_dxfCode = 360;
        if (!refusesAtomically())
            return fail("proxy adapter admitted an unsupported hard-owner target");
        retained->m_objectIdRefs[0] = softPointer;
        retained->m_objectIdRefs[0].m_handleCode = 7u;
        if (!refusesAtomically())
            return fail("proxy adapter admitted an unknown handle-code alias");
        retained->m_objectIdRefs[0] = softPointer;

        dx_ifaceRawEntityEvent rawCollision;
        rawCollision.typedEntityIndex = 0u;
        rawCollision.record.name = "LINE";
        rawCollision.record.handle = firstTarget.handle;
        data.mBlock->rawEntities.push_back(std::move(rawCollision));
        if (!refusesAtomically())
            return fail("proxy adapter admitted a raw-record target collision");
        data.mBlock->rawEntities.pop_back();

        DRW_Layer objectCollision;
        objectCollision.handle = firstTarget.handle;
        objectCollision.name = "PROXY_TARGET_COLLISION";
        data.layers.push_back(objectCollision);
        if (!refusesAtomically())
            return fail("proxy adapter admitted an OBJECTS/TABLES target collision");
        data.layers.pop_back();

        DRW_UnsupportedObject acdsHistoryCollision;
        acdsHistoryCollision.m_handle = secondTarget.handle;
        data.acdsHistoryDwgFrames.push_back(acdsHistoryCollision);
        if (!refusesAtomically())
            return fail("proxy adapter admitted an ACDS-history object target collision");
        data.acdsHistoryDwgFrames.pop_back();

        if (!DxIfaceStandardDwgCaptureTestAccess::
                proxySourceNamespaceCollisionControls(
                    data, firstTarget.handle, refusesAtomically))
            return fail("proxy adapter admitted a retained source-namespace collision");

        DRW_Line duplicateTarget = firstTarget;
        adapter.addLine(duplicateTarget);
        if (!refusesAtomically())
            return fail("proxy graph accepted duplicate typed target identities");
        DRW_Entity* duplicateEntity = data.mBlock->ent.back();
        data.mBlock->ent.pop_back();
        delete duplicateEntity;

        if (!adapter.fileExport(path.string(), DRW::AC1024, binary,
                                &data, false, true))
            return fail("proxy graph with unique typed targets failed export");
        dx_data graphReadData;
        ProxyReadback graphReadback;
        if (!graphReadback.fileImport(path.string(), &graphReadData, false)
            || graphReadback.proxies.size() != 1u
            || graphReadback.lines.size() != 5u)
            return fail("proxy graph output failed typed ASCII/Binary readback");
        const auto readLineHandle = [&graphReadback](std::uint32_t source) {
            const double expectedX = source == 0x456u ? 1.0
                : source == 0x457u ? 7.0
                : source == 0x124u ? 13.0
                : source == 0x122u ? 19.0
                : source == 0x100u ? 25.0 : -1.0;
            for (const DRW_Line& line : graphReadback.lines) {
                if (line.basePoint.x == expectedX)
                    return line.handle;
            }
            return 0u;
        };
        const DRW_ProxyEntity& graphProxy = graphReadback.proxies.front();
        if (graphProxy.m_objectIdRefs.size() != proxyReferences.size()
            || graphProxy.m_objectIdRefs[0].m_dxfCode != 330
            || graphProxy.m_objectIdRefs[1].m_dxfCode != 340
            || graphProxy.m_objectIdRefs[0].m_handle
                != readLineHandle(0x456u)
            || graphProxy.m_objectIdRefs[1].m_handle
                != readLineHandle(0x457u)
            || graphProxy.m_objectIdRefs[0].m_handle == 0u
            || graphProxy.m_objectIdRefs[1].m_handle == 0u)
            return fail("proxy graph did not preserve remapped typed target identities");
        for (std::size_t index = 2u;
             index < graphProxy.m_objectIdRefs.size(); ++index) {
            const std::uint32_t source = proxyReferences[index].m_handle;
            if (proxyReferences[index].m_dxfCode != 330
                || proxyReferences[index].m_handleCode
                    != std::get<0>(offsetPointerAliases[index - 2u])
                || proxyReferences[index].m_rawHandle
                    != std::get<2>(offsetPointerAliases[index - 2u])
                || graphProxy.m_objectIdRefs[index].m_dxfCode != 330
                || graphProxy.m_objectIdRefs[index].m_handle
                    != readLineHandle(source))
                return fail("proxy offset-pointer alias did not canonicalize to its remapped target");
        }

        class OmitProxyTargetAdapter final : public dx_iface {
        public:
            void writeEntities() override {
                if (!omitTargets) {
                    dx_iface::writeEntities();
                    return;
                }
                for (DRW_Entity* entity : cData->mBlock->ent) {
                    if (entity != nullptr
                        && entity->eType == DRW::PROXYENTITY)
                        writeEntity(entity);
                }
            }
            bool omitTargets{true};
        } omitAdapter;
        omitAdapter.cData = &data;
        omitAdapter.currentBlock = data.mBlock;
        const auto omitPath = std::filesystem::temp_directory_path()
            / ("libdxfrw-dwg-proxy-omitted-target-"
               + std::to_string(std::chrono::steady_clock::now()
                                    .time_since_epoch().count())
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct OmitCleanup {
            std::filesystem::path path;
            ~OmitCleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } omitCleanup{omitPath};
        {
            std::ofstream existing(omitPath, std::ios::binary);
            existing << graphSentinel;
            if (!existing)
                return fail("could not create proxy omission destination sentinel");
        }
        if (omitAdapter.fileExport(omitPath.string(), DRW::AC1024, binary,
                                   &data, false, true))
            return fail("proxy graph published when a planned target was omitted");
        {
            std::ifstream previous(omitPath, std::ios::binary);
            if (std::string{std::istreambuf_iterator<char>(previous), {}}
                != graphSentinel)
                return fail("omitted proxy target changed the destination");
        }
        omitAdapter.omitTargets = false;
        if (!omitAdapter.fileExport(omitPath.string(), DRW::AC1024, binary,
                                    &data, false, true))
            return fail("corrected proxy target omission failed adapter retry");

        class MutateProxyReferenceAdapter final : public dx_iface {
        public:
            void writeEntities() override {
                if (mutateReference) {
                    for (DRW_Entity* entity : cData->mBlock->ent) {
                        if (entity == nullptr
                            || entity->eType != DRW::PROXYENTITY)
                            continue;
                        auto* proxy = dynamic_cast<DRW_ProxyEntity*>(entity);
                        if (proxy != nullptr
                            && !proxy->m_objectIdRefs.empty())
                            proxy->m_objectIdRefs.front().m_handle = 0x999u;
                        break;
                    }
                }
                dx_iface::writeEntities();
            }
            bool mutateReference{true};
        } mutationAdapter;
        mutationAdapter.cData = &data;
        mutationAdapter.currentBlock = data.mBlock;
        const auto mutationPath = std::filesystem::temp_directory_path()
            / ("libdxfrw-dwg-proxy-mutated-reference-"
               + std::to_string(std::chrono::steady_clock::now()
                                    .time_since_epoch().count())
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct MutationCleanup {
            std::filesystem::path path;
            ~MutationCleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } mutationCleanup{mutationPath};
        {
            std::ofstream existing(mutationPath, std::ios::binary);
            existing << graphSentinel;
            if (!existing)
                return fail("could not create late-mutation destination sentinel");
        }
        if (mutationAdapter.fileExport(mutationPath.string(), DRW::AC1024,
                                       binary, &data, false, true))
            return fail("proxy writer accepted a reference changed after planning");
        {
            std::ifstream previous(mutationPath, std::ios::binary);
            if (std::string{std::istreambuf_iterator<char>(previous), {}}
                != graphSentinel)
                return fail("late proxy-reference mutation changed the destination");
        }
        retained->m_objectIdRefs = {softPointer, hardPointer};
        mutationAdapter.mutateReference = false;
        if (!mutationAdapter.fileExport(mutationPath.string(), DRW::AC1024,
                                        binary, &data, false, true))
            return fail("restored proxy reference failed same-adapter retry");
    }

    // The low-level DXF writer can serialize typed proxy object-ID edges only
    // when the caller supplies final target identities. The adapter path above
    // intentionally has no such graph resolver and must continue to refuse.
    class DirectProxyWriter final : public dx_iface {
    public:
        void writeEntities() override {
            written = dxfW->writeProxyEntity(&proxy, 500u, resolver);
        }
        DRW_ProxyEntity proxy;
        std::function<std::uint32_t(std::uint32_t)> resolver;
        bool written {false};
    };
    struct ProxyReferenceCase {
        std::uint8_t handleCode;
        int dxfCode;
        std::uint32_t sourceHandle;
        std::uint32_t outputHandle;
    };
    const std::array<ProxyReferenceCase, 8> referenceCases{{
        {4u, 330, 0x456u, 0xD101u},
        {5u, 340, 0x457u, 0xD102u},
        {2u, 350, 0x458u, 0xD103u},
        {3u, 360, 0x459u, 0xD104u},
        {6u, 330, 0x45Au, 0xD105u},
        {8u, 330, 0x45Bu, 0xD106u},
        {10u, 330, 0x45Cu, 0xD107u},
        {12u, 330, 0x45Du, 0xD108u},
    }};
    for (const bool binary : {false, true}) {
        dx_data data;
        DirectProxyWriter adapter;
        adapter.cData = &data;
        adapter.currentBlock = data.mBlock;
        adapter.proxy = makeProxy();
        adapter.proxy.m_proxyClassId = 500;
        for (const ProxyReferenceCase& selected : referenceCases) {
            DRW_ProxyObjectIdRef reference;
            reference.m_handleCode = selected.handleCode;
            reference.m_dxfCode = selected.dxfCode;
            reference.m_handle = selected.sourceHandle;
            reference.m_rawHandle = selected.sourceHandle;
            adapter.proxy.m_objectIdRefs.push_back(reference);
        }
        const std::vector<DRW_ProxyObjectIdRef> originalReferences =
            adapter.proxy.m_objectIdRefs;
        DRW_Class proxyClass;
        proxyClass.recName = "TEST_PROXY_RECORD";
        proxyClass.className = "AcDbTestProxyEntity";
        proxyClass.appName = "TEST_APPLICATION";
        proxyClass.proxyFlag = 0x401;
        proxyClass.entityFlag = 1;
        proxyClass.instanceCount = 1;
        proxyClass.wasaProxyFlag = 1;

        const auto path = std::filesystem::temp_directory_path()
            / ("libdxfrw-dwg-proxy-object-ids-"
               + std::to_string(std::chrono::steady_clock::now()
                                    .time_since_epoch().count())
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{path};
        const std::string sentinel = "PROXY_OBJECT_IDS_DESTINATION\n";
        {
            std::ofstream existing(path, std::ios::binary);
            existing << sentinel;
            if (!existing)
                return fail("could not create proxy object-ID destination sentinel");
        }

        dxfRW writer(path.string().c_str());
        adapter.dxfW = &writer;
        writer.setDxfClasses(std::vector<DRW_Class>{proxyClass});
        writer.setReferenceResolver(
            [](std::uint32_t) { return 0xE100u; });
        std::map<std::uint32_t, std::size_t> resolverCalls;
        bool omitOneTarget = true;
        const auto installResolver = [&]() {
            adapter.resolver =
                [&resolverCalls, &omitOneTarget, &referenceCases](
                    std::uint32_t source) {
                    ++resolverCalls[source];
                    for (const ProxyReferenceCase& selected : referenceCases) {
                        if (selected.sourceHandle != source)
                            continue;
                        if (omitOneTarget && source == 0x459u)
                            return 0u;
                        return selected.outputHandle;
                    }
                    return 0u;
                };
        };
        installResolver();
        if (writer.write(&adapter, DRW::AC1024, binary) || adapter.written)
            return fail("proxy object-ID writer accepted a missing target mapping");
        {
            std::ifstream previous(path, std::ios::binary);
            const std::string bytes{
                std::istreambuf_iterator<char>(previous), {}};
            if (bytes != sentinel)
                return fail("missing proxy object-ID target changed the destination");
        }

        // A mismatched source handle-code/group-code pair must fail before any
        // record bytes are published; correcting both inputs then retries on
        // the same writer and adapter.
        omitOneTarget = false;
        installResolver();
        adapter.proxy.m_objectIdRefs[1].m_dxfCode = 330;
        if (writer.write(&adapter, DRW::AC1024, binary) || adapter.written)
            return fail("proxy object-ID writer accepted a mismatched handle role");
        {
            std::ifstream previous(path, std::ios::binary);
            const std::string bytes{
                std::istreambuf_iterator<char>(previous), {}};
            if (bytes != sentinel)
                return fail("mismatched proxy object-ID role changed the destination");
        }
        adapter.proxy.m_objectIdRefs[1].m_dxfCode = 340;

        adapter.proxy.m_objectIdRefs[0].m_handleCode = 7u;
        if (writer.write(&adapter, DRW::AC1024, binary) || adapter.written)
            return fail("proxy object-ID writer accepted an unsupported DWG handle code");
        {
            std::ifstream previous(path, std::ios::binary);
            const std::string bytes{
                std::istreambuf_iterator<char>(previous), {}};
            if (bytes != sentinel)
                return fail("unsupported proxy object-ID code changed the destination");
        }
        adapter.proxy.m_objectIdRefs[0].m_handleCode = 4u;

        adapter.proxy.m_objectIdRefs[0].m_handle =
            static_cast<std::uint64_t>(std::numeric_limits<std::uint32_t>::max())
            + 1u;
        if (writer.write(&adapter, DRW::AC1024, binary) || adapter.written)
            return fail("proxy object-ID writer accepted a wider-than-supported source handle");
        {
            std::ifstream previous(path, std::ios::binary);
            const std::string bytes{
                std::istreambuf_iterator<char>(previous), {}};
            if (bytes != sentinel)
                return fail("wide proxy object-ID handle changed the destination");
        }
        adapter.proxy.m_objectIdRefs[0].m_handle = 0x456u;
        if (!writer.write(&adapter, DRW::AC1024, binary) || !adapter.written)
            return fail("corrected proxy object-ID profile failed same-writer retry");

        dx_data readData;
        ProxyReadback readback;
        const bool imported = readback.fileImport(path.string(), &readData, false);
        readback.classes.erase(std::remove_if(readback.classes.begin(), readback.classes.end(),
            [](const DRW_Class& row) { return row.recName != "TEST_PROXY_RECORD"; }),
            readback.classes.end());
        if (!imported || readback.proxies.size() != 1u
            || readback.classes.size() != 1u)
            return fail("proxy object-ID output failed typed DXF readback");
        const DRW_ProxyEntity& actual = readback.proxies.front();
        if (actual.m_objectIdRefs.size() != referenceCases.size())
            return fail("proxy object-ID output changed the reference count");
        for (std::size_t index = 0; index < referenceCases.size(); ++index) {
            const ProxyReferenceCase& expected = referenceCases[index];
            const DRW_ProxyObjectIdRef& reference =
                actual.m_objectIdRefs[index];
            const std::uint8_t expectedRoundTripHandleCode =
                expected.handleCode == 4u || expected.handleCode == 6u
                    || expected.handleCode == 8u || expected.handleCode == 10u
                    || expected.handleCode == 12u
                ? 4u : expected.handleCode;
            if (reference.m_dxfCode != expected.dxfCode
                || reference.m_handleCode != expectedRoundTripHandleCode
                || reference.m_handle != expected.outputHandle
                || reference.m_rawHandle != expected.outputHandle)
                return fail("proxy object-ID order, role, or mapped target changed on readback");
        }
        if (resolverCalls != std::map<std::uint32_t, std::size_t>{
                {0x456u, 3u}, {0x457u, 2u}, {0x458u, 2u},
                {0x459u, 2u}, {0x45Au, 1u}, {0x45Bu, 1u},
                {0x45Cu, 1u}, {0x45Du, 1u}})
            return fail("proxy object-ID resolver was not called once per attempted edge");
        if (adapter.proxy.m_objectIdRefs.size() != originalReferences.size())
            return fail("proxy object-ID serialization changed caller reference storage");
        for (std::size_t index = 0; index < originalReferences.size(); ++index) {
            const DRW_ProxyObjectIdRef& before = originalReferences[index];
            const DRW_ProxyObjectIdRef& after =
                adapter.proxy.m_objectIdRefs[index];
            if (before.m_dxfCode != after.m_dxfCode
                || before.m_handleCode != after.m_handleCode
                || before.m_handle != after.m_handle
                || before.m_rawHandle != after.m_rawHandle)
                return fail("proxy object-ID serialization mutated source handles");
        }
    }

    // DXF-origin proxy entities use the exact raw carrier delivered directly
    // after the typed convenience callback; preserve that replay route.
    dx_data dxfData;
    dxfData.sourceFormat = dx_source_format::DXF;
    dx_iface dxfAdapter;
    dxfAdapter.cData = &dxfData;
    dxfAdapter.currentBlock = dxfData.mBlock;
    DRW_ProxyEntity dxfProxy;
    dxfProxy.handle = 0x234u;
    dxfAdapter.addProxyEntity(dxfProxy);
    DRW_RawDxfObject raw;
    raw.name = "ACAD_PROXY_ENTITY";
    raw.handle = dxfProxy.handle;
    raw.groups = {{5, std::string("234")},
                  {100, std::string("AcDbProxyEntity")}};
    dxfAdapter.addRawDxfEntity(raw);
    if (dxfData.dwgProxyEntityPresent
        || dxfData.rawDxfEntityCaptureFailed
        || dxfData.mBlock->rawEntities.size() != 1u
        || dxfData.mBlock->rawEntities.front().record.name
            != "ACAD_PROXY_ENTITY")
        return fail("DXF proxy raw-carrier replay path was changed");

    // A BLOCK identity encountered before the proxy that references its
    // colliding typed entity must still participate in the completed source
    // namespace inventory.
    for (const bool binary : {false, true}) {
        dx_data collisionData;
        collisionData.sourceFormat = dx_source_format::DWG;
        collisionData.sourceVersion = DRW::AC1024;
        seedClassCoverage(collisionData);
        dx_iface collisionAdapter;
        collisionAdapter.cData = &collisionData;
        collisionAdapter.currentBlock = collisionData.mBlock;

        DRW_Block earlierBlock;
        earlierBlock.name = "EARLIER_SOURCE_BLOCK";
        earlierBlock.handle = 0x456u;
        earlierBlock.parentHandle = 0x900u;
        collisionAdapter.addBlock(earlierBlock);
        DRW_Line collidingTarget;
        collidingTarget.handle = earlierBlock.handle;
        collidingTarget.parentHandle = earlierBlock.parentHandle;
        collidingTarget.basePoint = DRW_Coord{1.0, 2.0, 3.0};
        collidingTarget.secPoint = DRW_Coord{4.0, 5.0, 6.0};
        collisionAdapter.addLine(collidingTarget);
        DRW_Block earlierEnd = earlierBlock;
        earlierEnd.handle = 0x457u;
        earlierEnd.setIsEnd(true);
        collisionAdapter.addBlockEnd(earlierEnd);
        collisionAdapter.endBlock();

        DRW_Block laterBlock;
        laterBlock.name = "LATER_PROXY_BLOCK";
        laterBlock.handle = 0x800u;
        laterBlock.parentHandle = 0x901u;
        collisionAdapter.addBlock(laterBlock);
        DRW_ProxyEntity laterProxy = makeProxy();
        laterProxy.handle = 0x801u;
        laterProxy.parentHandle = laterBlock.parentHandle;
        DRW_ProxyObjectIdRef forwardReference;
        forwardReference.m_handleCode = 4u;
        forwardReference.m_dxfCode = 330;
        forwardReference.m_handle = collidingTarget.handle;
        forwardReference.m_rawHandle = collidingTarget.handle;
        laterProxy.m_objectIdRefs.push_back(forwardReference);
        collisionAdapter.addProxyEntity(laterProxy);
        DRW_Block laterEnd = laterBlock;
        laterEnd.handle = 0x802u;
        laterEnd.setIsEnd(true);
        collisionAdapter.addBlockEnd(laterEnd);
        collisionAdapter.endBlock();

        DRW_Block_Record earlierRecord;
        earlierRecord.name = earlierBlock.name;
        earlierRecord.handle = earlierBlock.parentHandle;
        collisionAdapter.addBlockRecord(earlierRecord);
        DRW_Block_Record laterRecord;
        laterRecord.name = laterBlock.name;
        laterRecord.handle = laterBlock.parentHandle;
        collisionAdapter.addBlockRecord(laterRecord);

        const auto collisionPath = std::filesystem::temp_directory_path()
            / ("libdxfrw-proxy-prior-block-collision-"
               + std::to_string(std::chrono::steady_clock::now()
                                    .time_since_epoch().count())
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct CollisionCleanup {
            std::filesystem::path path;
            ~CollisionCleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } collisionCleanup{collisionPath};
        const std::string collisionSentinel =
            "PROXY_PRIOR_BLOCK_COLLISION_DESTINATION\n";
        {
            std::ofstream existing(collisionPath, std::ios::binary);
            existing << collisionSentinel;
            if (!existing)
                return fail("could not create prior-block collision sentinel");
        }
        std::ostringstream collisionDiagnostics;
        bool collisionExported = false;
        {
            CerrRedirect redirect(collisionDiagnostics);
            collisionExported = collisionAdapter.fileExport(
                collisionPath.string(), DRW::AC1024, binary,
                &collisionData, false, true);
        }
        if (collisionExported
            || collisionDiagnostics.str().find(
                   "proxy entity object-ID graph has a missing")
                == std::string::npos)
            return fail("proxy reference escaped an earlier BLOCK identity collision");
        {
            std::ifstream previous(collisionPath, std::ios::binary);
            if (std::string{std::istreambuf_iterator<char>(previous), {}}
                != collisionSentinel)
                return fail("prior-block identity collision changed the destination");
        }
    }
    return true;
}

bool lightAdapterTransport() {
    class DirectLightWriter final : public dx_iface {
    public:
        DRW_Light light;
        void writeEntities() override {
            (void)dxfW->writeLight(&light);
        }
    };

    for (const bool binary : {false, true}) {
        dx_data data;
        dx_iface adapter;
        adapter.cData = &data;
        adapter.currentBlock = data.mBlock;
        DRW_Light source;
        source.m_classVersion = 2u;
        source.m_name = "LOCAL_LIGHT";
        source.m_type = 2u;
        source.m_status = true;
        source.m_color = 7u;
        source.m_plotGlyph = true;
        source.m_intensity = 2.5;
        source.m_position = DRW_Coord{1.0, 2.0, 3.0};
        source.m_target = DRW_Coord{4.0, 5.0, 6.0};
        source.m_attenuationType = 1u;
        source.m_useAttenuationLimits = true;
        source.m_attenuationStartLimit = 0.25;
        source.m_attenuationEndLimit = 12.5;
        source.m_hotspotAngle = 0.3;
        source.m_falloffAngle = 0.8;
        source.m_castShadows = true;
        source.m_shadowType = 1u;
        source.m_shadowMapSize = 256u;
        source.m_shadowMapSoftness = 4u;
        adapter.addLight(source);
        if (data.mBlock == nullptr || data.mBlock->ent.size() != 1u
            || data.typedEntityCaptureFailed)
            return fail("LIGHT callback was not retained");

        const auto path = std::filesystem::temp_directory_path()
            / ("libdxfrw-light-adapter-"
               + std::to_string(std::chrono::steady_clock::now()
                                    .time_since_epoch().count())
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        if (std::filesystem::exists(path))
            return fail("LIGHT adapter output path unexpectedly exists");
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{path};
        const std::string sentinel = "LIGHT_ADAPTER_DESTINATION\n";
        {
            std::ofstream existing(path, std::ios::binary);
            existing << sentinel;
            if (!existing)
                return fail("could not create LIGHT destination sentinel");
        }
        if (adapter.fileExport(path.string(), DRW::AC1018, binary,
                               &data, false, false))
            return fail("LIGHT was emitted below its writer target floor");
        {
            std::ifstream previous(path, std::ios::binary);
            const std::string bytes{std::istreambuf_iterator<char>(previous), {}};
            if (bytes != sentinel)
                return fail("unsupported LIGHT target changed the destination");
        }
        auto* retained = dynamic_cast<DRW_Light*>(data.mBlock->ent.front());
        if (retained == nullptr)
            return fail("retained LIGHT had the wrong runtime type");
        retained->m_colorRgb = 0x123456;
        retained->m_colorDwgMetadataPresent = true;
        if (adapter.fileExport(path.string(), DRW::AC1021, binary,
                               &data, false, false))
            return fail("LIGHT with unqualified DWG color metadata was emitted");
        {
            std::ifstream previous(path, std::ios::binary);
            const std::string bytes{std::istreambuf_iterator<char>(previous), {}};
            if (bytes != sentinel)
                return fail("unqualified LIGHT color changed the destination");
        }
        retained->m_colorRgb = -1;
        retained->m_colorDwgMetadataPresent = false;
        retained->m_hasPhotometricData = true;
        if (adapter.fileExport(path.string(), DRW::AC1021, binary,
                               &data, false, false))
            return fail("LIGHT with unrepresented photometric data was emitted");
        {
            std::ifstream previous(path, std::ios::binary);
            const std::string bytes{std::istreambuf_iterator<char>(previous), {}};
            if (bytes != sentinel)
                return fail("unrepresented LIGHT fields changed the destination");
        }
        retained->m_hasPhotometricData = false;
        if (!adapter.fileExport(path.string(), DRW::AC1021, binary,
                                &data, false, false))
            return fail("LIGHT corrected-target retry failed");

        dx_data readback;
        dx_iface reader;
        if (!reader.fileImport(path.string(), &readback, false))
            return fail("LIGHT output did not read back");
        if (readback.mBlock == nullptr)
            return fail("LIGHT readback did not create model space");
        if (readback.mBlock->ent.size() != 1u) {
            return fail("LIGHT readback entity count was "
                        + std::to_string(readback.mBlock->ent.size()));
        }
        const auto* actual = dynamic_cast<const DRW_Light*>(
            readback.mBlock->ent.front());
        if (actual == nullptr || actual->eType != DRW::LIGHT
            || actual->m_classVersion != 2u
            || actual->m_name != "LOCAL_LIGHT" || actual->m_type != 2u
            || !actual->m_status || actual->m_color != 7u
            || !actual->m_plotGlyph || actual->m_intensity != 2.5
            || actual->m_position.x != 1.0 || actual->m_position.z != 3.0
            || actual->m_target.y != 5.0 || actual->m_target.z != 6.0
            || actual->m_attenuationType != 1u
            || !actual->m_useAttenuationLimits
            || actual->m_attenuationStartLimit != 0.25
            || actual->m_attenuationEndLimit != 12.5
            || actual->m_hotspotAngle != 0.3
            || actual->m_falloffAngle != 0.8
            || !actual->m_castShadows || actual->m_shadowType != 1u
            || actual->m_shadowMapSize != 256u
            || actual->m_shadowMapSoftness != 4u)
            return fail("LIGHT modeled fields changed on readback");
        if (!binary) {
            std::ifstream input(path, std::ios::binary);
            std::string bytes{std::istreambuf_iterator<char>(input), {}};
            const std::size_t lightStart = bytes.find("AcDbLight");
            const std::size_t colorIndex = lightStart == std::string::npos
                ? std::string::npos : bytes.find("\n 63\n", lightStart);
            if (colorIndex == std::string::npos)
                return fail("generated LIGHT did not contain the bounded color field");
            bytes.replace(colorIndex + 1u, 3u, "421");
            {
                std::ofstream output(path, std::ios::binary | std::ios::trunc);
                output.write(bytes.data(),
                             static_cast<std::streamsize>(bytes.size()));
                if (!output)
                    return fail("could not create LIGHT true-color control");
            }
            dx_data colorData;
            dx_iface colorReader;
            if (!colorReader.fileImport(path.string(), &colorData, false)
                || colorData.mBlock == nullptr || colorData.mBlock->ent.size() != 1u)
                return fail("LIGHT true-color input did not import");
            const auto* colorLight = dynamic_cast<const DRW_Light*>(
                colorData.mBlock->ent.front());
            if (colorLight == nullptr || colorLight->m_colorRgb != 7)
                return fail("LIGHT true-color input changed value");
        }

        DirectLightWriter directWriter;
        dx_data directData;
        directWriter.light = source;
        const auto refuseDirectWrite = [&](const char* field) {
            {
                std::ofstream previous(path, std::ios::binary | std::ios::trunc);
                previous << sentinel;
                if (!previous)
                    return fail(std::string("could not reset LIGHT direct-writer ")
                                + field + " sentinel");
            }
            if (directWriter.fileExport(path.string(), DRW::AC1021, binary,
                                        &directData, false, false))
                return fail(std::string("direct LIGHT writer emitted unqualified ")
                            + field);
            std::ifstream previous(path, std::ios::binary);
            const std::string bytes{
                std::istreambuf_iterator<char>(previous), {}};
            if (bytes != sentinel)
                return fail(std::string("direct LIGHT writer changed destination for ")
                            + field);
            return true;
        };
        directWriter.light.m_color = 0xC2FFFFFFu;
        if (!refuseDirectWrite("packed DWG CMC color"))
            return false;
        directWriter.light = source;
        directWriter.light.m_colorDwgMetadataPresent = true;
        if (!refuseDirectWrite("DWG CMC metadata"))
            return false;
        directWriter.light = source;
        directWriter.light.m_hasPhotometricData = true;
        if (!refuseDirectWrite("photometric payload"))
            return false;
        directWriter.light = source;
        if (!directWriter.fileExport(path.string(), DRW::AC1021, binary,
                                     &directData, false, false))
            return fail("direct LIGHT writer corrected retry failed");
        dx_data directReadback;
        dx_iface directReader;
        if (!directReader.fileImport(path.string(), &directReadback, false)
            || directReadback.mBlock == nullptr
            || directReadback.mBlock->ent.size() != 1u) {
            return fail("direct LIGHT writer output did not read back");
        }
        const auto* directActual = dynamic_cast<const DRW_Light*>(
            directReadback.mBlock->ent.front());
        if (directActual == nullptr || directActual->m_color != source.m_color
            || directActual->m_name != source.m_name)
            return fail("direct LIGHT writer corrected output changed fields");

        dx_data blockData;
        DRW_Block_Record blockRecord;
        blockRecord.handle = 0xA601u;
        blockRecord.name = "LIGHT_BLOCK_CONTROL";
        blockData.blockRecords.push_back(blockRecord);
        auto* namedBlock = new dx_ifaceBlock();
        namedBlock->name = blockRecord.name;
        namedBlock->parentHandle = blockRecord.handle;
        auto* blockLight = new DRW_Light(source);
        blockLight->handle = 0xA603u;
        blockLight->parentHandle = blockRecord.handle;
        namedBlock->ent.push_back(blockLight);
        blockData.blocks.push_back(namedBlock);
        dx_iface blockWriter;
        if (!blockWriter.fileExport(path.string(), DRW::AC1021, binary,
                                    &blockData, false, false))
            return fail("named-BLOCK LIGHT export failed");
        dx_data blockReadback;
        dx_iface blockReader;
        if (!blockReader.fileImport(path.string(), &blockReadback, false)
            || blockReadback.typedEntityCaptureFailed)
            return fail("named-BLOCK LIGHT delivery failed");
        const auto blockIt = std::find_if(
            blockReadback.blocks.begin(), blockReadback.blocks.end(),
            [](const dx_ifaceBlock* value) {
                return value != nullptr
                    && value->name == "LIGHT_BLOCK_CONTROL";
            });
        if (blockIt == blockReadback.blocks.end()
            || (*blockIt)->ent.size() != 1u)
            return fail("named-BLOCK LIGHT was not retained");
        const auto* blockReadbackLight = dynamic_cast<const DRW_Light*>(
            (*blockIt)->ent.front());
        if (blockReadbackLight == nullptr
            || blockReadbackLight->m_name != "LOCAL_LIGHT"
            || blockReadbackLight->m_position.y != 2.0)
            return fail("named-BLOCK LIGHT fields changed on readback");
    }
    return true;
}

bool cameraViewReferenceClosure() {
    class DerivedCamera final : public DRW_Camera {};

    for (const bool binary : {false, true}) {
        dx_data data;
        constexpr std::uint32_t sourceViewHandle = 0xA701u;
        auto* camera = new DRW_Camera();
        camera->m_viewHandle = sourceViewHandle;
        data.mBlock->ent.push_back(camera);

        const auto path = std::filesystem::temp_directory_path()
            / ("libdxfrw-camera-view-"
               + std::to_string(std::chrono::steady_clock::now()
                                    .time_since_epoch().count())
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        if (std::filesystem::exists(path))
            return fail("CAMERA output path unexpectedly exists");
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{path};
        constexpr const char* sentinel = "CAMERA_VIEW_DESTINATION\n";
        dx_iface writer;
        const auto preserveSentinel = [&]() {
            std::ofstream previous(path, std::ios::binary | std::ios::trunc);
            previous << sentinel;
            return static_cast<bool>(previous);
        };
        const auto destinationIsPreserved = [&]() {
            std::ifstream previous(path, std::ios::binary);
            const std::string bytes{
                std::istreambuf_iterator<char>(previous), {}};
            return bytes == sentinel;
        };

        if (!preserveSentinel())
            return fail("could not create CAMERA output sentinel");
        if (writer.fileExport(path.string(), DRW::AC1021, binary,
                              &data, false, false))
            return fail("CAMERA with a missing VIEW target was emitted");
        if (!destinationIsPreserved())
            return fail("missing CAMERA VIEW target changed the destination");

        DRW_Layer wrongTarget;
        wrongTarget.handle = sourceViewHandle;
        wrongTarget.name = "CAMERA_WRONG_KIND";
        data.layers.push_back(wrongTarget);
        if (!preserveSentinel())
            return fail("could not reset CAMERA wrong-kind sentinel");
        if (writer.fileExport(path.string(), DRW::AC1021, binary,
                              &data, false, false))
            return fail("CAMERA reference to a non-VIEW table row was emitted");
        if (!destinationIsPreserved())
            return fail("wrong-kind CAMERA VIEW target changed the destination");

        data.layers.clear();
        DRW_View unrelatedView;
        unrelatedView.handle = 0xA702u;
        unrelatedView.name = "CAMERA_UNRELATED_VIEW";
        data.views.push_back(unrelatedView);
        if (!preserveSentinel())
            return fail("could not reset CAMERA missing-target sentinel");
        if (writer.fileExport(path.string(), DRW::AC1021, binary,
                              &data, false, false))
            return fail("CAMERA with an unrelated emitted VIEW was accepted");
        if (!destinationIsPreserved())
            return fail("late missing CAMERA VIEW target published a prefix");

        DRW_View view;
        view.handle = sourceViewHandle;
        view.name = "CAMERA_TARGET_VIEW";
        data.views.push_back(view);

        const auto refuseMalformedCamera = [&](const char* reason) {
            if (!preserveSentinel())
                return fail(std::string("could not reset CAMERA ")
                            + reason + " sentinel");
            if (writer.fileExport(path.string(), DRW::AC1021, binary,
                                  &data, false, false))
                return fail(std::string("CAMERA with ") + reason
                            + " was emitted");
            if (!destinationIsPreserved())
                return fail(std::string("CAMERA ") + reason
                            + " changed the destination");
            return true;
        };
        camera->eType = DRW::POINT;
        if (!refuseMalformedCamera("a mismatched public entity tag"))
            return false;
        camera->eType = DRW::CAMERA;

        auto* derivedCamera = new DerivedCamera();
        derivedCamera->m_viewHandle = sourceViewHandle;
        data.mBlock->ent.front() = derivedCamera;
        delete camera;
        if (!refuseMalformedCamera("a derived runtime type"))
            return false;

        camera = new DRW_Camera();
        camera->m_viewHandle = sourceViewHandle;
        data.mBlock->ent.front() = camera;
        delete derivedCamera;
        if (!writer.fileExport(path.string(), DRW::AC1021, binary,
                               &data, false, false))
            return fail("CAMERA VIEW target corrected retry failed");

        dx_data readback;
        dx_iface reader;
        if (!reader.fileImport(path.string(), &readback, false)
            || readback.mBlock == nullptr
            || readback.mBlock->ent.size() != 1u)
            return fail("CAMERA with a VIEW target did not read back");
        const auto* actualCamera = dynamic_cast<const DRW_Camera*>(
            readback.mBlock->ent.front());
        const auto actualView = std::find_if(
            readback.views.begin(), readback.views.end(),
            [](const DRW_View& candidate) {
                return candidate.name == "CAMERA_TARGET_VIEW";
            });
        if (actualCamera == nullptr || actualView == readback.views.end()
            || actualView->handle == 0u
            || actualCamera->m_viewHandle != actualView->handle)
            return fail("CAMERA code-340 handle did not remap to the emitted VIEW");
    }
    return true;
}

bool evaluationGraphCaptureLimitsFailClosed(bool binary) {
    dx_data data;
    dx_iface iface;
    iface.cData = &data;

    DRW_EvaluationGraph graph;
    graph.handle = 0xE601u;
    graph.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
    graph.name = "evaluation";
    DRW_EvaluationGraphNode node;
    node.m_index = 1;
    node.m_flags = 32;
    node.m_nextNodeIndex = 2;
    node.m_expressionHandle = 0xE602u;
    node.m_data1 = -1;
    node.m_data2 = 11;
    node.m_data3 = 12;
    node.m_data4 = 13;
    graph.m_nodes.push_back(node);
    DRW_EvaluationGraphNode secondNode;
    secondNode.m_index = 9;
    secondNode.m_flags = 64;
    secondNode.m_nextNodeIndex = 10;
    secondNode.m_expressionHandle = 0xE607u;
    secondNode.m_data1 = 21;
    secondNode.m_data2 = 22;
    secondNode.m_data3 = 23;
    secondNode.m_data4 = 24;
    graph.m_nodes.push_back(secondNode);
    DRW_EvaluationGraphEdge edge;
    edge.m_value92 = 3;
    edge.m_value93 = 5;
    edge.m_value94 = 4;
    edge.m_value91a = 1;
    edge.m_value91b = 9;
    edge.m_value92a = 31;
    edge.m_value92b = 32;
    edge.m_value92c = 33;
    edge.m_value92d = 34;
    edge.m_value92e = 35;
    graph.m_edges.push_back(edge);
    DRW_EvaluationGraphEdge secondEdge;
    secondEdge.m_value92 = 6;
    secondEdge.m_value93 = 7;
    secondEdge.m_value94 = 8;
    secondEdge.m_value91a = 9;
    secondEdge.m_value91b = 1;
    secondEdge.m_value92a = 41;
    secondEdge.m_value92b = 42;
    secondEdge.m_value92c = 43;
    secondEdge.m_value92d = 44;
    secondEdge.m_value92e = 45;
    graph.m_edges.push_back(secondEdge);
    iface.addEvaluationGraph(graph);
    if (data.evaluationGraphCaptureFailed
        || data.evaluationGraphs.size() != 1u
        || data.evaluationGraphs.front().handle != graph.handle
        || data.evaluationGraphs.front().m_nodes.size() != 2u
        || data.evaluationGraphs.front().m_edges.size() != 2u
        || data.evaluationGraphRetainedBytes
               < sizeof(DRW_EvaluationGraph)) {
        return fail("EvaluationGraph callback was not bounded and retained");
    }

    auto* expression = new DRW_Line();
    expression->handle = 0xE602u;
    data.mBlock->ent.push_back(expression);
    auto* secondExpression = new DRW_Line();
    secondExpression->handle = 0xE607u;
    data.mBlock->ent.push_back(secondExpression);
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::string encoding = binary ? "binary" : "ascii";
    const std::filesystem::path output =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-evaluation-graph-limit-" + encoding + "-"
           + std::to_string(nonce) + ".dxf");
    if (std::filesystem::exists(output))
        return fail("EvaluationGraph control output path unexpectedly exists");
    if (!iface.fileExport(output.string(), DRW::AC1027, binary, &data, false))
        return fail("valid rooted EvaluationGraph control did not export");
    dx_data readback;
    dx_iface rereader;
    std::vector<std::pair<std::string, std::string>> objectRecordOrder;
    const bool imported = rereader.fileImport(output.string(), &readback, binary);
    const auto importedGraph = std::find_if(
        readback.evaluationGraphs.begin(), readback.evaluationGraphs.end(),
        [](const DRW_EvaluationGraph& candidate) {
            return candidate.handle != 0;
        });
    std::vector<std::pair<int, std::string>> graphWireGroups;
    const std::vector<std::pair<int, std::string>> expectedGraphWireGroups = {
        {96, "0"}, {97, "0"}, {91, "1"}, {93, "32"}, {95, "2"},
        {360, importedGraph == readback.evaluationGraphs.end()
                    || importedGraph->m_nodes.size() < 2u ? std::string{}
            : std::to_string(importedGraph->m_nodes.front().m_expressionHandle)},
        {92, "-1"}, {92, "11"}, {92, "12"}, {92, "13"},
        {91, "9"}, {93, "64"}, {95, "10"},
        {360, importedGraph == readback.evaluationGraphs.end()
                    || importedGraph->m_nodes.size() < 2u ? std::string{}
            : std::to_string(importedGraph->m_nodes[1].m_expressionHandle)},
        {92, "21"}, {92, "22"}, {92, "23"}, {92, "24"},
        {92, "3"}, {93, "5"}, {94, "4"}, {91, "1"}, {91, "9"},
        {92, "31"}, {92, "32"}, {92, "33"}, {92, "34"}, {92, "35"},
        {92, "6"}, {93, "7"}, {94, "8"}, {91, "9"}, {91, "1"},
        {92, "41"}, {92, "42"}, {92, "43"}, {92, "44"}, {92, "45"}};
    if (!readDxfEvaluationGraphWireGroups(
            output, binary, graphWireGroups)
        || graphWireGroups != expectedGraphWireGroups) {
        std::ostringstream actual;
        for (const auto& group : graphWireGroups)
            actual << ' ' << group.first << ':' << group.second;
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("EvaluationGraph emitted group sequence differs from the "
                    "corroborated wire-field map; actual:" + actual.str());
    }
    std::size_t expressionMatches = 0;
    if (readback.mBlock != nullptr
        && importedGraph != readback.evaluationGraphs.end()
        && !importedGraph->m_nodes.empty()) {
        for (const DRW_Entity* entity : readback.mBlock->ent) {
            if (entity != nullptr && entity->eType == DRW::LINE
                && std::any_of(importedGraph->m_nodes.begin(),
                    importedGraph->m_nodes.end(),
                    [entity](const DRW_EvaluationGraphNode& candidate) {
                        return entity->handle == candidate.m_expressionHandle;
                    })) {
                ++expressionMatches;
            }
        }
    }
    const bool orderRead = readDxfObjectsRecordOrder(
        output, binary, objectRecordOrder);
    std::unordered_set<std::string> objectHandles;
    bool uniqueObjectHandles = orderRead;
    for (const auto& record : objectRecordOrder) {
        uniqueObjectHandles = uniqueObjectHandles
            && !record.second.empty()
            && objectHandles.insert(record.second).second;
    }
    const std::string nodHandle = readback.hasNamedObjectDictionary
        ? std::to_string(readback.namedObjectDictionary.handle) : std::string{};
    const auto graphRecord = importedGraph == readback.evaluationGraphs.end()
        ? objectRecordOrder.end()
        : std::find(objectRecordOrder.begin(), objectRecordOrder.end(),
              std::make_pair(std::string("ACAD_EVALUATION_GRAPH"),
                             std::to_string(importedGraph->handle)));
    const bool graphOwnerOrder = imported && orderRead
        && uniqueObjectHandles && !objectRecordOrder.empty()
        && objectRecordOrder.front().first == "DICTIONARY"
        && objectRecordOrder.front().second == nodHandle
        && readback.hasNamedObjectDictionary
        && readback.namedObjectDictionary.parentHandle == 0u
        && importedGraph != readback.evaluationGraphs.end()
        && readback.evaluationGraphs.size() == 1u
        && importedGraph->parentHandle
            == readback.namedObjectDictionary.handle
        && importedGraph->m_nodes.size() == 2u
        && importedGraph->m_edges.size() == 2u
        && expressionMatches == 2u
        && graphRecord != objectRecordOrder.end()
        && graphRecord > objectRecordOrder.begin();
    std::error_code ignored;
    std::filesystem::remove(output, ignored);
    if (!graphOwnerOrder)
        return fail("EvaluationGraph output closure failed: imported="
            + std::to_string(imported) + " orderRead="
            + std::to_string(orderRead) + " uniqueHandles="
            + std::to_string(uniqueObjectHandles) + " nodPresent="
            + std::to_string(readback.hasNamedObjectDictionary)
            + " nodHandle=" + nodHandle + " nodOwner="
            + std::to_string(readback.namedObjectDictionary.parentHandle)
            + " graphCount=" + std::to_string(readback.evaluationGraphs.size())
            + " graphHandle=" + std::to_string(importedGraph == readback.evaluationGraphs.end()
                ? 0u : importedGraph->handle)
            + " graphOwner=" + std::to_string(importedGraph == readback.evaluationGraphs.end()
                ? 0u : importedGraph->parentHandle)
            + " graphRecord=" + std::to_string(graphRecord != objectRecordOrder.end())
            + " expressionMatches=" + std::to_string(expressionMatches));

    const std::filesystem::path wrongOwnerOutput =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-evaluation-graph-wrong-owner-" + encoding + "-"
           + std::to_string(nonce) + ".dxf");
    const std::string wrongOwnerSentinel =
        "dangling EvaluationGraph owner must preserve destination\n";
    { std::ofstream previous(wrongOwnerOutput); previous << wrongOwnerSentinel; }
    const std::uint32_t validGraphOwner =
        readback.evaluationGraphs.front().parentHandle;
    readback.evaluationGraphs.front().parentHandle = 0xDEADu;
    dx_iface wrongOwnerWriter;
    const bool wrongOwnerExported = wrongOwnerWriter.fileExport(
        wrongOwnerOutput.string(), DRW::AC1027, binary, &readback, false, true);
    readback.evaluationGraphs.front().parentHandle = validGraphOwner;
    std::ifstream wrongOwnerInput(wrongOwnerOutput, std::ios::binary);
    const std::string wrongOwnerPreserved{
        std::istreambuf_iterator<char>(wrongOwnerInput),
        std::istreambuf_iterator<char>()};
    std::filesystem::remove(wrongOwnerOutput, ignored);
    if (wrongOwnerExported
        || wrongOwnerWriter.extensionGraphFailureDetail()
            != "EvaluationGraph owner is unresolved or not representable"
        || wrongOwnerPreserved != wrongOwnerSentinel)
        return fail("dangling EvaluationGraph owner was not refused atomically");

    const std::filesystem::path unresolvedExpressionOutput =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-evaluation-graph-unresolved-expression-" + encoding
           + "-" + std::to_string(nonce) + ".dxf");
    const std::string unresolvedExpressionSentinel =
        "dangling EvaluationGraph expression must preserve destination\n";
    { std::ofstream previous(unresolvedExpressionOutput);
      previous << unresolvedExpressionSentinel; }
    const std::uint32_t validExpressionHandle =
        readback.evaluationGraphs.front().m_nodes.front().m_expressionHandle;
    readback.evaluationGraphs.front().m_nodes.front().m_expressionHandle =
        0xDEADu;
    dx_iface unresolvedExpressionWriter;
    const bool unresolvedExpressionExported =
        unresolvedExpressionWriter.fileExport(
            unresolvedExpressionOutput.string(), DRW::AC1027, binary,
            &readback, false, true);
    readback.evaluationGraphs.front().m_nodes.front().m_expressionHandle =
        validExpressionHandle;
    std::ifstream unresolvedExpressionInput(unresolvedExpressionOutput,
                                             std::ios::binary);
    const std::string unresolvedExpressionPreserved{
        std::istreambuf_iterator<char>(unresolvedExpressionInput),
        std::istreambuf_iterator<char>()};
    std::filesystem::remove(unresolvedExpressionOutput, ignored);
    if (unresolvedExpressionExported
        || unresolvedExpressionWriter.extensionGraphFailureDetail()
            != "EvaluationGraph expression target is unresolved or not representable"
        || unresolvedExpressionPreserved != unresolvedExpressionSentinel)
        return fail("dangling EvaluationGraph expression was not refused atomically");

    data.evaluationGraphRetainedBytes = DRW::kMaxDxfBinaryPayloadBytes;
    DRW_EvaluationGraph rejected;
    rejected.handle = 0xE603u;
    iface.addEvaluationGraph(rejected);
    if (!data.evaluationGraphCaptureFailed
        || data.evaluationGraphs.size() != 1u) {
        return fail("over-budget EvaluationGraph callback was not rejected");
    }

    if (std::filesystem::exists(output))
        return fail("EvaluationGraph guard output path unexpectedly exists");
    if (iface.fileExport(output.string(), DRW::AC1027, false, &data, true))
        return fail("export unexpectedly passed after EvaluationGraph rejection");
    if (std::filesystem::exists(output)) {
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("rejected EvaluationGraph export published a DXF");
    }
    return true;
}

bool fileExtensionAsciiCaseAndNonAsciiSafety() {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::filesystem::path directory =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-file-extension-case-" + std::to_string(nonce));
    std::filesystem::create_directories(directory);

    const std::filesystem::path uppercaseDxf = directory / "input.DXF";
    {
        std::ofstream output(uppercaseDxf, std::ios::binary);
        if (!output)
            return fail("could not create uppercase-extension DXF control");
        output << "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n"
               << "0\nENDSEC\n0\nSECTION\n2\nENTITIES\n"
               << "0\nENDSEC\n0\nEOF\n";
    }
    dx_data uppercaseData;
    dx_iface uppercaseReader;
    if (!uppercaseReader.fileImport(uppercaseDxf.string(), &uppercaseData,
                                    false)
        || uppercaseData.sourceFormat != dx_source_format::DXF
        || !uppercaseData.dxfReadOutcome.attempted)
        return fail("ASCII uppercase DXF extension was not recognized");

    const std::string nonAsciiSuffixPath =
        (directory / "input").string() + ".\xC4\xB1";
    dx_data unsupportedData;
    dx_iface unsupportedReader;
    if (unsupportedReader.fileImport(nonAsciiSuffixPath, &unsupportedData,
                                     false)
        || unsupportedData.sourceFormat != dx_source_format::Unknown
        || unsupportedData.dxfReadOutcome.attempted
        || unsupportedData.dwgReadOutcome.attempted)
        return fail("non-ASCII file suffix was not safely rejected as unknown");

    std::error_code ignored;
    std::filesystem::remove(uppercaseDxf, ignored);
    std::filesystem::remove(directory, ignored);
    return true;
}

bool writeBinaryDxfControl(const std::string& path,
                           const std::string& asciiDrawing,
                           const std::string& version = "AC1027");

bool generateRootMLeaderStyleControl(const std::filesystem::path& path,
                                     bool binary, bool includeTargets = true,
                                     int wrongReferenceKind = 0,
                                     bool includeMLeader = false,
                                     bool includeSecondStyle = false,
                                     double standardTextHeight = 0.0,
                                     double standardLandingGap = 0.0,
                                     bool includeDoubleScalars = false,
                                     int standardLeaderLineWeight = 0,
                                     bool includeLeaderColorExtension = false,
                                     bool includeTextColorField = false,
                                     bool includeTextColorExtension = false,
                                     bool includeBlockColorField = false,
                                     bool includeBlockColorExtension = false,
                                     bool includeAlternateLineType = false,
                                     bool includeAlternateTextStyle = false,
                                     bool includeAlternateBlockRecord = false,
                                     std::int32_t rawLeaderColor = 0,
                                     std::int32_t rawTextColor = 0,
                                     std::int32_t rawBlockColor = 0,
                                     bool includeMLeaderBlockContext = false);

bool readDxfObjectsRecordOrder(
    const std::filesystem::path& path, bool binary,
    std::vector<std::pair<std::string, std::string>>& records);

bool replaceModelDocFirst(std::string& text, const std::string& before,
                          const std::string& after) {
    const std::size_t offset = text.find(before);
    if (offset == std::string::npos)
        return false;
    text.replace(offset, before.size(), after);
    return true;
}

std::string reorderModelDocStylesBeforeDictionaries(
        const std::string& drawing) {
    std::string reordered = drawing;
    const std::size_t childDictionary =
        reordered.find("0\nDICTIONARY\n5\n10A\n");
    const std::size_t styleStart =
        reordered.find("0\nDETAILVIEWSTYLE\n5\n105\n");
    const std::size_t styleEnd = reordered.find(
        "0\nENDSEC\n0\nSECTION\n2\nENTITIES\n", styleStart);
    if (childDictionary == std::string::npos
        || styleStart == std::string::npos
        || styleEnd == std::string::npos
        || childDictionary >= styleStart)
        return std::string();
    const std::string styleRecords =
        reordered.substr(styleStart, styleEnd - styleStart);
    reordered.erase(styleStart, styleEnd - styleStart);
    reordered.insert(childDictionary, styleRecords);
    return reordered;
}

bool modelDocViewStyleNameGraphMatches(
        const dx_data& result, const std::string& detailPrimary,
        const std::string& detailSecondary,
        const std::string& sectionStandard) {
    if (result.detailViewStyles.size() != 2u
        || result.sectionViewStyles.size() != 1u
        || result.detailViewStyles.front().handle != 0x105u
        || result.detailViewStyles.back().handle != 0x107u)
        return false;
    const auto findName = [](const auto& styles, std::uint32_t handle) {
        const auto found = std::find_if(styles.begin(), styles.end(),
            [handle](const auto& style) {
                return style.handle == handle;
            });
        return found == styles.end() ? std::string() : found->name;
    };
    return findName(result.detailViewStyles, 0x105u) == detailPrimary
        && findName(result.detailViewStyles, 0x107u) == detailSecondary
        && findName(result.sectionViewStyles, 0x106u) == sectionStandard;
}

bool runModelDocViewStyleNameGraphControl(
        const std::filesystem::path& directory, bool binary,
        const std::string& profile, const std::string& source,
        const std::string& detailPrimary,
        const std::string& detailSecondary,
        const std::string& sectionStandard, bool roundTrip) {
    const std::string suffix = profile
        + (binary ? "-binary.dxf" : "-ascii.dxf");
    const std::filesystem::path controlPath = directory
        / ("name-graph-" + suffix);
    const std::filesystem::path controlOutput = directory
        / ("name-graph-output-" + suffix);
    bool written = false;
    if (binary) {
        written = writeBinaryDxfControl(controlPath.string(), source);
    } else {
        std::ofstream controlFile(controlPath, std::ios::binary);
        written = controlFile && static_cast<bool>(controlFile << source);
    }
    bool matched = false;
    if (written) {
        dx_data controlData;
        dx_iface controlIface;
        matched = controlIface.fileImport(
                      controlPath.string(), &controlData, false)
            && modelDocViewStyleNameGraphMatches(
                controlData, detailPrimary, detailSecondary, sectionStandard);
        if (matched && roundTrip) {
            matched = controlIface.fileExport(
                controlOutput.string(), DRW::AC1027, binary,
                &controlData, true);
            if (matched) {
                dx_data controlReadback;
                dx_iface controlReadbackIface;
                matched = controlReadbackIface.fileImport(
                              controlOutput.string(), &controlReadback, false)
                    && modelDocViewStyleNameGraphMatches(
                        controlReadback, detailPrimary, detailSecondary,
                        sectionStandard);
            }
        }
    }
    std::error_code ignored;
    std::filesystem::remove(controlPath, ignored);
    std::filesystem::remove(controlOutput, ignored);
    return matched;
}

template <typename ReplaceFirst, typename InsertExpectedGroup,
          typename NormalizeHandle, typename RawStyleCollectionMatches,
          typename ApplyExpectedHatchAngles,
          typename InsertExpectedViewStyleHeaderGroup>
struct ModelDocViewStyleControlContext {
    const std::filesystem::path& directory;
    const std::string& drawing;
    bool binary;
    const std::filesystem::path& inputPath;
    const std::filesystem::path& outputPath;
    ReplaceFirst& replaceFirst;
    InsertExpectedGroup& insertExpectedGroup;
    NormalizeHandle& normalizeHandle;
    RawStyleCollectionMatches& rawStyleCollectionMatches;
    ApplyExpectedHatchAngles& applyExpectedHatchAngles;
    InsertExpectedViewStyleHeaderGroup& insertExpectedViewStyleHeaderGroup;
};

template <typename ReplaceFirst, typename InsertExpectedGroup,
          typename NormalizeHandle, typename RawStyleCollectionMatches,
          typename ApplyExpectedHatchAngles,
          typename InsertExpectedViewStyleHeaderGroup>
ModelDocViewStyleControlContext<ReplaceFirst, InsertExpectedGroup,
    NormalizeHandle, RawStyleCollectionMatches, ApplyExpectedHatchAngles,
    InsertExpectedViewStyleHeaderGroup>
makeModelDocViewStyleControlContext(
        const std::filesystem::path& directory, const std::string& drawing,
        bool binary, const std::filesystem::path& inputPath,
        const std::filesystem::path& outputPath, ReplaceFirst& replaceFirst,
        InsertExpectedGroup& insertExpectedGroup,
        NormalizeHandle& normalizeHandle,
        RawStyleCollectionMatches& rawStyleCollectionMatches,
        ApplyExpectedHatchAngles& applyExpectedHatchAngles,
        InsertExpectedViewStyleHeaderGroup& insertExpectedViewStyleHeaderGroup) {
    return {directory, drawing, binary, inputPath, outputPath, replaceFirst,
            insertExpectedGroup, normalizeHandle, rawStyleCollectionMatches,
            applyExpectedHatchAngles, insertExpectedViewStyleHeaderGroup};
}

template <typename Context>
bool modelDocViewStyleSparseHandleControls(Context& context) {
    const auto& directory = context.directory;
    const auto& drawing = context.drawing;
    const bool binary = context.binary;
    const auto& path = context.inputPath;
    const auto& output = context.outputPath;
    const auto& insertExpectedGroup = context.insertExpectedGroup;
    const auto& normalizeHandle = context.normalizeHandle;
    const auto& rawStyleCollectionMatches = context.rawStyleCollectionMatches;
        std::string sparseHandleDrawing = drawing;
        if (!replaceModelDocFirst(sparseHandleDrawing,
                "71\n1\n340\n202\n340\n203\n62\n11\n62\n12\n",
                "71\n1\n62\n11\n62\n12\n")) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("could not create the missing group-1 style-handle control");
        }
        const std::filesystem::path sparseHandlePath = directory
            / (binary ? "missing-style-handles-binary.dxf"
                      : "missing-style-handles-ascii.dxf");
        const std::filesystem::path sparseHandleOutput = directory
            / (binary ? "inserted-style-handles-binary.dxf"
                      : "inserted-style-handles-ascii.dxf");
        bool sparseHandleWritten = false;
        if (binary) {
            sparseHandleWritten = writeBinaryDxfControl(
                sparseHandlePath.string(), sparseHandleDrawing);
        } else {
            std::ofstream sparseHandleFile(sparseHandlePath,
                                           std::ios::binary);
            sparseHandleWritten = sparseHandleFile
                && static_cast<bool>(sparseHandleFile << sparseHandleDrawing);
        }
        dx_data sparseHandleData;
        dx_iface sparseHandleIface;
        bool sparseHandleImported = sparseHandleWritten
            && sparseHandleIface.fileImport(
                sparseHandlePath.string(), &sparseHandleData, false)
            && sparseHandleData.detailViewStyles.size() == 2u
            && sparseHandleData.detailViewStyles.front()
                .m_identifierStyleHandle == 0u
            && sparseHandleData.detailViewStyles.front()
                .m_arrowSymbolHandle == 0u
            && sparseHandleData.rawDetailViewStyles.size() == 2u;
        if (sparseHandleImported) {
            sparseHandleData.detailViewStyles.front().m_identifierStyleHandle =
                0x202u;
            sparseHandleData.detailViewStyles.front().m_arrowSymbolHandle =
                0x203u;
        }
        const DRW_RawDxfObject originalSparseDetailRaw = sparseHandleImported
            ? sparseHandleData.rawDetailViewStyles.front()
            : DRW_RawDxfObject();
        auto expectedSparseHandleDetailRaw =
            sparseHandleData.rawDetailViewStyles;
        const auto expectedSparseHandleSectionRaw =
            sparseHandleData.rawSectionViewStyles;
        sparseHandleImported = sparseHandleImported
            && sparseHandleData.hasSingleSuccessfulModelDocViewStyleImport()
            && sparseHandleData.hasClosedModelDocViewStyleResourceReferences()
            && expectedSparseHandleDetailRaw.size() == 2u
            && insertExpectedGroup(expectedSparseHandleDetailRaw.front(),
                "AcDbDetailViewStyle", 1,
                DRW_Variant(340, UTF8STRING("202")), "202")
            && insertExpectedGroup(expectedSparseHandleDetailRaw.front(),
                "AcDbDetailViewStyle", 1,
                DRW_Variant(340, UTF8STRING("203")), "203");
        dx_data sparseHandleReadback;
        dx_iface sparseHandleReadbackIface;
        const bool sparseHandleExported = sparseHandleImported
            && sparseHandleIface.fileExport(
                sparseHandleOutput.string(), DRW::AC1027, binary,
                &sparseHandleData, true)
            && sparseHandleReadbackIface.fileImport(
                sparseHandleOutput.string(), &sparseHandleReadback, false);
        std::uint32_t emittedTextStyleHandle = 0;
        std::uint32_t emittedArrowBlockHandle = 0;
        const bool sparseHandleReferencesBound =
            normalizeHandle(0x202u, emittedTextStyleHandle)
            && normalizeHandle(0x203u, emittedArrowBlockHandle);
        const bool sparseHandleReadbackMatches = sparseHandleExported
            && sparseHandleReferencesBound
            && sparseHandleReadback.detailViewStyles.size() == 2u
            && sparseHandleReadback.detailViewStyles.front()
                .m_identifierStyleHandle == emittedTextStyleHandle
            && sparseHandleReadback.detailViewStyles.front()
                .m_arrowSymbolHandle == emittedArrowBlockHandle
            && sparseHandleReadback.hasSingleSuccessfulModelDocViewStyleImport()
            && sparseHandleReadback.hasClosedModelDocViewStyleResourceReferences()
            && rawStyleCollectionMatches(expectedSparseHandleDetailRaw,
                sparseHandleReadback.rawDetailViewStyles)
            && rawStyleCollectionMatches(expectedSparseHandleSectionRaw,
                sparseHandleReadback.rawSectionViewStyles)
            && sparseHandleReadback.mBlock->ent.size() == 1u
            && dynamic_cast<const DRW_Point*>(
                sparseHandleReadback.mBlock->ent.front()) != nullptr;
        std::error_code sparseHandleCleanupError;
        std::filesystem::remove(sparseHandlePath, sparseHandleCleanupError);
        std::filesystem::remove(sparseHandleOutput, sparseHandleCleanupError);
        if (!sparseHandleReadbackMatches) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail(std::string("missing DetailViewStyle group-1 handles were not inserted and replayed in ")
                + (binary ? "Binary DXF" : "ASCII DXF"));
        }
        sparseHandleData.rawDetailViewStyles.front() =
            originalSparseDetailRaw;
        sparseHandleData.detailViewStyles.front().m_identifierStyleHandle = 0u;
        sparseHandleData.detailViewStyles.front().m_arrowSymbolHandle = 0x203u;
        auto expectedArrowOnlyDetailRaw = sparseHandleData.rawDetailViewStyles;
        const bool arrowOnlyExpected =
            sparseHandleData.hasSingleSuccessfulModelDocViewStyleImport()
            && sparseHandleData.hasClosedModelDocViewStyleResourceReferences()
            && expectedArrowOnlyDetailRaw.size() == 2u
            && insertExpectedGroup(expectedArrowOnlyDetailRaw.front(),
                "AcDbDetailViewStyle", 1,
                DRW_Variant(340, UTF8STRING("0")), "0")
            && insertExpectedGroup(expectedArrowOnlyDetailRaw.front(),
                "AcDbDetailViewStyle", 1,
                DRW_Variant(340, UTF8STRING("203")), "203");
        std::error_code removePairOutputError;
        std::filesystem::remove(sparseHandleOutput, removePairOutputError);
        dx_data arrowOnlyReadback;
        dx_iface arrowOnlyReadbackIface;
        const bool arrowOnlyExported = arrowOnlyExpected
            && sparseHandleIface.fileExport(
                sparseHandleOutput.string(), DRW::AC1027, binary,
                &sparseHandleData, true)
            && arrowOnlyReadbackIface.fileImport(
                sparseHandleOutput.string(), &arrowOnlyReadback, false);
        const bool arrowOnlyReadbackMatches = arrowOnlyExported
            && arrowOnlyReadback.detailViewStyles.size() == 2u
            && arrowOnlyReadback.detailViewStyles.front()
                .m_identifierStyleHandle == 0u
            && arrowOnlyReadback.detailViewStyles.front()
                .m_arrowSymbolHandle == emittedArrowBlockHandle
            && arrowOnlyReadback.hasSingleSuccessfulModelDocViewStyleImport()
            && arrowOnlyReadback.hasClosedModelDocViewStyleResourceReferences()
            && rawStyleCollectionMatches(expectedArrowOnlyDetailRaw,
                arrowOnlyReadback.rawDetailViewStyles)
            && rawStyleCollectionMatches(expectedSparseHandleSectionRaw,
                arrowOnlyReadback.rawSectionViewStyles);
        std::filesystem::remove(sparseHandleOutput, sparseHandleCleanupError);
        if (!arrowOnlyReadbackMatches) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail(std::string("missing first group-1 handle was not preserved as a null slot in ")
                + (binary ? "Binary DXF" : "ASCII DXF"));
        }
    return true;
}

template <typename Context>
bool modelDocViewStyleMissingSectionHandlesControls(Context& context) {
    const auto& directory = context.directory;
    const auto& drawing = context.drawing;
    const bool binary = context.binary;
    const auto& path = context.inputPath;
    const auto& output = context.outputPath;
    const auto& insertExpectedGroup = context.insertExpectedGroup;
    const auto& rawStyleCollectionMatches = context.rawStyleCollectionMatches;
        std::string missingSectionHandlesDrawing = drawing;
        if (!replaceModelDocFirst(missingSectionHandlesDrawing,
                "71\n1\n340\n202\n340\n203\n340\n203\n62\n21\n62\n22\n",
                "71\n1\n62\n21\n62\n22\n")) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("could not create the missing SectionViewStyle group-1 handle control");
        }
        const std::filesystem::path missingSectionHandlesPath = directory
            / (binary ? "missing-section-style-handles-binary.dxf"
                      : "missing-section-style-handles-ascii.dxf");
        const std::filesystem::path insertedSectionHandlesPath = directory
            / (binary ? "inserted-section-style-handles-binary.dxf"
                      : "inserted-section-style-handles-ascii.dxf");
        bool missingSectionHandlesWritten = false;
        if (binary) {
            missingSectionHandlesWritten = writeBinaryDxfControl(
                missingSectionHandlesPath.string(),
                missingSectionHandlesDrawing);
        } else {
            std::ofstream missingSectionHandlesFile(
                missingSectionHandlesPath, std::ios::binary);
            missingSectionHandlesWritten = missingSectionHandlesFile
                && static_cast<bool>(missingSectionHandlesFile
                    << missingSectionHandlesDrawing);
        }
        dx_data missingSectionHandlesData;
        dx_iface missingSectionHandlesIface;
        const bool missingSectionHandlesImported = missingSectionHandlesWritten
            && missingSectionHandlesIface.fileImport(
                missingSectionHandlesPath.string(),
                &missingSectionHandlesData, false)
            && missingSectionHandlesData.sectionViewStyles.size() == 1u
            && missingSectionHandlesData.sectionViewStyles.front()
                .m_identifierStyleHandle == 0u
            && missingSectionHandlesData.sectionViewStyles.front()
                .m_arrowStartSymbolHandle == 0u
            && missingSectionHandlesData.sectionViewStyles.front()
                .m_arrowEndSymbolHandle == 0u
            && missingSectionHandlesData.rawSectionViewStyles.size() == 1u;
        if (missingSectionHandlesImported)
            missingSectionHandlesData.sectionViewStyles.front()
                .m_arrowEndSymbolHandle = 0x203u;
        auto expectedMissingSectionHandlesRaw =
            missingSectionHandlesData.rawSectionViewStyles;
        const auto expectedMissingSectionDetailRaw =
            missingSectionHandlesData.rawDetailViewStyles;
        const bool missingSectionHandlesRepresentable =
            missingSectionHandlesImported
            && missingSectionHandlesData.hasSingleSuccessfulModelDocViewStyleImport()
            && missingSectionHandlesData.hasClosedModelDocViewStyleResourceReferences()
            && insertExpectedGroup(expectedMissingSectionHandlesRaw.front(),
                "AcDbSectionViewStyle", 1,
                DRW_Variant(340, UTF8STRING("0")), "0")
            && insertExpectedGroup(expectedMissingSectionHandlesRaw.front(),
                "AcDbSectionViewStyle", 1,
                DRW_Variant(340, UTF8STRING("0")), "0")
            && insertExpectedGroup(expectedMissingSectionHandlesRaw.front(),
                "AcDbSectionViewStyle", 1,
                DRW_Variant(340, UTF8STRING("203")), "203");
        dx_data insertedSectionHandlesReadback;
        dx_iface insertedSectionHandlesReadbackIface;
        const bool missingSectionHandlesExported =
            missingSectionHandlesRepresentable
            && missingSectionHandlesIface.fileExport(
                insertedSectionHandlesPath.string(), DRW::AC1027, binary,
                &missingSectionHandlesData, true)
            && insertedSectionHandlesReadbackIface.fileImport(
                insertedSectionHandlesPath.string(),
                &insertedSectionHandlesReadback, false);
        const auto emittedSectionArrow = std::find_if(
            insertedSectionHandlesReadback.blockRecords.begin(),
            insertedSectionHandlesReadback.blockRecords.end(),
            [](const DRW_Block_Record& block) {
                return block.name == "VIEW_STYLE_ARROW";
            });
        const auto insertedSectionStyle = std::find_if(
            insertedSectionHandlesReadback.sectionViewStyles.begin(),
            insertedSectionHandlesReadback.sectionViewStyles.end(),
            [](const DRW_SectionViewStyle& style) {
                return style.name == "Section Standard";
            });
        const bool missingSectionHandlesReadbackMatches =
            missingSectionHandlesExported
            && emittedSectionArrow
                != insertedSectionHandlesReadback.blockRecords.end()
            && insertedSectionStyle
                != insertedSectionHandlesReadback.sectionViewStyles.end()
            && insertedSectionStyle->m_identifierStyleHandle == 0u
            && insertedSectionStyle->m_arrowStartSymbolHandle == 0u
            && insertedSectionStyle->m_arrowEndSymbolHandle
                == emittedSectionArrow->handle
            && insertedSectionHandlesReadback.hasSingleSuccessfulModelDocViewStyleImport()
            && insertedSectionHandlesReadback.hasClosedModelDocViewStyleResourceReferences()
            && rawStyleCollectionMatches(expectedMissingSectionHandlesRaw,
                insertedSectionHandlesReadback.rawSectionViewStyles)
            && rawStyleCollectionMatches(expectedMissingSectionDetailRaw,
                insertedSectionHandlesReadback.rawDetailViewStyles)
            && insertedSectionHandlesReadback.mBlock->ent.size() == 1u
            && dynamic_cast<const DRW_Point*>(
                insertedSectionHandlesReadback.mBlock->ent.front()) != nullptr;
        std::error_code missingSectionHandlesCleanupError;
        std::filesystem::remove(missingSectionHandlesPath,
                                missingSectionHandlesCleanupError);
        std::filesystem::remove(insertedSectionHandlesPath,
                                missingSectionHandlesCleanupError);
        if (!missingSectionHandlesReadbackMatches) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail(std::string("missing SectionViewStyle group-1 handles were not inserted with null placeholders and replayed in ")
                + (binary ? "Binary DXF" : "ASCII DXF"));
        }
    return true;
}

template <typename Context>
bool modelDocViewStyleMissingGroup1ColorsControls(Context& context) {
    const auto& directory = context.directory;
    const auto& drawing = context.drawing;
    const bool binary = context.binary;
    const auto& path = context.inputPath;
    const auto& output = context.outputPath;
    const auto& insertExpectedGroup = context.insertExpectedGroup;
    const auto& rawStyleCollectionMatches = context.rawStyleCollectionMatches;
        std::string missingGroup1ColorsDrawing = drawing;
        if (!replaceModelDocFirst(missingGroup1ColorsDrawing,
                "62\n11\n62\n12\n", "")) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("could not create the missing group-1 color control");
        }
        const std::filesystem::path missingColorsPath = directory
            / (binary ? "missing-style-colors-binary.dxf"
                      : "missing-style-colors-ascii.dxf");
        const std::filesystem::path insertedColorsPath = directory
            / (binary ? "inserted-style-colors-binary.dxf"
                      : "inserted-style-colors-ascii.dxf");
        bool missingColorsWritten = false;
        if (binary) {
            missingColorsWritten = writeBinaryDxfControl(
                missingColorsPath.string(), missingGroup1ColorsDrawing);
        } else {
            std::ofstream missingColorsFile(missingColorsPath,
                                            std::ios::binary);
            missingColorsWritten = missingColorsFile
                && static_cast<bool>(missingColorsFile
                    << missingGroup1ColorsDrawing);
        }
        dx_data missingColorsData;
        dx_iface missingColorsIface;
        const bool missingColorsImported = missingColorsWritten
            && missingColorsIface.fileImport(
                missingColorsPath.string(), &missingColorsData, false)
            && missingColorsData.detailViewStyles.size() == 2u
            && missingColorsData.detailViewStyles.front().m_identifierColor
                == 256
            && missingColorsData.detailViewStyles.front().m_arrowSymbolColor
                == 256
            && missingColorsData.rawDetailViewStyles.size() == 2u;
        if (missingColorsImported)
            missingColorsData.detailViewStyles.front().m_arrowSymbolColor = 19;
        auto expectedMissingColorDetailRaw =
            missingColorsData.rawDetailViewStyles;
        const auto expectedMissingColorSectionRaw =
            missingColorsData.rawSectionViewStyles;
        const bool missingColorsRepresentable = missingColorsImported
            && missingColorsData.hasSingleSuccessfulModelDocViewStyleImport()
            && missingColorsData.hasClosedModelDocViewStyleResourceReferences()
            && insertExpectedGroup(expectedMissingColorDetailRaw.front(),
                "AcDbDetailViewStyle", 1,
                DRW_Variant(62, static_cast<std::int32_t>(256)), "256")
            && insertExpectedGroup(expectedMissingColorDetailRaw.front(),
                "AcDbDetailViewStyle", 1,
                DRW_Variant(62, static_cast<std::int32_t>(19)), "19");
        dx_data insertedColorsReadback;
        dx_iface insertedColorsReadbackIface;
        const bool missingColorsExported = missingColorsRepresentable
            && missingColorsIface.fileExport(
                insertedColorsPath.string(), DRW::AC1027, binary,
                &missingColorsData, true)
            && insertedColorsReadbackIface.fileImport(
                insertedColorsPath.string(), &insertedColorsReadback, false);
        const bool missingColorsReadbackMatches = missingColorsExported
            && insertedColorsReadback.detailViewStyles.size() == 2u
            && insertedColorsReadback.detailViewStyles.front().m_identifierColor
                == 256
            && insertedColorsReadback.detailViewStyles.front().m_arrowSymbolColor
                == 19
            && insertedColorsReadback.hasSingleSuccessfulModelDocViewStyleImport()
            && insertedColorsReadback.hasClosedModelDocViewStyleResourceReferences()
            && rawStyleCollectionMatches(expectedMissingColorDetailRaw,
                insertedColorsReadback.rawDetailViewStyles)
            && rawStyleCollectionMatches(expectedMissingColorSectionRaw,
                insertedColorsReadback.rawSectionViewStyles);
        std::error_code missingColorsCleanupError;
        std::filesystem::remove(missingColorsPath, missingColorsCleanupError);
        std::filesystem::remove(insertedColorsPath, missingColorsCleanupError);
        if (!missingColorsReadbackMatches) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail(std::string("missing group-1 colors did not preserve the default identifier slot before the edited arrow color in ")
                + (binary ? "Binary DXF" : "ASCII DXF"));
        }
    return true;
}

template <typename Context>
bool modelDocViewStyleMissingSectionGroup1ColorsControls(Context& context) {
    const auto& directory = context.directory;
    const auto& drawing = context.drawing;
    const bool binary = context.binary;
    const auto& path = context.inputPath;
    const auto& output = context.outputPath;
    const auto& insertExpectedGroup = context.insertExpectedGroup;
    const auto& rawStyleCollectionMatches = context.rawStyleCollectionMatches;
        std::string missingSectionGroup1ColorsDrawing = drawing;
        if (!replaceModelDocFirst(missingSectionGroup1ColorsDrawing,
                "71\n1\n340\n202\n340\n203\n340\n203\n62\n21\n62\n22\n",
                "71\n1\n340\n202\n340\n203\n340\n203\n")) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("could not create the missing SectionViewStyle group-1 color control");
        }
        const std::filesystem::path missingSectionColorsPath = directory
            / (binary ? "missing-section-style-colors-binary.dxf"
                      : "missing-section-style-colors-ascii.dxf");
        const std::filesystem::path insertedSectionColorsPath = directory
            / (binary ? "inserted-section-style-colors-binary.dxf"
                      : "inserted-section-style-colors-ascii.dxf");
        bool missingSectionColorsWritten = false;
        if (binary) {
            missingSectionColorsWritten = writeBinaryDxfControl(
                missingSectionColorsPath.string(),
                missingSectionGroup1ColorsDrawing);
        } else {
            std::ofstream missingSectionColorsFile(
                missingSectionColorsPath, std::ios::binary);
            missingSectionColorsWritten = missingSectionColorsFile
                && static_cast<bool>(missingSectionColorsFile
                    << missingSectionGroup1ColorsDrawing);
        }
        dx_data missingSectionColorsData;
        dx_iface missingSectionColorsIface;
        const bool missingSectionColorsImported = missingSectionColorsWritten
            && missingSectionColorsIface.fileImport(
                missingSectionColorsPath.string(),
                &missingSectionColorsData, false)
            && missingSectionColorsData.sectionViewStyles.size() == 1u
            && missingSectionColorsData.sectionViewStyles.front()
                .m_identifierColor == 256
            && missingSectionColorsData.sectionViewStyles.front()
                .m_arrowSymbolColor == 256
            && missingSectionColorsData.rawSectionViewStyles.size() == 1u;
        if (missingSectionColorsImported)
            missingSectionColorsData.sectionViewStyles.front()
                .m_arrowSymbolColor = 23;
        auto expectedMissingSectionColorRaw =
            missingSectionColorsData.rawSectionViewStyles;
        const auto expectedMissingSectionColorDetailRaw =
            missingSectionColorsData.rawDetailViewStyles;
        const bool missingSectionColorsRepresentable =
            missingSectionColorsImported
            && missingSectionColorsData.hasSingleSuccessfulModelDocViewStyleImport()
            && missingSectionColorsData.hasClosedModelDocViewStyleResourceReferences()
            && insertExpectedGroup(expectedMissingSectionColorRaw.front(),
                "AcDbSectionViewStyle", 1,
                DRW_Variant(62, static_cast<std::int32_t>(256)), "256")
            && insertExpectedGroup(expectedMissingSectionColorRaw.front(),
                "AcDbSectionViewStyle", 1,
                DRW_Variant(62, static_cast<std::int32_t>(23)), "23");
        dx_data insertedSectionColorsReadback;
        dx_iface insertedSectionColorsReadbackIface;
        const bool missingSectionColorsExported =
            missingSectionColorsRepresentable
            && missingSectionColorsIface.fileExport(
                insertedSectionColorsPath.string(), DRW::AC1027, binary,
                &missingSectionColorsData, true)
            && insertedSectionColorsReadbackIface.fileImport(
                insertedSectionColorsPath.string(),
                &insertedSectionColorsReadback, false);
        const bool missingSectionColorsReadbackMatches =
            missingSectionColorsExported
            && insertedSectionColorsReadback.sectionViewStyles.size() == 1u
            && insertedSectionColorsReadback.sectionViewStyles.front()
                .m_identifierColor == 256
            && insertedSectionColorsReadback.sectionViewStyles.front()
                .m_arrowSymbolColor == 23
            && insertedSectionColorsReadback.hasSingleSuccessfulModelDocViewStyleImport()
            && insertedSectionColorsReadback.hasClosedModelDocViewStyleResourceReferences()
            && rawStyleCollectionMatches(expectedMissingSectionColorRaw,
                insertedSectionColorsReadback.rawSectionViewStyles)
            && rawStyleCollectionMatches(expectedMissingSectionColorDetailRaw,
                insertedSectionColorsReadback.rawDetailViewStyles)
            && insertedSectionColorsReadback.mBlock->ent.size() == 1u
            && dynamic_cast<const DRW_Point*>(
                insertedSectionColorsReadback.mBlock->ent.front()) != nullptr;
        std::error_code missingSectionColorsCleanupError;
        std::filesystem::remove(missingSectionColorsPath,
                                missingSectionColorsCleanupError);
        std::filesystem::remove(insertedSectionColorsPath,
                                missingSectionColorsCleanupError);
        if (!missingSectionColorsReadbackMatches) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail(std::string("missing SectionViewStyle group-1 colors did not preserve the default identifier slot before the edited arrow color in ")
                + (binary ? "Binary DXF" : "ASCII DXF"));
        }
    return true;
}

template <typename Context>
bool modelDocViewStyleMissingSectionGroup1DoublesControls(Context& context) {
    const auto& directory = context.directory;
    const auto& drawing = context.drawing;
    const bool binary = context.binary;
    const auto& path = context.inputPath;
    const auto& output = context.outputPath;
    const auto& insertExpectedGroup = context.insertExpectedGroup;
    const auto& rawStyleCollectionMatches = context.rawStyleCollectionMatches;
        std::string missingSectionGroup1DoublesDrawing = drawing;
        if (!replaceModelDocFirst(missingSectionGroup1DoublesDrawing,
                "71\n1\n340\n202\n340\n203\n340\n203\n62\n21\n62\n22\n"
                "40\n0.8\n40\n0.6\n40\n0.4\n40\n0.2\n",
                "71\n1\n340\n202\n340\n203\n340\n203\n62\n21\n62\n22\n")) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail("could not create the missing SectionViewStyle group-1 double control");
        }
        const std::filesystem::path missingSectionDoublesPath = directory
            / (binary ? "missing-section-style-doubles-binary.dxf"
                      : "missing-section-style-doubles-ascii.dxf");
        const std::filesystem::path insertedSectionDoublesPath = directory
            / (binary ? "inserted-section-style-doubles-binary.dxf"
                      : "inserted-section-style-doubles-ascii.dxf");
        bool missingSectionDoublesWritten = false;
        if (binary) {
            missingSectionDoublesWritten = writeBinaryDxfControl(
                missingSectionDoublesPath.string(),
                missingSectionGroup1DoublesDrawing);
        } else {
            std::ofstream missingSectionDoublesFile(
                missingSectionDoublesPath, std::ios::binary);
            missingSectionDoublesWritten = missingSectionDoublesFile
                && static_cast<bool>(missingSectionDoublesFile
                    << missingSectionGroup1DoublesDrawing);
        }
        dx_data missingSectionDoublesData;
        dx_iface missingSectionDoublesIface;
        const bool missingSectionDoublesImported = missingSectionDoublesWritten
            && missingSectionDoublesIface.fileImport(
                missingSectionDoublesPath.string(),
                &missingSectionDoublesData, false)
            && missingSectionDoublesData.sectionViewStyles.size() == 1u
            && missingSectionDoublesData.sectionViewStyles.front()
                .m_identifierHeight == 0.0
            && missingSectionDoublesData.sectionViewStyles.front()
                .m_arrowSymbolSize == 0.0
            && missingSectionDoublesData.sectionViewStyles.front()
                .m_arrowSymbolExtensionLength == 0.0
            && missingSectionDoublesData.sectionViewStyles.front()
                .m_identifierOffset == 0.0
            && missingSectionDoublesData.rawSectionViewStyles.size() == 1u;
        if (missingSectionDoublesImported)
            missingSectionDoublesData.sectionViewStyles.front()
                .m_identifierOffset = 0.75;
        auto expectedMissingSectionDoubleRaw =
            missingSectionDoublesData.rawSectionViewStyles;
        const auto expectedMissingSectionDoubleDetailRaw =
            missingSectionDoublesData.rawDetailViewStyles;
        const bool missingSectionDoublesRepresentable =
            missingSectionDoublesImported
            && missingSectionDoublesData.hasSingleSuccessfulModelDocViewStyleImport()
            && missingSectionDoublesData.hasClosedModelDocViewStyleResourceReferences()
            && insertExpectedGroup(expectedMissingSectionDoubleRaw.front(),
                "AcDbSectionViewStyle", 1,
                DRW_Variant(40, 0.0), "0")
            && insertExpectedGroup(expectedMissingSectionDoubleRaw.front(),
                "AcDbSectionViewStyle", 1,
                DRW_Variant(40, 0.0), "0")
            && insertExpectedGroup(expectedMissingSectionDoubleRaw.front(),
                "AcDbSectionViewStyle", 1,
                DRW_Variant(40, 0.0), "0")
            && insertExpectedGroup(expectedMissingSectionDoubleRaw.front(),
                "AcDbSectionViewStyle", 1,
                DRW_Variant(40, 0.75), "0.75");
        dx_data insertedSectionDoublesReadback;
        dx_iface insertedSectionDoublesReadbackIface;
        const bool missingSectionDoublesExported =
            missingSectionDoublesRepresentable
            && missingSectionDoublesIface.fileExport(
                insertedSectionDoublesPath.string(), DRW::AC1027, binary,
                &missingSectionDoublesData, true)
            && insertedSectionDoublesReadbackIface.fileImport(
                insertedSectionDoublesPath.string(),
                &insertedSectionDoublesReadback, false);
        const bool missingSectionDoublesReadbackMatches =
            missingSectionDoublesExported
            && insertedSectionDoublesReadback.sectionViewStyles.size() == 1u
            && insertedSectionDoublesReadback.sectionViewStyles.front()
                .m_identifierHeight == 0.0
            && insertedSectionDoublesReadback.sectionViewStyles.front()
                .m_arrowSymbolSize == 0.0
            && insertedSectionDoublesReadback.sectionViewStyles.front()
                .m_arrowSymbolExtensionLength == 0.0
            && insertedSectionDoublesReadback.sectionViewStyles.front()
                .m_identifierOffset == 0.75
            && insertedSectionDoublesReadback.hasSingleSuccessfulModelDocViewStyleImport()
            && insertedSectionDoublesReadback.hasClosedModelDocViewStyleResourceReferences()
            && rawStyleCollectionMatches(expectedMissingSectionDoubleRaw,
                insertedSectionDoublesReadback.rawSectionViewStyles)
            && rawStyleCollectionMatches(expectedMissingSectionDoubleDetailRaw,
                insertedSectionDoublesReadback.rawDetailViewStyles)
            && insertedSectionDoublesReadback.mBlock->ent.size() == 1u
            && dynamic_cast<const DRW_Point*>(
                insertedSectionDoublesReadback.mBlock->ent.front()) != nullptr;
        std::error_code missingSectionDoublesCleanupError;
        std::filesystem::remove(missingSectionDoublesPath,
                                missingSectionDoublesCleanupError);
        std::filesystem::remove(insertedSectionDoublesPath,
                                missingSectionDoublesCleanupError);
        if (!missingSectionDoublesReadbackMatches) {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
            std::filesystem::remove(output, ignored);
            return fail(std::string("missing SectionViewStyle group-1 doubles did not insert default earlier slots before the edited offset in ")
                + (binary ? "Binary DXF" : "ASCII DXF"));
        }
    return true;
}
}
