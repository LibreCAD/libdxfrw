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
bool generatedSelectedAssociativeNetworksOutput() {
    class MutationOnMarkerBuffer final : public std::streambuf {
    public:
        explicit MutationOnMarkerBuffer(std::function<void()> mutation)
            : mutation_(std::move(mutation)) {}
        bool triggered() const noexcept { return triggered_; }
    protected:
        std::streamsize xsputn(const char* bytes,
                               std::streamsize count) override {
            for (std::streamsize index = 0; index < count; ++index)
                consume(bytes[index]);
            return count;
        }
        int_type overflow(int_type value) override {
            if (!traits_type::eq_int_type(value, traits_type::eof()))
                consume(traits_type::to_char_type(value));
            return value;
        }
    private:
        void consume(char value) {
            constexpr std::string_view marker =
                "selected associative projection snapshot prepared";
            tail_.push_back(value);
            if (tail_.size() > marker.size())
                tail_.erase(0u, tail_.size() - marker.size());
            if (!triggered_ && tail_ == marker) {
                triggered_ = true;
                mutation_();
            }
        }
        std::function<void()> mutation_;
        std::string tail_;
        bool triggered_{false};
    };

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path();
    for (const bool binary : {false, true}) {
        const auto path = directory / ("libdxfrw-selected-assoc-generated-"
            + std::to_string(nonce)
            + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{path};

        dx_data source;
        source.sourceFormat = dx_source_format::DWG;
        source.sourceVersion = DRW::AC1024;
        source.importGeneration = 1u;
        source.dwgReadOutcome.attempted = true;
        source.dwgReadOutcome.operationSucceeded = true;
        source.dwgReadOutcome.sourceVersion = DRW::AC1024;
        source.hasNamedObjectDictionary = true;
        source.namedObjectDictionary.handle = 0x900u;
        source.namedObjectDictionary.name = "NOD";
        source.namedObjectDictionary.m_entries.push_back(
            {"ACAD_ASSOCNETWORK", 0x901u});

        DRW_Dictionary rootDictionary;
        rootDictionary.handle = 0x901u;
        rootDictionary.parentHandle = source.namedObjectDictionary.handle;
        rootDictionary.reactorHandles = {
            source.namedObjectDictionary.handle};
        rootDictionary.m_entries.push_back({"ACAD_ASSOCNETWORK", 0x902u});
        source.dictionaries.push_back(rootDictionary);

        DRW_Block_Record modelSpace;
        modelSpace.handle = 0x500u;
        modelSpace.name = "*Model_Space";
        modelSpace.xDictHandle = 0x230u;
        source.blockRecords.push_back(modelSpace);
        for (const auto& owner : {
                 std::pair<std::uint32_t, std::string>{0x510u, "SELECT_A"},
                 {0x520u, "SELECT_B"}}) {
            DRW_Block_Record block;
            block.handle = owner.first;
            block.name = owner.second;
            block.xDictHandle = owner.first == 0x510u ? 0x210u : 0x220u;
            source.blockRecords.push_back(std::move(block));
        }

        dx_iface converter;
        converter.cData = &source;
        converter.currentBlock = source.mBlock;
        for (const auto& blockName : {std::string("SELECT_A"),
                                      std::string("SELECT_B")}) {
            DRW_Block begin;
            begin.name = blockName;
            begin.handle = blockName == "SELECT_A" ? 0x610u : 0x620u;
            begin.layer = "0";
            converter.addBlock(begin);
            DRW_Block end = begin;
            end.handle += 1u;
            end.setIsEnd(true);
            converter.addBlockEnd(end);
        }
        converter.currentBlock = source.mBlock;
        DRW_Line line;
        line.handle = 0x100u;
        line.parentHandle = modelSpace.handle;
        line.layer = "0";
        line.basePoint = DRW_Coord(1.0, 2.0, 0.0);
        line.secPoint = DRW_Coord(3.0, 4.0, 0.0);
        converter.addLine(line);

        const auto addOwner = [&source](std::uint32_t blockHandle,
                std::uint32_t ownerHandle, std::uint32_t nestedHandle,
                std::uint32_t networkHandle, bool withSortEnts) {
            DRW_Dictionary owner;
            owner.handle = ownerHandle;
            owner.parentHandle = blockHandle;
            if (withSortEnts)
                owner.m_entries.push_back({"ACAD_SORTENTS", 0x300u});
            owner.m_entries.push_back({"ACAD_ASSOCNETWORK", nestedHandle});
            source.dictionaries.push_back(std::move(owner));

            DRW_Dictionary nested;
            nested.handle = nestedHandle;
            nested.parentHandle = ownerHandle;
            nested.reactorHandles.push_back(ownerHandle);
            nested.m_entries.push_back({"ACAD_ASSOCNETWORK", networkHandle});
            source.dictionaries.push_back(std::move(nested));
        };
        addOwner(0x510u, 0x210u, 0x211u, 0x910u, false);
        addOwner(0x520u, 0x220u, 0x221u, 0x920u, false);
        addOwner(0x500u, 0x230u, 0x231u, 0x930u, true);

        DRW_SortEntsTable sortEnts;
        sortEnts.handle = 0x300u;
        sortEnts.parentHandle = 0x230u;
        sortEnts.m_blockOwnerHandle = 0x500u;
        sortEnts.m_entityHandles = {line.handle};
        sortEnts.m_sortHandles = {DRW::NoHandle};
        DwgBlockOwnershipTestAccess::markSortEntsEntriesComplete(sortEnts);
        sortEnts.reactorHandles = {0x230u};
        converter.addSortEntsTable(sortEnts);
        DRW_DwgSortEntsMembership sortReceipt;
        sortReceipt.m_version = DRW::AC1024;
        sortReceipt.m_tableHandle = sortEnts.handle;
        sortReceipt.m_sourceOffset = 0x4000u;
        sortReceipt.m_sourceMapOrdinal = 2u;
        sortReceipt.m_sourceOffsetSpace =
            DRW_DwgFrameOffsetSpace::PhysicalFile;
        sortReceipt.m_hasSourceLocation = true;
        sortReceipt.m_complete = true;
        sortReceipt.m_recordName = "SORTENTSTABLE";
        sortReceipt.m_className = "AcDbSortentsTable";
        sortReceipt.m_classStreamOrdinal = 4u;
        sortReceipt.m_blockOwnerHandle = 0x500u;
        sortReceipt.m_resolvedType = 517;
        sortReceipt.m_entries.push_back(
            {line.handle, DRW::NoHandle, 0u, true});

        // This generated graph supplies source-proof-shaped fixtures for the
        // graph validator; these frames are not physical DWG observations.
        const auto modelSpaceOwnerDictionary = std::find_if(
            source.dictionaries.begin(), source.dictionaries.end(),
            [&sortEnts](const DRW_Dictionary& dictionary) {
                return dictionary.handle == sortEnts.parentHandle;
            });
        if (modelSpaceOwnerDictionary == source.dictionaries.end())
            return fail("generated SORTENTSTABLE owner dictionary is missing");
        if (!DxIfaceExtensionGraphTestAccess::seedSortEntsSourceProof(
                source, *modelSpaceOwnerDictionary, sortEnts,
                sortReceipt.m_resolvedType))
            return fail("generated SORTENTSTABLE source proof collided");
        converter.addDwgSortEntsMembership(sortReceipt);

        DRW_AssociativeObject root("ACDBASSOCNETWORK");
        root.handle = 0x902u;
        root.parentHandle = rootDictionary.handle;
        root.reactorHandles = {rootDictionary.handle};
        root.m_classVersion = 1u;
        root.m_networkFieldsParsed = true;
        root.m_actions = {{false, 0x910u}, {false, 0x920u},
                          {false, 0x930u}};
        root.m_prefixStatuses.push_back({
            DRW_AssociativePrefixStatus::Kind::AcDbAssocAction,
            0u, 0u, 1u,
            DRW_AssociativePrefixStatus::ParseStatus::Complete,
            2u, 0u, 0, "generated selected-network root action"});
        root.m_prefixStatuses.push_back({
            DRW_AssociativePrefixStatus::Kind::AcDbAssocNetwork,
            0u, 0u, 1u,
            DRW_AssociativePrefixStatus::ParseStatus::Complete,
            3u, 0u, 3, "generated three-branch root network"});

        std::vector<DRW_AssociativeObject> networks;
        networks.push_back(root);
        for (const auto& row : {
                 std::array<std::uint32_t, 3>{{0x910u, 0x211u, 0x902u}},
                 std::array<std::uint32_t, 3>{{0x920u, 0x221u, 0x902u}},
                 std::array<std::uint32_t, 3>{{0x930u, 0x231u, 0x902u}}}) {
            DRW_AssociativeObject child("ACDBASSOCNETWORK");
            child.handle = row[0];
            child.parentHandle = row[1];
            child.reactorHandles = {row[1]};
            child.m_classVersion = 1u;
            child.m_owningNetworkHandle = row[2];
            child.m_networkFieldsParsed = true;
            child.m_prefixStatuses.push_back({
                DRW_AssociativePrefixStatus::Kind::AcDbAssocAction,
                0u, 0u, 1u,
                DRW_AssociativePrefixStatus::ParseStatus::Complete,
                2u, 0u, 0, "generated nested-network action"});
            child.m_prefixStatuses.push_back({
                DRW_AssociativePrefixStatus::Kind::AcDbAssocNetwork,
                0u, 0u, 1u,
                DRW_AssociativePrefixStatus::ParseStatus::Complete,
                0u, 0u, 0, "generated empty nested network"});
            networks.push_back(std::move(child));
        }
        source.dwgAssociativeObjects = std::move(networks);
        source.associativeDwgImport.generation = source.importGeneration;
        source.associativeDwgImport.sourceVersion = source.sourceVersion;
        source.associativeDwgImport.typedRange = {0u,
            source.dwgAssociativeObjects.size()};
        source.associativeDwgImport.typedCallbacks =
            source.dwgAssociativeObjects.size();
        source.associativeDwgImport.successful = true;
        source.associativeDwgImport.captureComplete = true;

        const std::string sentinel =
            "generated selected associative destination sentinel\n";
        {
            std::ofstream output(path, std::ios::binary | std::ios::trunc);
            if (!output || !(output << sentinel))
                return fail("could not seed generated selected output sentinel");
        }
        dx_iface exporter;
        if (exporter.fileExportSelectedDwgAssociativeNetworks(
                path.string(), DRW::AC1024, binary, &source, root.handle,
                {0x910u, DRW::NoHandle}, false))
            return fail("generated selected output accepted a wrong-kind handle");
        if (exporter.fileExportSelectedDwgAssociativeNetworks(
                path.string(), DRW::AC1024, binary, &source, root.handle,
                {0x910u, 0x100u}, false))
            return fail("generated selected output accepted an entity handle as a network");
        {
            std::ifstream input(path, std::ios::binary);
            const std::string contents{
                std::istreambuf_iterator<char>(input),
                std::istreambuf_iterator<char>()};
            if (contents != sentinel)
                return fail("generated invalid selection changed destination");
        }
        if (!exporter.fileExportSelectedDwgAssociativeNetworks(
                path.string(), DRW::AC1024, binary, &source, root.handle,
                {0x910u, 0x920u}, true))
            return fail(std::string("generated selected projection failed: ")
                + exporter.extensionGraphFailureName() + ": "
                + exporter.extensionGraphFailureDetail());

        dx_iface reader;
        dx_data readback;
        if (!reader.fileImport(path.string(), &readback, false))
            return fail("generated selected projection did not re-import");
        const auto findRecord = [&readback](std::uint32_t handle)
                -> const DRW_AssociativeObject* {
            const auto found = std::find_if(
                readback.associativeObjects.begin(),
                readback.associativeObjects.end(),
                [handle](const DRW_AssociativeObject& object) {
                    return object.handle == handle
                        && object.m_recordName == "ACDBASSOCNETWORK";
                });
            return found == readback.associativeObjects.end()
                ? nullptr : &*found;
        };
        const DRW_AssociativeObject* readRoot = findRecord(0x902u);
        if (readRoot == nullptr || readRoot->m_actions.size() != 2u
            || readback.sortEntsTables.size() != 1u
            || readback.associativeObjects.size() != 3u)
            return fail("generated selected readback did not retain two branches and SORTENTS");
        std::set<std::uint32_t> branches;
        for (const DRW_AssociativeHandleRef& action : readRoot->m_actions) {
            const DRW_AssociativeObject* child = findRecord(action.m_handle);
            if (action.m_isOwned || child == nullptr
                || child->m_owningNetworkHandle != readRoot->handle)
                return fail("generated selected readback has an invalid network edge");
            branches.insert(child->handle);
        }
        if (branches != std::set<std::uint32_t>{0x910u, 0x920u})
            return fail("generated selected readback retained the excluded branch");
        const auto excludedOwner = std::find_if(readback.dictionaries.begin(),
            readback.dictionaries.end(), [](const DRW_Dictionary& dictionary) {
                return dictionary.handle == 0x230u;
            });
        if (excludedOwner == readback.dictionaries.end()
            || excludedOwner->m_entries.size() != 1u
            || excludedOwner->m_entries.front().m_name != "ACAD_SORTENTS"
            || excludedOwner->m_entries.front().m_handle != 0x300u
            || readback.sortEntsTables.front().handle != 0x300u)
            return fail("generated excluded owner lost SORTENTS during projection");

        const auto readSentinel = [&path]() {
            std::ifstream input(path, std::ios::binary);
            return std::string(std::istreambuf_iterator<char>(input),
                               std::istreambuf_iterator<char>());
        };
        const auto seedSentinel = [&path, &sentinel]() {
            std::ofstream output(path, std::ios::binary | std::ios::trunc);
            return output && static_cast<bool>(output << sentinel);
        };
        for (unsigned fault = 0u; fault < 3u; ++fault) {
            if (!seedSentinel())
                return fail("could not reseed generated mutation destination");
            std::function<void()> mutation;
            std::function<void()> restore;
            if (fault == 0u) {
                const std::int32_t original =
                    source.dwgAssociativeObjects[1].m_networkActionIndex;
                mutation = [&source]() {
                    ++source.dwgAssociativeObjects[1].m_networkActionIndex;
                };
                restore = [&source, original]() {
                    source.dwgAssociativeObjects[1].m_networkActionIndex =
                        original;
                };
            } else if (fault == 1u) {
                const std::uint32_t original =
                    source.dwgAssociativeObjects.front().m_actions.front().m_handle;
                mutation = [&source]() {
                    source.dwgAssociativeObjects.front()
                        .m_actions.front().m_handle = 0x930u;
                };
                restore = [&source, original]() {
                    source.dwgAssociativeObjects.front()
                        .m_actions.front().m_handle = original;
                };
            } else {
                const auto owner = std::find_if(source.dictionaries.begin(),
                    source.dictionaries.end(), [](const DRW_Dictionary& row) {
                        return row.handle == 0x210u;
                    });
                if (owner == source.dictionaries.end()
                    || owner->m_entries.empty())
                    return fail("generated mutation owner dictionary is missing");
                const std::string original = owner->m_entries.front().m_name;
                mutation = [&source]() {
                    const auto row = std::find_if(source.dictionaries.begin(),
                        source.dictionaries.end(), [](const DRW_Dictionary& item) {
                            return item.handle == 0x210u;
                        });
                    row->m_entries.front().m_name = "BROKEN_ASSOC_EDGE";
                };
                restore = [&source, original]() {
                    const auto row = std::find_if(source.dictionaries.begin(),
                        source.dictionaries.end(), [](const DRW_Dictionary& item) {
                            return item.handle == 0x210u;
                        });
                    row->m_entries.front().m_name = original;
                };
            }
            MutationOnMarkerBuffer mutationBuffer(std::move(mutation));
            std::streambuf* previousCerr = std::cerr.rdbuf(&mutationBuffer);
            const bool mutationExported =
                exporter.fileExportSelectedDwgAssociativeNetworks(
                    path.string(), DRW::AC1024, binary, &source, root.handle,
                    {0x910u, 0x920u}, true);
            std::cerr.rdbuf(previousCerr);
            if (mutationExported || !mutationBuffer.triggered()
                || readSentinel() != sentinel) {
                restore();
                return fail("post-plan mutation was not refused atomically");
            }
            restore();
            if (!exporter.fileExportSelectedDwgAssociativeNetworks(
                    path.string(), DRW::AC1024, binary, &source, root.handle,
                    {0x910u, 0x920u}, false))
                return fail("corrected generated source did not retry on the same adapter");
            dx_data retried;
            dx_iface retryReader;
            if (!retryReader.fileImport(path.string(), &retried, false)
                || retried.associativeObjects.size() != 3u
                || retried.sortEntsTables.size() != 1u)
                return fail("corrected post-mutation retry did not read back");
        }
    }
    return true;
}

bool verifySelectedAssociativeEdgeOutput(
        const dx_data& source, const dx_data& readback,
        const std::vector<std::uint32_t>& selected,
        const std::filesystem::path& output) {
    const auto associative = [](const dx_data& data, std::uint32_t handle)
            -> const DRW_AssociativeObject* {
        const DRW_AssociativeObject* result = nullptr;
        std::size_t matches = 0u;
        const auto visit = [&result, &matches, handle](const auto& objects) {
            for (const DRW_AssociativeObject& object : objects) {
                if (object.handle != handle)
                    continue;
                result = &object;
                ++matches;
            }
        };
        visit(data.dwgAssociativeObjects);
        visit(data.associativeObjects);
        return matches == 1u ? result : nullptr;
    };
    std::unordered_map<std::uint32_t, const DRW_AssociativeObject*>
        sourceAssociativeByHandle;
    for (const DRW_AssociativeObject& object :
         source.dwgAssociativeObjects)
        sourceAssociativeByHandle.emplace(object.handle, &object);
    std::vector<std::uint32_t> work(selected.begin(), selected.end());
    std::unordered_set<std::uint32_t> visited;
    std::set<std::uint32_t> selectedEdgeHandles;
    const auto enqueueAssociative = [&sourceAssociativeByHandle, &work](
            std::uint32_t handle) {
        if (sourceAssociativeByHandle.count(handle) != 0u)
            work.push_back(handle);
    };
    for (std::size_t index = 0u; index < work.size(); ++index) {
        const std::uint32_t handle = work[index];
        if (!visited.insert(handle).second)
            continue;
        const auto objectAt = sourceAssociativeByHandle.find(handle);
        if (objectAt == sourceAssociativeByHandle.end())
            continue;
        const DRW_AssociativeObject& object = *objectAt->second;
        if (object.m_recordName == "ACDBASSOCGEOMDEPENDENCY")
            selectedEdgeHandles.insert(handle);
        for (const DRW_AssociativeHandleRef& ref : object.m_actions)
            enqueueAssociative(ref.m_handle);
        for (const DRW_AssociativeHandleRef& ref : object.m_dependencies)
            enqueueAssociative(ref.m_handle);
        for (const DRW_AssociativeHandleRef& ref :
             object.m_variableOwnedDependencies)
            enqueueAssociative(ref.m_handle);
        for (const std::uint32_t ref : object.m_ownedParams)
            enqueueAssociative(ref);
        for (const std::uint32_t ref : object.m_ownedActions)
            enqueueAssociative(ref);
        for (const std::uint32_t ref : object.m_constraintActions)
            enqueueAssociative(ref);
        enqueueAssociative(object.m_readDependencyHandle);
        enqueueAssociative(object.m_writeDependencyHandle);
        enqueueAssociative(object.m_dependencyNodeHandle);
        enqueueAssociative(object.m_dependencyBodyHandle);
        enqueueAssociative(object.m_dependencyHandle);
    }
    if (selectedEdgeHandles.size() != 10u) {
        std::filesystem::remove(output);
        return fail("selected physical source did not expose ten reachable Edge records");
    }
    const auto entityByHandle = [](const dx_data& data,
                                   std::uint32_t handle)
            -> const DRW_Entity* {
        const DRW_Entity* result = nullptr;
        std::size_t matches = 0u;
        const auto visit = [&result, &matches, handle](
                const dx_ifaceBlock* block) {
            if (block == nullptr)
                return;
            for (const DRW_Entity* entity : block->ent)
                if (entity != nullptr && entity->handle == handle) {
                    result = entity;
                    ++matches;
                }
        };
        visit(data.mBlock);
        for (const dx_ifaceBlock* block : data.blocks)
            if (block != data.mBlock)
                visit(block);
        return matches == 1u ? result : nullptr;
    };
    const auto samePolyline = [](const DRW_LWPolyline& lhs,
                                 const DRW_LWPolyline& rhs) {
        if (lhs.layer != rhs.layer || lhs.flags != rhs.flags
            || lhs.vertexnum != rhs.vertexnum
            || lhs.vertlist.size() != rhs.vertlist.size()
            || lhs.elevation != rhs.elevation
            || lhs.thickness != rhs.thickness || lhs.width != rhs.width
            || lhs.extPoint.x != rhs.extPoint.x
            || lhs.extPoint.y != rhs.extPoint.y
            || lhs.extPoint.z != rhs.extPoint.z)
            return false;
        for (std::size_t index = 0u; index < lhs.vertlist.size(); ++index) {
            const auto& a = lhs.vertlist[index];
            const auto& b = rhs.vertlist[index];
            if (a == nullptr || b == nullptr
                || a->x != b->x || a->y != b->y
                || a->stawidth != b->stawidth
                || a->endwidth != b->endwidth || a->bulge != b->bulge)
                return false;
        }
        return true;
    };
    for (const std::uint32_t edgeHandle : selectedEdgeHandles) {
        const auto original = sourceAssociativeByHandle.find(edgeHandle);
        const DRW_AssociativeObject* actual = associative(
            readback, edgeHandle);
        const DRW_Entity* sourceTarget = original
                == sourceAssociativeByHandle.end()
            ? nullptr : entityByHandle(source,
                original->second->m_dependencyHandle);
        const DRW_Entity* actualTarget = actual == nullptr ? nullptr
            : entityByHandle(readback, actual->m_dependencyHandle);
        const auto* sourcePolyline = dynamic_cast<const DRW_LWPolyline*>(
            sourceTarget);
        const auto* actualPolyline = dynamic_cast<const DRW_LWPolyline*>(
            actualTarget);
        if (original == sourceAssociativeByHandle.end()
            || actual == nullptr
            || actual->m_recordName != "ACDBASSOCGEOMDEPENDENCY"
            || actual->parentHandle != original->second->parentHandle
            || actual->reactorHandles != original->second->reactorHandles
            || actual->m_dependencyOrder
                != original->second->m_dependencyOrder
            || actual->m_dependencyFieldsParsed
                != original->second->m_dependencyFieldsParsed
            || actual->m_dependencyWireComplete
                != original->second->m_dependencyWireComplete
            || actual->m_readDependencyHandle
                != original->second->m_readDependencyHandle
            || actual->m_writeDependencyHandle
                != original->second->m_writeDependencyHandle
            || actual->m_dependencyNodeHandle
                != original->second->m_dependencyNodeHandle
            || actual->m_dependencyBodyHandle
                != original->second->m_dependencyBodyHandle
            || actual->m_geomDependencyFieldsParsed
                != original->second->m_geomDependencyFieldsParsed
            || actual->m_geomClassVersion
                != original->second->m_geomClassVersion
            || actual->m_geomEnabled != original->second->m_geomEnabled
            || actual->m_geomPersistentSubentityClassName
                != original->second->m_geomPersistentSubentityClassName
            || actual->m_geomPersistentSubentityFieldsParsed
                != original->second->m_geomPersistentSubentityFieldsParsed
            || actual->m_geomPersistentSubentityClassVersion
                != original->second->m_geomPersistentSubentityClassVersion
            || actual->m_geomPersistentSubentityIndex1
                != original->second->m_geomPersistentSubentityIndex1
            || actual->m_geomPersistentSubentityIndex2
                != original->second->m_geomPersistentSubentityIndex2
            || actual->m_geomDependentOnCompoundObject
                != original->second->m_geomDependentOnCompoundObject
            || sourcePolyline == nullptr || actualPolyline == nullptr
            || !samePolyline(*sourcePolyline, *actualPolyline)) {
            std::filesystem::remove(output);
            return fail("selected physical Edge fields or linked handles changed on typed readback");
        }
    }
    return true;
}

bool physicalAc1024CivilSelectedAssociativeNetworks(
        const std::filesystem::path& sourcePath) {
    dx_iface reader;
    dx_data source;
    if (!reader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1024
        || !source.hasNamedObjectDictionary)
        return fail("selected associative source did not import as AC1024 DWG");

    const auto keyIs = [](const std::string& key, const char* expected) {
        return key.size() == std::strlen(expected)
            && std::equal(key.begin(), key.end(), expected,
                [](unsigned char left, unsigned char right) {
                    return std::toupper(left) == std::toupper(right);
                });
    };
    const auto dictionary = [](const dx_data& data, std::uint32_t handle)
            -> const DRW_Dictionary* {
        const DRW_Dictionary* result = nullptr;
        std::size_t matches = 0u;
        if (data.hasNamedObjectDictionary
            && data.namedObjectDictionary.handle == handle) {
            result = &data.namedObjectDictionary;
            ++matches;
        }
        for (const DRW_Dictionary& candidate : data.dictionaries) {
            if (candidate.handle != handle)
                continue;
            result = &candidate;
            ++matches;
        }
        return matches == 1u ? result : nullptr;
    };
    const auto associative = [](const dx_data& data, std::uint32_t handle)
            -> const DRW_AssociativeObject* {
        const DRW_AssociativeObject* result = nullptr;
        std::size_t matches = 0u;
        const auto visit = [&result, &matches, handle](
                const auto& objects) {
            for (const DRW_AssociativeObject& object : objects) {
                if (object.handle != handle)
                    continue;
                result = &object;
                ++matches;
            }
        };
        visit(data.dwgAssociativeObjects);
        visit(data.associativeObjects);
        return matches == 1u ? result : nullptr;
    };
    const auto blockName = [](const dx_data& data, std::uint32_t handle)
            -> std::string {
        const DRW_Block_Record* found = nullptr;
        for (const DRW_Block_Record& block : data.blockRecords) {
            if (block.handle != handle)
                continue;
            if (found != nullptr)
                return {};
            found = &block;
        }
        return found == nullptr ? std::string() : found->name;
    };

    const DRW_Dictionary::Entry* rootNodEntry = nullptr;
    for (const DRW_Dictionary::Entry& entry :
         source.namedObjectDictionary.m_entries) {
        if (!keyIs(entry.m_name, "ACAD_ASSOCNETWORK"))
            continue;
        if (rootNodEntry != nullptr)
            return fail("selected associative NOD root is ambiguous");
        rootNodEntry = &entry;
    }
    const DRW_Dictionary* rootDictionary = rootNodEntry == nullptr
        ? nullptr : dictionary(source, rootNodEntry->m_handle);
    if (rootDictionary == nullptr || rootDictionary->m_entries.size() != 1u
        || !keyIs(rootDictionary->m_entries.front().m_name,
                  "ACAD_ASSOCNETWORK"))
        return fail("selected associative root dictionary is incomplete");
    const DRW_AssociativeObject* root = associative(
        source, rootDictionary->m_entries.front().m_handle);
    if (root == nullptr || root->m_recordName != "ACDBASSOCNETWORK"
        || root->m_actions.size() != 3u)
        return fail("selected associative root no longer has its three source branches");

    std::vector<std::uint32_t> selected;
    std::uint32_t excluded = 0u;
    std::uint32_t excludedOwnerDictionary = 0u;
    std::uint32_t excludedSortEnts = 0u;
    std::string excludedOwnerBlock;
    for (const DRW_AssociativeHandleRef& action : root->m_actions) {
        const DRW_AssociativeObject* child = associative(source, action.m_handle);
        const DRW_Dictionary* childDictionary = child == nullptr
            ? nullptr : dictionary(source,
                static_cast<std::uint32_t>(child->parentHandle));
        const DRW_Dictionary* ownerDictionary = childDictionary == nullptr
            ? nullptr : dictionary(source,
                static_cast<std::uint32_t>(childDictionary->parentHandle));
        if (action.m_isOwned || child == nullptr || childDictionary == nullptr
            || ownerDictionary == nullptr
            || child->m_recordName != "ACDBASSOCNETWORK")
            return fail("selected associative root child ownership is invalid");
        const std::string ownerBlock = blockName(
            source, static_cast<std::uint32_t>(ownerDictionary->parentHandle));
        if (ownerBlock == "BLDG" || ownerBlock == "*U2") {
            selected.push_back(action.m_handle);
            continue;
        }
        if (excluded != 0u)
            return fail("selected associative source has multiple excluded branches");
        excluded = action.m_handle;
        excludedOwnerDictionary = ownerDictionary->handle;
        excludedOwnerBlock = ownerBlock;
        for (const DRW_Dictionary::Entry& entry : ownerDictionary->m_entries)
            if (keyIs(entry.m_name, "ACAD_SORTENTS"))
                excludedSortEnts = entry.m_handle;
    }
    if (selected.size() != 2u || excluded == 0u
        || excludedOwnerDictionary == 0u || excludedSortEnts == 0u)
        return fail("selected associative profile lacks two selected branches and excluded SORTENTS owner");
    const DRW_AssociativeObject sourceRoot = *root;
    const DRW_Dictionary sourceExcludedOwner =
        *dictionary(source, excludedOwnerDictionary);
    const auto stamp = std::chrono::steady_clock::now()
                           .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const auto output = std::filesystem::temp_directory_path()
            / ("libdxfrw-civil-selected-assoc-" + std::to_string(stamp)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        const std::string sentinel = "preserve selected associative output\n";
        {
            std::ofstream prior(output, std::ios::binary | std::ios::trunc);
            if (!prior || !(prior << sentinel))
                return fail("could not seed selected associative destination");
        }
        dx_iface exporter;
        if (exporter.fileExportSelectedDwgAssociativeNetworks(
                output.string(), DRW::AC1024, binary, &source,
                root->handle, {DRW::NoHandle}, false))
            return fail("invalid selected child unexpectedly exported");
        {
            std::ifstream prior(output, std::ios::binary);
            const std::string bytes{
                std::istreambuf_iterator<char>(prior),
                std::istreambuf_iterator<char>()};
            if (bytes != sentinel)
                return fail("invalid selected child changed destination");
        }
        if (!exporter.fileExportSelectedDwgAssociativeNetworks(
                output.string(), DRW::AC1024, binary, &source,
                root->handle, selected, true)) {
            std::filesystem::remove(output);
            return fail(std::string("selected physical associative export failed: ")
                + exporter.extensionGraphFailureName() + ": "
                + exporter.extensionGraphFailureDetail());
        }
        bool sourceActionsUnchanged = root->m_actions.size()
            == sourceRoot.m_actions.size();
        for (std::size_t index = 0u;
             sourceActionsUnchanged && index < sourceRoot.m_actions.size();
             ++index)
            sourceActionsUnchanged =
                root->m_actions[index].m_handle
                    == sourceRoot.m_actions[index].m_handle
                && root->m_actions[index].m_isOwned
                    == sourceRoot.m_actions[index].m_isOwned;
        const DRW_Dictionary* liveExcludedOwner = dictionary(
            source, excludedOwnerDictionary);
        bool sourceDictionaryUnchanged = liveExcludedOwner != nullptr
            && liveExcludedOwner->m_entries.size()
                == sourceExcludedOwner.m_entries.size();
        for (std::size_t index = 0u;
             sourceDictionaryUnchanged
                && index < sourceExcludedOwner.m_entries.size(); ++index)
            sourceDictionaryUnchanged =
                liveExcludedOwner->m_entries[index].m_name
                    == sourceExcludedOwner.m_entries[index].m_name
                && liveExcludedOwner->m_entries[index].m_handle
                    == sourceExcludedOwner.m_entries[index].m_handle;
        if (!sourceActionsUnchanged || !sourceDictionaryUnchanged) {
            std::filesystem::remove(output);
            return fail("selected graph export mutated the imported source");
        }

        dx_iface outputReader;
        dx_data readback;
        if (!outputReader.fileImport(output.string(), &readback, false)) {
            std::filesystem::remove(output);
            return fail("selected physical associative DXF did not re-import");
        }
        const DRW_Dictionary* readRootDictionary = nullptr;
        for (const DRW_Dictionary::Entry& entry :
             readback.namedObjectDictionary.m_entries) {
            if (!keyIs(entry.m_name, "ACAD_ASSOCNETWORK"))
                continue;
            if (readRootDictionary != nullptr) {
                std::filesystem::remove(output);
                return fail("selected readback has duplicate associative NOD roots");
            }
            readRootDictionary = dictionary(readback, entry.m_handle);
        }
        if (readRootDictionary == nullptr
            || readRootDictionary->m_entries.size() != 1u) {
            std::filesystem::remove(output);
            return fail("selected readback root dictionary is incomplete");
        }
        const DRW_AssociativeObject* readRoot = associative(
            readback, readRootDictionary->m_entries.front().m_handle);
        if (readRoot == nullptr || readRoot->m_actions.size() != 2u) {
            std::filesystem::remove(output);
            return fail("selected readback did not retain exactly two root branches");
        }
        for (const DRW_AssociativeHandleRef& action : readRoot->m_actions) {
            const DRW_AssociativeObject* child =
                associative(readback, action.m_handle);
            if (action.m_isOwned || child == nullptr
                || child->m_recordName != "ACDBASSOCNETWORK"
                || child->m_owningNetworkHandle != readRoot->handle) {
                std::filesystem::remove(output);
                return fail("selected readback root action is not a closed nested network");
            }
        }
        std::uint32_t readExcludedOwnerHandle = 0u;
        for (const DRW_Block_Record& block : readback.blockRecords)
            if (block.name == excludedOwnerBlock)
                readExcludedOwnerHandle = block.xDictHandle;
        const DRW_Dictionary* readExcludedOwner = readExcludedOwnerHandle == 0u
            ? nullptr : dictionary(readback, readExcludedOwnerHandle);
        bool retainedSortEnts = false;
        bool excludedNetworkEdge = false;
        if (readExcludedOwner != nullptr) {
            for (const DRW_Dictionary::Entry& entry :
                 readExcludedOwner->m_entries) {
                retainedSortEnts = retainedSortEnts
                    || (keyIs(entry.m_name, "ACAD_SORTENTS")
                        && entry.m_handle != 0u
                        && entry.m_handle != DRW::NoHandle);
                excludedNetworkEdge = excludedNetworkEdge
                    || keyIs(entry.m_name, "ACAD_ASSOCNETWORK");
            }
        }
        retainedSortEnts = retainedSortEnts
            && std::any_of(readback.sortEntsTables.begin(),
                readback.sortEntsTables.end(), [readExcludedOwnerHandle](
                    const DRW_SortEntsTable& table) {
                    return table.parentHandle == readExcludedOwnerHandle;
                });
        const std::size_t outputNetworkCount = static_cast<std::size_t>(
            std::count_if(readback.associativeObjects.begin(),
                readback.associativeObjects.end(), [](
                    const DRW_AssociativeObject& object) {
                    return object.m_recordName == "ACDBASSOCNETWORK";
                }));
        if (!retainedSortEnts || excludedNetworkEdge
            || outputNetworkCount != 3u) {
            std::filesystem::remove(output);
            return fail("selected readback did not preserve SORTENTS while excluding the third branch");
        }
        if (!verifySelectedAssociativeEdgeOutput(source, readback, selected,
                                                 output))
            return false;
        std::filesystem::remove(output);
    }
    std::cerr << "AC1024 civil associative selected output passed in ASCII/Binary: "
                 "two complete root branches retained, third branch excluded, "
                 "SORTENTSTABLE retained, invalid-selection refusal and retry.\n";
    return true;
}

bool cellStyleMapExtensionGraph() {
    const auto populate = [](dx_data& data, const std::string& key,
                             std::uint32_t mapParent) {
        populateTypedDwgTableStyleGraph(data);
        DRW_TableStyle& tableStyle = data.tableStyles.front();
        tableStyle.xDictHandle = 0x710u;

        DRW_Dictionary extensionDictionary;
        extensionDictionary.handle = 0x710u;
        extensionDictionary.parentHandle = tableStyle.handle;
        extensionDictionary.m_entries.push_back({key, 0x720u});
        data.dictionaries.push_back(std::move(extensionDictionary));

        DRW_LType lineType;
        lineType.handle = 0x570u;
        lineType.name = "CELLSTYLE_LINE";
        data.lineTypes.push_back(std::move(lineType));

        DRW_CellStyleMap map;
        map.handle = 0x720u;
        map.parentHandle = mapParent;
        DRW_TableStyleCellStyle custom;
        custom.m_type = 1;
        custom.m_hasData = true;
        custom.m_id = 101;
        custom.m_styleClass = 1;
        custom.m_name = "generated-map-style";
        custom.m_backgroundColor = 256;
        custom.m_backgroundColorCmc.m_method = 0xC8u;
        custom.m_contentFormat.m_textStyleHandle = 0x560u;
        custom.m_contentFormat.m_cellAlignment = 1;
        custom.m_contentFormat.m_textHeight = 1.0;
        DRW_TableStyleBorder border;
        border.m_edgeFlags = 1;
        border.m_lineTypeHandle = lineType.handle;
        custom.m_borders.push_back(border);
        map.m_cellStyles.push_back(std::move(custom));
        DRW_TableStyleCellStyle noData;
        noData.m_type = 2;
        noData.m_id = 102;
        noData.m_styleClass = 2;
        noData.m_name = "generated-empty-map-style";
        map.m_cellStyles.push_back(std::move(noData));
        data.cellStyleMaps.push_back(std::move(map));
    };
    static constexpr char canonicalKey[] =
        "ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP";

    dx_data valid;
    populate(valid, canonicalKey, 0x710u);
    dx_iface validGraph;
    if (!DxIfaceExtensionGraphTestAccess::prepare(validGraph, valid, true)
        || DxIfaceExtensionGraphTestAccess::cellStyleMapHandles(validGraph)
            != std::vector<std::uint32_t>{0x720u})
        return fail("rooted TABLESTYLE extension graph did not stage its unique CELLSTYLEMAP");

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch().count();
    const std::filesystem::path directory =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-cellstylemap-graph-" + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(directory, error) || error)
        return fail("CELLSTYLEMAP graph temporary directory unavailable");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } cleanup{directory};
    const auto hasRetainedCellStyleMapCount = [](
            const dx_data& data, const std::string& expected,
            bool requireRawSpelling) {
        if (data.rawCellStyleMaps.size() != 1u)
            return false;
        const DRW_RawDxfObject& raw = data.rawCellStyleMaps.front();
        std::size_t mapCounts = 0u;
        for (std::size_t index = 0; index < raw.groups.size(); ++index) {
            if (raw.groups[index].code() != 90)
                continue;
            ++mapCounts;
            if (mapCounts == 1u)
                return !requireRawSpelling
                    || (raw.hasRawValues
                        && index < raw.rawValues.size()
                        && raw.rawValues[index] == expected);
        }
        return false;
    };
    const auto hasRetainedCellStyleMapString = [](
            const dx_data& data, const std::string& expected) {
        if (data.rawCellStyleMaps.size() != 1u)
            return false;
        const DRW_RawDxfObject& raw = data.rawCellStyleMaps.front();
        return std::any_of(raw.groups.begin(), raw.groups.end(),
            [&expected](const DRW_Variant& group) {
                return group.code() == 300
                    && group.type() == DRW_Variant::STRING
                    && group.c_str() != nullptr
                    && std::string_view(group.c_str()) == expected;
            });
    };
    const auto hasRetainedCellStyleMapClass = [](
            const dx_data& data, std::int32_t styleId,
            std::int32_t styleClass, bool requireRawSpelling) {
        if (data.rawCellStyleMaps.size() != 1u)
            return false;
        const DRW_RawDxfObject& raw = data.rawCellStyleMaps.front();
        for (std::size_t index = 0; index + 4u < raw.groups.size(); ++index) {
            const DRW_Variant& marker = raw.groups[index];
            if (marker.code() != 1 || marker.type() != DRW_Variant::STRING
                || marker.c_str() == nullptr
                || std::string_view(marker.c_str()) != "CELLSTYLE_BEGIN")
                continue;
            const DRW_Variant& id = raw.groups[index + 1u];
            const DRW_Variant& cellClass = raw.groups[index + 2u];
            if (id.code() != 90 || id.type() != DRW_Variant::INTEGER
                || cellClass.code() != 91
                || cellClass.type() != DRW_Variant::INTEGER
                || id.i_val() != styleId
                || cellClass.i_val() != styleClass)
                continue;
            if (!requireRawSpelling)
                return true;
            if (!raw.hasRawValues || index + 2u >= raw.rawValues.size())
                return false;
            std::string_view spelling(raw.rawValues[index + 2u]);
            while (!spelling.empty()
                   && std::isspace(
                       static_cast<unsigned char>(spelling.front())))
                spelling.remove_prefix(1u);
            while (!spelling.empty()
                   && std::isspace(
                       static_cast<unsigned char>(spelling.back())))
                spelling.remove_suffix(1u);
            return spelling == std::to_string(styleClass);
        }
        return false;
    };
    for (const bool binary : {false, true}) {
        dx_data source;
        populate(source, canonicalKey, 0x710u);
        dx_iface writer;
        writer.cData = &source;
        const std::filesystem::path output = directory
            / (binary ? "graph-binary.dxf" : "graph-ascii.dxf");
        if (binary) {
            const std::filesystem::path asciiSeed =
                directory / "graph-binary-seed-ascii.dxf";
            if (!writer.fileExport(asciiSeed.string(), DRW::AC1027, false,
                                   &source, true)
                || !rewriteAsciiObjectGroupValue(
                    asciiSeed, "CELLSTYLEMAP", 90, 0u, "0002"))
                return fail("generated CELLSTYLEMAP ASCII seed could not be prepared for binary replay");
            dx_data asciiSeedData;
            dx_iface asciiSeedReader;
            if (!asciiSeedReader.fileImport(asciiSeed.string(),
                                            &asciiSeedData, false)
                || !hasRetainedCellStyleMapCount(asciiSeedData, "0002", true))
                return fail("noncanonical CELLSTYLEMAP count lexeme was not captured before binary replay");
            dx_iface binarySeedWriter;
            if (!binarySeedWriter.fileExport(output.string(), DRW::AC1027,
                                             true, &asciiSeedData, true))
                return fail("DXF-origin CELLSTYLEMAP could not be replayed to a generated Binary DXF");
        } else if (!writer.fileExport(output.string(), DRW::AC1027, false,
                                      &source, true)
                   || !rewriteAsciiObjectGroupValue(
                       output, "CELLSTYLEMAP", 90, 0u, "0002")) {
            return fail("ASCII CELLSTYLEMAP source could not be generated with a noncanonical count lexeme");
        }

        dx_data readback;
        dx_iface reader;
        const bool graphImported =
            reader.fileImport(output.string(), &readback, false);
        if (!graphImported
            || readback.tableStyles.size() != 1u
            || readback.rawTableStyles.size() != 1u
            || readback.cellStyleMaps.size() != 1u
            || readback.rawCellStyleMaps.size() != 1u
            || readback.cellStyleMaps.front().m_cellStyles.size() != 2u
            || readback.cellStyleMaps.front().m_cellStyles.front().m_id
                != 101
            || readback.cellStyleMaps.front().m_cellStyles.front().m_name
                != "generated-map-style"
            || readback.cellStyleMaps.front().m_cellStyles.front()
                    .m_backgroundColor != 257
            || readback.cellStyleMaps.front().m_cellStyles.front()
                    .m_backgroundColorCmc.m_method != 0u
            || readback.cellStyleMaps.front().m_cellStyles.back().m_id != 102
            || readback.cellStyleMaps.front().m_cellStyles.back().m_name
                != "generated-empty-map-style") {
            return fail(std::string(binary
                ? "Binary CELLSTYLEMAP rooted graph readback failed"
                : "ASCII CELLSTYLEMAP rooted graph readback failed")
                + " imported=" + std::to_string(graphImported)
                + " maps=" + std::to_string(readback.cellStyleMaps.size())
                + " styles=" + std::to_string(
                    readback.cellStyleMaps.empty() ? 0u
                    : readback.cellStyleMaps.front().m_cellStyles.size())
                + " typed-capture-failed="
                + std::to_string(readback.cellStyleMapsCaptureFailed));
        }
        if (!hasRetainedCellStyleMapCount(
                readback, binary ? "2" : "0002", !binary))
            return fail(binary
                ? "Binary CELLSTYLEMAP raw record lost its count field"
                : "ASCII CELLSTYLEMAP import did not retain its exact count spelling");
        const DRW_CellStyleMap& readMap = readback.cellStyleMaps.front();
        const auto extensionDictionary = std::find_if(
            readback.dictionaries.begin(), readback.dictionaries.end(),
            [&readMap](const DRW_Dictionary& dictionary) {
                return dictionary.handle == readMap.parentHandle;
            });
        if (extensionDictionary == readback.dictionaries.end()
            || extensionDictionary->parentHandle
                != readback.tableStyles.front().handle
            || readback.tableStyles.front().xDictHandle
                != extensionDictionary->handle)
            return fail("CELLSTYLEMAP readback lost its TABLESTYLE extension-dictionary owner chain");
        std::size_t canonicalEdges = 0;
        for (const DRW_Dictionary::Entry& entry :
             extensionDictionary->m_entries) {
            if (entry.m_name == canonicalKey
                && entry.m_handle == readMap.handle)
                ++canonicalEdges;
        }
        if (canonicalEdges != 1u)
            return fail("CELLSTYLEMAP readback lost its unique canonical dictionary edge");

        const std::filesystem::path replayedOutput = directory
            / (binary ? "graph-binary-replayed.dxf"
                      : "graph-ascii-replayed.dxf");
        if (!reader.fileExport(replayedOutput.string(), DRW::AC1027, binary,
                               &readback, true))
            return fail(binary
                ? "Binary DXF-origin CELLSTYLEMAP raw replay failed"
                : "ASCII DXF-origin CELLSTYLEMAP raw replay failed");
        dx_data replayed;
        dx_iface replayedReader;
        if (!replayedReader.fileImport(replayedOutput.string(), &replayed,
                                       false)
            || replayed.cellStyleMaps.size() != 1u
            || replayed.rawCellStyleMaps.size() != 1u
            || replayed.cellStyleMaps.front().m_cellStyles.front().m_id
                != 101
            || !hasRetainedCellStyleMapCount(
                replayed, binary ? "2" : "0002", !binary))
            return fail(binary
                ? "Binary DXF-origin CELLSTYLEMAP round-trip lost its typed/raw map"
                : "ASCII DXF-origin CELLSTYLEMAP replay normalized a retained source lexeme");

        readback.cellStyleMaps.front().m_cellStyles.front().m_name =
            "generated-map-style-\xCE\x94-edited";
        readback.cellStyleMaps.front().m_cellStyles.back().m_name =
            "generated-empty-map-style-edited";
        readback.cellStyleMaps.front().m_cellStyles.front().m_styleClass = 2;
        readback.cellStyleMaps.front().m_cellStyles.back().m_styleClass = 0;
        const std::filesystem::path editedOutput = directory
            / (binary ? "graph-binary-name-class-edited.dxf"
                      : "graph-ascii-name-class-edited.dxf");
        if (!reader.fileExport(editedOutput.string(), DRW::AC1027, binary,
                               &readback, true))
            return fail(binary
                ? "Binary DXF-origin CELLSTYLEMAP name/class edits were not merged"
                : "ASCII DXF-origin CELLSTYLEMAP name/class edits were not merged");
        dx_data editedReadback;
        dx_iface editedReader;
        if (!editedReader.fileImport(editedOutput.string(), &editedReadback,
                                     false)
            || editedReadback.cellStyleMaps.size() != 1u
            || editedReadback.cellStyleMaps.front().m_cellStyles.size() != 2u
            || editedReadback.cellStyleMaps.front().m_cellStyles.front().m_name
                != "generated-map-style-\xCE\x94-edited"
            || editedReadback.cellStyleMaps.front().m_cellStyles.back().m_name
                != "generated-empty-map-style-edited"
            || editedReadback.cellStyleMaps.front().m_cellStyles.front()
                    .m_styleClass != 2
            || editedReadback.cellStyleMaps.front().m_cellStyles.back()
                    .m_styleClass != 0)
            return fail(binary
                ? "Binary CELLSTYLEMAP name/class edit lost typed values"
                : "ASCII CELLSTYLEMAP name/class edit lost typed values");
        if (!hasRetainedCellStyleMapString(
                editedReadback, "generated-map-style-\xCE\x94-edited")
            || !hasRetainedCellStyleMapString(
                editedReadback, "generated-empty-map-style-edited")
            || !hasRetainedCellStyleMapCount(
                editedReadback, binary ? "2" : "0002", !binary))
            return fail(binary
                ? "Binary CELLSTYLEMAP name edit lost its raw fields"
                : "ASCII CELLSTYLEMAP name edit lost its raw spelling");
        if (!hasRetainedCellStyleMapClass(
                editedReadback, 101, 2, !binary)
            || !hasRetainedCellStyleMapClass(
                editedReadback, 102, 0, !binary))
            return fail(binary
                ? "Binary CELLSTYLEMAP name/class edit lost raw values"
                : "ASCII CELLSTYLEMAP class edit lost raw spelling");
    }

    const auto verifyDxFOriginMutationRefused = [&](bool editRaw) {
        const std::filesystem::path sourcePath =
            directory / "graph-ascii.dxf";
        dx_data data;
        dx_iface importer;
        if (!importer.fileImport(sourcePath.string(), &data, false))
            return fail("CELLSTYLEMAP mutation control could not import its source");
        if (editRaw) {
            DRW_RawDxfObject& raw = data.rawCellStyleMaps.front();
            const auto group = std::find_if(
                raw.groups.begin(), raw.groups.end(),
                [](const DRW_Variant& value) {
                    return value.code() == 90;
                });
            if (group == raw.groups.end())
                return fail("CELLSTYLEMAP raw mutation control has no count group");
            *group = DRW_Variant(90, std::int32_t{3});
        } else {
            data.cellStyleMaps.front().m_cellStyles.front()
                .m_contentFormat.m_textHeight += 1.0;
        }
        const std::filesystem::path rejectedOutput = directory
            / (editRaw ? "graph-raw-mutated.dxf"
                       : "graph-typed-mutated.dxf");
        dx_iface exporter;
        if (exporter.fileExport(rejectedOutput.string(), DRW::AC1027, false,
                                &data, true)
            || std::filesystem::exists(rejectedOutput))
            return fail(editRaw
                ? "changed CELLSTYLEMAP raw carrier was replayed or published"
                : "changed CELLSTYLEMAP typed projection was replayed or published");
        return true;
    };
    if (!verifyDxFOriginMutationRefused(false)
        || !verifyDxFOriginMutationRefused(true))
        return false;
    dx_data rawClassMutation;
    dx_iface rawClassMutationReader;
    if (!rawClassMutationReader.fileImport(
            (directory / "graph-ascii.dxf").string(),
            &rawClassMutation, false))
        return fail("CELLSTYLEMAP raw-class control could not import its source");
    DRW_RawDxfObject& rawClassMap =
        rawClassMutation.rawCellStyleMaps.front();
    bool rawClassChanged = false;
    for (std::size_t index = 0; index + 2u < rawClassMap.groups.size();
         ++index) {
        const DRW_Variant& marker = rawClassMap.groups[index];
        if (marker.code() != 1 || marker.type() != DRW_Variant::STRING
            || marker.c_str() == nullptr
            || std::string_view(marker.c_str()) != "CELLSTYLE_BEGIN")
            continue;
        DRW_Variant& cellClass = rawClassMap.groups[index + 2u];
        if (cellClass.code() != 91
            || cellClass.type() != DRW_Variant::INTEGER)
            return fail("CELLSTYLEMAP raw-class control has no typed group-91 field");
        cellClass = DRW_Variant(91, std::int32_t{2});
        rawClassChanged = true;
        break;
    }
    const std::filesystem::path rawClassRejected =
        directory / "graph-raw-class-mutated.dxf";
    dx_iface rawClassMutationWriter;
    if (!rawClassChanged
        || rawClassMutationWriter.fileExport(
            rawClassRejected.string(), DRW::AC1027, false,
            &rawClassMutation, true)
        || std::filesystem::exists(rawClassRejected))
        return fail("changed CELLSTYLEMAP raw class carrier was replayed or published");

    dx_data invalidClass;
    dx_iface invalidClassReader;
    if (!invalidClassReader.fileImport(
            (directory / "graph-ascii.dxf").string(),
            &invalidClass, false))
        return fail("CELLSTYLEMAP invalid-class control could not import its source");
    for (const std::int32_t invalidValue : {-1, 3}) {
        invalidClass.cellStyleMaps.front().m_cellStyles.front().m_styleClass =
            invalidValue;
        const std::filesystem::path invalidClassOutput = directory
            / ("graph-invalid-class-" + std::to_string(invalidValue) + ".dxf");
        dx_iface invalidClassWriter;
        if (invalidClassWriter.fileExport(
                invalidClassOutput.string(), DRW::AC1027, false,
                &invalidClass, true)
            || std::filesystem::exists(invalidClassOutput))
            return fail("out-of-domain CELLSTYLEMAP class was published");
    }
    dx_data oversizedName;
    dx_iface oversizedNameReader;
    if (!oversizedNameReader.fileImport(
            (directory / "graph-ascii.dxf").string(),
            &oversizedName, false))
        return fail("CELLSTYLEMAP edited-name limit control could not import its source");
    oversizedName.cellStyleMaps.front().m_cellStyles.front().m_name.assign(
        1024u * 1024u + 1u, 'x');
    const std::filesystem::path oversizedNameOutput = directory
        / "graph-oversized-name.dxf";
    dx_iface oversizedNameWriter;
    if (oversizedNameWriter.fileExport(
            oversizedNameOutput.string(), DRW::AC1027, false,
            &oversizedName, true)
        || std::filesystem::exists(oversizedNameOutput))
        return fail("oversized CELLSTYLEMAP name edit was not refused before publication");
    const auto verifyInvalidEditedName = [&directory, &oversizedName](
            std::string value, const std::string& label) {
        oversizedName.cellStyleMaps.front().m_cellStyles.front().m_name =
            std::move(value);
        const std::filesystem::path rejected = directory
            / ("graph-invalid-name-" + label + ".dxf");
        dx_iface exporter;
        return !exporter.fileExport(rejected.string(), DRW::AC1027, false,
                                    &oversizedName, true)
            && !std::filesystem::exists(rejected);
    };
    if (!verifyInvalidEditedName(
            std::string(1u, static_cast<char>(0xFF)), "utf8")
        || !verifyInvalidEditedName("bad\nname", "line-break")
        || !verifyInvalidEditedName(std::string("bad\0name", 8u), "nul"))
        return fail("invalid UTF-8 or record-control CELLSTYLEMAP name edit was published");

    dx_data convertedVersion;
    dx_iface convertedVersionReader;
    if (!convertedVersionReader.fileImport(
            (directory / "graph-ascii.dxf").string(),
            &convertedVersion, false))
        return fail("CELLSTYLEMAP version-conversion control could not import its source");
    const std::filesystem::path convertedOutput =
        directory / "graph-version-converted.dxf";
    dx_iface convertedVersionWriter;
    if (convertedVersionWriter.fileExport(
            convertedOutput.string(), DRW::AC1024, false,
            &convertedVersion, true)
        || std::filesystem::exists(convertedOutput))
        return fail("DXF-origin CELLSTYLEMAP cross-version replay was not refused before publication");

    dx_data wrongKey;
    populate(wrongKey, "ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP_BAD",
             0x710u);
    dx_iface wrongKeyGraph;
    if (DxIfaceExtensionGraphTestAccess::prepare(
            wrongKeyGraph, wrongKey, true))
        return fail("CELLSTYLEMAP was accepted under a noncanonical dictionary key");

    dx_data wrongOwner;
    populate(wrongOwner, canonicalKey, 0x711u);
    dx_iface wrongOwnerGraph;
    if (DxIfaceExtensionGraphTestAccess::prepare(
            wrongOwnerGraph, wrongOwner, true))
        return fail("CELLSTYLEMAP was accepted with a mismatched dictionary owner");

    dx_data unreachable;
    populate(unreachable, canonicalKey, 0x710u);
    unreachable.dictionaries.back().m_entries.clear();
    dx_iface unreachableGraph;
    if (DxIfaceExtensionGraphTestAccess::prepare(
            unreachableGraph, unreachable, true))
        return fail("unreachable CELLSTYLEMAP was accepted outside the rooted graph");
    return true;
}

bool tableContentStyleRemapFast() {
    const auto stamp=std::chrono::steady_clock::now().time_since_epoch().count();
    std::filesystem::path directory;
    for(unsigned attempt=0u;attempt!=64u;++attempt) {
        const auto candidate=std::filesystem::temp_directory_path()
            / ("libdxfrw-table-style-remap-"+std::to_string(stamp)+"-"+std::to_string(attempt));
        std::error_code error;
        if(std::filesystem::create_directory(candidate,error)){directory=candidate;break;}
        if(error && error!=std::errc::file_exists)break;
    }
    if(directory.empty())return fail("TABLECONTENT style remap scratch directory failed");
    struct Cleanup {std::filesystem::path path;~Cleanup(){std::error_code error;std::filesystem::remove_all(path,error);}} cleanup{directory};
    const auto source=directory/"source.dxf",target=directory/"target.dxf";
    {
        std::ofstream out(source,std::ios::binary);
        out<<"0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
              "0\nSECTION\n2\nOBJECTS\n0\nDICTIONARY\n5\nC\n330\n0\n"
              "100\nAcDbDictionary\n280\n0\n281\n1\n3\nACAD_TABLESTYLE\n350\nC130\n"
              "0\nDICTIONARY\n5\nC130\n330\nC\n100\nAcDbDictionary\n280\n1\n281\n1\n3\nStandard\n360\nC100\n"
              "0\nTABLESTYLE\n5\nC100\n330\nC130\n100\nAcDbTableStyle\n280\n0\n3\nStandard\n"
              "70\n0\n71\n0\n40\n1\n41\n1\n280\n0\n281\n0\n0\nENDSEC\n0\nEOF\n";
        if(!out)return fail("TABLECONTENT style remap source write failed");
    }
    for(const bool binary:{false,true}) {
        dx_iface reader;dx_data data;
        if(!reader.fileImport(source.string(),&data,false) || data.tableStyles.size()!=1u
            || data.tableStyles.front().handle!=0xC100u)return fail("TABLECONTENT style remap source import failed");
        dx_iface writer;writer.cData=&data;writer.currentBlock=data.mBlock;
        DRW_TableContentObject grid;grid.handle=0xC200u;grid.parentHandle=DRW::DwgNamedObjectsDictionaryHandle;
        grid.m_parseComplete=true;grid.m_semanticContentComplete=true;grid.m_content.m_name="generated-grid";
        grid.m_content.m_tableStyleHandle=0xC100u;grid.m_content.m_columns={{"left",12.0},{"right",18.0}};
        grid.m_content.m_rows.resize(2u);
        for(auto& row:grid.m_content.m_rows){row.m_height=5.0;row.m_cells.resize(2u);}
        grid.m_content.m_columns.front().m_styleId=1;grid.m_content.m_rows.front().m_styleId=2;
        grid.m_content.m_rows.front().m_cells.front().m_styleId=3;
        DRW_TableContentObject single=grid;single.handle=0xC201u;
        single.m_content.m_columns.resize(1u);single.m_content.m_rows.resize(1u);
        single.m_content.m_rows.front().m_cells.resize(1u);single.m_content.m_rows.front().m_cells.front().m_styleId=2;
        writer.addTableContent(grid);writer.addTableContent(single);
        if(!writer.fileExport(target.string(),DRW::AC1027,binary,&data,false))return fail("TABLECONTENT style remap export failed");
        std::string style;std::vector<std::string> refs;bool inStyle=false,inContent=false,inSubclass=false;
        for(const auto& tag:attdefWireTags(target,binary)) {
            if(tag.code==0){inStyle=tag.text=="TABLESTYLE";inContent=tag.text=="TABLECONTENT";inSubclass=false;}
            else if(inStyle && tag.code==5)style=tag.text;
            else if(inContent && tag.code==100 && tag.text=="AcDbTableContent")inSubclass=true;
            else if(inContent && inSubclass && tag.code==340)refs.push_back(tag.text);
        }
        if(style.empty() || style=="C100" || refs.size()!=2u || refs[0]!=style || refs[1]!=style)
            return fail("multi-cell TABLECONTENT did not use the remapped TABLESTYLE handle");
        dx_iface rereader;dx_data actual;
        if(!rereader.fileImport(target.string(),&actual,false) || actual.tableStyles.size()!=1u || actual.tableContents.size()!=2u
            || actual.tableContents[0].m_content.m_tableStyleHandle!=actual.tableStyles.front().handle
            || actual.tableContents[1].m_content.m_tableStyleHandle!=actual.tableStyles.front().handle)
            return fail("TABLECONTENT remapped style did not survive fresh readback");
    }
    return true;
}

bool tableContentStyleReferenceCensus() {
    static constexpr char canonicalKey[] =
        "ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP";
    const auto addTable = [](dx_data& data, std::uint32_t tableStyleHandle,
                            std::int32_t columnStyle,
                            std::int32_t rowStyle,
                            std::int32_t cellStyle) {
        DRW_Table table;
        table.handle = 0x850u;
        table.m_hasSemanticContent = true;
        table.m_semanticContentComplete = true;
        table.m_tableStyleHandle = tableStyleHandle;
        table.m_content.m_tableStyleHandle = tableStyleHandle;
        DRW_TableColumn column;
        column.m_styleId = columnStyle;
        table.m_content.m_columns.push_back(column);
        DRW_TableRow row;
        row.m_styleId = rowStyle;
        DRW_TableCell cell;
        cell.m_styleId = cellStyle;
        row.m_cells.push_back(cell);
        table.m_content.m_rows.push_back(row);
        data.tables.push_back(std::move(table));
    };
    const auto addStandaloneContent = [](dx_data& data,
            std::uint32_t tableStyleHandle, std::int32_t columnStyle,
            std::int32_t rowStyle, std::int32_t cellStyle) {
        DRW_TableContentObject content;
        content.handle = 0x860u;
        content.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        content.m_parseComplete = true;
        content.m_semanticContentComplete = true;
        content.m_content.m_name = "generated-standalone-tablecontent";
        content.m_content.m_tableStyleHandle = tableStyleHandle;
        DRW_TableColumn column;
        column.m_styleId = columnStyle;
        content.m_content.m_columns.push_back(column);
        DRW_TableRow row;
        row.m_styleId = rowStyle;
        DRW_TableCell cell;
        cell.m_styleId = cellStyle;
        row.m_cells.push_back(cell);
        content.m_content.m_rows.push_back(std::move(row));
        data.tableContents.push_back(std::move(content));
    };
    const auto addCellStyleMap = [](dx_data& data,
                                   bool duplicateFirstStyle = false,
                                   bool includeR24TableStyle = false) {
        DRW_TableStyle& style = data.tableStyles.front();
        style.xDictHandle = 0x710u;
        DRW_Dictionary extension;
        extension.handle = 0x710u;
        extension.parentHandle = style.handle;
        extension.m_entries.push_back({canonicalKey, 0x720u});
        data.dictionaries.push_back(std::move(extension));
        DRW_CellStyleMap map;
        map.tType = DRW::CELLSTYLEMAP;
        map.handle = 0x720u;
        map.parentHandle = 0x710u;
        for (const std::int32_t id : {101, 102}) {
            DRW_TableStyleCellStyle cellStyle;
            cellStyle.m_type = 1;
            cellStyle.m_id = id;
            cellStyle.m_styleClass = 1;
            map.m_cellStyles.push_back(std::move(cellStyle));
            if (duplicateFirstStyle && id == 101) {
                DRW_TableStyleCellStyle duplicate;
                duplicate.m_type = 1;
                duplicate.m_id = 101;
                duplicate.m_styleClass = 1;
                map.m_cellStyles.push_back(std::move(duplicate));
            }
        }
        if (includeR24TableStyle) {
            DRW_TableStyleCellStyle tableStyle;
            tableStyle.m_type = 5;
            tableStyle.m_id = 4;
            tableStyle.m_styleClass = 2;
            tableStyle.m_name = "generated-table-style";
            map.m_cellStyles.push_back(std::move(tableStyle));
        }
        data.cellStyleMaps.push_back(std::move(map));
    };
    const auto makeData = [](DRW::Version version) {
        dx_data data;
        populateTypedDwgTableStyleGraph(data);
        data.sourceVersion = version;
        return data;
    };
    const auto accepts = [](dx_data& data) {
        dx_iface graph;
        return DxIfaceExtensionGraphTestAccess::prepare(graph, data, true);
    };

    dx_data builtins = makeData(DRW::AC1021);
    addTable(builtins, 0x520u, 1, 2, 3);
    if (!accepts(builtins))
        return fail("built-in TABLECONTENT base-style IDs were not resolved against a rooted TABLESTYLE");
    dx_data standaloneBuiltins = makeData(DRW::AC1021);
    addStandaloneContent(standaloneBuiltins, 0x520u, 1, 2, 3);
    if (!accepts(standaloneBuiltins))
        return fail("standalone built-in TABLECONTENT IDs 1-3 were not resolved against a rooted TABLESTYLE");

    dx_data noBaseStyle = makeData(DRW::AC1021);
    addTable(noBaseStyle, 0u, 0, 0, 0);
    if (!accepts(noBaseStyle))
        return fail("TABLECONTENT zero base-style IDs incorrectly required a TABLESTYLE");

    dx_data custom = makeData(DRW::AC1021);
    addCellStyleMap(custom);
    addTable(custom, 0x520u, 101, 102, 101);
    if (!accepts(custom))
        return fail("column/row/cell custom IDs did not resolve in their owning CELLSTYLEMAP");
    dx_data standaloneCustom = makeData(DRW::AC1021);
    addCellStyleMap(standaloneCustom);
    addStandaloneContent(standaloneCustom, 0x520u, 101, 102, 101);
    if (!accepts(standaloneCustom))
        return fail("standalone custom IDs did not resolve in their owning CELLSTYLEMAP");

    dx_data missingCustom = makeData(DRW::AC1021);
    addCellStyleMap(missingCustom);
    addTable(missingCustom, 0x520u, 101, 102, 103);
    dx_iface retryGraph;
    if (DxIfaceExtensionGraphTestAccess::prepare(
            retryGraph, missingCustom, true))
        return fail("missing custom TABLECONTENT base-style ID was accepted");
    missingCustom.tables.front().m_content.m_rows.front().m_cells.front()
        .m_styleId = 102;
    if (!DxIfaceExtensionGraphTestAccess::prepare(
            retryGraph, missingCustom, true))
        return fail("TABLECONTENT style census did not reset and retry after repairing a missing ID");
    dx_data missingStandaloneCustom = makeData(DRW::AC1021);
    addCellStyleMap(missingStandaloneCustom);
    addStandaloneContent(missingStandaloneCustom, 0x520u, 0, 0, 103);
    dx_iface standaloneRetryGraph;
    if (DxIfaceExtensionGraphTestAccess::prepare(
            standaloneRetryGraph, missingStandaloneCustom, true))
        return fail("missing standalone custom base-style ID was accepted");
    missingStandaloneCustom.tableContents.front().m_content.m_rows.front()
        .m_cells.front().m_styleId = 102;
    if (!DxIfaceExtensionGraphTestAccess::prepare(
            standaloneRetryGraph, missingStandaloneCustom, true))
        return fail("standalone CELLSTYLEMAP census did not reset and retry after ID repair");

    dx_data duplicateCustom = makeData(DRW::AC1021);
    addCellStyleMap(duplicateCustom, true);
    addTable(duplicateCustom, 0x520u, 101, 102, 101);
    if (accepts(duplicateCustom))
        return fail("ambiguous duplicate custom ID in CELLSTYLEMAP was accepted");
    dx_data duplicateStandaloneCustom = makeData(DRW::AC1021);
    addCellStyleMap(duplicateStandaloneCustom, true);
    addStandaloneContent(duplicateStandaloneCustom, 0x520u, 0, 0, 101);
    if (accepts(duplicateStandaloneCustom))
        return fail("ambiguous standalone custom ID in CELLSTYLEMAP was accepted");

    dx_data wrongOwner = makeData(DRW::AC1021);
    addCellStyleMap(wrongOwner);
    addTable(wrongOwner, 0x521u, 101, 102, 101);
    if (accepts(wrongOwner))
        return fail("custom TABLECONTENT IDs resolved through another TABLESTYLE's map");
    dx_data standaloneWrongOwner = makeData(DRW::AC1021);
    addCellStyleMap(standaloneWrongOwner);
    addStandaloneContent(standaloneWrongOwner, 0x521u, 0, 0, 101);
    if (accepts(standaloneWrongOwner))
        return fail("standalone custom ID resolved through another TABLESTYLE's map");

    dx_data noStyleHandle = makeData(DRW::AC1021);
    addTable(noStyleHandle, 0u, 101, 0, 0);
    if (accepts(noStyleHandle))
        return fail("custom TABLECONTENT ID without a TABLESTYLE handle was accepted");
    dx_data standaloneNoStyleHandle = makeData(DRW::AC1021);
    addCellStyleMap(standaloneNoStyleHandle);
    addStandaloneContent(standaloneNoStyleHandle, 0u, 0, 0, 101);
    if (accepts(standaloneNoStyleHandle))
        return fail("standalone custom ID without a TABLESTYLE handle was accepted");

    dx_data reserved = makeData(DRW::AC1021);
    addTable(reserved, 0x520u, 5, 0, 0);
    if (accepts(reserved))
        return fail("reserved TABLECONTENT base-style ID was accepted");
    dx_data standaloneReserved = makeData(DRW::AC1021);
    addStandaloneContent(standaloneReserved, 0x520u, 0, 0, 5);
    if (accepts(standaloneReserved))
        return fail("reserved standalone TABLECONTENT style ID was accepted");

    dx_data r24Builtin = makeData(DRW::AC1024);
    addTable(r24Builtin, 0x520u, 4, 0, 0);
    if (!accepts(r24Builtin))
        return fail("R24 built-in TABLECONTENT style ID 4 was rejected");
    dx_data standaloneR24WithoutMap = makeData(DRW::AC1024);
    addStandaloneContent(standaloneR24WithoutMap, 0x520u, 4, 0, 0);
    if (accepts(standaloneR24WithoutMap))
        return fail("standalone R24 ID 4 without its CELLSTYLEMAP entry was accepted");
    dx_data standaloneR24Builtin = makeData(DRW::AC1024);
    addCellStyleMap(standaloneR24Builtin, false, true);
    addStandaloneContent(standaloneR24Builtin, 0x520u, 4, 0, 0);
    if (!accepts(standaloneR24Builtin))
        return fail("standalone R24 ID 4 with its unique CELLSTYLEMAP entry was rejected");

    dx_data preR24Builtin = makeData(DRW::AC1021);
    addTable(preR24Builtin, 0x520u, 4, 0, 0);
    if (accepts(preR24Builtin))
        return fail("pre-R24 TABLECONTENT style ID 4 was accepted");
    dx_data standalonePreR24Builtin = makeData(DRW::AC1021);
    addCellStyleMap(standalonePreR24Builtin, false, true);
    addStandaloneContent(standalonePreR24Builtin, 0x520u, 4, 0, 0);
    if (accepts(standalonePreR24Builtin))
        return fail("pre-R24 standalone ID 4 was accepted through CELLSTYLEMAP");

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch().count();
    const std::filesystem::path outputDirectory =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-standalone-cellstylemap-" + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(outputDirectory, error) || error)
        return fail("standalone CELLSTYLEMAP output temporary directory unavailable");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } cleanup{outputDirectory};
    for (const auto& profile : {
             std::make_pair(DRW::AC1021, 101),
             std::make_pair(DRW::AC1024, 4)}) {
        for (const bool binary : {false, true}) {
            dx_data data = makeData(profile.first);
            addCellStyleMap(data, false, profile.second == 4);
            addStandaloneContent(data, 0x520u, 0, 0, profile.second);
            dx_iface writer;
            writer.cData = &data;
            writer.currentBlock = data.mBlock;
            const std::filesystem::path output = outputDirectory
                / ("standalone-" + std::to_string(profile.second)
                   + (binary ? "-binary.dxf" : "-ascii.dxf"));
            if (!writer.fileExport(output.string(), profile.first, binary,
                                   &data, true))
                return fail("standalone TABLECONTENT CELLSTYLEMAP output failed");

            const auto tags = attdefWireTags(output, binary);
            std::vector<int> emittedContentStyleIds;
            std::vector<int> emittedMapStyleIds;
            bool inContent = false;
            bool inMap = false;
            bool awaitContentStyleId = false;
            bool awaitMapStyleId = false;
            for (const AttdefWireTag& tag : tags) {
                if (tag.code == 0) {
                    inContent = tag.text == "TABLECONTENT";
                    inMap = tag.text == "CELLSTYLEMAP";
                    awaitContentStyleId = false;
                    awaitMapStyleId = false;
                } else if (inContent && tag.code == 1
                           && tag.text == "TABLECELL_BEGIN") {
                    awaitContentStyleId = true;
                } else if (inMap && tag.code == 1
                           && tag.text == "CELLSTYLE_BEGIN") {
                    awaitMapStyleId = true;
                } else if (awaitContentStyleId && tag.code == 90) {
                    if (tag.kind != AttdefWireTag::Integer)
                        return fail("standalone TABLECONTENT style ID was not an integer");
                    emittedContentStyleIds.push_back(
                        static_cast<int>(tag.integer));
                    awaitContentStyleId = false;
                } else if (awaitMapStyleId && tag.code == 90) {
                    if (tag.kind != AttdefWireTag::Integer)
                        return fail("CELLSTYLEMAP style ID was not an integer");
                    emittedMapStyleIds.push_back(
                        static_cast<int>(tag.integer));
                    awaitMapStyleId = false;
                }
            }
            if (emittedContentStyleIds != std::vector<int>{profile.second}
                || std::find(emittedMapStyleIds.begin(),
                             emittedMapStyleIds.end(), profile.second)
                    == emittedMapStyleIds.end())
                return fail("standalone base-style group 90 did not join the emitted CELLSTYLEMAP ID");

            dx_data readback;
            dx_iface reader;
            if (!reader.fileImport(output.string(), &readback, false)
                || readback.tableContents.size() != 1u
                || readback.tableStyles.size() != 1u
                || readback.cellStyleMaps.size() != 1u
                || readback.tableContents.front().m_content
                    .m_tableStyleHandle != readback.tableStyles.front().handle
                || readback.tableContents.front().m_content.m_rows.front()
                    .m_cells.front().m_styleId != profile.second
                || std::count_if(
                    readback.cellStyleMaps.front().m_cellStyles.begin(),
                    readback.cellStyleMaps.front().m_cellStyles.end(),
                    [&profile](const DRW_TableStyleCellStyle& style) {
                        return style.m_id == profile.second;
                    }) != 1)
                return fail("standalone TABLECONTENT/CELLSTYLEMAP typed readback join failed");

            const std::int32_t supportedStyleId = profile.second;
            data.tableContents.front().m_content.m_rows.front().m_cells.front()
                .m_styleId = 103;
            const std::string sentinel =
                "PRESERVE_STANDALONE_CELLSTYLEMAP_DESTINATION";
            { std::ofstream out(output, std::ios::binary); out << sentinel; }
            if (writer.fileExport(output.string(), profile.first, binary,
                                  &data, false))
                return fail("missing standalone CELLSTYLEMAP ID was accepted");
            if (data.tableContents.front().m_content.m_rows.front()
                    .m_cells.front().m_styleId != 103)
                return fail("standalone CELLSTYLEMAP refusal changed caller style ID");
            { std::ifstream in(output, std::ios::binary);
              if (std::string(std::istreambuf_iterator<char>(in), {})
                  != sentinel)
                  return fail("missing standalone CELLSTYLEMAP ID replaced destination"); }
            data.tableContents.front().m_content.m_rows.front().m_cells.front()
                .m_styleId = supportedStyleId;
            if (!writer.fileExport(output.string(), profile.first, binary,
                                   &data, false))
                return fail("standalone CELLSTYLEMAP same-adapter retry failed");
            dx_data retryReadback;
            dx_iface retryReader;
            if (!retryReader.fileImport(output.string(), &retryReadback, false)
                || retryReadback.tableContents.size() != 1u
                || retryReadback.tableContents.front().m_content.m_rows.front()
                    .m_cells.front().m_styleId != supportedStyleId)
                return fail("standalone CELLSTYLEMAP retry did not publish corrected style ID");
        }
    }
    return true;
}

bool cellStyleMapDxfWriter() {
    if (!cellStyleMapExtensionGraph())
        return false;
    class DirectWriter final : public dx_iface {
    public:
        DRW_CellStyleMap first;
        DRW_CellStyleMap second;
        bool emitted{false};

        void writeBlocks() override {
            dxfW->addDxfWriteHandleRemap(0xD001u, 0xD101u);
            dxfW->addDxfWriteHandleRemap(0xD002u, 0xD102u);
        }

        void writeObjects() override {
            emitted = dxfW->writeCellStyleMap(&first);
            if (!emitted) {
                const DRW_OperationDiagnostic diagnostic =
                    dxfW->getLastDiagnostic();
                std::cerr << "CELLSTYLEMAP diagnostic: " << diagnostic.code
                          << ": " << diagnostic.message << '\n';
                return;
            }
            emitted = dxfW->writeCellStyleMap(&second);
        }
    };

    const auto makeFirst = []() {
        DRW_CellStyleMap map;
        map.handle = 0xDA01u;
        map.parentHandle = 0xCu;
        DRW_TableStyleCellStyle custom;
        custom.m_type = 1;
        custom.m_hasData = true;
        custom.m_propertyOverrideFlags = 0x420u;
        custom.m_mergeFlags = 0x8000u;
        custom.m_backgroundColor = 4;
        custom.m_backgroundColorCmc.m_rgb = 0xDADADA;
        custom.m_backgroundColorCmc.m_name = "Cloud White";
        custom.m_backgroundColorCmc.m_bookName = "Generated Background";
        // DXF carries the RGB and book name, so the absent source method is
        // normalized to C2 by the parser on readback.
        custom.m_backgroundColorCmc.m_method = 0u;
        custom.m_backgroundColorCmc.m_flags = 0x03u;
        custom.m_contentLayout = 1u;
        DRW_TableStyleContentFormat& format = custom.m_contentFormat;
        format.m_propertyOverrideFlags = 0x121u;
        format.m_propertyFlags = 0x100u;
        format.m_valueDataType = 1;
        format.m_valueUnitType = 2;
        format.m_valueFormatString = "generated-format";
        format.m_rotation = 1.25;
        format.m_blockScale = 2.0;
        format.m_cellAlignment = 5;
        format.m_contentColor = 7;
        format.m_contentColorCmc.m_rgb = 0x123456;
        format.m_contentColorCmc.m_name = "generated-content-color";
        format.m_contentColorCmc.m_bookName = "generated-book";
        format.m_contentColorCmc.m_method = 0xC2u;
        format.m_textStyleHandle = 0xD001u;
        format.m_textHeight = 2.5;
        custom.m_marginOverrideFlags = 1;
        custom.m_verticalMargin = 1.0;
        custom.m_horizontalMargin = 2.0;
        custom.m_bottomMargin = 3.0;
        custom.m_rightMargin = 4.0;
        custom.m_marginHorizontalSpacing = 5.0;
        custom.m_marginVerticalSpacing = 6.0;
        DRW_TableStyleBorder border;
        border.m_edgeFlags = 1;
        border.m_propertyOverrideFlags = 0x1F;
        border.m_borderType = 1;
        border.m_color = 5;
        border.m_colorCmc.m_rgb = 0xABCDEF;
        border.m_colorCmc.m_name = "Olive";
        border.m_colorCmc.m_bookName = "Generated Border";
        border.m_colorCmc.m_method = 0xC2u;
        border.m_colorCmc.m_flags = 0x03u;
        border.m_lineWeight = 25;
        border.m_lineTypeHandle = 0xD002u;
        border.m_visible = 1;
        border.m_doubleLineSpacing = 0.5;
        custom.m_borders.push_back(border);
        custom.m_borders.emplace_back(); // zero edge mask is a real slot.
        custom.m_id = 101;
        custom.m_styleClass = 1;
        custom.m_name = "generated-custom-style";
        map.m_cellStyles.push_back(custom);

        DRW_TableStyleCellStyle noData;
        noData.m_type = 2;
        noData.m_id = 102;
        noData.m_styleClass = 2;
        noData.m_name = "generated-empty-style";
        map.m_cellStyles.push_back(noData);
        return map;
    };
    const auto readMaps = [](const std::filesystem::path& path, bool binary,
            std::vector<std::vector<std::pair<int, std::string>>>& maps) {
        std::ifstream input(path, std::ios::binary);
        if (!input)
            return false;
        if (binary)
            input.seekg(22);
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        std::vector<std::pair<int, std::string>>* current = nullptr;
        int code = 0;
        while (reader->readRec(&code)) {
            if (code == 0) {
                const std::string type = reader->getString();
                current = nullptr;
                if (type == "CELLSTYLEMAP") {
                    maps.emplace_back();
                    current = &maps.back();
                } else if (!maps.empty()) {
                    break;
                }
            } else if (current != nullptr) {
                std::string value;
                if (code == 1 || code == 5 || code == 100 || code == 102
                    || code == 300 || code == 301 || code == 302
                    || code == 309 || code == 330 || code == 340
                    || code == 430 || code == 431) {
                    value = reader->getString();
                } else if (code == 40 || code == 140 || code == 144) {
                    value = std::to_string(reader->getDouble());
                } else {
                    value = std::to_string(reader->getInt32());
                }
                current->emplace_back(code, std::move(value));
            }
        }
        return maps.size() == 2u;
    };

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch().count();
    const std::filesystem::path directory =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-cellstylemap-writer-" + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(directory, error) || error)
        return fail("CELLSTYLEMAP writer temporary directory unavailable");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } cleanup{directory};

    for (const bool binary : {false, true}) {
        DirectWriter writer;
        writer.first = makeFirst();
        writer.second.handle = 0xDA02u;
        writer.second.parentHandle = 0xCu;
        DRW_TableStyleCellStyle builtIn;
        builtIn.m_type = 1;
        builtIn.m_id = 3;
        builtIn.m_styleClass = 0;
        builtIn.m_name = "generated-data-style";
        writer.second.m_cellStyles.push_back(builtIn);
        dx_data source;
        const std::filesystem::path output = directory
            / (binary ? "cellstylemap-binary.dxf" : "cellstylemap-ascii.dxf");
        const std::string refusalSentinel =
            "preserve CELLSTYLEMAP CMC refusal destination\n";
        const auto seedRefusalSentinel = [&]() {
            std::ofstream prior(output, std::ios::binary | std::ios::trunc);
            return prior && static_cast<bool>(prior << refusalSentinel);
        };
        const auto refusalDestinationIsPreserved = [&]() {
            std::ifstream prior(output, std::ios::binary);
            const std::string contents{
                std::istreambuf_iterator<char>{prior}, {}};
            return prior.good() || prior.eof()
                ? contents == refusalSentinel : false;
        };
        if (!seedRefusalSentinel())
            return fail("could not seed CELLSTYLEMAP CMC refusal destination");
        DRW_TableStyleContentFormat& firstContent =
            writer.first.m_cellStyles.front().m_contentFormat;
        const std::uint8_t savedContentMethod =
            firstContent.m_contentColorCmc.m_method;
        const int savedContentRgb = firstContent.m_contentColorCmc.m_rgb;
        firstContent.m_contentColorCmc.m_method = 0u;
        firstContent.m_contentColorCmc.m_rgb = -1;
        if (writer.fileExport(output.string(), DRW::AC1027, binary,
                              &source, false)
            || !refusalDestinationIsPreserved())
            return fail("CELLSTYLEMAP accepted a method-zero color-book name without an RGB base or replaced the destination");
        firstContent.m_contentColorCmc.m_rgb = savedContentRgb;
        firstContent.m_contentColorCmc.m_method = savedContentMethod;
        if (!writer.fileExport(output.string(), DRW::AC1027, binary,
                               &source, false) || !writer.emitted)
            return fail(binary
                ? "binary CELLSTYLEMAP writer failed"
                : "ASCII CELLSTYLEMAP writer failed");

        std::vector<std::vector<std::pair<int, std::string>>> maps;
        if (!readMaps(output, binary, maps))
            return fail("CELLSTYLEMAP writer did not emit two readable objects");
        dx_data typedReadback;
        dx_iface typedReader;
        if (!typedReader.fileImport(output.string(), &typedReadback, false)
            || typedReadback.cellStyleMapsCaptureFailed
            || typedReadback.cellStyleMaps.size() != 2u
            || typedReadback.rawCellStyleMaps.size() != 2u
            || typedReadback.cellStyleMaps.front().m_cellStyles.size() != 2u
            || typedReadback.cellStyleMaps.front().m_cellStyles[0].m_id != 101
            || typedReadback.cellStyleMaps.front().m_cellStyles[0].m_name
                != "generated-custom-style"
            || typedReadback.cellStyleMaps.front().m_cellStyles[0]
                    .m_contentFormat.m_textStyleHandle != 0xD101u
            || typedReadback.cellStyleMaps.front().m_cellStyles[0]
                    .m_backgroundColorCmc.m_rgb != 0xDADADA
            || typedReadback.cellStyleMaps.front().m_cellStyles[0]
                    .m_backgroundColorCmc.m_name != "Cloud White"
            || typedReadback.cellStyleMaps.front().m_cellStyles[0]
                    .m_backgroundColorCmc.m_bookName != "Generated Background"
            || typedReadback.cellStyleMaps.front().m_cellStyles[0]
                    .m_backgroundColorCmc.m_method != 0xC2u
            || typedReadback.cellStyleMaps.front().m_cellStyles[0]
                    .m_backgroundColorCmc.m_flags != 0x03u
            || typedReadback.cellStyleMaps.front().m_cellStyles[0]
                    .m_contentFormat.m_contentColorCmc.m_rgb != 0x123456
            || typedReadback.cellStyleMaps.front().m_cellStyles[0]
                    .m_contentFormat.m_contentColorCmc.m_name
                != "generated-content-color"
            || typedReadback.cellStyleMaps.front().m_cellStyles[0]
                    .m_contentFormat.m_contentColorCmc.m_bookName
                != "generated-book"
            || typedReadback.cellStyleMaps.front().m_cellStyles[0]
                    .m_contentFormat.m_contentColorCmc.m_method != 0xC2u
            || typedReadback.cellStyleMaps.front().m_cellStyles[0]
                    .m_contentFormat.m_contentColorCmc.m_flags != 0x03u
            || typedReadback.cellStyleMaps.front().m_cellStyles[0]
                    .m_contentFormat.m_propertyOverrideFlags != 0x121u
            || typedReadback.cellStyleMaps.front().m_cellStyles[0]
                    .m_contentFormat.m_propertyFlags != 0x100u
            || typedReadback.cellStyleMaps.front().m_cellStyles[0]
                    .m_borders[0].m_lineWeight != 25
            || typedReadback.cellStyleMaps.front().m_cellStyles[0]
                    .m_borders[0].m_lineTypeHandle != 0xD102u
            || typedReadback.cellStyleMaps.front().m_cellStyles[0]
                    .m_borders[0].m_colorCmc.m_rgb != 0xABCDEF
            || typedReadback.cellStyleMaps.front().m_cellStyles[0]
                    .m_borders[0].m_colorCmc.m_name != "Olive"
            || typedReadback.cellStyleMaps.front().m_cellStyles[0]
                    .m_borders[0].m_colorCmc.m_bookName != "Generated Border"
            || typedReadback.cellStyleMaps.front().m_cellStyles[0]
                    .m_borders[0].m_colorCmc.m_method != 0xC2u
            || typedReadback.cellStyleMaps.front().m_cellStyles[0]
                    .m_borders[0].m_colorCmc.m_flags != 0x03u
            || typedReadback.cellStyleMaps.front().m_cellStyles[1].m_id
                != 102
            || typedReadback.cellStyleMaps.back().m_cellStyles.front().m_id
                != 3)
            return fail(binary
                ? "binary CELLSTYLEMAP typed/raw DXF readback failed"
                : "ASCII CELLSTYLEMAP typed/raw DXF readback failed");
        const auto hasGroup = [](const auto& groups, int code,
                                 const std::string& value) {
            return std::find(groups.begin(), groups.end(),
                std::make_pair(code, value)) != groups.end();
        };
        const auto hasSequence = [](const auto& groups, const auto& sequence) {
            return std::search(groups.begin(), groups.end(),
                               sequence.begin(), sequence.end())
                != groups.end();
        };
        const auto markerSequence = [](const auto& groups) {
            std::vector<std::pair<int, std::string>> markers;
            for (const auto& group : groups) {
                if ((group.first == 1 || group.first == 300
                     || group.first == 301 || group.first == 302
                     || group.first == 309)
                    && (group.second == "CELLSTYLE"
                        || group.second == "TABLEFORMAT_BEGIN"
                        || group.second == "CONTENTFORMAT"
                        || group.second == "CONTENTFORMAT_BEGIN"
                        || group.second == "CONTENTFORMAT_END"
                        || group.second == "MARGIN"
                        || group.second == "CELLMARGIN_BEGIN"
                        || group.second == "CELLMARGIN_END"
                        || group.second == "GRIDFORMAT"
                        || group.second == "GRIDFORMAT_BEGIN"
                        || group.second == "GRIDFORMAT_END"
                        || group.second == "TABLEFORMAT_END"
                        || group.second == "CELLSTYLE_BEGIN"
                        || group.second == "CELLSTYLE_END"))
                    markers.push_back(group);
            }
            return markers;
        };
        const std::vector<std::pair<int, std::string>> expectedMarkers = {
            {300, "CELLSTYLE"}, {1, "TABLEFORMAT_BEGIN"},
            {300, "CONTENTFORMAT"}, {1, "CONTENTFORMAT_BEGIN"},
            {309, "CONTENTFORMAT_END"}, {301, "MARGIN"},
            {1, "CELLMARGIN_BEGIN"}, {309, "CELLMARGIN_END"},
            {302, "GRIDFORMAT"}, {1, "GRIDFORMAT_BEGIN"},
            {309, "GRIDFORMAT_END"}, {309, "GRIDFORMAT_END"},
            {309, "TABLEFORMAT_END"}, {1, "CELLSTYLE_BEGIN"},
            {309, "CELLSTYLE_END"},
            {300, "CELLSTYLE"}, {1, "TABLEFORMAT_BEGIN"},
            {309, "TABLEFORMAT_END"}, {1, "CELLSTYLE_BEGIN"},
            {309, "CELLSTYLE_END"}};
        const auto actualMarkers = markerSequence(maps.front());
        if (actualMarkers != expectedMarkers) {
            std::cerr << "CELLSTYLEMAP marker sequence mismatch:";
            for (const auto& marker : actualMarkers)
                std::cerr << " {" << marker.first << "," << marker.second << "}";
            std::cerr << '\n';
        }
        if (actualMarkers != expectedMarkers
            || !hasGroup(maps.front(), 90, "2")
            || !hasGroup(maps.front(), 90, "101")
            || !hasGroup(maps.front(), 90, "102")
            || !hasSequence(maps.front(), std::vector<std::pair<int, std::string>>{
                   {300, "CONTENTFORMAT"}, {1, "CONTENTFORMAT_BEGIN"},
                   {90, "289"}, {91, "256"}})
            || !hasSequence(maps.front(), std::vector<std::pair<int, std::string>>{
                   {62, "4"}, {420, "14342874"},
                   {430, "Generated Background$Cloud White"}})
            || !hasSequence(maps.front(), std::vector<std::pair<int, std::string>>{
                   {62, "7"}, {420, "1193046"},
                   {430, "generated-book$generated-content-color"}})
            || !hasSequence(maps.front(), std::vector<std::pair<int, std::string>>{
                   {62, "5"}, {420, "11259375"},
                   {430, "Generated Border$Olive"}})
            || !hasGroup(maps.front(), 92, "25")
            || std::any_of(maps.front().begin(), maps.front().end(),
                [](const auto& group) { return group.first == 431; })
            || !hasGroup(maps.front(), 300, "generated-custom-style")
            || !hasGroup(maps.back(), 300, "generated-data-style")
            || !hasGroup(maps.front(), 340, "D101")
            || !hasGroup(maps.front(), 340, "D102")
            || !hasGroup(maps.back(), 90, "1")
            || !hasGroup(maps.back(), 90, "3"))
            return fail(binary
                ? "binary CELLSTYLEMAP wire groups differ from the documented schema"
                : "ASCII CELLSTYLEMAP wire groups differ from the documented schema");

        DRW_TableStyleCmcColor& invalidColor = writer.first.m_cellStyles[0]
            .m_contentFormat.m_contentColorCmc;
        const std::string originalName = invalidColor.m_name;
        const std::string originalBookName = invalidColor.m_bookName;
        DRW_TableStyleContentFormat& invalidContentFormat =
            writer.first.m_cellStyles[0].m_contentFormat;
        const std::uint32_t originalContentOverrideFlags =
            invalidContentFormat.m_propertyOverrideFlags;
        const std::uint32_t originalContentPropertyFlags =
            invalidContentFormat.m_propertyFlags;
        DRW_TableStyleBorder& invalidBorder = writer.first.m_cellStyles[0]
            .m_borders[0];
        const int originalLineWeight = invalidBorder.m_lineWeight;
        const std::string sentinel = "PRESERVE_CELLSTYLEMAP_CMC_DESTINATION";
        { std::ofstream out(output, std::ios::binary); out << sentinel; }
        const auto refusalPreservesState = [&](const std::string& name,
                                                const std::string& bookName,
                                                int lineWeight,
                                                std::uint32_t contentOverrideFlags,
                                                std::uint32_t contentPropertyFlags) {
            if (writer.fileExport(output.string(), DRW::AC1027, binary,
                                  &source, false))
                return false;
            std::ifstream in(output, std::ios::binary);
            return std::string(std::istreambuf_iterator<char>(in), {})
                    == sentinel
                && invalidColor.m_name == name
                && invalidColor.m_bookName == bookName
                && invalidBorder.m_lineWeight == lineWeight
                && invalidContentFormat.m_propertyOverrideFlags
                    == contentOverrideFlags
                && invalidContentFormat.m_propertyFlags
                    == contentPropertyFlags;
        };
        invalidColor.m_name = "invalid$name";
        if (!refusalPreservesState("invalid$name", originalBookName,
                                   originalLineWeight,
                                   originalContentOverrideFlags,
                                   originalContentPropertyFlags))
            return fail("ambiguous CMC entry name was accepted or mutated state");
        invalidColor.m_name = originalName;
        invalidColor.m_bookName = "invalid$book";
        if (!refusalPreservesState(originalName, "invalid$book",
                                   originalLineWeight,
                                   originalContentOverrideFlags,
                                   originalContentPropertyFlags))
            return fail("ambiguous CMC book name was accepted or mutated state");
        invalidColor.m_bookName = originalBookName;
        invalidColor.m_name.clear();
        if (!refusalPreservesState("", originalBookName, originalLineWeight,
                                   originalContentOverrideFlags,
                                   originalContentPropertyFlags))
            return fail("book-only CMC color was accepted or mutated state");
        invalidColor.m_name = originalName;
        invalidBorder.m_lineWeight = 26;
        if (!refusalPreservesState(originalName, originalBookName, 26,
                                   originalContentOverrideFlags,
                                   originalContentPropertyFlags))
            return fail("invalid CELLSTYLEMAP lineweight was accepted or mutated state");
        invalidBorder.m_lineWeight = -4;
        if (!refusalPreservesState(originalName, originalBookName, -4,
                                   originalContentOverrideFlags,
                                   originalContentPropertyFlags))
            return fail("internal CELLSTYLEMAP lineweight was accepted or mutated state");
        invalidBorder.m_lineWeight = -2;
        invalidContentFormat.m_propertyOverrideFlags = 0x21u;
        if (!refusalPreservesState(originalName, originalBookName, -2,
                                   0x21u, originalContentPropertyFlags))
            return fail("AutoScale property without override was accepted or mutated state");
        invalidContentFormat.m_propertyOverrideFlags =
            originalContentOverrideFlags;
        if (!writer.fileExport(output.string(), DRW::AC1027, binary,
                               &source, false))
            return fail("same-adapter CELLSTYLEMAP retry failed");
        dx_data retried;
        dx_iface retryReader;
        if (!retryReader.fileImport(output.string(), &retried, false)
            || retried.cellStyleMaps.size() != 2u
            || retried.cellStyleMaps.front().m_cellStyles[0]
                    .m_contentFormat.m_contentColorCmc.m_bookName
                != "generated-book"
            || retried.cellStyleMaps.front().m_cellStyles[0]
                    .m_borders[0].m_lineWeight != -2)
            return fail("corrected CMC retry readback differs");
    }

    // ID 4 is the R24 addition; refusal at AC1021 must remain atomic.
    DirectWriter versioned;
    versioned.first = makeFirst();
    versioned.first.m_cellStyles.front().m_id = 4;
    versioned.second.handle = 0xDA02u;
    versioned.second.parentHandle = 0xCu;
    dx_data source;
    const std::filesystem::path output = directory / "cellstylemap-r21.dxf";
    if (versioned.fileExport(output.string(), DRW::AC1021, false,
                             &source, false) || std::filesystem::exists(output))
        return fail("pre-R24 CELLSTYLEMAP writer accepted built-in style ID 4");
    versioned.first.m_cellStyles.front().m_id = 101;
    if (!versioned.fileExport(output.string(), DRW::AC1021, false,
                              &source, false) || !versioned.emitted)
        return fail("same CELLSTYLEMAP writer did not retry after ID repair");
    // The declared DXF revision, not the codec's normalized UTF8 tier,
    // controls built-in ID 4 on readback as well as on write.
    versioned.first.m_cellStyles.front().m_id = 4;
    for (const auto revision : {DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        for (const bool binary : {false, true}) {
            dx_data readback;
            dx_iface reader;
            if (!versioned.fileExport(output.string(), revision, binary,
                                      &source, false)
                || !reader.fileImport(output.string(), &readback, false)
                || readback.sourceVersion != revision
                || readback.cellStyleMaps.size() != 2u
                || readback.cellStyleMaps.front().m_cellStyles.front().m_id != 4)
                return fail("R24+ CELLSTYLEMAP ID-4 writer/readback failed");
        }
    }
    return true;
}
}
