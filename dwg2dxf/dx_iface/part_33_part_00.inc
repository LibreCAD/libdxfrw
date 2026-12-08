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

#include <iostream>
#include <algorithm>
#include <charconv>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include "../dx_iface.h"
#include "../dx_partial_dwg_integrity.h"
#include "intern/dwgreader.h"
#include "intern/dwg_table_model.h"
#include "../dwg_table_projection_ac1018_candidate.h"
#include "../dx_ac1024_byblock_material_wire.h"
#include "../dx_ac1024_material_eed_wire.h"
#include "../dx_ac1024_aerial_appid_wire.h"
#include "../dx_ac1024_aerial_tile_wire.h"
#include "../dx_ac1024_mechanical_tile_wire.h"
#include "../dx_ac1024_aerial_fbxasset_wire.h"
#include "../dx_ac1024_aerial_advmaterial_wire.h"
#include "../dx_ac1014_dictionaryvar_wire.h"
#include "../dx_legacy_mlinestyle_wire.h"
#include "../dx_ac1021_dictionaryvar_wire.h"
#include "../dx_ac1024_dictionaryvar_wire.h"
#include "../dx_current_tablestyle_reference.h"
#include "../dx_ac1024_mentalray_wire.h"
#include "../dx_ac1024_mleaderstyle_wire.h"
#include "../dx_ac1024_mlinestyle_wire.h"
#include "../dx_ac1024_renderglobal_wire.h"
#include "../dx_ac1024_tablestyle_wire.h"
#include "../dx_ac1024_visualstyle_wire.h"
#include "../dx_ac1027_plotstyle_wire.h"
#include "../dx_ac1027_material_wire.h"
#include "../dx_ac1027_layer_wire.h"
#include "../dx_wide_dictionary_source.h"
#include "../dx_raster_dwg_wire.h"
#include "../dx_layerstates_dwg_wire.h"
#include "../dx_mline_dictionary_source_live.h"
#include "../dx_sunstudy_dxf_profile.h"
#include "../dx_mline_layer_source_live.h"
#include "intern/dwg_ac1024_oda_line_source.h"
#include "../dx_mline_ltype_source_live.h"
#include "../dx_legacy_blockref_source_relation.h"
#include "../dx_layout_associations.h"
#include "../dx_legacy_layout_wire.h"
#include "../dx_legacy_block_record_wire.h"
#include "../dx_standard_output.h"
#include "../dx_material_body.h"
#include "../dx_legacy_identity_join.h"
#include "../dx_legacy_attribute_compound_join.h"
#include "../dx_raster_output.h"
#include "../dx_symbol_output.h"
#include "../dx_symbol_name_key.h"
#include "libdwgr.h"
#include "libdxfrw.h"
#include "intern/dxfparserlimits.h"
#include "intern/dxfstylefont.h"
#include "intern/dxfcode.h"
#include "intern/dxfwriter.h"
#include "intern/drw_dbg.h"
#include "intern/drw_textcodec.h"
#include "intern/dwgutil.h"
#include "intern/proxygraphicdecoder.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/sabheader.h"
#include "intern/dwgreader.h"
#include "intern/dwg_fixed_handles.h"
#include "intern/dxftablecontent.h"
#include "intern/dxffield.h"
#include "intern/dxfblockrecord.h"
#include "intern/dxflayout.h"
#include "intern/dxfviewucs.h"
#include "intern/dxfrenderingsource.h"
#include "intern/dxfrendersettings.h"
#include "intern/dxfmleadercolor.h"
bool dx_iface::validateImportedDxfPointCloudSourceBindings(
        dx_data& data, std::size_t& boundCount,
        const char*& failure, bool allowDefinitionReferences) noexcept {
    using Physical = DRW_DxfPhysicalEntitySource;
    using Callback = DRW_DxfEntitiesCallback;
    boundCount = 0u;
    failure = "incomplete DXF POINTCLOUD source capture";
    auto& source = data.m_tableDxfSource;
    data.pointCloudSourceBindingAttempted = true;
    data.pointCloudSourceBindingComplete = false;
    data.pointCloudSourceFieldProfileComplete = false;
    data.pointCloudSourceBoundEntities = 0u;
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
        || !data.m_entitiesContainerIdentity.value)
        return false;

    std::unordered_map<std::uint32_t, const DRW_PointCloud*> output;
    std::unordered_set<const dx_ifaceBlock*> scanned;
    std::unordered_set<std::uint32_t> boundHandles;
    std::size_t outputCount = 0u;
    const auto scanOutput = [&](const dx_ifaceBlock* block) {
        if (block == nullptr)
            return false;
        if (!scanned.insert(block).second)
            return true;
        for (const DRW_Entity* entity : block->ent) {
            if (entity == nullptr)
                return false;
            if (entity->eType != DRW::POINTCLOUD)
                continue;
            const auto* cloud = dynamic_cast<const DRW_PointCloud*>(entity);
            if (cloud == nullptr || typeid(*entity) != typeid(DRW_PointCloud)
                || cloud->handle == 0u || cloud->handle == DRW::NoHandle
                || !output.emplace(cloud->handle, cloud).second)
                return false;
            ++outputCount;
        }
        return true;
    };
    try {
        if (!scanOutput(data.mBlock)) {
            failure = "retained DXF POINTCLOUD output inventory is ambiguous";
            return false;
        }
        for (const dx_ifaceBlock* block : data.blocks) {
            if (!scanOutput(block)) {
                failure = "retained DXF POINTCLOUD output inventory is ambiguous";
                return false;
            }
        }
        const auto bind = [&](const DRW_PointCloud& original,
                              DRW::Version version) {
            const auto emitted = output.find(original.handle);
            return emitted != output.end()
                && original.parentHandle == emitted->second->parentHandle
                && pointCloudModelEqual(original, *emitted->second, version)
                && boundHandles.insert(original.handle).second;
        };
        const auto findRecord = [](const std::vector<Physical>& records,
                                   const DRW_DxfPhysicalRecordSpan& begin)
                -> const Physical* {
            const auto found = std::lower_bound(records.begin(), records.end(),
                begin.ordinal, [](const Physical& record, std::size_t ordinal) {
                    return record.marker.ordinal < ordinal;
                });
            return found != records.end()
                    && found->marker.ordinal == begin.ordinal
                ? &*found : nullptr;
        };

        std::size_t physicalEntityCount = 0u;
        for (const auto& scope : source.entitiesDeliveries) {
            const auto& certificate = scope.certificate;
            if (scope.container != &data
                || scope.generation != data.importGeneration
                || scope.containerId != data.m_entitiesContainerIdentity.value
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
                failure = "DXF ENTITIES POINTCLOUD source/delivery ownership is incomplete";
                return false;
            }
            std::unordered_set<std::size_t> matchedPhysical;
            for (std::size_t i = 0u; i < scope.delivery->events.size(); ++i) {
                const auto& event = scope.delivery->events[i];
                if (event.callback != Callback::addPointCloud)
                    continue;
                const auto& observed = (*scope.observed)[i];
                if (event.origin
                        != DRW_DxfEntitiesDeliveryEvent::Origin::Parser
                    || event.dispatch >= scope.delivery->dispatches.size()
                    || !event.hasValue
                    || event.entityType
                        != static_cast<std::int32_t>(DRW::POINTCLOUD)
                    || !observed.valueObserved || observed.modelUnavailable
                    || !observed.model) {
                    failure = "DXF ENTITIES POINTCLOUD event lacks an exact typed callback";
                    return false;
                }
                const auto& dispatch =
                    scope.delivery->dispatches[event.dispatch];
                if (dispatch.events != 1u || dispatch.firstEvent != i) {
                    failure = "DXF ENTITIES POINTCLOUD dispatch is not one-to-one";
                    return false;
                }
                const Physical* record = findRecord(
                    scope.physical->records, dispatch.begin);
                if (record == nullptr
                    || !pointCloudExDispatchMatchesRecord(
                        *record, dispatch.begin, dispatch.end)
                    || !pointCloudPhysicalRecordValid(
                        *record, "POINTCLOUD", scope.physical->version,
                        scope.physical->binary)
                    || !matchedPhysical.insert(record->marker.ordinal).second) {
                    failure = "DXF ENTITIES POINTCLOUD event does not bind to one complete physical record";
                    return false;
                }
                const DRW_Entity& observedModel = *observed.model;
                const auto* cloud =
                    dynamic_cast<const DRW_PointCloud*>(&observedModel);
                if (cloud == nullptr
                    || typeid(observedModel) != typeid(DRW_PointCloud)
                    || cloud->handle != event.handle
                    || cloud->parentHandle != event.owner) {
                    failure = "DXF ENTITIES POINTCLOUD callback identity or owner differs from its dispatch";
                    return false;
                }
                if (!pointCloudSourceFieldProfileComplete(
                        *record, *cloud, scope.physical->version,
                        scope.physical->binary,
                        allowDefinitionReferences)) {
                    failure = allowDefinitionReferences
                        ? "DXF ENTITIES POINTCLOUD fields or definition/reactor references are outside the classic graph profile"
                        : "DXF ENTITIES POINTCLOUD fields are outside the reference-free field profile";
                    return false;
                }
                if (!bind(*cloud, scope.physical->version)) {
                    failure = "DXF ENTITIES POINTCLOUD callback differs from its emitted model";
                    return false;
                }
                ++physicalEntityCount;
            }
            for (const Physical& record : scope.physical->records) {
                if (dx_block_membership::equal(record.name, "POINTCLOUD")
                    && matchedPhysical.count(record.marker.ordinal) != 1u) {
                    failure = "DXF ENTITIES POINTCLOUD physical record has no unique typed callback";
                    return false;
                }
            }
        }
        if (physicalEntityCount != outputCount
            || boundHandles.size() != outputCount) {
            failure = "DXF POINTCLOUD callbacks and emitted entity inventory differ";
            return false;
        }
    } catch (...) {
        failure = "allocation failure while binding DXF POINTCLOUD source rows";
        return false;
    }
    boundCount = outputCount;
    data.pointCloudSourceBoundEntities = outputCount;
    data.pointCloudSourceFieldProfileComplete = true;
    data.pointCloudSourceBindingComplete = true;
    failure = nullptr;
    return true;
}

bool dx_iface::preparePointCloudOutputGraph(
        dx_data& data, DRW::Version targetVersion, bool debug) {
    m_pointCloudExDictionaryHandle = 0u;
    m_pointCloudExDefinitionHandles.clear();
    m_pointCloudExReactorHandles.clear();
    m_pointCloudClassicDictionaryHandle = 0u;
    m_pointCloudClassicRootKey.clear();
    m_pointCloudClassicDefinitionHandles.clear();
    m_pointCloudClassicReactorHandles.clear();
    std::unordered_set<const dx_ifaceBlock*> scanned;
    std::size_t pointCloudCount = 0u;
    bool hasClassicReferences = false;
    const auto countPointCloud = [&](const dx_ifaceBlock* block) {
        if (block == nullptr)
            return false;
        if (!scanned.insert(block).second)
            return true;
        for (const DRW_Entity* entity : block->ent) {
            if (entity == nullptr)
                return false;
            if (entity->eType != DRW::POINTCLOUD)
                continue;
            if (dynamic_cast<const DRW_PointCloud*>(entity) == nullptr
                || typeid(*entity) != typeid(DRW_PointCloud)
                || pointCloudCount
                    == (std::numeric_limits<std::size_t>::max)())
                return false;
            const auto* cloud = static_cast<const DRW_PointCloud*>(entity);
            hasClassicReferences = hasClassicReferences
                || cloud->definitionHandle != 0u
                || cloud->reactorHandle != 0u;
            ++pointCloudCount;
        }
        return true;
    };
    try {
        if (!countPointCloud(data.mBlock))
            return false;
        for (const dx_ifaceBlock* block : data.blocks) {
            if (!countPointCloud(block))
                return false;
        }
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
    if (data.pointCloudObjectCaptureFailed)
        return fail("typed object callback capture is incomplete");
    const std::size_t retainedTypedCount =
        data.pointCloudDefinitions.size()
        + data.navisworksModelDefinitions.size()
        + data.pointCloudColorMaps.size();
    if (retainedTypedCount != data.pointCloudObjectRetainedRecords)
        return fail("retained callback counters do not match the typed records");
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
        if (data.pointCloudDefinitions.size() != 2u
            || data.m_pointCloudDefinitionSourceCaptureFailed
            || data.m_pointCloudDefinitionSources.size()
                != data.pointCloudDefinitions.size())
            return fail("imported classic graph requires one source-bound definition/reactor pair");
        auto typed = data.pointCloudDefinitions.begin();
        for (const dx_data::PointCloudDefinitionSourceInput& input :
             data.m_pointCloudDefinitionSources) {
            if (typed == data.pointCloudDefinitions.end()
                || input.container != &data
                || input.generation != data.importGeneration
                || input.containerId
                    != data.m_entitiesContainerIdentity.value
                || input.physical == nullptr
                || input.physicalOwner.get() != input.physical.get()
                || input.physicalOwner.owner_before(input.physical)
                || input.physical.owner_before(input.physicalOwner)
                || input.physicalStatus
                    != DRW_DxfObjectPhysicalSource::Status::Complete
                || input.physical->status
                    != DRW_DxfObjectPhysicalSource::Status::Complete
                || input.physical->version != data.sourceVersion
                || input.physical->name != input.raw.name
                || input.raw.m_version != data.sourceVersion
                || !input.physicalCarrierMatched
                || !input.typedCallbackMatched
                || !pointCloudRawDxfObjectMatchesPhysical(
                    input.raw, *input.physical)
                || !pointCloudDefinitionRawProjectsToModel(
                    input.raw, input.typed, data.sourceVersion)
                || !pointCloudDefinitionModelEqual(
                    *typed, input.typed, data.sourceVersion))
                return fail("classic definition/reactor callbacks do not bind to complete unchanged physical source records");
            ++typed;
        }
        if (typed != data.pointCloudDefinitions.end())
            return fail("classic definition/reactor source rows are incomplete");
        std::size_t boundCount = 0u;
        const char* bindingFailure = nullptr;
        if (!validateImportedDxfPointCloudSourceBindings(
                data, boundCount, bindingFailure, true)
            || boundCount != 1u)
            return fail(bindingFailure != nullptr ? bindingFailure
                : "imported classic graph requires one source-bound modelspace POINTCLOUD");
    }
    if (!data.hasNamedObjectDictionary
        || data.namedObjectDictionary.handle == 0u
        || data.namedObjectDictionary.handle == DRW::NoHandle
        || data.namedObjectDictionary.parentHandle != 0u
        || !data.namedObjectDictionary.hasCompleteDxfEntries()
        || !data.namedObjectDictionary.hasCompleteDwgEntries())
        return fail("a complete named-object dictionary root is required");

    std::unordered_map<std::uint32_t, const DRW_PointCloudDef*> definitions;
    std::unordered_map<std::uint32_t, const DRW_PointCloudDef*> reactors;
    std::unordered_map<std::uint32_t, const DRW_Dictionary*> dictionaries;
    std::unordered_set<std::uint32_t> allEntityHandles;
    std::unordered_set<std::uint32_t> usedReactors;
    std::uint32_t dictionaryHandle = 0u;
    std::string rootKey;
    std::unordered_map<std::uint32_t, std::vector<std::uint32_t>>
        observedReactorsByDefinition;
    std::unordered_set<std::string> definitionEntryNames;
    std::unordered_set<std::uint32_t> definitionEntryHandles;
    const auto commonMetadataIsEmpty = [](const DRW_TableEntry& entry) {
        return entry.name.empty() && entry.flags == 0
            && entry.xDictHandle == 0u
            && entry.extensionDictionaryFlag() == 0u
            && entry.reactorCount()
                == static_cast<std::int32_t>(entry.reactorHandles.size())
            && entry.pendingAppIdResolutions.empty()
            && entry.pendingLayerRefResolutions.empty()
            && entry.appData.empty() && entry.extData.empty()
            && !entry.hasDataStorageBinaryData();
    };
    const auto finiteCoord = [](const DRW_Coord& value) {
        return std::isfinite(value.x) && std::isfinite(value.y)
            && std::isfinite(value.z);
    };
    const auto sourceDictionaryMatches = [&data, importedDxf](
            std::uint32_t handle,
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
    };
    if (!sourceDictionaryMatches(
            data.namedObjectDictionary.handle,
            dxfRW::DxfStructuralSourceView::Kind::RootDictionary,
            data.namedObjectDictionary))
        return fail("imported NOD key/entries lack same-generation physical source binding");
    try {
        definitions.reserve(data.pointCloudDefinitions.size());
        reactors.reserve(data.pointCloudDefinitions.size());
        dictionaries.reserve(data.dictionaries.size());
        for (const DRW_Dictionary& dictionary : data.dictionaries) {
            if (dictionary.handle == 0u
                || dictionary.handle == DRW::NoHandle
                || !dictionaries.emplace(dictionary.handle,
                                         &dictionary).second)
                return fail("DICTIONARY identities are invalid or duplicated");
        }
        for (const DRW_PointCloudDef& object : data.pointCloudDefinitions) {
            if (object.tType != DRW::POINTCLOUDDEF
                || object.handle == 0u || object.handle == DRW::NoHandle
                || object.m_classVersion < 0
                || object.m_classVersion
                    > DRW_PointCloudDef::kMaxClassVersion
                || !commonMetadataIsEmpty(object))
                return fail("classic point-cloud object identity, class version, or common metadata is outside the profile");
            if (object.m_kind == DRW_PointCloudDef::Definition) {
                if (object.parentHandle == 0u
                    || object.parentHandle == DRW::NoHandle
                    || object.m_sourceFilename.empty()
                    || object.m_pointCount
                        > DRW_PointCloudDef::kMaxPointCount
                    || !finiteCoord(object.m_extentsMin)
                    || !finiteCoord(object.m_extentsMax)
                    || !definitions.emplace(object.handle, &object).second)
                    return fail("POINTCLOUDDEFINITION fields or identity are invalid");
                m_pointCloudClassicDefinitionHandles.push_back(object.handle);
            } else if (object.m_kind == DRW_PointCloudDef::Reactor) {
                if (object.parentHandle == 0u
                    || object.parentHandle == DRW::NoHandle
                    || !object.reactorHandles.empty()
                    || object.reactorCount() != 0
                    || !object.m_sourceFilename.empty()
                    || object.m_isLoaded || object.m_pointCount != 0u
                    || object.m_extentsMin.x != 0.0
                    || object.m_extentsMin.y != 0.0
                    || object.m_extentsMin.z != 0.0
                    || object.m_extentsMax.x != 0.0
                    || object.m_extentsMax.y != 0.0
                    || object.m_extentsMax.z != 0.0
                    || !reactors.emplace(object.handle, &object).second)
                    return fail("POINTCLOUDDEFREACTOR fields or owner are invalid");
                m_pointCloudClassicReactorHandles.push_back(object.handle);
            } else {
                return fail("classic and DefinitionEx/ReactorEx records cannot be mixed");
            }
        }
        if (definitions.empty() || reactors.empty()
            || definitions.size() + reactors.size()
                != data.pointCloudDefinitions.size())
            return fail("only complete classic Definition/Reactor graphs are admitted");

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
                [&definitions](const DRW_Dictionary::Entry& entry) {
                    return definitions.count(entry.m_handle) != 0u;
                });
            if (!namesDefinition)
                continue;
            ++dictionaryCandidates;
            definitionDictionary = &candidate;
            dictionaryHandle = candidate.handle;
            rootKey = rootEntry.m_name;
        }
        const std::size_t rootAliases = static_cast<std::size_t>(
            std::count_if(
                data.namedObjectDictionary.m_entries.begin(),
                data.namedObjectDictionary.m_entries.end(),
                [dictionaryHandle](const DRW_Dictionary::Entry& entry) {
                    return entry.m_handle == dictionaryHandle;
                }));
        if (dictionaryCandidates != 1u || definitionDictionary == nullptr
            || dictionaryHandle == 0u || dictionaryHandle == DRW::NoHandle
            || rootKey.empty() || rootAliases != 1u
            || definitionDictionary->parentHandle
                != data.namedObjectDictionary.handle
            || definitionDictionary->hardOwner < 0
            || definitionDictionary->hardOwner > 1
            || definitionDictionary->xDictHandle != 0u
            || !definitionDictionary->reactorHandles.empty()
            || definitionDictionary->reactorCount() != 0
            || !definitionDictionary->appData.empty()
            || !definitionDictionary->extData.empty()
            || definitionDictionary->hasDataStorageBinaryData()
            || !definitionDictionary->hasCompleteDxfEntries()
            || !definitionDictionary->hasCompleteDwgEntries())
            return fail("classic definitions require one directly NOD-owned dictionary with complete entries");
        if (!sourceDictionaryMatches(
                dictionaryHandle,
                dxfRW::DxfStructuralSourceView::Kind::Dictionary,
                *definitionDictionary))
            return fail("imported classic definition dictionary lacks same-generation physical source binding");

        const int expectedEntryCode = definitionDictionary->hardOwner == 1
            ? 360 : 350;
        if (definitionDictionary->m_entries.size() != definitions.size())
            return fail("definition dictionary contains unsupported or missing entries");
        definitionEntryHandles.reserve(definitions.size());
        definitionEntryNames.reserve(definitions.size());
        for (const DRW_Dictionary::Entry& entry :
             definitionDictionary->m_entries) {
            const std::string name = layoutSymbolKey(entry.m_name);
            const auto definition = definitions.find(entry.m_handle);
            const int actualCode = entry.m_dxfHandleCode
                    == DRW_Dictionary::Entry::DxfHandleCode::Unspecified
                ? expectedEntryCode
                : static_cast<int>(entry.m_dxfHandleCode);
            if (entry.m_name.empty() || name.empty()
                || !definitionEntryNames.insert(name).second
                || !definitionEntryHandles.insert(entry.m_handle).second
                || actualCode != expectedEntryCode
                || definition == definitions.end()
                || definition->second->parentHandle != dictionaryHandle)
                return fail("dictionary entries do not uniquely own every classic definition");
        }
        for (const auto& definition : definitions) {
            const DRW_PointCloudDef& value = *definition.second;
            if (definitionEntryHandles.count(definition.first) != 1u
                || value.reactorHandles.empty()
                || value.reactorCount()
                    != static_cast<std::int32_t>(value.reactorHandles.size()))
                return fail("each classic definition needs a complete reactor list");
            std::unordered_set<std::uint32_t> uniqueReactors;
            uniqueReactors.reserve(value.reactorHandles.size());
            for (const std::uint32_t reactorHandle : value.reactorHandles) {
                if (reactorHandle == 0u || reactorHandle == DRW::NoHandle
                    || reactors.count(reactorHandle) != 1u
                    || !uniqueReactors.insert(reactorHandle).second)
                    return fail("definition reactor list contains a missing, duplicate, or wrong-kind target");
            }
        }

        std::size_t cloudCount = 0u;
        std::unordered_set<const dx_ifaceBlock*> scannedBlocks;
        const auto inspectBlock = [&](const dx_ifaceBlock* block) {
            if (block == nullptr || !scannedBlocks.insert(block).second)
                return true;
            for (const DRW_Entity* entity : block->ent) {
                if (entity == nullptr)
                    return false;
                if (entity->handle != 0u
                    && entity->handle != DRW::NoHandle
                    && !allEntityHandles.insert(entity->handle).second)
                    return false;
                if (entity->eType != DRW::POINTCLOUD)
                    continue;
                const auto* cloud = dynamic_cast<const DRW_PointCloud*>(entity);
                if (cloud == nullptr || typeid(*entity) != typeid(DRW_PointCloud)
                    || cloud->handle == 0u || cloud->handle == DRW::NoHandle
                    || cloud->definitionHandle == 0u
                    || cloud->definitionHandle == DRW::NoHandle
                    || cloud->reactorHandle == 0u
                    || cloud->reactorHandle == DRW::NoHandle
                    || definitions.count(cloud->definitionHandle) != 1u
                    || reactors.count(cloud->reactorHandle) != 1u
                    || reactors.at(cloud->reactorHandle)->parentHandle
                        != cloud->handle
                    || !usedReactors.insert(cloud->reactorHandle).second)
                    return false;
                observedReactorsByDefinition[cloud->definitionHandle]
                    .push_back(cloud->reactorHandle);
                ++cloudCount;
            }
            return true;
        };
        if (!inspectBlock(data.mBlock))
            return fail("POINTCLOUD references are missing, ambiguous, or wrongly owned");
        for (const dx_ifaceBlock* block : data.blocks) {
            if (!inspectBlock(block))
                return fail("POINTCLOUD references are missing, ambiguous, or wrongly owned");
        }
        if (cloudCount == 0u || usedReactors.size() != reactors.size()
            || observedReactorsByDefinition.size() != definitions.size())
            return fail("every classic definition and reactor must reach an emitted POINTCLOUD entity");
        for (const auto& definition : definitions) {
            std::vector<std::uint32_t> expected =
                definition.second->reactorHandles;
            std::vector<std::uint32_t> observed =
                observedReactorsByDefinition[definition.first];
            std::sort(expected.begin(), expected.end());
            std::sort(observed.begin(), observed.end());
            if (expected != observed)
                return fail("definition reactor list is not reciprocal with its cloud entities");
        }
        for (const std::uint32_t entityHandle : allEntityHandles) {
            if (definitions.count(entityHandle) != 0u
                || reactors.count(entityHandle) != 0u
                || entityHandle == data.namedObjectDictionary.handle
                || entityHandle == dictionaryHandle)
                return fail("classic point-cloud graph identity collides with an entity");
        }
        for (const DRW_Dictionary& dictionary : data.dictionaries) {
            if (definitions.count(dictionary.handle) != 0u
                || reactors.count(dictionary.handle) != 0u)
                return fail("classic point-cloud object identity collides with a DICTIONARY");
        }
        if (definitions.count(data.namedObjectDictionary.handle) != 0u
            || reactors.count(data.namedObjectDictionary.handle) != 0u)
            return fail("classic point-cloud object identity collides with the NOD");
    } catch (...) {
        m_pointCloudClassicDefinitionHandles.clear();
        m_pointCloudClassicReactorHandles.clear();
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
    if (data.pointCloudObjectCaptureFailed)
        return fail("typed object callback capture is incomplete");
    const std::size_t retainedTypedCount =
        data.pointCloudDefinitions.size()
        + data.navisworksModelDefinitions.size()
        + data.pointCloudColorMaps.size();
    if (retainedTypedCount != data.pointCloudObjectRetainedRecords)
        return fail("retained callback counters do not match the typed records");
    std::size_t pointCloudExEntityCount = 0u;
    std::unordered_set<const dx_ifaceBlock*> scannedPointCloudBlocks;
    const auto countPointCloudEx = [&](const dx_ifaceBlock* block) {
        if (block == nullptr)
            return false;
        if (!scannedPointCloudBlocks.insert(block).second)
            return true;
        for (const DRW_Entity* entity : block->ent) {
            if (entity == nullptr)
                return false;
            if (entity->eType == DRW::POINTCLOUDEX) {
                if (dynamic_cast<const DRW_PointCloudEx*>(entity) == nullptr
                    || typeid(*entity) != typeid(DRW_PointCloudEx)
                    || pointCloudExEntityCount
                        == (std::numeric_limits<std::size_t>::max)())
                    return false;
                ++pointCloudExEntityCount;
            }
        }
        return true;
    };
    try {
        if (!countPointCloudEx(data.mBlock))
            return fail("invalid POINTCLOUDEX output inventory");
        for (const dx_ifaceBlock* block : data.blocks) {
            if (!countPointCloudEx(block))
                return fail("invalid POINTCLOUDEX output inventory");
        }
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
    if (retainedTypedCount == 0u) {
        if (pointCloudExEntityCount != 0u
            && data.sourceFormat != dx_source_format::Unknown)
            return fail("POINTCLOUDEX entity has no retained definition/reactor graph");
        return true;
    }
    if (data.sourceFormat == dx_source_format::DXF) {
        const auto& capture = data.m_pointCloudDefinitionSources;
        if (data.m_pointCloudDefinitionSourceCaptureFailed
            || capture.size() != data.pointCloudDefinitions.size())
            return fail("DXF definition source/carrier capture is incomplete");
        auto typed = data.pointCloudDefinitions.begin();
        for (const dx_data::PointCloudDefinitionSourceInput& input : capture) {
            if (typed == data.pointCloudDefinitions.end()
                || input.container != &data
                || input.generation != data.importGeneration
                || input.containerId != data.m_entitiesContainerIdentity.value
                || input.physical == nullptr
                || input.physicalOwner.get() != input.physical.get()
                || input.physicalStatus
                    != DRW_DxfObjectPhysicalSource::Status::Complete
                || !input.physicalCarrierMatched
                || !input.typedCallbackMatched
                || input.raw.m_version != data.sourceVersion
                || input.physical->version != data.sourceVersion
                || !pointCloudRawDxfObjectMatchesPhysical(
                    input.raw, *input.physical)
                || !pointCloudDefinitionRawProjectsToModel(
                    input.raw, input.typed, input.physical->version)
                || !pointCloudDefinitionModelEqual(
                    *typed, input.typed, input.physical->version)) {
                return fail("DXF definition physical fields, raw carrier, and typed callback do not bind");
            }
            ++typed;
        }
        if (typed != data.pointCloudDefinitions.end())
            return fail("DXF definition source rows are not complete");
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
    if (!data.hasNamedObjectDictionary
        || data.namedObjectDictionary.handle == 0u
        || data.namedObjectDictionary.handle == DRW::NoHandle
        || data.namedObjectDictionary.parentHandle != 0u
        || !data.namedObjectDictionary.hasCompleteDxfEntries()
        || !data.namedObjectDictionary.hasCompleteDwgEntries())
        return fail("a complete named-object dictionary root is required");
    std::size_t rootMatches = 0u;
    std::uint32_t dictionaryHandle = 0u;
    for (const DRW_Dictionary::Entry& entry :
         data.namedObjectDictionary.m_entries) {
        if (!sameAsciiName(entry.m_name, "ACAD_POINTCLOUD_EX_DICT"))
            continue;
        ++rootMatches;
        dictionaryHandle = entry.m_handle;
    }
    const std::size_t rootTargetAliases = static_cast<std::size_t>(
        std::count_if(data.namedObjectDictionary.m_entries.begin(),
                      data.namedObjectDictionary.m_entries.end(),
            [dictionaryHandle](const DRW_Dictionary::Entry& entry) {
                return entry.m_handle == dictionaryHandle;
            }));
    if (rootMatches != 1u || dictionaryHandle == 0u
        || dictionaryHandle == DRW::NoHandle || rootTargetAliases != 1u)
        return fail("NOD must contain one ACAD_POINTCLOUD_EX_DICT edge");

    const DRW_Dictionary* definitionDictionary = nullptr;
    std::size_t dictionaryMatches = 0u;
    for (const DRW_Dictionary& candidate : data.dictionaries) {
        if (candidate.handle != dictionaryHandle)
            continue;
        definitionDictionary = &candidate;
        ++dictionaryMatches;
    }
    if (dictionaryMatches != 1u || definitionDictionary == nullptr
        || definitionDictionary->tType != DRW::DICTIONARY
        || definitionDictionary->parentHandle
            != data.namedObjectDictionary.handle
        || !definitionDictionary->hasCompleteDxfEntries()
        || !definitionDictionary->hasCompleteDwgEntries()
        || definitionDictionary->hardOwner < 0
        || definitionDictionary->hardOwner > 1
        || definitionDictionary->xDictHandle != 0u
        || !definitionDictionary->reactorHandles.empty()
        || definitionDictionary->reactorCount() != 0
        || !definitionDictionary->appData.empty()
        || !definitionDictionary->extData.empty()
        || definitionDictionary->hasDataStorageBinaryData())
        return fail("point-cloud definition dictionary is missing, ambiguous, or has unsupported metadata");

    std::unordered_map<std::uint32_t, const DRW_PointCloudDef*> definitions;
    std::unordered_map<std::uint32_t, const DRW_PointCloudDef*> reactors;
    std::unordered_set<std::uint32_t> entryHandles;
    std::unordered_set<std::string> entryNames;
    std::unordered_set<std::uint32_t> entityHandles;
    std::unordered_set<std::uint32_t> allEntityHandles;
    std::unordered_map<std::uint32_t, std::vector<std::uint32_t>>
        entityReactorsByDefinition;
    std::unordered_set<std::uint32_t> usedReactors;
    const auto commonMetadataIsEmpty = [](const DRW_TableEntry& entry) {
        return entry.xDictHandle == 0u
            && entry.extensionDictionaryFlag() == 0u
            && entry.reactorCount()
                == static_cast<std::int32_t>(entry.reactorHandles.size())
            && entry.pendingAppIdResolutions.empty()
            && entry.pendingLayerRefResolutions.empty()
            && entry.appData.empty() && entry.extData.empty()
            && !entry.hasDataStorageBinaryData();
    };
    const auto finiteCoord = [](const DRW_Coord& value) {
        return std::isfinite(value.x) && std::isfinite(value.y)
            && std::isfinite(value.z);
    };
    try {
        definitions.reserve(data.pointCloudDefinitions.size());
        reactors.reserve(data.pointCloudDefinitions.size());
        entryHandles.reserve(definitionDictionary->m_entries.size());
        entryNames.reserve(definitionDictionary->m_entries.size());
        for (const DRW_PointCloudDef& definition :
             data.pointCloudDefinitions) {
            if (definition.tType != DRW::POINTCLOUDDEF)
                return fail("point-cloud definition callback has the wrong object type");
            if (definition.handle == 0u
                || definition.handle == DRW::NoHandle)
                return fail("point-cloud definition callback has no valid identity");
            if (definition.m_classVersion < 0
                || definition.m_classVersion
                    > DRW_PointCloudDef::kMaxClassVersion)
                return fail("point-cloud definition class version is outside the closed profile");
            if (!commonMetadataIsEmpty(definition))
                return fail("point-cloud definition has unbound common object metadata");
            if (definition.m_kind == DRW_PointCloudDef::DefinitionEx) {
                if (definition.parentHandle != dictionaryHandle
                    || definition.m_sourceFilename.empty()
                    || definition.m_pointCount
                        > DRW_PointCloudDef::kMaxPointCount
                    || !finiteCoord(definition.m_extentsMin)
                    || !finiteCoord(definition.m_extentsMax)
                    || !definitions.emplace(definition.handle,
                                             &definition).second)
                    return fail("POINTCLOUDDEFINITIONEX fields or dictionary owner are invalid");
                m_pointCloudExDefinitionHandles.push_back(definition.handle);
            } else if (definition.m_kind == DRW_PointCloudDef::ReactorEx) {
                if (definition.parentHandle == 0u
                    || definition.parentHandle == DRW::NoHandle
                    || !definition.reactorHandles.empty()
                    || definition.reactorCount() != 0
                    || !definition.m_sourceFilename.empty()
                    || definition.m_isLoaded || definition.m_pointCount != 0u
                    || definition.m_extentsMin.x != 0.0
                    || definition.m_extentsMin.y != 0.0
                    || definition.m_extentsMin.z != 0.0
                    || definition.m_extentsMax.x != 0.0
                    || definition.m_extentsMax.y != 0.0
                    || definition.m_extentsMax.z != 0.0
                    || !reactors.emplace(definition.handle,
                                         &definition).second)
                    return fail("POINTCLOUDDEFREACTOREX fields or entity owner are invalid");
                m_pointCloudExReactorHandles.push_back(definition.handle);
            } else {
                return fail("classic point-cloud definition/reactor variants are outside this graph profile");
            }
        }
        if (definitions.empty() || reactors.empty()
            || definitions.size() + reactors.size()
                != data.pointCloudDefinitions.size()
            || definitionDictionary->m_entries.size() != definitions.size())
            return fail("only complete DefinitionEx/ReactorEx pairs are admitted");

        for (const DRW_Dictionary::Entry& entry :
             definitionDictionary->m_entries) {
            const std::string foldedName = layoutSymbolKey(entry.m_name);
            const std::uint32_t target = entry.m_handle;
            const bool hasUniqueDefinition = definitions.count(target) == 1u;
            const int expectedCode = definitionDictionary->hardOwner == 1
                ? 360 : 350;
            const int actualCode = entry.m_dxfHandleCode
                    == DRW_Dictionary::Entry::DxfHandleCode::Unspecified
                ? expectedCode
                : static_cast<int>(entry.m_dxfHandleCode);
            if (entry.m_name.empty() || foldedName.empty()
                || target == 0u || target == DRW::NoHandle
                || !entryHandles.insert(target).second
                || !entryNames.insert(foldedName).second
                || actualCode != expectedCode || !hasUniqueDefinition
                || definitions.at(target)->parentHandle
                    != definitionDictionary->handle)
                return fail("definition dictionary entries do not uniquely own every DefinitionEx");
        }
        for (const auto& definition : definitions) {
            if (entryHandles.count(definition.first) != 1u
                || definition.second->reactorHandles.empty()
                || definition.second->reactorCount()
                    != static_cast<std::int32_t>(
                        definition.second->reactorHandles.size()))
                return fail("each DefinitionEx must own its complete reactor list");
            std::unordered_set<std::uint32_t> reactorSet;
            reactorSet.reserve(definition.second->reactorHandles.size());
            for (const std::uint32_t reactorHandle :
                 definition.second->reactorHandles) {
                if (reactorHandle == 0u || reactorHandle == DRW::NoHandle
                    || reactors.count(reactorHandle) != 1u
                    || !reactorSet.insert(reactorHandle).second)
                    return fail("DefinitionEx reactor list contains a missing, duplicate, or wrong-kind target");
            }
        }

        std::unordered_set<const dx_ifaceBlock*> scannedBlocks;
        const auto inspectBlock = [&](const dx_ifaceBlock* block) {
            if (block == nullptr || !scannedBlocks.insert(block).second)
                return true;
            for (const DRW_Entity* entity : block->ent) {
                if (entity == nullptr)
                    return false;
                if (entity->handle != 0u
                    && entity->handle != DRW::NoHandle
                    && !allEntityHandles.insert(entity->handle).second)
                    return false;
                if (entity->eType != DRW::POINTCLOUDEX)
                    continue;
                const auto* cloud = dynamic_cast<const DRW_PointCloudEx*>(entity);
                if (cloud == nullptr || typeid(*entity) != typeid(DRW_PointCloudEx)
                    || cloud->handle == 0u || cloud->handle == DRW::NoHandle
                    || !entityHandles.insert(cloud->handle).second
                    || !cloud->appData.empty() || !cloud->extData.empty()
                    || cloud->numProxyGraph != 0
                    || !cloud->proxyGraphics.empty()
                    || cloud->definitionHandle == 0u
                    || cloud->definitionHandle == DRW::NoHandle
                    || cloud->reactorHandle == 0u
                    || cloud->reactorHandle == DRW::NoHandle
                    || definitions.count(cloud->definitionHandle) != 1u
                    || reactors.count(cloud->reactorHandle) != 1u
                    || reactors.at(cloud->reactorHandle)->parentHandle
                        != cloud->handle
                    || !usedReactors.insert(cloud->reactorHandle).second)
                    return false;
                entityReactorsByDefinition[cloud->definitionHandle]
                    .push_back(cloud->reactorHandle);
            }
            return true;
        };
        if (!inspectBlock(data.mBlock))
            return fail("POINTCLOUDEX entity references are missing, ambiguous, or wrongly owned");
        for (const dx_ifaceBlock* block : data.blocks) {
            if (!inspectBlock(block))
                return fail("POINTCLOUDEX entity references are missing, ambiguous, or wrongly owned");
        }
        if (usedReactors.size() != reactors.size()
            || entityReactorsByDefinition.size() != definitions.size())
            return fail("every retained reactor and definition must be referenced by an emitted POINTCLOUDEX entity");
        for (const std::uint32_t entityHandle : allEntityHandles) {
            if (definitions.count(entityHandle) != 0u
                || reactors.count(entityHandle) != 0u
                || entityHandle == data.namedObjectDictionary.handle
                || entityHandle == definitionDictionary->handle)
                return fail("POINTCLOUDEX graph identities collide with a source entity");
        }
        for (const auto& definition : definitions) {
            auto expected = definition.second->reactorHandles;
            auto observed = entityReactorsByDefinition[definition.first];
            std::sort(expected.begin(), expected.end());
            std::sort(observed.begin(), observed.end());
            if (expected != observed)
                return fail("DefinitionEx reactor list is not reciprocal with its cloud entities");
        }
        for (const auto& dictionary : data.dictionaries) {
            if (dictionary.handle == definitionDictionary->handle)
                continue;
            if (dictionary.handle == 0u
                || dictionary.handle == DRW::NoHandle)
                continue;
            if (definitions.count(dictionary.handle) != 0u
                || reactors.count(dictionary.handle) != 0u)
                return fail("point-cloud object identity collides with a DICTIONARY");
        }
        if (definitions.count(data.namedObjectDictionary.handle) != 0u
            || reactors.count(data.namedObjectDictionary.handle) != 0u
            || definitions.count(definitionDictionary->handle) != 0u
            || reactors.count(definitionDictionary->handle) != 0u)
            return fail("point-cloud object identity collides with its owner dictionary");
    } catch (...) {
        m_pointCloudExDefinitionHandles.clear();
        m_pointCloudExReactorHandles.clear();
        return fail("allocation failure while validating the bounded graph");
    }
    m_pointCloudExDictionaryHandle = dictionaryHandle;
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
