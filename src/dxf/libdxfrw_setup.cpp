/******************************************************************************
**  libDXFrw - Library to read/write DXF files (ascii & binary)              **
**                                                                           **
**  Copyright (C) 2016-2021 A. Stebich (librecad@mail.lordofbikes.de)        **
**  Copyright (C) 2011-2015 José F. Soriano, rallazz@gmail.com               **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/


#include "libdxfrw.h"
#include "drw_dxf_capabilities.h"
#include <cerrno>
#include <cctype>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <limits>
#include <new>
#include <set>
#include <sstream>
#include <cassert>
#include <chrono>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <unordered_set>
#include "handle_allocator.h"
#include "intern/drw_textcodec.h"
#include "intern/sabheader.h"
#include "intern/dxfparserlimits.h"
#include "intern/dxfreader.h"
#include "intern/dxfstylefont.h"
#include "intern/dxfnumber.h"
#include "intern/dxf_hex.h"
#include "intern/dxfcode.h"
#include "intern/dxfwriter.h"
#include "intern/dxfmaterial.h"
#include "intern/dxf_staged_output.h"
#include "intern/dxf_raster_output.h"
#include "intern/dxf_symbol_output.h"
#include "intern/dxftransparency.h"
#include "intern/dxf_ac1027_bound_layer.h"
#include "intern/dxftablecapacity.h"
#include "intern/dxftablecontent.h"
#include "intern/dxffield.h"
#include "intern/dxfblockrecord.h"
#include "intern/dxfattdef.h"
#include "intern/dxfcompound.h"
#include "intern/dxftable.h"
#include "intern/dxflayout.h"
#include "intern/dxfviewucs.h"
#include "intern/dxfrendersettings.h"
#include "intern/dxfrenderingsource.h"
#include "intern/dxfblock.h"
#include "intern/dxfblockchildren.h"
#include "intern/dxfentitiessource.h"
#include "intern/dxfwholesource.h"
#include "intern/dxfentitiesauth.h"
#include "intern/dxfmleadercolor.h"
#include "intern/dxfidentitysource.h"
#include "intern/dxfobjectphysicalsource.h"
#include "intern/dxfentitiesdelivery.h"
#include "intern/dxfblockdelivery.h"
#include "intern/drw_dbg.h"
#include "intern/drw_reserve.h"
#include "intern/dwg_dxf_output_transaction.h"
#include "intern/dwgsafety.h"
#include "intern/dwgutil.h"
#include "intern/proxygraphicdecoder.h"

#define FIRSTHANDLE 48

#include "libdxfrw_detail.h"

namespace {
constexpr std::size_t kMaxDxfSetupTableRecords =
    DRW::kMaxDxfTypedTableRecords;
}

namespace {
constexpr std::size_t kMaxDxfSetupTableItems =
    DRW::kMaxDxfTypedTableItems;
}

namespace {
constexpr std::size_t kMaxDxfSetupTableRetainedBytes =
    DRW::kMaxDxfTypedTableRetainedBytes;
}

namespace {
bool validImageDefinitionPlanEntry(
        const dxfRW::ImageDefinitionPlanEntry& entry);
}
namespace {
bool addDxfSetupRetainedBytes(std::size_t amount,
                              std::size_t& total) noexcept;
}
namespace {
bool addDxfSetupItems(std::size_t count, std::size_t& total) noexcept;
}
namespace {
bool addDxfSetupVectorStorage(std::size_t count, std::size_t slotSize,
                              std::size_t& bytes) noexcept;
}
namespace {
bool addDxfSetupSlots(std::size_t count, std::size_t slotSize,
                      std::size_t& bytes,
                      std::size_t& items) noexcept;
}
namespace {
bool addDxfSetupText(const std::string& value, std::size_t& bytes,
                     std::size_t& items) noexcept;
}
namespace {
bool addDxfSetupVariant(const DRW_Variant& value, std::size_t nodeBytes,
                        std::size_t& bytes,
                        std::size_t& items,
                        bool countItem = true) noexcept;
}
namespace {
bool addDxfSetupTableEntryPayload(const DRW_TableEntry& entry,
                                  std::size_t& bytes,
                                  std::size_t& items) noexcept;
}
namespace {
template <typename Records, typename EstimateRecord>
bool estimateDxfSetupRecords(const Records& records,
                             std::size_t& estimate,
                             std::size_t& itemCount,
                             EstimateRecord estimateRecord) noexcept;
}
namespace {
bool estimateOneSourceBlockRecord(const DRW_Block_Record& record,
                                  std::size_t& bytes,
                                  std::size_t& items) noexcept;
}
namespace {
bool estimateOneCanonicalLineType(const DRW_LType& lineType,
                                  std::size_t& bytes,
                                  std::size_t& items) noexcept;
}
namespace {
bool estimateOneNamedDictionary(const DRW_Dictionary& dictionary,
                                std::size_t& bytes,
                                std::size_t& items) noexcept;
}
namespace {
bool estimateOneGroup(const DRW_Group& group, std::size_t& bytes,
                      std::size_t& items) noexcept;
}
namespace {
bool estimateOneImageDefinitionPlanEntry(
        const dxfRW::ImageDefinitionPlanEntry& entry,
        std::size_t& bytes, std::size_t& items) noexcept;
}

dxfRW::dxfRW(const char* name)
    : m_handleAllocator(std::make_unique<HandleAllocator>()) {
    DRW_DBGSL(DRW_dbg::Level::None);
    fileName = name == nullptr ? std::string{} : std::string{name};
}

dxfRW::~dxfRW(){
    for (std::vector<DRW_ImageDef*>::iterator it=imageDef.begin(); it!=imageDef.end(); ++it)
        delete *it;

    imageDef.clear();
}

namespace {
bool validImageDefinitionPlanEntry(
        const dxfRW::ImageDefinitionPlanEntry& entry){
    const DRW_ImageDef& definition = entry.definition;
    if (entry.selectedReactors.size() > dwgSafety::MaxReactorCount
        || definition.reactorHandles.size() > dwgSafety::MaxReactorCount
        || definition.reactors.size() > dwgSafety::MaxReactorCount)
        return false;
    std::set<std::uint32_t> reactors;
    for (const auto& reactor : entry.selectedReactors) {
        if (reactor.handle == 0u || reactor.handle == DRW::NoHandle
            || reactor.handle == entry.sourceHandle || reactor.parentHandle == 0u || reactor.parentHandle == DRW::NoHandle
            || reactor.m_classVersion != 2 || reactor.hasDataStorageBinaryData()
            || !reactor.pendingAppIdResolutions.empty()
            || !reactor.pendingLayerRefResolutions.empty()
            || !reactors.insert(reactor.handle).second) return false;
    }
    return entry.sourceHandle != 0
        && entry.sourceHandle != DRW::NoHandle
        && definition.handle == entry.sourceHandle
        && !definition.name.empty()
        && definition.imgVersion >= 0
        && definition.imgVersion <= DRW_ImageDef::kMaxClassVersion
        && std::isfinite(definition.u)
        && std::isfinite(definition.v)
        && std::isfinite(definition.up)
        && std::isfinite(definition.vp)
        && definition.u >= 0.0 && definition.v >= 0.0
        && definition.loaded >= 0 && definition.loaded <= 1
        && definition.resolution >= 0 && definition.resolution <= 0xff;
}
}

bool dxfRW::setImageDefinitionPlan(
        const std::vector<ImageDefinitionPlanEntry>& definitions) {
    if (!preflightDxfSetup() || writer != nullptr)
        return false;
    std::size_t estimate = 0u;
    std::size_t itemCount = 0u;
    if (!estimateImageDefinitionPlanRetainedBytes(
            definitions, DRW::kMaxDxfTypedTableRetainedBytes,
            estimate, itemCount))
        return false;
    std::map<ImageDefinitionKey, ImageDefinitionPlanEntry> planned;
    try {
        for (const ImageDefinitionPlanEntry& entry : definitions) {
            if (!validImageDefinitionPlanEntry(entry))
                return false;
            const ImageDefinitionKey key{entry.importGeneration,
                                         entry.sourceHandle};
            if (!planned.emplace(key, entry).second)
                return false;
        }
        m_sourceImageDefinitionPlan.swap(planned);
    } catch (...) {
        return false;
    }
    return true;
}

bool dxfRW::setImageDefinitionPlan(
        std::vector<ImageDefinitionPlanEntry>&& definitions) {
    if (!preflightDxfSetup() || writer != nullptr)
        return false;
    std::size_t estimate = 0u;
    std::size_t itemCount = 0u;
    if (!estimateImageDefinitionPlanRetainedBytes(
            definitions, DRW::kMaxDxfTypedTableRetainedBytes,
            estimate, itemCount))
        return false;
    std::map<ImageDefinitionKey, ImageDefinitionPlanEntry> planned;
    try {
        for (const ImageDefinitionPlanEntry& entry : definitions) {
            if (!validImageDefinitionPlanEntry(entry))
                return false;
            const ImageDefinitionKey key{entry.importGeneration,
                                         entry.sourceHandle};
            if (!planned.emplace(key, ImageDefinitionPlanEntry{}).second)
                return false;
        }
        static_assert(std::is_nothrow_move_assignable<
                          ImageDefinitionPlanEntry>::value,
                      "IMAGEDEF plan transfer must be nothrow after allocation");
        for (ImageDefinitionPlanEntry& entry : definitions) {
            const ImageDefinitionKey key{entry.importGeneration,
                                         entry.sourceHandle};
            const auto destination = planned.find(key);
            if (destination == planned.end())
                return false;
            destination->second = std::move(entry);
        }
        m_sourceImageDefinitionPlan.swap(planned);
    } catch (...) {
        return false;
    }
    return true;
}

bool dxfRW::materializeImageDefinitionPlan() noexcept {
    try {
        if (m_sourceImageDefinitionPlan.size()
            > DRW_Dictionary::kMaxEntries)
            return false;
        std::map<std::uint32_t, unsigned char> sourceCounts;
        std::set<std::uint32_t> destinations;
        if (m_generatedImageDictionarySource) {
            for (const auto& entry : m_sourceImageDefinitionPlan) {
                auto& count = sourceCounts[entry.first.second];
                if (count < 2u) ++count;
                if (entry.first.second == m_generatedImageDictionarySource->handle
                    || entry.first.second == m_generatedNodSourceHandle
                    || entry.first.second == m_generatedGroupDictionarySourceHandle)
                    return false;
            }
        }
        const auto allocateSourceTarget = [this, &destinations](std::uint32_t source, std::uint32_t& output) {
            const auto remap = m_handleRemap.find(source);
            if (m_generatedImageDictionarySource && remap != m_handleRemap.end()) {
                output = remap->second;
                if (output == 0u || isDxfFixedOutputHandle(output)) return false;
                m_handleAllocator->reserveForWrite(output);
            } else if (!allocateDxfHandle(output)) return false;
            return !m_generatedImageDictionarySource || destinations.insert(output).second;
        };
        for (const auto& entry : m_sourceImageDefinitionPlan) {
            std::unique_ptr<DRW_ImageDef> definition =
                std::make_unique<DRW_ImageDef>(entry.second.definition);
            std::uint32_t outputHandle = 0;
            if (!allocateSourceTarget(entry.first.second, outputHandle))
                return false;
            definition->handle = outputHandle;
            // Generated IMAGEDEF_REACTOR children replace only the source
            // children identified by actual IMAGE writes. Independent source
            // reactors retain their typed handles for one translated emission.
            definition->reactors.clear();
            definition->appData.remove_if([](
                    const std::list<DRW_Variant>& group) {
                if (group.empty() || group.front().code() != 102
                    || group.front().c_str() == nullptr)
                    return false;
                std::string_view marker(group.front().c_str());
                if (!marker.empty() && marker.front() == '{')
                    marker.remove_prefix(1u);
                return dxfKeywordEquals(marker, "ACAD_REACTORS")
                    || dxfKeywordEquals(marker, "ACAD_XDICTIONARY");
            });
            DRW_ImageDef* raw = definition.get();
            imageDef.push_back(raw);
            definition.release();
            const auto inserted = m_plannedImageDefinitions.emplace(
                entry.first, raw);
            if (!inserted.second)
                return false;
            m_imagePlanSources.emplace(raw, &entry.second);
            auto& reactors = m_imagePlanReactorSources[raw];
            for (const auto& reactor : entry.second.selectedReactors) reactors.emplace(reactor.handle, &reactor);
            if (m_generatedImageDictionarySource
                && entry.first.first == m_generatedImageDictionaryGeneration) {
                if (sourceCounts.at(entry.first.second) == 1u)
                    m_plannedImageSourceHandles.emplace(entry.first.second, outputHandle);
                else
                    markSourceHandleAmbiguous(entry.first.second);
                for (const auto& reactor : entry.second.selectedReactors) {
                    std::uint32_t emitted = 0u;
                    if (!allocateSourceTarget(reactor.handle, emitted)
                        || !m_plannedImageSourceHandles.emplace(reactor.handle, emitted).second)
                        return false;
                }
            }
        }
        if (m_generatedImageDictionarySource) {
            if (!allocateSourceTarget(m_generatedImageDictionarySource->handle,
                                          m_plannedImageDictionaryHandle)) return false;
            m_plannedImageSourceHandles.emplace(m_generatedImageDictionarySource->handle,
                                                m_plannedImageDictionaryHandle);
        }
    } catch (...) {
        m_writeError = true;
        return false;
    }
    return true;
}

std::uint32_t dxfRW::dxfWriteImageDefinitionHandle(ImageDefinitionKey source) const noexcept {
    if (!m_dxfWriteAttemptActive || writer == nullptr) return 0u;
    const auto found = m_plannedImageDefinitions.find(source);
    return found == m_plannedImageDefinitions.end() ? 0u : found->second->handle;
}

const dxfRW::ImageDefinitionPlanEntry* dxfRW::dxfWriteImageSource(ImageDefinitionKey source) const noexcept {
    if (!m_dxfWriteAttemptActive || writer == nullptr) return nullptr;
    const auto found = m_sourceImageDefinitionPlan.find(source);
    return found == m_sourceImageDefinitionPlan.end() ? nullptr : &found->second;
}

const DRW_ImageDef* dxfRW::dxfWriteGeneratedImageDefinition(ImageDefinitionKey source) const noexcept {
    if (!m_dxfWriteAttemptActive || writer == nullptr) return nullptr;
    const auto found = m_plannedImageDefinitions.find(source);
    return found == m_plannedImageDefinitions.end() ? nullptr : found->second;
}

std::uint32_t dxfRW::dxfWriteImageReactorHandle(ImageDefinitionKey definition,
                                             std::uint32_t sourceReactor) const noexcept {
    if (!m_dxfWriteAttemptActive || writer == nullptr) return 0u;
    const auto found = m_plannedImageDefinitions.find(definition);
    if (found == m_plannedImageDefinitions.end()) return 0u;
    const auto replacements = m_regeneratedImageSourceReactors.find(found->second);
    if (replacements == m_regeneratedImageSourceReactors.end()) return 0u;
    const auto reactor = replacements->second.find(sourceReactor);
    return reactor == replacements->second.end() ? 0u : reactor->second;
}

const DRW_Dictionary* dxfRW::dxfWriteImageDictionarySource(std::uint32_t& emitted) const noexcept {
    emitted = 0u;
    if (!m_dxfWriteAttemptActive || writer == nullptr || !m_generatedImageDictionarySource) return nullptr;
    emitted = m_plannedImageDictionaryHandle;
    return m_generatedImageDictionarySource.get();
}

const DRW_Dictionary* dxfRW::dxfWriteGeneratedRootSource(bool groups) const noexcept {
    if (!m_dxfWriteAttemptActive || !m_dxfGroupPlanFrozen || writer == nullptr) return nullptr;
    return groups ? m_generatedGroupDictionarySource.get() : m_generatedNodSource.get();
}

const std::vector<std::pair<std::string, std::string>>* dxfRW::dxfWriteRootEntries() const noexcept {
    return m_dxfWriteAttemptActive && m_dxfGroupPlanFrozen && writer != nullptr ? &m_rootDictEntries : nullptr;
}

std::uint32_t dxfRW::dxfWriteDefaultPlotStyleDictionaryHandle() const noexcept {
    return m_dxfWriteAttemptActive && m_dxfGroupPlanFrozen && writer != nullptr
        ? m_dxfDefaultPlotDictionary : 0u;
}

std::uint32_t dxfRW::dxfWriteDefaultPlotStylePlaceholderHandle() const noexcept {
    return m_dxfWriteAttemptActive && m_dxfGroupPlanFrozen && writer != nullptr
        ? m_dxfDefaultPlotPlaceholder : 0u;
}

std::uint32_t dxfRW::dxfWriteImageDictionaryHandle() const noexcept {
    return m_dxfWriteAttemptActive && m_dxfGroupPlanFrozen && writer != nullptr ? m_plannedImageDictionaryHandle : 0u;
}

bool dxfRW::reserveHandle(std::uint32_t h) {
    if (!preflightDxfSetup())
        return false;
    try {
        if (m_dxfWriteAttemptActive)
            m_handleAllocator->reserveForWrite(h);
        else
            m_handleAllocator->reserve(h);
        return true;
    } catch (...) {
        m_handleReservationFailed = true;
        if (m_dxfWriteAttemptActive) {
            // The admitted write will fail and roll back this reservation
            // failure itself. Do not poison its corrected same-codec retry
            // with a second, stale preflight failure.
            m_writeError = true;
        } else {
            // A caller may reserve raw/source handles before write(). Keep
            // the generation guard for a failure that would otherwise be
            // invisible to the next whole-file transaction.
            ++m_reservationFailureGeneration;
        }
        return false;
    }
}

void dxfRW::addDxfWriteHandleRemap(std::uint32_t sourceHandle,
                                  std::uint32_t emittedHandle) {
    if (!preflightDxfWrite())
        return;
    if (!m_dxfWriteBlockRemapPhase || sourceHandle == 0
        || sourceHandle == DRW::NoHandle || emittedHandle == 0
        || emittedHandle == DRW::NoHandle) {
        m_writeError = true;
        return;
    }

    // Explicit caller policy remains authoritative if the same source is also
    // reported by the consumer's per-write BLOCK_RECORD discovery.
    if (m_handleRemap.find(sourceHandle) != m_handleRemap.end())
        return;

    try {
        const auto inserted = m_dxfWriteHandleRemap.emplace(
            sourceHandle, emittedHandle);
        if (!inserted.second && inserted.first->second != emittedHandle)
            m_writeError = true;
    } catch (...) {
        m_writeError = true;
    }
}

void dxfRW::setReferenceResolver(
    std::function<std::uint32_t(std::uint32_t)> resolver) {
    if (!preflightDxfSetup())
        return;
    // Replacing or clearing a std::function from inside its own callback can
    // destroy the active target. Keep this setup-only, including finalization.
    if (writer != nullptr) {
        m_writeError = true;
        return;
    }
    m_referenceResolver = std::move(resolver);
}

bool dxfRW::setGeneratedDictionarySourceRecords(
        std::unique_ptr<DRW_Dictionary> nod,
        std::unique_ptr<DRW_Dictionary> groups,
        std::size_t maxRetainedBytes) {
    return setGeneratedDictionarySourceRecords(std::move(nod), std::move(groups),
        nullptr, 0u, maxRetainedBytes);
}

bool dxfRW::setGeneratedDictionarySourceRecords(
        std::unique_ptr<DRW_Dictionary> nod,
        std::unique_ptr<DRW_Dictionary> groups,
        std::unique_ptr<DRW_Dictionary> images,
        std::uint64_t imageImportGeneration,
        std::size_t maxRetainedBytes) {
    if (!preflightDxfSetup())
        return false;
    if ((m_dxfWriteAttemptActive && m_dxfGroupPlanFrozen)
        || (writer != nullptr && (images || m_generatedImageDictionarySource))) {
        m_writeError = true;
        return false;
    }
    if (maxRetainedBytes > DRW::kMaxDxfBinaryPayloadBytes || (!nod && (groups || images)))
        return false;
    std::size_t remaining = maxRetainedBytes;
    std::size_t items = DRW_TableEntry::kMaxExtendedDataItems;
    const auto charge = [&remaining](std::size_t size) {
        if (size > remaining)
            return false;
        remaining -= size;
        return true;
    };
    const auto slots = [&charge](std::size_t count, std::size_t size) {
        return count <= DRW::kMaxDxfBinaryPayloadBytes / size
            && charge(count * size);
    };
    const auto variant = [&charge, &items](const DRW_Variant* value) {
        if (value == nullptr || items == 0 || !charge(sizeof(DRW_Variant)))
            return false;
        --items;
        if (value->type() == DRW_Variant::STRING
            && (value->content.s == nullptr || !charge(value->content.s->size())))
            return false;
        if (value->type() == DRW_Variant::BINARY
            && (value->content.b == nullptr || !charge(value->content.b->size())))
            return false;
        const auto* color = value->dwgCmColorValue();
        return color == nullptr || (charge(sizeof(*color))
            && charge(color->colorName.size()) && charge(color->bookName.size()));
    };
    const auto valid = [&charge, &slots, &variant, &items](const DRW_Dictionary& value) {
        if (value.tType != DRW::DICTIONARY || value.handle == 0 || value.handle == DRW::NoHandle
            || value.hardOwner < 0 || value.hardOwner > 1 || value.cloning < 0
            || value.cloning > 5
            || value.m_entries.size() > DRW_Dictionary::kMaxEntries
            || !value.hasCompleteDwgEntries() || !value.m_pendingEntryName.empty()
            || value.countCap || value.hasDataStorageBinaryData()
            || !charge(sizeof(value)) || !charge(value.name.size())
            || value.reactorHandles.size() > items
            || !slots(value.reactorHandles.size(), sizeof(std::uint32_t))
            || !slots(value.extData.size(), sizeof(DRW_Variant*))
            || !slots(value.appData.size(), sizeof(std::list<DRW_Variant>) + 2u * sizeof(void*))
            || !slots(value.m_entries.size(), sizeof(DRW_Dictionary::Entry)))
            return false;
        items -= value.reactorHandles.size();
        for (const auto* pending : {&value.pendingAppIdResolutions, &value.pendingLayerRefResolutions}) {
            if (pending->size() > items
                || !slots(pending->size(), sizeof(DRW_TableEntry::PendingHandleRef)))
                return false;
            items -= pending->size();
        }
        for (const auto* data : value.extData) {
            if (!variant(data))
                return false;
        }
        for (const auto& group : value.appData) {
            if (!slots(group.size(), 2u * sizeof(void*)))
                return false;
            for (const auto& data : group) {
                if (!variant(&data))
                    return false;
            }
        }
        for (const auto& entry : value.m_entries) {
            using Edge = DRW_Dictionary::Entry::DxfHandleCode;
            if (items == 0 || entry.m_name.empty() || !charge(entry.m_name.size())
                || (entry.m_dxfHandleCode != Edge::Unspecified
                    && entry.m_dxfHandleCode != Edge::SoftOwner
                    && entry.m_dxfHandleCode != Edge::HardOwner))
                return false;
            --items;
        }
        return isValidDxfAppData(value.appData);
    };
    if ((nod && (!valid(*nod) || nod->parentHandle != 0))
        || (groups && (!valid(*groups) || groups->handle == nod->handle
                       || groups->parentHandle != nod->handle))
        || (images && (!valid(*images) || images->handle == nod->handle
                       || (groups && images->handle == groups->handle)
                       || images->parentHandle != nod->handle)))
        return false;
    try {
        std::size_t groupRoots = 0, imageRoots = 0;
        if (nod) {
            DxfDictionaryEntryAdmission entries;
            for (const auto& entry : nod->m_entries) {
                if (!entries.accept(entry.m_name, entry.m_handle))
                    return false;
                if (dxfSymbolNameKey(entry.m_name) == "ACAD_GROUP") {
                    if (!groups || entry.m_handle != groups->handle)
                        return false;
                    ++groupRoots;
                }
                if (dxfSymbolNameKey(entry.m_name) == "ACAD_IMAGE_DICT" && images) {
                    if (entry.m_handle != images->handle) return false;
                    ++imageRoots;
                }
            }
        }
        if (groups && groupRoots != 1u)
            return false;
        if (images && imageRoots != 1u)
            return false;
        if (images) {
            DxfDictionaryEntryAdmission entries;
            for (const auto& entry : images->m_entries)
                if (!entries.accept(entry.m_name, entry.m_handle)) return false;
        }
    } catch (...) {
        return false;
    }
    m_generatedNodSourceHandle = nod ? nod->handle : 0u;
    m_generatedGroupDictionarySourceHandle = groups ? groups->handle : 0u;
    m_generatedNodSource = std::move(nod);
    m_generatedGroupDictionarySource = std::move(groups);
    m_generatedImageDictionarySource = std::move(images);
    m_generatedImageDictionaryGeneration = imageImportGeneration;
    return true;
}

bool dxfRW::setFixedSpaceBlockEndCarriers(
        const DRW_Block *modelSpaceFooter,
        const DRW_Block *paperSpaceFooter) {
    if (!preflightDxfSetup() || writer != nullptr
        || (modelSpaceFooter != nullptr && !modelSpaceFooter->getIsEnd())
        || (paperSpaceFooter != nullptr && !paperSpaceFooter->getIsEnd())) {
        m_writeError = true;
        return false;
    }
    std::unique_ptr<DRW_Block> modelCopy;
    std::unique_ptr<DRW_Block> paperCopy;
    try {
        if (modelSpaceFooter != nullptr)
            modelCopy.reset(new DRW_Block(*modelSpaceFooter));
        if (paperSpaceFooter != nullptr)
            paperCopy.reset(new DRW_Block(*paperSpaceFooter));
    } catch (...) {
        m_writeError = true;
        return false;
    }
    m_fixedModelSpaceBlockEnd = std::move(modelCopy);
    m_fixedPaperSpaceBlockEnd = std::move(paperCopy);
    return true;
}

bool dxfRW::setFixedSpaceBlockBeginCarriers(
        const DRW_Block *modelSpaceBlock,
        const DRW_Block *paperSpaceBlock) {
    if (!preflightDxfSetup() || writer != nullptr
        || (modelSpaceBlock != nullptr && modelSpaceBlock->getIsEnd())
        || (paperSpaceBlock != nullptr && paperSpaceBlock->getIsEnd())) {
        m_writeError = true;
        return false;
    }
    std::unique_ptr<DRW_Block> modelCopy;
    std::unique_ptr<DRW_Block> paperCopy;
    try {
        if (modelSpaceBlock != nullptr)
            modelCopy.reset(new DRW_Block(*modelSpaceBlock));
        if (paperSpaceBlock != nullptr)
            paperCopy.reset(new DRW_Block(*paperSpaceBlock));
    } catch (...) {
        m_writeError = true;
        return false;
    }
    m_fixedModelSpaceBlockBegin = std::move(modelCopy);
    m_fixedPaperSpaceBlockBegin = std::move(paperCopy);
    return true;
}

std::uint32_t dxfRW::highWaterHandle() const {
    return m_handleAllocator->current();
}

bool dxfRW::isReservedHandle(std::uint32_t h) const {
    return m_handleAllocator->isExplicitlyReserved(h)
        || (m_dxfWriteAttemptActive
            && m_handleAllocator->isWriteReserved(h));
}

void dxfRW::setDebug(DRW::DebugLevel lvl){
    switch (lvl){
    case DRW::DebugLevel::Debug:
        DRW_DBGSL(DRW_dbg::Level::Debug);
        break;
    case DRW::DebugLevel::None:
        DRW_DBGSL(DRW_dbg::Level::None);
    }
}

void dxfRW::setDxfCompatibilityProfile(
    DxfCompatibilityProfile profile) noexcept {
    m_useTargetLegacyClassifier =
        profile == DxfCompatibilityProfile::LibreCadMasterLegacy;
}

dxfRW::DxfCompatibilityProfile dxfRW::dxfCompatibilityProfile() const noexcept {
    return m_useTargetLegacyClassifier
        ? DxfCompatibilityProfile::LibreCadMasterLegacy
        : DxfCompatibilityProfile::StandaloneSafe;
}

void dxfRW::setDxfWriteRecordInventoryEnabled(
        bool enabled, std::size_t maxHandles) {
    if (!preflightDxfSetup())
        return;
    if (writer != nullptr) {
        m_writeError = true;
        return;
    }
    m_dxfWriteRecordInventoryEnabled = enabled;
    m_dxfWriteRecordInventoryLimit = maxHandles;
}

namespace {
bool addDxfSetupRetainedBytes(std::size_t amount,
                              std::size_t& total) noexcept{
    if (total > kMaxDxfSetupTableRetainedBytes
        || amount > kMaxDxfSetupTableRetainedBytes - total)
        return false;
    total += amount;
    return true;
}
}

namespace {
bool addDxfSetupItems(std::size_t count, std::size_t& total) noexcept{
    if (total > kMaxDxfSetupTableItems
        || count > kMaxDxfSetupTableItems - total)
        return false;
    total += count;
    return true;
}
}

namespace {
bool addDxfSetupVectorStorage(std::size_t count, std::size_t slotSize,
                              std::size_t& bytes) noexcept{
    if (slotSize != 0u
        && count > kMaxDxfSetupTableRetainedBytes / slotSize)
        return false;
    return addDxfSetupRetainedBytes(count * slotSize, bytes);
}
}

namespace {
bool addDxfSetupSlots(std::size_t count, std::size_t slotSize,
                      std::size_t& bytes,
                      std::size_t& items) noexcept{
    if (!addDxfSetupItems(count, items))
        return false;
    return addDxfSetupVectorStorage(count, slotSize, bytes);
}
}

namespace {
bool addDxfSetupText(const std::string& value, std::size_t& bytes,
                     std::size_t& items) noexcept{
    if (value.size() >= kMaxDxfSetupTableRetainedBytes
        || !addDxfSetupItems(1u, items))
        return false;
    return addDxfSetupRetainedBytes(value.size() + 1u, bytes);
}
}

namespace {
bool addDxfSetupVariant(const DRW_Variant& value, std::size_t nodeBytes,
                        std::size_t& bytes,
                        std::size_t& items,
                        bool countItem) noexcept{
    if ((countItem && !addDxfSetupItems(1u, items))
        || !addDxfSetupRetainedBytes(nodeBytes, bytes))
        return false;
    std::size_t payload = 0u;
    if (!value.estimateRetainedPayloadBytes(
            kMaxDxfSetupTableRetainedBytes - bytes, payload))
        return false;
    return addDxfSetupRetainedBytes(payload, bytes);
}
}

namespace {
bool addDxfSetupTableEntryPayload(const DRW_TableEntry& entry,
                                  std::size_t& bytes,
                                  std::size_t& items) noexcept{
    if (!addDxfSetupText(entry.name, bytes, items)
        || !addDxfSetupSlots(entry.reactorHandles.size(),
                             sizeof(std::uint32_t), bytes, items)
        || !addDxfSetupSlots(entry.pendingAppIdResolutions.size(),
                             sizeof(DRW_TableEntry::PendingHandleRef),
                             bytes, items)
        || !addDxfSetupSlots(entry.pendingLayerRefResolutions.size(),
                             sizeof(DRW_TableEntry::PendingHandleRef),
                             bytes, items)
        || !addDxfSetupItems(entry.extData.size(), items)
        || !addDxfSetupVectorStorage(entry.extData.size(),
                                     sizeof(DRW_Variant*), bytes))
        return false;
    for (const DRW_Variant* value : entry.extData) {
        if (value != nullptr
            && !addDxfSetupVariant(*value, sizeof(DRW_Variant), bytes,
                                   items, false))
            return false;
    }

    for (const auto& appGroup : entry.appData) {
        if (!addDxfSetupItems(1u, items)
            || !addDxfSetupRetainedBytes(
                   sizeof(std::list<DRW_Variant>) + 2u * sizeof(void*),
                   bytes))
            return false;
        for (const DRW_Variant& value : appGroup) {
            if (!addDxfSetupVariant(
                    value, sizeof(DRW_Variant) + 2u * sizeof(void*),
                    bytes, items))
                return false;
        }
    }
    return true;
}
}

namespace {
template <typename Records, typename EstimateRecord>
bool estimateDxfSetupRecords(const Records& records,
                             std::size_t& estimate,
                             std::size_t& itemCount,
                             EstimateRecord estimateRecord) noexcept{
    using Record = typename Records::value_type;
    estimate = 0u;
    itemCount = 0u;
    if (records.size() > kMaxDxfSetupTableRecords
        || !addDxfSetupSlots(records.size(), sizeof(Record), estimate,
                             itemCount))
        return false;
    for (const Record& record : records) {
        if (!estimateRecord(record, estimate, itemCount))
            return false;
    }
    return true;
}
}

namespace {
bool estimateOneSourceBlockRecord(const DRW_Block_Record& record,
                                  std::size_t& bytes,
                                  std::size_t& items) noexcept{
    return addDxfSetupTableEntryPayload(record, bytes, items)
        && addDxfSetupText(record.xrefPath, bytes, items)
        && addDxfSetupText(record.description, bytes, items)
        && addDxfSetupSlots(record.previewData.size(), sizeof(std::uint8_t),
                            bytes, items)
        && addDxfSetupSlots(record.insertHandles.size(),
                            sizeof(std::uint32_t), bytes, items)
        && addDxfSetupSlots(record.entityMapCount(), sizeof(std::uint32_t),
                            bytes, items);
}
}

namespace {
bool estimateOneCanonicalLineType(const DRW_LType& lineType,
                                  std::size_t& bytes,
                                  std::size_t& items) noexcept{
    if (!addDxfSetupTableEntryPayload(lineType, bytes, items)
        || !addDxfSetupText(lineType.desc, bytes, items)
        || !addDxfSetupSlots(lineType.path.size(), sizeof(double), bytes,
                             items)
        || !addDxfSetupSlots(lineType.segments.size(),
                             sizeof(DRW_LTypeSegment), bytes, items)
        || !addDxfSetupSlots(lineType.shapeHandles.size(),
                             sizeof(std::uint32_t), bytes, items)
        || !addDxfSetupSlots(lineType.synchronizedLengthCount(),
                             sizeof(double), bytes, items)
        || !addDxfSetupSlots(lineType.retainedSegmentTextCount(),
                             sizeof(std::size_t), bytes, items))
        return false;
    for (const DRW_LTypeSegment& segment : lineType.segments) {
        if (!addDxfSetupText(segment.text, bytes, items))
            return false;
    }
    return true;
}
}

namespace {
bool estimateOneNamedDictionary(const DRW_Dictionary& dictionary,
                                std::size_t& bytes,
                                std::size_t& items) noexcept{
    if (dictionary.m_entries.size() > DRW_Dictionary::kMaxEntries
        || !addDxfSetupTableEntryPayload(dictionary, bytes, items)
        || !addDxfSetupSlots(dictionary.m_entries.size(),
                             sizeof(DRW_Dictionary::Entry), bytes, items))
        return false;
    for (const DRW_Dictionary::Entry& entry : dictionary.m_entries) {
        if (!addDxfSetupText(entry.m_name, bytes, items))
            return false;
    }
    return true;
}
}

namespace {
bool estimateOneGroup(const DRW_Group& group, std::size_t& bytes,
                      std::size_t& items) noexcept{
    return group.m_entityHandles.size() <= DRW_Group::kMaxEntityHandles
        && addDxfSetupTableEntryPayload(group, bytes, items)
        && addDxfSetupText(group.m_description, bytes, items)
        && addDxfSetupSlots(group.m_entityHandles.size(),
                            sizeof(std::uint32_t), bytes, items);
}
}

namespace {
bool estimateOneImageDefinitionPlanEntry(
        const dxfRW::ImageDefinitionPlanEntry& entry,
        std::size_t& bytes, std::size_t& items) noexcept{
    const DRW_ImageDef& definition = entry.definition;
    if (entry.selectedReactors.size() > dwgSafety::MaxReactorCount
        || definition.reactorHandles.size() > dwgSafety::MaxReactorCount
        || definition.reactors.size() > dwgSafety::MaxReactorCount
        || !addDxfSetupTableEntryPayload(definition, bytes, items)
        || !addDxfSetupText(definition.name, bytes, items)
        || !addDxfSetupSlots(
               definition.reactors.size(),
               sizeof(std::pair<const std::string, std::string>)
                   + 3u * sizeof(void*),
               bytes, items))
        return false;
    for (const auto& reactor : definition.reactors) {
        if (!addDxfSetupText(reactor.first, bytes, items)
            || !addDxfSetupText(reactor.second, bytes, items))
            return false;
    }
    if (!addDxfSetupSlots(entry.selectedReactors.size(),
                          sizeof(DRW_ImageDefinitionReactor), bytes, items))
        return false;
    for (const DRW_ImageDefinitionReactor& reactor : entry.selectedReactors) {
        if (!addDxfSetupTableEntryPayload(reactor, bytes, items))
            return false;
    }
    return true;
}
}

bool dxfRW::estimateSourceBlockRecordsRetainedBytes(
        const std::vector<DRW_Block_Record>& records,
        std::size_t& estimate, std::size_t& itemCount) noexcept {
    return estimateDxfSetupRecords(records, estimate, itemCount,
                                   estimateOneSourceBlockRecord);
}

bool dxfRW::estimateCanonicalLineTypeMetadataRetainedBytes(
        const std::vector<DRW_LType>& lineTypes,
        std::size_t& estimate, std::size_t& itemCount) noexcept {
    return estimateDxfSetupRecords(lineTypes, estimate, itemCount,
                                   estimateOneCanonicalLineType);
}

bool dxfRW::estimateRootDictEntriesRetainedBytes(
        const std::vector<std::pair<std::string, std::string>>& entries,
        std::size_t byteLimit, std::size_t& estimate) noexcept {
    using Entry = std::pair<std::string, std::string>;
    estimate = 0u;
    if (entries.size() > DRW_Dictionary::kMaxEntries
        || entries.size() > byteLimit / sizeof(Entry))
        return false;
    estimate = entries.size() * sizeof(Entry);
    const auto addText = [byteLimit, &estimate](
            const std::string& value) noexcept {
        if (estimate > byteLimit || value.size() >= byteLimit
            || value.size() + 1u > byteLimit - estimate)
            return false;
        estimate += value.size() + 1u;
        return true;
    };
    for (const auto& entry : entries) {
        if (!addText(entry.first) || !addText(entry.second))
            return false;
    }
    return true;
}

bool dxfRW::estimateNamedDictObjectsRetainedBytes(
        const std::vector<DRW_Dictionary>& dicts,
        std::size_t byteLimit, std::size_t& estimate,
        std::size_t& itemCount) noexcept {
    return byteLimit <= DRW::kMaxDxfTypedTableRetainedBytes
        && estimateDxfSetupRecords(dicts, estimate, itemCount,
                                   estimateOneNamedDictionary)
        && estimate <= byteLimit;
}

bool dxfRW::estimateGroupsRetainedBytes(
        const std::vector<DRW_Group>& groups, std::size_t byteLimit,
        std::size_t& estimate, std::size_t& itemCount) noexcept {
    return byteLimit <= DRW::kMaxDxfTypedTableRetainedBytes
        && estimateDxfSetupRecords(groups, estimate, itemCount,
                                   estimateOneGroup)
        && estimate <= byteLimit;
}

bool dxfRW::estimateGroupsRetainedBytes(
        const std::list<DRW_Group>& groups, std::size_t byteLimit,
        std::size_t& estimate, std::size_t& itemCount) noexcept {
    return byteLimit <= DRW::kMaxDxfTypedTableRetainedBytes
        && estimateDxfSetupRecords(groups, estimate, itemCount,
                                   estimateOneGroup)
        && estimate <= byteLimit;
}

bool dxfRW::estimateImageDefinitionPlanRetainedBytes(
        const std::vector<ImageDefinitionPlanEntry>& definitions,
        std::size_t byteLimit, std::size_t& estimate,
        std::size_t& itemCount) noexcept {
    estimate = 0u;
    itemCount = 0u;
    using ImagePlanMapEntry =
        std::pair<const ImageDefinitionKey, ImageDefinitionPlanEntry>;
    if (byteLimit > DRW::kMaxDxfTypedTableRetainedBytes
        || definitions.size() > DRW::kMaxDxfTypedTableRecords)
        return false;
    for (const ImageDefinitionPlanEntry& definition : definitions) {
        if (!addDxfSetupItems(1u, itemCount)
            || !addDxfSetupRetainedBytes(
                   sizeof(ImagePlanMapEntry) + 3u * sizeof(void*), estimate)
            || !estimateOneImageDefinitionPlanEntry(
                   definition, estimate, itemCount))
            return false;
    }
    return estimate <= byteLimit;
}

void dxfRW::rejectDxfRootDictEntriesInput() noexcept {
    std::vector<std::pair<std::string, std::string>>().swap(m_rootDictEntries);
    m_dxfRootDictEntriesInputRejected = true;
    if (m_dxfWriteAttemptActive)
        m_writeError = true;
}

void dxfRW::rejectDxfNamedDictObjectsInput() noexcept {
    std::vector<DRW_Dictionary>().swap(m_namedDictObjects);
    m_dxfNamedDictObjectsInputRejected = true;
    if (m_dxfWriteAttemptActive)
        m_writeError = true;
}

void dxfRW::rejectDxfGroupsInput() noexcept {
    std::vector<DRW_Group>().swap(m_groups);
    m_dxfGroupsInputRejected = true;
    clearDxfGroupPlan();
    if (m_dxfWriteAttemptActive)
        m_writeError = true;
}

bool dxfRW::setDxfDefaultPlotStyleSourceHandles(
        std::uint32_t dictionary, std::uint32_t placeholder) noexcept {
    if (m_wholeOperationActive || writer != nullptr) {
        if (m_dxfWriteAttemptActive) m_writeError = true;
        return false;
    }
    if ((dictionary == 0u) != (placeholder == 0u)
        || (dictionary != 0u && dictionary == placeholder))
        return false;
    m_dxfCallerPlotDictionarySource = dictionary;
    m_dxfCallerPlotPlaceholderSource = placeholder;
    return true;
}

void dxfRW::setRootDictEntries(
        const std::vector<std::pair<std::string, std::string>>& entries) {
    if (!preflightDxfSetup())
        return;
    if (m_dxfWriteAttemptActive
        && (m_dxfDefaultPlotDictionary != 0u
            || m_dxfCallerPlotDictionaryTarget != 0u
            || (m_dxfGroupPlanFrozen && m_generatedNodSource))) {
        m_writeError = true;
        return;
    }
    std::size_t estimate = 0u;
    if (!estimateRootDictEntriesRetainedBytes(
            entries, DRW::kMaxDxfTypedTableRetainedBytes, estimate)) {
        rejectDxfRootDictEntriesInput();
        return;
    }
    try {
        std::vector<std::pair<std::string, std::string>> copied = entries;
        m_rootDictEntries.swap(copied);
    } catch (...) {
        rejectDxfRootDictEntriesInput();
        return;
    }
    m_dxfRootDictEntriesInputRejected = false;
}

void dxfRW::setRootDictEntries(
        std::vector<std::pair<std::string, std::string>>&& entries) {
    if (!preflightDxfSetup())
        return;
    if (m_dxfWriteAttemptActive
        && (m_dxfDefaultPlotDictionary != 0u
            || m_dxfCallerPlotDictionaryTarget != 0u
            || (m_dxfGroupPlanFrozen && m_generatedNodSource))) {
        m_writeError = true;
        return;
    }
    std::size_t estimate = 0u;
    if (!estimateRootDictEntriesRetainedBytes(
            entries, DRW::kMaxDxfTypedTableRetainedBytes, estimate)) {
        rejectDxfRootDictEntriesInput();
        return;
    }
    m_rootDictEntries = std::move(entries);
    m_dxfRootDictEntriesInputRejected = false;
}

void dxfRW::setNamedDictObjects(
        const std::vector<DRW_Dictionary>& dicts) {
    if (!preflightDxfSetup())
        return;
    if (m_dxfWriteAttemptActive && m_dxfGroupPlanFrozen
        && !m_groups.empty()) {
        m_writeError = true;
        return;
    }
    std::size_t estimate = 0u;
    std::size_t itemCount = 0u;
    if (!estimateNamedDictObjectsRetainedBytes(
            dicts, DRW::kMaxDxfTypedTableRetainedBytes,
            estimate, itemCount)) {
        rejectDxfNamedDictObjectsInput();
        return;
    }
    try {
        std::vector<DRW_Dictionary> copied = dicts;
        m_namedDictObjects.swap(copied);
    } catch (...) {
        rejectDxfNamedDictObjectsInput();
        return;
    }
    m_dxfNamedDictObjectsInputRejected = false;
}

void dxfRW::setNamedDictObjects(std::vector<DRW_Dictionary>&& dicts) {
    if (!preflightDxfSetup())
        return;
    if (m_dxfWriteAttemptActive && m_dxfGroupPlanFrozen
        && !m_groups.empty()) {
        m_writeError = true;
        return;
    }
    std::size_t estimate = 0u;
    std::size_t itemCount = 0u;
    if (!estimateNamedDictObjectsRetainedBytes(
            dicts, DRW::kMaxDxfTypedTableRetainedBytes,
            estimate, itemCount)) {
        rejectDxfNamedDictObjectsInput();
        return;
    }
    m_namedDictObjects = std::move(dicts);
    m_dxfNamedDictObjectsInputRejected = false;
}

void dxfRW::setGroups(const std::vector<DRW_Group>& groups) {
    if (!preflightDxfSetup())
        return;
    if (m_dxfWriteAttemptActive && m_dxfGroupPlanFrozen) {
        m_writeError = true;
        return;
    }
    std::size_t estimate = 0u;
    std::size_t itemCount = 0u;
    if (!estimateGroupsRetainedBytes(
            groups, DRW::kMaxDxfTypedTableRetainedBytes,
            estimate, itemCount)) {
        rejectDxfGroupsInput();
        return;
    }
    try {
        std::vector<DRW_Group> copied = groups;
        m_groups.swap(copied);
    } catch (...) {
        rejectDxfGroupsInput();
        return;
    }
    m_dxfGroupsInputRejected = false;
    clearDxfGroupPlan();
}

bool dxfRW::adoptGroupsForWrite(std::list<DRW_Group>& groups) {
    if (!preflightDxfSetup())
        return false;
    if (m_dxfWriteAttemptActive && m_dxfGroupPlanFrozen) {
        m_writeError = true;
        return false;
    }
    std::size_t estimate = 0u;
    std::size_t itemCount = 0u;
    if (!estimateGroupsRetainedBytes(
            groups, DRW::kMaxDxfTypedTableRetainedBytes,
            estimate, itemCount)) {
        rejectDxfGroupsInput();
        return false;
    }
    static_assert(noexcept(DRW_Group(std::declval<DRW_Group&&>())),
                  "GROUP write transfer requires nothrow move construction");
    std::vector<DRW_Group> adopted;
    try {
        adopted.reserve(groups.size());
    } catch (...) {
        rejectDxfGroupsInput();
        return false;
    }
    for (DRW_Group& group : groups)
        adopted.emplace_back(std::move(group));
    m_groups.swap(adopted);
    m_dxfGroupsInputRejected = false;
    clearDxfGroupPlan();
    return true;
}

void dxfRW::setSourceBlockRecords(
        const std::vector<DRW_Block_Record>& records,
        bool requireResolvedOwners) {
    if (!preflightDxfSetup())
        return;
    if (m_dxfWriteAttemptActive) {
        m_writeError = true;
        return;
    }
    std::size_t estimate = 0u;
    std::size_t itemCount = 0u;
    if (!estimateSourceBlockRecordsRetainedBytes(records, estimate, itemCount)) {
        std::vector<DRW_Block_Record>().swap(m_sourceBlockRecords);
        m_dxfSourceBlockRecordsInputRejected = true;
        return;
    }
    try {
        std::vector<DRW_Block_Record> copied = records;
        m_sourceBlockRecords.swap(copied);
    } catch (...) {
        std::vector<DRW_Block_Record>().swap(m_sourceBlockRecords);
        m_dxfSourceBlockRecordsInputRejected = true;
        return;
    }
    m_requireResolvedBlockOwners = requireResolvedOwners;
    m_dxfSourceBlockRecordsInputRejected = false;
}

void dxfRW::setSourceBlockRecords(
        std::vector<DRW_Block_Record>&& records,
        bool requireResolvedOwners) {
    if (!preflightDxfSetup())
        return;
    if (m_dxfWriteAttemptActive) {
        m_writeError = true;
        return;
    }
    std::size_t estimate = 0u;
    std::size_t itemCount = 0u;
    if (!estimateSourceBlockRecordsRetainedBytes(records, estimate, itemCount)) {
        std::vector<DRW_Block_Record>().swap(m_sourceBlockRecords);
        m_dxfSourceBlockRecordsInputRejected = true;
        return;
    }
    m_sourceBlockRecords = std::move(records);
    m_requireResolvedBlockOwners = requireResolvedOwners;
    m_dxfSourceBlockRecordsInputRejected = false;
}

void dxfRW::setCanonicalLineTypeMetadata(
        const std::vector<DRW_LType>& lineTypes) {
    if (!preflightDxfSetup())
        return;
    if (m_dxfWriteAttemptActive) {
        m_writeError = true;
        return;
    }
    std::size_t estimate = 0u;
    std::size_t itemCount = 0u;
    if (!estimateCanonicalLineTypeMetadataRetainedBytes(
            lineTypes, estimate, itemCount)) {
        std::vector<DRW_LType>().swap(m_canonicalLineTypeMetadata);
        m_dxfCanonicalLineTypeMetadataInputRejected = true;
        return;
    }
    try {
        std::vector<DRW_LType> copied = lineTypes;
        m_canonicalLineTypeMetadata.swap(copied);
    } catch (...) {
        std::vector<DRW_LType>().swap(m_canonicalLineTypeMetadata);
        m_dxfCanonicalLineTypeMetadataInputRejected = true;
        return;
    }
    m_dxfCanonicalLineTypeMetadataInputRejected = false;
}

void dxfRW::setCanonicalLineTypeMetadata(
        std::vector<DRW_LType>&& lineTypes) {
    if (!preflightDxfSetup())
        return;
    if (m_dxfWriteAttemptActive) {
        m_writeError = true;
        return;
    }
    std::size_t estimate = 0u;
    std::size_t itemCount = 0u;
    if (!estimateCanonicalLineTypeMetadataRetainedBytes(
            lineTypes, estimate, itemCount)) {
        std::vector<DRW_LType>().swap(m_canonicalLineTypeMetadata);
        m_dxfCanonicalLineTypeMetadataInputRejected = true;
        return;
    }
    m_canonicalLineTypeMetadata = std::move(lineTypes);
    m_dxfCanonicalLineTypeMetadataInputRejected = false;
}

bool dxfRW::estimateRawDxfSectionRetainedBytes(
        const DRW_RawDxfSection& section, std::size_t byteLimit,
        std::size_t& estimate) noexcept {
    estimate = sizeof(DRW_RawDxfSection);
    const auto add = [byteLimit, &estimate](std::size_t amount) {
        if (estimate > byteLimit || amount > byteLimit - estimate)
            return false;
        estimate += amount;
        return true;
    };
    const auto addSlots = [&add, byteLimit](std::size_t count,
                                             std::size_t slotSize) {
        if (slotSize != 0u && count > byteLimit / slotSize)
            return false;
        return add(count * slotSize);
    };
    const auto addText = [&add, byteLimit](const std::string& text) {
        if (text.size() >= byteLimit)
            return false;
        return add(text.size()) && add(1u);
    };

    if (!addText(section.m_name)
        || section.m_groups.size() > DRW::kMaxDxfRawSectionGroups
        || section.m_rawValues.size() > DRW::kMaxDxfRawSectionGroups
        || !addSlots(section.m_groups.size(), sizeof(DRW_Variant))
        || !addSlots(section.m_rawValues.size(), sizeof(UTF8STRING)))
        return false;

    for (const DRW_Variant& value : section.m_groups) {
        std::size_t payload = 0u;
        if (!value.estimateRetainedPayloadBytes(byteLimit, payload)
            || !add(payload))
            return false;
    }
    for (const UTF8STRING& rawValue : section.m_rawValues) {
        if (!addText(rawValue))
            return false;
    }
    return true;
}

bool dxfRW::estimateRawDxfSectionsRetainedBytes(
        const std::vector<DRW_RawDxfSection>& sections,
        std::size_t maxRecords, std::size_t maxGroups,
        std::size_t maxBytes, std::size_t& estimate) noexcept {
    estimate = 0u;
    if (sections.size() > maxRecords)
        return false;

    std::size_t groupCount = 0u;
    std::size_t rawValueCount = 0u;
    for (const DRW_RawDxfSection& section : sections) {
        if (groupCount > maxGroups || rawValueCount > maxGroups
            || section.m_groups.size() > maxGroups - groupCount
            || section.m_rawValues.size() > maxGroups - rawValueCount)
            return false;
        groupCount += section.m_groups.size();
        rawValueCount += section.m_rawValues.size();

        std::size_t sectionBytes = 0u;
        if (!estimateRawDxfSectionRetainedBytes(
                section, maxBytes - estimate, sectionBytes)
            || sectionBytes > maxBytes - estimate)
            return false;
        estimate += sectionBytes;
    }
    return true;
}

bool dxfRW::preflightRawDxfSections() noexcept {
    std::size_t estimate = 0u;
    if (m_dxfRawDxfSectionsInputRejected
        || !estimateRawDxfSectionsRetainedBytes(
            m_rawDxfSections, DRW::kMaxDxfRawSections,
            DRW::kMaxDxfRawSectionGroups,
            DRW::kMaxDxfRawSectionsRetainedBytes, estimate)) {
        m_writeError = true;
        return false;
    }
    return true;
}

void dxfRW::setRawDxfSections(
        const std::vector<DRW_RawDxfSection>& sections) {
    if (!preflightDxfSetup())
        return;
    std::size_t estimate = 0u;
    if (!estimateRawDxfSectionsRetainedBytes(
            sections, DRW::kMaxDxfRawSections,
            DRW::kMaxDxfRawSectionGroups,
            DRW::kMaxDxfRawSectionsRetainedBytes, estimate)) {
        m_dxfRawDxfSectionsInputRejected = true;
        std::vector<DRW_RawDxfSection>().swap(m_rawDxfSections);
        return;
    }
    try {
        std::vector<DRW_RawDxfSection> copied = sections;
        m_rawDxfSections.swap(copied);
        m_dxfRawDxfSectionsInputRejected = false;
    } catch (...) {
        m_dxfRawDxfSectionsInputRejected = true;
        std::vector<DRW_RawDxfSection>().swap(m_rawDxfSections);
    }
}

void dxfRW::setRawDxfSections(
        std::vector<DRW_RawDxfSection>&& sections) {
    if (!preflightDxfSetup())
        return;
    std::size_t estimate = 0u;
    if (!estimateRawDxfSectionsRetainedBytes(
            sections, DRW::kMaxDxfRawSections,
            DRW::kMaxDxfRawSectionGroups,
            DRW::kMaxDxfRawSectionsRetainedBytes, estimate)) {
        m_dxfRawDxfSectionsInputRejected = true;
        std::vector<DRW_RawDxfSection>().swap(m_rawDxfSections);
        return;
    }
    m_rawDxfSections = std::move(sections);
    m_dxfRawDxfSectionsInputRejected = false;
}

bool dxfRW::adoptRawDxfSectionsForWrite(
        std::vector<DRW_RawDxfSection>&& sections) {
    if (!preflightDxfSetup())
        return false;
    std::size_t estimate = 0u;
    if (!estimateRawDxfSectionsRetainedBytes(
            sections, DRW::kMaxDxfRawSections,
            DRW::kMaxDxfRawSectionGroups,
            DRW::kMaxDxfRawSectionsRetainedBytes, estimate)) {
        m_dxfRawDxfSectionsInputRejected = true;
        std::vector<DRW_RawDxfSection>().swap(m_rawDxfSections);
        return false;
    }
    m_rawDxfSections = std::move(sections);
    m_dxfRawDxfSectionsInputRejected = false;
    return true;
}

bool dxfRW::setDxfNoRawSectionsWriteGuard(bool enabled) noexcept {
    if (m_wholeOperationActive || writer != nullptr) {
        if (m_dxfWriteAttemptActive) m_writeError = true;
        return false;
    }
    m_dxfNoRawSectionsPolicy = enabled;
    return true;
}

bool dxfRW::dxfWriteNoRawSectionsObserved() const noexcept {
    return m_dxfWriteAttemptActive && m_dxfWriteFinalizing
        && m_dxfNoRawSectionsSelected && m_dxfNoRawSectionsObserved
        && m_rawDxfSections.empty() && !m_writeError;
}

bool dxfRW::setDxfObjectsWriteInspector(DxfObjectsWriteInspector inspector) {
    if (!preflightDxfSetup() || m_wholeOperationActive || writer != nullptr)
        return failDxfWrite();
    m_dxfObjectsWriteInspector = std::move(inspector);
    return true;
}

bool dxfRW::setDxfTablesWriteInspector(DxfTablesWriteInspector inspector) {
    if (!preflightDxfSetup() || m_wholeOperationActive || writer != nullptr)
        return failDxfWrite();
    m_dxfTablesWriteInspector = std::move(inspector);
    return true;
}

bool dxfRW::setDxfHeaderWriteInspector(DxfHeaderWriteInspector inspector) {
    if (!preflightDxfSetup() || m_wholeOperationActive || writer != nullptr)
        return failDxfWrite();
    m_dxfHeaderWriteInspector = std::move(inspector);
    return true;
}
