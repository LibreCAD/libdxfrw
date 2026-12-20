/******************************************************************************
**  dwg2dxf - Program to convert dwg/dxf to dxf(ascii & binary)              **
**                                                                           **
**  Copyright (C) 2015 José F. Soriano, rallazz@gmail.com                    **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/

#line 104
namespace {
namespace point_cloud_source {
using Physical = DRW_DxfPhysicalEntitySource;

const Physical* findRecord(const std::vector<Physical>& records,
                           const DRW_DxfPhysicalRecordSpan& begin) {
    const auto found = std::lower_bound(records.begin(), records.end(),
        begin.ordinal, [](const Physical& record, std::size_t ordinal) {
            return record.marker.ordinal < ordinal;
        });
    return found != records.end()
            && found->marker.ordinal == begin.ordinal
        ? &*found : nullptr;
}

template<typename Visit>
bool visitEntities(const dx_data& data, Visit visit, bool skipNullBlocks = false) {
    std::unordered_set<const dx_ifaceBlock*> scanned;
    const auto scan = [&](const dx_ifaceBlock* block) {
        if (!block)
            return skipNullBlocks;
        if (!scanned.insert(block).second)
            return true;
        for (const DRW_Entity* entity : block->ent) {
            if (!entity || !visit(*entity))
                return false;
        }
        return true;
    };
    return scan(data.mBlock) && std::all_of(data.blocks.begin(), data.blocks.end(), scan);
}

// Erasing a matched handle rejects duplicate callbacks, including a callback
// from a BLOCK that already appeared in ENTITIES. The inventory must end empty.
template<typename Cloud>
struct Inventory {
    static constexpr bool extended = std::is_same_v<Cloud, DRW_PointCloudEx>;
    static constexpr auto type = extended ? DRW::POINTCLOUDEX : DRW::POINTCLOUD;
    std::unordered_map<std::uint32_t, const Cloud*> pending;

    bool collect(const dx_data& data) {
        return visitEntities(data, [&](const DRW_Entity& entity) {
            if (entity.eType != type)
                return true;
            const auto* cloud = dynamic_cast<const Cloud*>(&entity);
            return cloud && typeid(entity) == typeid(Cloud)
                && cloud->handle != 0u && cloud->handle != DRW::NoHandle
                && pending.emplace(cloud->handle, cloud).second;
        });
    }

    bool bind(const Cloud& original, DRW::Version version) {
        const auto emitted = pending.find(original.handle);
        if (emitted == pending.end() || original.parentHandle != emitted->second->parentHandle)
            return false;
        if constexpr (extended) {
            if (!pointCloudExModelEqual(original, *emitted->second, version))
                return false;
        } else if (!pointCloudModelEqual(original, *emitted->second, version)) {
            return false;
        }
        pending.erase(emitted);
        return true;
    }

    template<typename Scope>
    const char* bindEntities(const Scope& scope, const dx_data& data,
                             std::uint64_t containerId, bool allowDefinitionReferences) {
        using Callback = DRW_DxfEntitiesCallback;
        constexpr auto callback = extended ? Callback::addPointCloudEx : Callback::addPointCloud;
        constexpr auto name = extended ? "POINTCLOUDEX" : "POINTCLOUD";
        const auto& certificate = scope.certificate;
        if (scope.container != &data
            || scope.generation != data.importGeneration
            || scope.containerId != containerId
            || !scope.physical || !scope.delivery || !scope.observed
            || !scope.context || !certificate
            || certificate->container != &data
            || certificate->generation != scope.generation
            || certificate->containerId != scope.containerId
            || certificate->section != scope.section
            || certificate->physical.get() != scope.physical.get()
            || certificate->delivery.get() != scope.delivery.get()
            || certificate->observed.get() != scope.observed.get()
            || scope.physical->status
                != DRW_DxfEntitiesSource::Status::Complete
            || scope.delivery->status
                != DRW_DxfEntitiesDeliverySource::Status::Complete
            || scope.delivery->completedEvents
                != scope.delivery->events.size()
            || scope.observed->size() != scope.delivery->events.size()
            || scope.physical->version != data.sourceVersion
            || scope.delivery->version != scope.physical->version
            || scope.delivery->binary != scope.physical->binary
            || !scope.context->captured
            || scope.context->sourceVersion != scope.physical->version
            || scope.context->binary != scope.physical->binary) {
            return extended
                ? "DXF ENTITIES source/delivery ownership is incomplete"
                : "DXF ENTITIES POINTCLOUD source/delivery ownership is incomplete";
        }
        std::unordered_set<std::size_t> matchedPhysical;
        for (std::size_t i = 0u; i < scope.delivery->events.size(); ++i) {
            const auto& event = scope.delivery->events[i];
            if (event.callback != callback)
                continue;
            const auto& observed = (*scope.observed)[i];
            if (event.origin
                    != DRW_DxfEntitiesDeliveryEvent::Origin::Parser
                || event.dispatch >= scope.delivery->dispatches.size()
                || !event.hasValue
                || event.entityType
                    != static_cast<std::int32_t>(type)
                || !observed.valueObserved || observed.modelUnavailable
                || !observed.model) {
                return extended
                    ? "DXF ENTITIES POINTCLOUDEX event lacks an exact typed callback"
                    : "DXF ENTITIES POINTCLOUD event lacks an exact typed callback";
            }
            const auto& dispatch =
                scope.delivery->dispatches[event.dispatch];
            if (dispatch.events != 1u || dispatch.firstEvent != i) {
                return extended
                    ? "DXF ENTITIES POINTCLOUDEX dispatch is not one-to-one"
                    : "DXF ENTITIES POINTCLOUD dispatch is not one-to-one";
            }
            const Physical* record = findRecord(
                scope.physical->records, dispatch.begin);
            if (record == nullptr
                || !pointCloudExDispatchMatchesRecord(
                    *record, dispatch.begin, dispatch.end)
                || !pointCloudPhysicalRecordValid(*record, name, data.sourceVersion,
                                                  scope.physical->binary)
                || !matchedPhysical.insert(record->marker.ordinal).second) {
                return extended
                    ? "DXF ENTITIES POINTCLOUDEX event does not bind to one complete physical record"
                    : "DXF ENTITIES POINTCLOUD event does not bind to one complete physical record";
            }
            const DRW_Entity& observedModel = *observed.model;
            const auto* cloud = dynamic_cast<const Cloud*>(&observedModel);
            const bool identified = cloud && typeid(observedModel) == typeid(Cloud)
                && cloud->handle == event.handle && cloud->parentHandle == event.owner;
            if constexpr (extended) {
                if (!identified || !pointCloudExSourceFieldProfileComplete(
                        *record, *cloud, data.sourceVersion, scope.physical->binary)
                    || !bind(*cloud, data.sourceVersion))
                    return "DXF ENTITIES POINTCLOUDEX fields are outside the bounded profile or differ from its emitted model";
            } else {
                if (!identified)
                    return "DXF ENTITIES POINTCLOUD callback identity or owner differs from its dispatch";
                if (!pointCloudSourceFieldProfileComplete(
                        *record, *cloud, data.sourceVersion, scope.physical->binary,
                        allowDefinitionReferences))
                    return allowDefinitionReferences
                        ? "DXF ENTITIES POINTCLOUD fields or definition/reactor references are outside the classic graph profile"
                        : "DXF ENTITIES POINTCLOUD fields are outside the reference-free field profile";
                if (!bind(*cloud, data.sourceVersion))
                    return "DXF ENTITIES POINTCLOUD callback differs from its emitted model";
            }
        }
        for (const Physical& record : scope.physical->records) {
            if (dx_block_membership::equal(record.name, name)
                && matchedPhysical.count(record.marker.ordinal) != 1u) {
                return extended
                    ? "DXF ENTITIES POINTCLOUDEX physical record has no unique typed callback"
                    : "DXF ENTITIES POINTCLOUD physical record has no unique typed callback";
            }
        }
        return nullptr;
    }
};

template<typename Source>
const char* bindExBlocks(const Source& source, const dx_data& data,
                         Inventory<DRW_PointCloudEx>& inventory) {
    using BlockCallback = DRW_DxfBlockCallback;
    for (const auto& blockEntry : source.blockSources) {
        const auto& row = blockEntry.second;
        if (!row.children || !row.delivery) {
            if (row.deliveryExpected) {
                return "DXF BLOCK POINTCLOUDEX source scope was not fully captured";
            }
            continue;
        }
        if (!row.closed || !row.beginPaired || !row.footerPaired
            || !row.deliveryFinished || row.deliveryPending
            || row.deliveryNext != row.delivery->events.size()
            || row.children->status
                != DRW_DxfBlockChildrenSource::Status::Complete
            || row.delivery->status
                != DRW_DxfBlockDeliverySource::Status::Complete
            || row.children->version != data.sourceVersion
            || row.delivery->version != row.children->version
            || row.delivery->binary != row.children->binary
            || row.children->blockHandle != blockEntry.first
            || row.delivery->blockHandle != blockEntry.first
            || row.pointCloudExModels.size()
                != row.pointCloudExModelOwners.size()) {
            return "DXF BLOCK point-cloud source/delivery closure is incomplete";
        }
        std::unordered_set<std::size_t> matchedPhysical;
        std::size_t blockCloudEvents = 0u;
        for (std::size_t i = 0u; i < row.delivery->events.size(); ++i) {
            const auto& event = row.delivery->events[i];
            if (event.callback != BlockCallback::addPointCloudEx)
                continue;
            ++blockCloudEvents;
            if (!event.hasValue
                || event.entityType
                    != static_cast<std::int32_t>(DRW::POINTCLOUDEX)
                || event.dispatch >= row.delivery->dispatches.size()) {
                return "DXF BLOCK POINTCLOUDEX event is malformed";
            }
            const auto& dispatch = row.delivery->dispatches[event.dispatch];
            const Physical* record = findRecord(
                row.children->records, dispatch.begin);
            const auto model = row.pointCloudExModels.find(event.dispatch);
            const auto owner = row.pointCloudExModelOwners.find(event.dispatch);
            if (dispatch.events != 1u || dispatch.firstEvent != i
                || record == nullptr
                || !pointCloudExDispatchMatchesRecord(
                    *record, dispatch.begin, dispatch.end)
                || !pointCloudExPhysicalRecordValid(
                    *record, row.children->version, row.children->binary)
                || !matchedPhysical.insert(record->marker.ordinal).second
                || model == row.pointCloudExModels.end()
                || owner == row.pointCloudExModelOwners.end()
                || !model->second || !owner->second
                || model->second.get() != owner->second.get()
                || model->second->handle != event.handle
                || model->second->parentHandle != event.owner
                || !pointCloudExSourceFieldProfileComplete(
                    *record, *model->second, row.children->version,
                    row.children->binary)
                || !inventory.bind(*model->second, row.children->version)) {
                return "DXF BLOCK POINTCLOUDEX fields are outside the bounded profile or differ from their output model";
            }
        }
        if (blockCloudEvents != row.pointCloudExModels.size()) {
            return "DXF BLOCK POINTCLOUDEX model snapshots do not match callbacks";
        }
        for (const Physical& record : row.children->records) {
            if (dx_block_membership::equal(record.name, "POINTCLOUDEX")
                && matchedPhysical.count(record.marker.ordinal) != 1u) {
                return "DXF BLOCK POINTCLOUDEX physical record has no unique typed callback";
            }
        }
    }
    return nullptr;
}

template<typename Cloud, typename Source>
bool bindSources(const dx_data& data, const Source& source, std::uint64_t containerId,
                 std::size_t& boundCount, const char*& failure,
                 bool allowDefinitionReferences = false) noexcept {
    constexpr bool extended = Inventory<Cloud>::extended;
    boundCount = 0u;
    failure = extended ? "incomplete DXF point-cloud source capture"
                       : "incomplete DXF POINTCLOUD source capture";
    if (data.sourceFormat != dx_source_format::DXF
        || data.importGeneration == 0u
        || !data.dxfReadOutcome.readReturned
        || data.dxfReadOutcome.readThrew
        || !data.dxfReadOutcome.operationSucceeded
        || data.dxfReadOutcome.error != DRW::BAD_NONE
        || source.generation != data.importGeneration
        || !source.closed || !source.successful || source.failed
        || source.contextFailed || source.reader != nullptr
        || source.entitiesCaptureFailed
        || source.entitiesDeliveryCaptureFailed
        || source.blockSourceCaptureFailed
        || source.blockChildrenCaptureFailed
        || source.blockDeliveryCaptureFailed
        || !containerId)
        return false;
    try {
        Inventory<Cloud> inventory;
        if (!inventory.collect(data)) {
            failure = extended
                ? "retained DXF POINTCLOUDEX output inventory is ambiguous"
                : "retained DXF POINTCLOUD output inventory is ambiguous";
            return false;
        }
        const auto count = inventory.pending.size();
        for (const auto& scope : source.entitiesDeliveries) {
            failure = inventory.bindEntities(scope, data, containerId, allowDefinitionReferences);
            if (failure)
                return false;
        }
        if constexpr (extended) {
            failure = bindExBlocks(source, data, inventory);
            if (failure)
                return false;
        }
        if (!inventory.pending.empty()) {
            failure = extended
                ? "DXF POINTCLOUDEX callbacks and emitted entity inventory differ"
                : "DXF POINTCLOUD callbacks and emitted entity inventory differ";
            return false;
        }
        boundCount = count;
        failure = nullptr;
        return true;
    } catch (...) {
        failure = extended
            ? "allocation failure while binding DXF POINTCLOUDEX source rows"
            : "allocation failure while binding DXF POINTCLOUD source rows";
        return false;
    }
}
} // namespace point_cloud_source
}

bool dx_iface::validateImportedDxfPointCloudExSourceBindings(
        dx_data& data, std::size_t& boundCount,
        const char*& failure) noexcept {
    data.pointCloudExSourceBindingAttempted = true;
    data.pointCloudExSourceBindingComplete = false;
    data.pointCloudExSourceFieldProfileComplete = false;
    data.pointCloudExSourceBoundEntities = 0u;
    if (!point_cloud_source::bindSources<DRW_PointCloudEx>(data, data.m_tableDxfSource,
            data.m_entitiesContainerIdentity.value, boundCount, failure))
        return false;
    data.pointCloudExSourceBoundEntities = boundCount;
    data.pointCloudExSourceFieldProfileComplete = true;
    data.pointCloudExSourceBindingComplete = true;
    return true;
}

bool dx_iface::validateImportedDxfPointCloudSourceBindings(
        dx_data& data, std::size_t& boundCount,
        const char*& failure, bool allowDefinitionReferences) noexcept {
    data.pointCloudSourceBindingAttempted = true;
    data.pointCloudSourceBindingComplete = false;
    data.pointCloudSourceFieldProfileComplete = false;
    data.pointCloudSourceBoundEntities = 0u;
    if (!point_cloud_source::bindSources<DRW_PointCloud>(data, data.m_tableDxfSource,
            data.m_entitiesContainerIdentity.value, boundCount, failure, allowDefinitionReferences))
        return false;
    data.pointCloudSourceBoundEntities = boundCount;
    data.pointCloudSourceFieldProfileComplete = true;
    data.pointCloudSourceBindingComplete = true;
    return true;
}

namespace {
namespace point_cloud_graph {
using Handle = std::uint32_t;
using Object = DRW_PointCloudDef;
using Dictionary = DRW_Dictionary;

bool validHandle(Handle handle) {
    return handle != 0u && handle != DRW::NoHandle;
}

template<typename Cloud>
bool countEntities(const dx_data& data, std::size_t& count, bool* references = nullptr) {
    return point_cloud_source::visitEntities(data, [&](const DRW_Entity& entity) {
        if (entity.eType != point_cloud_source::Inventory<Cloud>::type)
            return true;
        const auto* cloud = dynamic_cast<const Cloud*>(&entity);
        if (!cloud || typeid(entity) != typeid(Cloud)
            || count == (std::numeric_limits<std::size_t>::max)())
            return false;
        ++count;
        if (references && (cloud->definitionHandle != 0u || cloud->reactorHandle != 0u))
            *references = true;
        return true;
    });
}

const char* checkCapture(const dx_data& data) {
    if (data.pointCloudObjectCaptureFailed)
        return "typed object callback capture is incomplete";
    if (data.pointCloudDefinitions.size() + data.navisworksModelDefinitions.size()
            + data.pointCloudColorMaps.size() != data.pointCloudObjectRetainedRecords)
        return "retained callback counters do not match the typed records";
    return nullptr;
}

template<typename Rows>
const char* checkSources(const dx_data& data, const Rows& capture, std::uint64_t containerId,
                         bool failed, bool classic) {
    if (failed || capture.size() != data.pointCloudDefinitions.size()
        || (classic && capture.size() != 2u))
        return classic ? "imported classic graph requires one source-bound definition/reactor pair"
                       : "DXF definition source/carrier capture is incomplete";
    auto typed = data.pointCloudDefinitions.begin();
    for (const auto& input : capture) {
        if (typed == data.pointCloudDefinitions.end()
            || input.container != &data || input.generation != data.importGeneration
            || input.containerId != containerId || !input.physical
            || input.physicalOwner.get() != input.physical.get()
            || input.physicalStatus != DRW_DxfObjectPhysicalSource::Status::Complete
            || (classic && (input.physicalOwner.owner_before(input.physical)
                            || input.physical.owner_before(input.physicalOwner)
                            || input.physical->status != DRW_DxfObjectPhysicalSource::Status::Complete
                            || input.physical->name != input.raw.name))
            || !input.physicalCarrierMatched || !input.typedCallbackMatched
            || input.raw.m_version != data.sourceVersion
            || input.physical->version != data.sourceVersion
            || !pointCloudRawDxfObjectMatchesPhysical(input.raw, *input.physical)
            || !pointCloudDefinitionRawProjectsToModel(input.raw, input.typed, data.sourceVersion)
            || !pointCloudDefinitionModelEqual(*typed, input.typed, data.sourceVersion))
            return classic
                ? "classic definition/reactor callbacks do not bind to complete unchanged physical source records"
                : "DXF definition physical fields, raw carrier, and typed callback do not bind";
        ++typed;
    }
    if (typed != data.pointCloudDefinitions.end())
        return classic ? "classic definition/reactor source rows are incomplete"
                       : "DXF definition source rows are not complete";
    return nullptr;
}

bool validRoot(const dx_data& data) {
    const auto& root = data.namedObjectDictionary;
    return data.hasNamedObjectDictionary && validHandle(root.handle)
        && root.parentHandle == 0u && root.hasCompleteDxfEntries() && root.hasCompleteDwgEntries();
}

bool validDictionary(const Dictionary& root, const Dictionary& dictionary) {
    return dictionary.parentHandle == root.handle
        && dictionary.hardOwner >= 0 && dictionary.hardOwner <= 1
        && dictionary.xDictHandle == 0u && dictionary.reactorHandles.empty()
        && dictionary.reactorCount() == 0 && dictionary.appData.empty()
        && dictionary.extData.empty() && !dictionary.hasDataStorageBinaryData()
        && dictionary.hasCompleteDxfEntries() && dictionary.hasCompleteDwgEntries();
}

bool uniqueRootTarget(const Dictionary& root, Handle target) {
    return validHandle(target) && std::count_if(root.m_entries.begin(), root.m_entries.end(),
        [target](const auto& entry) { return entry.m_handle == target; }) == 1;
}

const char* findExDictionary(const dx_data& data, const Dictionary*& result) {
    const auto& root = data.namedObjectDictionary;
    Handle handle = 0u;
    std::size_t matches = 0u;
    for (const auto& entry : root.m_entries) {
        if (sameAsciiName(entry.m_name, "ACAD_POINTCLOUD_EX_DICT")) {
            ++matches;
            handle = entry.m_handle;
        }
    }
    if (matches != 1u || !uniqueRootTarget(root, handle))
        return "NOD must contain one ACAD_POINTCLOUD_EX_DICT edge";
    matches = 0u;
    for (const auto& candidate : data.dictionaries) {
        if (candidate.handle == handle) {
            result = &candidate;
            ++matches;
        }
    }
    if (matches != 1u || result->tType != DRW::DICTIONARY || !validDictionary(root, *result))
        return "point-cloud definition dictionary is missing, ambiguous, or has unsupported metadata";
    return nullptr;
}

bool emptyMetadata(const Object& object) {
    return object.xDictHandle == 0u && object.extensionDictionaryFlag() == 0u
        && object.reactorCount() == static_cast<std::int32_t>(object.reactorHandles.size())
        && object.pendingAppIdResolutions.empty() && object.pendingLayerRefResolutions.empty()
        && object.appData.empty() && object.extData.empty() && !object.hasDataStorageBinaryData();
}

bool finite(const DRW_Coord& point) {
    return std::isfinite(point.x) && std::isfinite(point.y) && std::isfinite(point.z);
}

bool zero(const DRW_Coord& point) {
    return point.x == 0.0 && point.y == 0.0 && point.z == 0.0;
}

// Classic definitions identify their dictionary by membership. EX knows its
// owner from the named root edge before inspecting the definitions.
template<typename Cloud>
struct Graph {
    static constexpr bool extended = std::is_same_v<Cloud, DRW_PointCloudEx>;
    std::unordered_map<Handle, const Object*> definitions, reactors;

    const char* collect(const dx_data& data, std::vector<Handle>& definitionOrder,
                        std::vector<Handle>& reactorOrder, Handle owner = 0u) {
        definitions.reserve(data.pointCloudDefinitions.size());
        reactors.reserve(data.pointCloudDefinitions.size());
        for (const auto& object : data.pointCloudDefinitions) {
            const bool validVersion = object.m_classVersion >= 0
                && object.m_classVersion <= Object::kMaxClassVersion;
            if constexpr (extended) {
                if (object.tType != DRW::POINTCLOUDDEF)
                    return "point-cloud definition callback has the wrong object type";
                if (!validHandle(object.handle))
                    return "point-cloud definition callback has no valid identity";
                if (!validVersion)
                    return "point-cloud definition class version is outside the closed profile";
                if (!emptyMetadata(object))
                    return "point-cloud definition has unbound common object metadata";
            } else if (object.tType != DRW::POINTCLOUDDEF || !validHandle(object.handle)
                       || !validVersion || !object.name.empty() || object.flags != 0
                       || !emptyMetadata(object)) {
                return "classic point-cloud object identity, class version, or common metadata is outside the profile";
            }
            if (object.m_kind == (extended ? Object::DefinitionEx : Object::Definition)) {
                if ((extended ? object.parentHandle != owner : !validHandle(object.parentHandle))
                    || object.m_sourceFilename.empty() || object.m_pointCount > Object::kMaxPointCount
                    || !finite(object.m_extentsMin) || !finite(object.m_extentsMax)
                    || !definitions.emplace(object.handle, &object).second)
                    return extended ? "POINTCLOUDDEFINITIONEX fields or dictionary owner are invalid"
                                    : "POINTCLOUDDEFINITION fields or identity are invalid";
                definitionOrder.push_back(object.handle);
            } else if (object.m_kind == (extended ? Object::ReactorEx : Object::Reactor)) {
                if (!validHandle(object.parentHandle) || !object.reactorHandles.empty()
                    || object.reactorCount() != 0 || !object.m_sourceFilename.empty()
                    || object.m_isLoaded || object.m_pointCount != 0u
                    || !zero(object.m_extentsMin) || !zero(object.m_extentsMax)
                    || !reactors.emplace(object.handle, &object).second)
                    return extended ? "POINTCLOUDDEFREACTOREX fields or entity owner are invalid"
                                    : "POINTCLOUDDEFREACTOR fields or owner are invalid";
                reactorOrder.push_back(object.handle);
            } else {
                return extended ? "classic point-cloud definition/reactor variants are outside this graph profile"
                                : "classic and DefinitionEx/ReactorEx records cannot be mixed";
            }
        }
        if (definitions.empty() || reactors.empty())
            return extended ? "only complete DefinitionEx/ReactorEx pairs are admitted"
                            : "only complete classic Definition/Reactor graphs are admitted";
        return nullptr;
    }

    const char* checkEntries(const Dictionary& dictionary) const {
        if (dictionary.m_entries.size() != definitions.size())
            return extended ? "only complete DefinitionEx/ReactorEx pairs are admitted"
                            : "definition dictionary contains unsupported or missing entries";
        std::unordered_set<Handle> handles;
        std::unordered_set<std::string> names;
        handles.reserve(definitions.size());
        names.reserve(definitions.size());
        const int expectedCode = dictionary.hardOwner == 1 ? 360 : 350;
        for (const auto& entry : dictionary.m_entries) {
            const auto name = layoutSymbolKey(entry.m_name);
            const auto found = definitions.find(entry.m_handle);
            if (entry.m_name.empty() || name.empty()
                || !names.insert(name).second || !handles.insert(entry.m_handle).second
                || (entry.m_dxfHandleCode != Dictionary::Entry::DxfHandleCode::Unspecified
                    && static_cast<int>(entry.m_dxfHandleCode) != expectedCode)
                || found == definitions.end() || found->second->parentHandle != dictionary.handle)
                return extended ? "definition dictionary entries do not uniquely own every DefinitionEx"
                                : "dictionary entries do not uniquely own every classic definition";
        }
        for (const auto& definition : definitions) {
            const auto& list = definition.second->reactorHandles;
            if (list.empty())
                return extended ? "each DefinitionEx must own its complete reactor list"
                                : "each classic definition needs a complete reactor list";
            std::unordered_set<Handle> unique;
            unique.reserve(list.size());
            for (const Handle handle : list) {
                if (!reactors.count(handle) || !unique.insert(handle).second)
                    return extended ? "DefinitionEx reactor list contains a missing, duplicate, or wrong-kind target"
                                    : "definition reactor list contains a missing, duplicate, or wrong-kind target";
            }
        }
        return nullptr;
    }

    const char* checkReferences(const dx_data& data, Handle dictionary) const {
        std::unordered_set<Handle> entities, used;
        std::unordered_map<Handle, std::vector<Handle>> observed;
        const auto inspect = [&](const DRW_Entity& entity) {
            if (validHandle(entity.handle) && !entities.insert(entity.handle).second)
                return false;
            if (entity.eType != point_cloud_source::Inventory<Cloud>::type)
                return true;
            const auto* cloud = dynamic_cast<const Cloud*>(&entity);
            if (!cloud || typeid(entity) != typeid(Cloud) || !validHandle(cloud->handle))
                return false;
            if (extended && (!cloud->appData.empty() || !cloud->extData.empty()
                            || cloud->numProxyGraph != 0 || !cloud->proxyGraphics.empty()))
                return false;
            const auto reactor = reactors.find(cloud->reactorHandle);
            if (!definitions.count(cloud->definitionHandle) || reactor == reactors.end()
                || reactor->second->parentHandle != cloud->handle
                || !used.insert(cloud->reactorHandle).second)
                return false;
            observed[cloud->definitionHandle].push_back(cloud->reactorHandle);
            return true;
        };
        if (!point_cloud_source::visitEntities(data, inspect, true))
            return extended ? "POINTCLOUDEX entity references are missing, ambiguous, or wrongly owned"
                            : "POINTCLOUD references are missing, ambiguous, or wrongly owned";
        if (used.size() != reactors.size() || observed.size() != definitions.size())
            return extended
                ? "every retained reactor and definition must be referenced by an emitted POINTCLOUDEX entity"
                : "every classic definition and reactor must reach an emitted POINTCLOUD entity";

        const auto objectHandle = [&](Handle handle) {
            return definitions.count(handle) || reactors.count(handle);
        };
        const auto collision = [&] {
            return std::any_of(entities.begin(), entities.end(), [&](Handle handle) {
                return objectHandle(handle) || handle == data.namedObjectDictionary.handle
                    || handle == dictionary;
            });
        };
        // The two profiles report simultaneous identity and reciprocity failures in different orders.
        if (extended && collision())
            return "POINTCLOUDEX graph identities collide with a source entity";
        for (const auto& definition : definitions) {
            auto expected = definition.second->reactorHandles;
            auto& actual = observed.at(definition.first);
            std::sort(expected.begin(), expected.end());
            std::sort(actual.begin(), actual.end());
            if (expected != actual)
                return extended ? "DefinitionEx reactor list is not reciprocal with its cloud entities"
                                : "definition reactor list is not reciprocal with its cloud entities";
        }
        if (!extended && collision())
            return "classic point-cloud graph identity collides with an entity";
        for (const auto& other : data.dictionaries) {
            if (extended && other.handle == dictionary)
                continue;
            if (objectHandle(other.handle))
                return extended ? "point-cloud object identity collides with a DICTIONARY"
                                : "classic point-cloud object identity collides with a DICTIONARY";
        }
        if (objectHandle(data.namedObjectDictionary.handle) || (extended && objectHandle(dictionary)))
            return extended ? "point-cloud object identity collides with its owner dictionary"
                            : "classic point-cloud object identity collides with the NOD";
        return nullptr;
    }
};
} // namespace point_cloud_graph
} // namespace

bool dx_iface::preparePointCloudOutputGraph(
        dx_data& data, DRW::Version targetVersion, bool debug) {
    m_pointCloudExDictionaryHandle = 0u;
    m_pointCloudExDefinitionHandles.clear();
    m_pointCloudExReactorHandles.clear();
    m_pointCloudClassicDictionaryHandle = 0u;
    m_pointCloudClassicRootKey.clear();
    m_pointCloudClassicDefinitionHandles.clear();
    m_pointCloudClassicReactorHandles.clear();
    std::size_t pointCloudCount = 0u;
    bool hasClassicReferences = false;
    try {
        if (!point_cloud_graph::countEntities<DRW_PointCloud>(data, pointCloudCount, &hasClassicReferences))
            return false;
    } catch (...) {
        return false;
    }
    const bool hasClassicObjects = std::any_of(
        data.pointCloudDefinitions.begin(), data.pointCloudDefinitions.end(),
        [](const DRW_PointCloudDef& definition) {
            return definition.m_kind == DRW_PointCloudDef::Definition
                || definition.m_kind == DRW_PointCloudDef::Reactor;
        });
    if (hasClassicObjects || hasClassicReferences)
        return preparePointCloudClassicOutputGraph(
            data, targetVersion, debug);
    if (data.sourceFormat == dx_source_format::DXF
        && pointCloudCount != 0u) {
        if (data.sourceVersion < DRW::AC1027
            || data.sourceVersion > DRW::AC1032
            || targetVersion != data.sourceVersion) {
            if (debug)
                std::cerr << "POINTCLOUD output graph failed: imported DXF "
                             "requires its exact AC1027+ source revision\n";
            return false;
        }
        std::size_t boundCount = 0u;
        const char* failure = nullptr;
        if (!validateImportedDxfPointCloudSourceBindings(
                data, boundCount, failure)) {
            if (debug)
                std::cerr << "POINTCLOUD output graph failed: "
                          << (failure != nullptr ? failure
                              : "DXF POINTCLOUD source binding failed")
                          << '\n';
            return false;
        }
        if (boundCount != pointCloudCount)
            return false;
    }
    return preparePointCloudExOutputGraph(data, targetVersion, debug);
}

bool dx_iface::pointCloudClassicSourceDictionaryMatches(
        dx_data& data, bool importedDxf, std::uint32_t handle,
        dxfRW::DxfStructuralSourceView::Kind expectedKind,
        const DRW_Dictionary& live) {
    if (!importedDxf)
        return true;
    const auto& source = data.m_tableDxfSource;
    const auto resource = source.resources.find(handle);
    const auto structural = source.structuralInputs.find(handle);
    const auto audit = source.structuralAudits.find(handle);
    const auto same = [](const auto& left, const auto& right) {
        return left.get() == right.get()
            && !left.owner_before(right) && !right.owner_before(left);
    };
    if (resource == source.resources.end()
        || structural == source.structuralInputs.end()
        || audit == source.structuralAudits.end()
        || !structural->second || !audit->second
        || resource->second.family != dx_tableResourceFamily::Dictionary
        || !resource->second.rawTypedMatched
        || resource->second.rawTypedMismatch
        || !resource->second.raw || !resource->second.model
        || !structural->second->paired
        || structural->second->kind != expectedKind
        || structural->second->container != &data
        || structural->second->generation != data.importGeneration
        || structural->second->containerId
            != data.m_entitiesContainerIdentity.value
        || !structural->second->model || !structural->second->raw
        || !structural->second->physical
        || !same(structural->second->physical,
                 structural->second->physicalOwner)
        || structural->second->physicalStatus
            != DRW_DxfObjectPhysicalSource::Status::Complete
        || structural->second->physical->status
            != DRW_DxfObjectPhysicalSource::Status::Complete
        || structural->second->physical->version != data.sourceVersion
        || structural->second->physical->binary
            == structural->second->raw->hasRawValues
        || structural->second->physical->name
            != structural->second->raw->name
        || structural->second->raw->handle != handle
        || structural->second->model->handle != handle
        || structural->second->raw->m_version != data.sourceVersion
        || !asciiIdentifierEquals(
            structural->second->raw->name, "DICTIONARY")
        || !pointCloudRawDxfObjectMatchesPhysical(
            *structural->second->raw,
            *structural->second->physical)
        || !structural->second->context
        || !structural->second->context->captured
        || structural->second->context->sourceVersion
            != data.sourceVersion
        || structural->second->context->binary
            != structural->second->physical->binary
        || structural->second->index
            >= source.structuralInputOwners.size()
        || !same(structural->second,
                 source.structuralInputOwners[
                     structural->second->index])
        || !same(structural->second->raw, resource->second.raw)
        || !same(structural->second->model, resource->second.model)
        || !same(audit->second->input, structural->second)
        || !same(audit->second->identities, source.identityAudit)
        || !audit->second->bodyMatched
        || !audit->second->stateComplete
        || !audit->second->originBound
        || audit->second->physical == DRW_DxfIdentitySource::None
        || audit->second->index >= source.structuralAuditOwners.size()
        || !same(audit->second,
                 source.structuralAuditOwners[audit->second->index]))
        return false;
    const auto* retained = dynamic_cast<const DRW_Dictionary*>(
        structural->second->model.get());
    return retained != nullptr
        && retained->handle == handle
        && retained->hasCompleteDxfEntries()
        && live.hasCompleteDxfEntries()
        && standardDwgModelsEqual(
            live, *retained, data.sourceVersion,
            dwgObjType::DICTIONARY);
}

bool dx_iface::preparePointCloudClassicOutputGraph(
        dx_data& data, DRW::Version targetVersion, bool debug) {
    const auto fail = [this, debug](const char* reason) {
        m_pointCloudClassicDictionaryHandle = 0u;
        m_pointCloudClassicRootKey.clear();
        m_pointCloudClassicDefinitionHandles.clear();
        m_pointCloudClassicReactorHandles.clear();
        if (debug)
            std::cerr << "POINTCLOUD classic output graph failed: "
                      << reason << '\n';
        return false;
    };
    const bool importedDxf = data.sourceFormat == dx_source_format::DXF;
    if (data.sourceFormat != dx_source_format::Unknown && !importedDxf)
        return fail("imported DWG classic point-cloud source binding is not installed");
    if (targetVersion < DRW::AC1027 || targetVersion > DRW::AC1032)
        return fail("classic point-cloud definition references require AC1027 or later");
    if (importedDxf
        && (data.sourceVersion < DRW::AC1027
            || data.sourceVersion > DRW::AC1032
            || targetVersion != data.sourceVersion))
        return fail("imported classic point-cloud output requires its exact AC1027+ source revision");
    if (const char* reason = point_cloud_graph::checkCapture(data))
        return fail(reason);
    if (!data.navisworksModelDefinitions.empty()
        || !data.pointCloudColorMaps.empty())
        return fail("NAVISWORKSMODELDEF and POINTCLOUDCOLORMAP are outside this graph profile");
    if (importedDxf) {
        auto& source = data.m_tableDxfSource;
        if (source.generation != data.importGeneration
            || source.version != data.sourceVersion
            || !source.closed || !source.successful || source.failed
            || source.contextFailed || source.reader != nullptr
            || source.resourceCaptureFailed
            || source.resourceProofCaptureFailed
            || source.structuralCaptureFailed
            || source.identityCaptureFailed
            || data.dictionaryCaptureFailed
            || !source.structuralPending.empty()
            || source.structuralInputs.size() != source.structuralAudits.size())
            return fail("same-generation POINTCLOUD dictionary source evidence is incomplete");
        if (const char* reason = point_cloud_graph::checkSources(
                data, data.m_pointCloudDefinitionSources, data.m_entitiesContainerIdentity.value,
                data.m_pointCloudDefinitionSourceCaptureFailed, true))
            return fail(reason);
        std::size_t boundCount = 0u;
        const char* bindingFailure = nullptr;
        if (!validateImportedDxfPointCloudSourceBindings(
                data, boundCount, bindingFailure, true)
            || boundCount != 1u)
            return fail(bindingFailure != nullptr ? bindingFailure
                : "imported classic graph requires one source-bound modelspace POINTCLOUD");
    }
    if (!point_cloud_graph::validRoot(data))
        return fail("a complete named-object dictionary root is required");
    if (!pointCloudClassicSourceDictionaryMatches(
            data, importedDxf, data.namedObjectDictionary.handle,
            dxfRW::DxfStructuralSourceView::Kind::RootDictionary,
            data.namedObjectDictionary))
        return fail("imported NOD key/entries lack same-generation physical source binding");

    std::uint32_t dictionaryHandle = 0u;
    std::string rootKey;
    try {
        point_cloud_graph::Graph<DRW_PointCloud> graph;
        std::unordered_map<std::uint32_t, const DRW_Dictionary*> dictionaries;
        dictionaries.reserve(data.dictionaries.size());
        for (const auto& dictionary : data.dictionaries) {
            if (!point_cloud_graph::validHandle(dictionary.handle)
                || !dictionaries.emplace(dictionary.handle, &dictionary).second)
                return fail("DICTIONARY identities are invalid or duplicated");
        }
        if (const char* reason = graph.collect(
                data, m_pointCloudClassicDefinitionHandles, m_pointCloudClassicReactorHandles))
            return fail(reason);

        const DRW_Dictionary* definitionDictionary = nullptr;
        std::size_t dictionaryCandidates = 0u;
        for (const DRW_Dictionary::Entry& rootEntry :
             data.namedObjectDictionary.m_entries) {
            const auto dictionary = dictionaries.find(rootEntry.m_handle);
            if (dictionary == dictionaries.end())
                continue;
            const DRW_Dictionary& candidate = *dictionary->second;
            const bool namesDefinition = std::any_of(
                candidate.m_entries.begin(), candidate.m_entries.end(),
                [&graph](const DRW_Dictionary::Entry& entry) {
                    return graph.definitions.count(entry.m_handle) != 0u;
                });
            if (!namesDefinition)
                continue;
            ++dictionaryCandidates;
            definitionDictionary = &candidate;
            dictionaryHandle = candidate.handle;
            rootKey = rootEntry.m_name;
        }
        if (dictionaryCandidates != 1u || !definitionDictionary || rootKey.empty()
            || !point_cloud_graph::uniqueRootTarget(data.namedObjectDictionary, dictionaryHandle)
            || !point_cloud_graph::validDictionary(data.namedObjectDictionary, *definitionDictionary))
            return fail("classic definitions require one directly NOD-owned dictionary with complete entries");
        if (!pointCloudClassicSourceDictionaryMatches(
                data, importedDxf, dictionaryHandle,
                dxfRW::DxfStructuralSourceView::Kind::Dictionary,
                *definitionDictionary))
            return fail("imported classic definition dictionary lacks same-generation physical source binding");
        if (const char* reason = graph.checkEntries(*definitionDictionary))
            return fail(reason);
        if (const char* reason = graph.checkReferences(data, dictionaryHandle))
            return fail(reason);
    } catch (...) {
        return fail("allocation failure while validating the bounded graph");
    }
    m_pointCloudClassicDictionaryHandle = dictionaryHandle;
    m_pointCloudClassicRootKey = std::move(rootKey);
    return !m_pointCloudClassicDefinitionHandles.empty()
        && !m_pointCloudClassicReactorHandles.empty();
}

bool dx_iface::preparePointCloudExOutputGraph(
        dx_data& data, DRW::Version targetVersion, bool debug) {
    m_pointCloudExDictionaryHandle = 0u;
    m_pointCloudExDefinitionHandles.clear();
    m_pointCloudExReactorHandles.clear();
    m_pointCloudClassicDictionaryHandle = 0u;
    m_pointCloudClassicRootKey.clear();
    m_pointCloudClassicDefinitionHandles.clear();
    m_pointCloudClassicReactorHandles.clear();
    const auto fail = [debug](const char* reason) {
        if (debug)
            std::cerr << "POINTCLOUDEX output graph failed: " << reason
                      << '\n';
        return false;
    };
    if (const char* reason = point_cloud_graph::checkCapture(data))
        return fail(reason);
    std::size_t pointCloudExEntityCount = 0u;
    try {
        if (!point_cloud_graph::countEntities<DRW_PointCloudEx>(data, pointCloudExEntityCount))
            return fail("invalid POINTCLOUDEX output inventory");
    } catch (...) {
        return fail("allocation failure while counting POINTCLOUDEX entities");
    }
    if (data.sourceFormat == dx_source_format::DXF
        && pointCloudExEntityCount != 0u) {
        std::size_t boundCount = 0u;
        const char* bindingFailure = nullptr;
        if (!validateImportedDxfPointCloudExSourceBindings(
                data, boundCount, bindingFailure))
            return fail(bindingFailure != nullptr
                ? bindingFailure : "DXF POINTCLOUDEX source binding failed");
        if (boundCount != pointCloudExEntityCount)
            return fail("DXF POINTCLOUDEX source and output counts differ");
    }
    if (data.pointCloudObjectRetainedRecords == 0u) {
        if (pointCloudExEntityCount != 0u
            && data.sourceFormat != dx_source_format::Unknown)
            return fail("POINTCLOUDEX entity has no retained definition/reactor graph");
        return true;
    }
    if (data.sourceFormat == dx_source_format::DXF) {
        if (const char* reason = point_cloud_graph::checkSources(
                data, data.m_pointCloudDefinitionSources, data.m_entitiesContainerIdentity.value,
                data.m_pointCloudDefinitionSourceCaptureFailed, false))
            return fail(reason);
    }
    if (data.sourceFormat == dx_source_format::DXF
        && (data.sourceVersion < DRW::AC1027
            || data.sourceVersion > DRW::AC1032
            || targetVersion != data.sourceVersion))
        return fail("imported DXF point-cloud graph requires its exact AC1027+ source revision");
    if (data.sourceFormat != dx_source_format::Unknown
        && data.sourceFormat != dx_source_format::DXF)
        return fail("imported DWG point-cloud CLASS/frame/output binding is not installed");
    if (targetVersion <= DRW::AC1024)
        return fail("POINTCLOUDEX output requires AC1027 or later");
    if (!data.navisworksModelDefinitions.empty()
        || !data.pointCloudColorMaps.empty())
        return fail("NAVISWORKSMODELDEF and POINTCLOUDCOLORMAP are outside this graph profile");
    if (!point_cloud_graph::validRoot(data))
        return fail("a complete named-object dictionary root is required");
    const DRW_Dictionary* definitionDictionary = nullptr;
    if (const char* reason = point_cloud_graph::findExDictionary(data, definitionDictionary))
        return fail(reason);
    try {
        point_cloud_graph::Graph<DRW_PointCloudEx> graph;
        if (const char* reason = graph.collect(data, m_pointCloudExDefinitionHandles,
                m_pointCloudExReactorHandles, definitionDictionary->handle))
            return fail(reason);
        if (const char* reason = graph.checkEntries(*definitionDictionary))
            return fail(reason);
        if (const char* reason = graph.checkReferences(data, definitionDictionary->handle))
            return fail(reason);
    } catch (...) {
        m_pointCloudExDefinitionHandles.clear();
        m_pointCloudExReactorHandles.clear();
        return fail("allocation failure while validating the bounded graph");
    }
    m_pointCloudExDictionaryHandle = definitionDictionary->handle;
    return !m_pointCloudExDefinitionHandles.empty()
        && !m_pointCloudExReactorHandles.empty();
}

// Verify the independently witnessed direct-NOD scalar and handle profiles.
// The physical AC1024 and AC1032 witnesses cover frames 0 and 1.
static bool matchesDirectNodRasterWire(const DRW_UnsupportedObject& raw,
                                       std::uint32_t parent,
                                       std::int32_t frame) noexcept {
    using namespace dx_raster_wire;
    if ((raw.m_version != DRW::AC1024 && raw.m_version != DRW::AC1032)
        || (frame != 0 && frame != 1)
        || raw.m_rawBytes.empty()
        || raw.m_rawBytes.size() > 64u * 1024u * 1024u) return false;
    const auto total = static_cast<std::uint32_t>(raw.m_rawBytes.size() * 8u);
    if (!raw.m_bodyBitSize || raw.m_bodyBitSize >= total) return false;
    const auto end = total - raw.m_bodyBitSize;
    detail::Bits body{raw.m_rawBytes.data(), 0u, end};
    const auto tag = body.take(2u);
    const auto type = tag == 0u ? body.take(8u)
        : tag == 1u ? body.take(8u) + 0x1F0u : body.little(2u);
    if (tag == 3u || type != static_cast<std::uint32_t>(raw.m_objectType)
        || detail::handle(body, 0u, 0u, true).value != raw.m_handle
        || body.shortValue() != 0u || body.longValue() != 1u
        || body.take(1u) != 1u
        || (raw.m_version >= DRW::AC1027 && body.take(1u) != 0u)
        || body.longValue() != 0u) return false;
    const auto frameStart = body.pos;
    if (body.shortValue() != static_cast<std::uint32_t>(frame)
        || (raw.m_version == DRW::AC1032 && frame == 1 && body.pos - frameStart != 10u)
        || body.shortValue() != 1u || body.shortValue() != 3u
        || !body.good || body.pos >= end || end - body.pos > 32u) return false;
    while (body.pos < end) if (body.take(1u) != 0u) return false;
    detail::Bits handles{raw.m_rawBytes.data(), end, total};
    const auto owner = detail::handle(handles, 4u, raw.m_handle);
    const auto reactor = detail::handle(handles, 4u, raw.m_handle);
    if (!handles.good || owner.role != 4u || reactor.role != 4u
        || owner.value != parent || reactor.value != parent
        || handles.end - handles.pos > 7u) return false;
    while (handles.pos < handles.end) if (handles.take(1u) != 0u) return false;
    return handles.good;
}
