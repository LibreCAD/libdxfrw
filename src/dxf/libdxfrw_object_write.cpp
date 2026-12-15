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



bool dxfRW::reserveDxfObjectRecordHandle(std::uint32_t source,
                                         std::uint32_t& emitted) {
    if (source == 0u)
        return allocateDxfHandle(emitted);
    return reserveHandle(emitted) || failDxfWrite();
}

bool dxfRW::commitDxfObjectRecord(DxfWriterRecordScope& record,
                                  RecordStateScope& state,
                                  std::uint32_t source, std::uint32_t emitted) {
    if (writer->hasWriteError() || !preflightDxfWrite()
        || (source != 0u && !bindDxfWriteSourceObjectHandle(source, emitted))
        || !record.commit())
        return failDxfWrite();
    state.commit();
    return true;
}

namespace {
class LightListResolverScope final {
public:
    explicit LightListResolverScope(const dxfRW* writer)
        : current{writer, {}, false, false, lightListResolverContext} {
        lightListResolverContext = &current;
    }
    ~LightListResolverScope() noexcept { lightListResolverContext = current.previous; }
    LightListResolverScope(const LightListResolverScope&) = delete;
    LightListResolverScope& operator=(const LightListResolverScope&) = delete;
private:
    LightListResolverContext current;
};
}




namespace {
bool dxfFieldValueHasData(const DRW_CadValue& value){
    return value.m_dataType != 0 || value.m_formatFlags != 0
        || value.m_dataSize != 0 || value.m_unitType != 0
        || value.m_value.type() != DRW_Variant::INVALID
        || !value.m_formatString.empty() || !value.m_valueString.empty()
        || value.m_handle != 0 || !value.m_rawData.empty();
}
}

namespace {
bool canWriteDxfField(DRW::Version version, const DRW_Field& field){
    if (field.m_childHandles.size() > DRW_Field::kMaxItems
        || field.m_objectHandles.size() > DRW_Field::kMaxItems
        || field.m_childValues.size() > DRW_Field::kMaxItems)
        return false;
    const bool modernValues = version > DRW::AC1018;
    if (modernValues
        && !field.m_formatString.empty()
        && !field.m_value.m_formatString.empty()
        && field.m_formatString != field.m_value.m_formatString)
        return false;
    // The legacy FIELD cache path has no CadValue flag slot; refuse flags
    // before output begins instead of silently dropping the root or child.
    if (!modernValues
        && (!field.m_value.m_formatString.empty()
            || !field.m_value.m_valueString.empty()
            || field.m_value.m_formatFlags != 0
            || std::any_of(field.m_childValues.begin(),
                           field.m_childValues.end(),
                [](const DRW_Field::ChildValue& child) {
                    return child.m_value.m_formatFlags != 0;
                })))
        return false;
    const auto canWriteValue = [version](const DRW_CadValue& source) {
        if (version <= DRW::AC1018
            && (!source.m_formatString.empty()
                || !source.m_valueString.empty()))
            return false;
        return canWriteDxfFieldValue(version, source);
    };
    DRW_CadValue value = field.m_value;
    if (modernValues && value.m_formatString.empty())
        value.m_formatString = field.m_formatString;
    const bool hasMainValue = dxfFieldValueHasData(value);
    return std::all_of(field.m_childHandles.begin(), field.m_childHandles.end(),
                       [](std::uint32_t handle) {
                           return handle != 0u && handle != DRW::NoHandle;
                       })
        && std::all_of(field.m_objectHandles.begin(), field.m_objectHandles.end(),
                       [](std::uint32_t handle) {
                           return handle != 0u && handle != DRW::NoHandle;
                       })
        && (!hasMainValue || canWriteValue(value))
        && std::all_of(field.m_childValues.begin(), field.m_childValues.end(),
                       [version](const DRW_Field::ChildValue& child) {
                           if (version <= DRW::AC1018
                               && (!child.m_value.m_formatString.empty()
                                   || !child.m_value.m_valueString.empty()))
                               return false;
                           return canWriteDxfFieldValue(version, child.m_value);
                       });
}
}

namespace {
bool canWriteDxfFieldList(const DRW_FieldList& list){
    return list.m_fieldHandles.size() <= DRW_Field::kMaxItems
        && std::all_of(list.m_fieldHandles.begin(), list.m_fieldHandles.end(),
                       [](std::uint32_t handle) {
                           return handle != 0u && handle != DRW::NoHandle;
                       });
}
}

bool dxfRW::resolveSortEntsEntityHandle(std::uint32_t source,
                                       std::uint32_t& resolved) const {
    if (source == 0
        || m_writingContext.ambiguousSourceHandles.count(source) != 0)
        return false;
    const auto explicitMap = m_handleRemap.find(source);
    if (explicitMap != m_handleRemap.end()) {
        const std::uint32_t target = explicitMap->second;
        if (m_writingContext.ambiguousSourceHandles.count(target) != 0)
            return false;
        const auto targetEntity =
            m_writingContext.sourceHandleToMintedMap.find(target);
        resolved = targetEntity != m_writingContext.sourceHandleToMintedMap.end()
            ? targetEntity->second : target;
        return resolved != 0;
    }
    const auto blockRecord = m_dxfWriteHandleRemap.find(source);
    if (blockRecord != m_dxfWriteHandleRemap.end()) {
        resolved = blockRecord->second;
        return resolved != 0;
    }
    const auto& sources = m_writingContext.sourceHandleToMintedMap;
    if (sources.empty()) {
        resolved = source;
        return true;
    }
    const auto entity = sources.find(source);
    if (entity == sources.end())
        return false;
    resolved = entity->second;
    return resolved != 0;
}

bool dxfRW::writeSortEntsTable(DRW_SortEntsTable *ent) {
    if (!preflightTableEntry(ent)
        || ent->m_blockOwnerHandle == DRW::NoHandle
        || ent->m_entityHandles.size() != ent->m_sortHandles.size()
        || ent->m_entityHandles.size() > DRW_SortEntsTable::kMaxEntries
        || std::any_of(ent->m_entityHandles.cbegin(),
                       ent->m_entityHandles.cend(),
                       [](std::uint32_t handle) {
                           return handle == DRW::NoHandle;
                       }))
        return failDxfWrite();

    RecordStateScope state(*this, ent);

    std::vector<std::uint32_t> entities;
    try {
        entities.reserve(ent->m_entityHandles.size());
        for (const std::uint32_t source : ent->m_entityHandles) {
            std::uint32_t entity = 0;
            if (!resolveSortEntsEntityHandle(source, entity))
                return failDxfWrite();
            entities.push_back(entity);
        }
    } catch (...) {
        return failDxfWrite();
    }
    const std::uint32_t self = remapObjectHandle(ent->handle);
    const auto block = m_sourceBlockRecordHandles.find(ent->m_blockOwnerHandle);
    const std::uint32_t owner = block != m_sourceBlockRecordHandles.end()
        ? block->second : remapObjectHandle(ent->m_blockOwnerHandle);
    if (self == 0 || owner == 0)
        return failDxfWrite();
    if (owner != DRW::DxfModelSpaceBlockRecordHandle
        && owner != DRW::DxfPaperSpaceBlockRecordHandle) {
        // An empty named-block table is safe to preserve only when the
        // caller supplied a unique source BLOCK_RECORD and its already
        // emitted extension dictionary names this exact output table. The
        // block definition must also have completed in this write attempt.
        // Nonempty named tables still need per-entity ownership proof.
        const auto *provider =
            dynamic_cast<const DRW_DxfEmptyNamedSortEntsProvider *>(iface);
        if (provider == nullptr || !provider->allowDxfEmptyNamedSortEnts()) {
            recordOperationDiagnostic(DRW::OperationPhase::Objects,
                DRW::OperationCause::ValidationFailure,
                "sortents-owner-space",
                "SORTENTSTABLE owner is not a Model/Paper Space BLOCK_RECORD",
                0, false, static_cast<std::uint32_t>(ent->m_blockOwnerHandle), true);
            return failDxfWrite();
        }
        bool namedProof = false;
        // Keep the per-record scan bounded; larger profiles remain refused.
        constexpr std::size_t maxNamedProofRecords = 128u;
        if (m_sourceBlockRecords.size() > maxNamedProofRecords
            || m_namedDictObjects.size() > maxNamedProofRecords)
            return failDxfWrite();
        try {
            const DRW_Block_Record *source = nullptr;
            for (const auto &candidate : m_sourceBlockRecords) {
                if (candidate.handle != ent->m_blockOwnerHandle)
                    continue;
                if (source != nullptr)
                    return failDxfWrite();
                source = &candidate;
            }
            const auto sourceName =
                m_sourceBlockRecordNamesByHandle.find(ent->m_blockOwnerHandle);
            if (block != m_sourceBlockRecordHandles.end() && source != nullptr
                && sourceName != m_sourceBlockRecordNamesByHandle.end()
                && m_requireResolvedBlockOwners && m_dxfBlockSectionComplete
                && m_emittedDxfBlockBodyNames.count(sourceName->second) == 1u
                && ent->m_entityHandles.empty() && source->xDictHandle != 0u) {
                const std::uint32_t expectedDictionary =
                    remapObjectHandle(source->xDictHandle);
                const std::uint32_t requestedDictionary = remapObjectHandle(
                    static_cast<std::uint32_t>(ent->parentHandle));
                const DRW_Dictionary *dictionary = nullptr;
                for (const auto &candidate : m_namedDictObjects) {
                    if (remapObjectHandle(candidate.handle) != expectedDictionary)
                        continue;
                    if (dictionary != nullptr)
                        return failDxfWrite();
                    dictionary = &candidate;
                }
                if (dictionary != nullptr && expectedDictionary != 0u
                    && requestedDictionary == expectedDictionary
                    && remapObjectHandle(static_cast<std::uint32_t>(
                           dictionary->parentHandle)) == owner) {
                    const auto emitted = m_writingContext.sourceHandleToWrittenObjectMap.find(
                        dictionary->handle);
                    std::size_t matches = 0u;
                    for (const auto &entry : dictionary->m_entries) {
                        if (entry.m_name != "ACAD_SORTENTS")
                            continue;
                        if (remapObjectHandle(entry.m_handle) != self)
                            return failDxfWrite();
                        ++matches;
                    }
                    namedProof = emitted != m_writingContext.sourceHandleToWrittenObjectMap.end()
                        && emitted->second == expectedDictionary && matches == 1u;
                }
            }
        } catch (...) {
            return failDxfWrite();
        }
        if (!namedProof) {
            recordOperationDiagnostic(DRW::OperationPhase::Objects,
                DRW::OperationCause::ValidationFailure,
                "sortents-owner-space",
                "SORTENTSTABLE named-block source graph is not proven",
                0, false, static_cast<std::uint32_t>(ent->m_blockOwnerHandle), true);
            return failDxfWrite();
        }
    }

    DxfWriterRecordScope record(*writer);
    writer->writeString(0, "SORTENTSTABLE");
    writer->writeString(5, toHexStr(self));
    if (!writeTableEntryAppData(*ent))
        return failDxfWrite();
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    writer->writeString(100, "AcDbSortentsTable");
    writer->writeString(330, toHexStr(owner));
    for (std::size_t i = 0; i < entities.size(); ++i) {
        writer->writeString(331, toHexStr(entities[i]));
        // These values determine numeric order. They are not references,
        // even when coincident with a source identity or shared by entries.
        writer->writeString(5, toHexStr(ent->m_sortHandles[i]));
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return failDxfWrite();
    if (!preflightDxfWrite()
        || !bindDxfWriteSourceObjectHandle(ent->handle, self)
        || !record.commit())
        return failDxfWrite();
    state.commit();
    return true;
}

// IDBUFFER uses repeated soft-pointer groups. The DXF subclass has no
// representation for a nonzero DWG class version.
bool dxfRW::writeIDBuffer(DRW_IDBuffer *ent) {
    if (version < DRW::AC1015 || !preflightTableEntry(ent)
        || ent->handle == 0u || ent->handle == DRW::NoHandle
        || ent->parentHandle == 0u || ent->parentHandle == DRW::NoHandle
        || ent->parentHandle > std::numeric_limits<std::uint32_t>::max()
        || ent->classVersion != 0 || ent->objIds.size() > DRW_IDBuffer::kMaxObjectIds)
        return failDxfWrite();
    const auto handle = remapObjectHandle(ent->handle);
    if (handle == 0u || handle == DRW::NoHandle || isDxfFixedOutputHandle(handle))
        return failDxfWrite();
    try {
        std::vector<std::uint32_t> references;
        references.reserve(ent->objIds.size());
        for (const auto source : ent->objIds) {
            if (source == 0u || source == DRW::NoHandle)
                return failDxfWrite();
            const auto target = m_referenceResolver ? resolveReference(source)
                                                   : remapObjectHandle(source);
            if (target == 0u || target == DRW::NoHandle)
                return failDxfWrite();
            references.push_back(target);
        }
        if (!reserveHandle(handle))
            return failDxfWrite();
        RecordStateScope state(*this, ent);
        DxfWriterRecordScope record(*writer);
        if (!writer->writeString(0, "IDBUFFER")
            || !writer->writeString(5, toHexStr(handle))
            || !writeTableEntryAppData(*ent))
            return failDxfWrite();
        writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
        if (!writer->writeString(100, "AcDbIdBuffer"))
            return failDxfWrite();
        for (const auto target : references)
            if (!writer->writeString(330, toHexStr(target)))
                return failDxfWrite();
        if ((!ent->extData.empty() && !writeExtData(ent->extData))
            || !preflightDxfWrite() || !bindDxfWriteSourceObjectHandle(ent->handle, handle)
            || !record.commit())
            return failDxfWrite();
        state.commit();
        return true;
    } catch (...) {
        return failDxfWrite();
    }
}

// LAYER_INDEX: Autodesk orders each layer name, IDBUFFER reference and count
// as 8/360/90. Resolve all references and validate the timestamp before writing.
bool dxfRW::writeLayerIndex(DRW_LayerIndex *ent) {
    if (version < DRW::AC1015 || !preflightTableEntry(ent)
        || ent->handle == 0u || ent->handle == DRW::NoHandle
        || ent->parentHandle == 0u || ent->parentHandle == DRW::NoHandle
        || ent->parentHandle > std::numeric_limits<std::uint32_t>::max()
        || ent->entries.size() > DRW_LayerIndex::kMaxEntries
        || ent->timestamp2 >= 86400000u)
        return failDxfWrite();

    const double timestamp = static_cast<double>(ent->timestamp1)
        + static_cast<double>(ent->timestamp2) / 86400000.0;
    const double days = std::floor(timestamp);
    if (days != static_cast<double>(ent->timestamp1)
        || std::round((timestamp - days) * 86400000.0)
            != static_cast<double>(ent->timestamp2))
        return failDxfWrite();

    const std::uint32_t handle = remapObjectHandle(ent->handle);
    if (handle == 0u || handle == DRW::NoHandle || isDxfFixedOutputHandle(handle))
        return failDxfWrite();
    try {
        std::vector<std::uint32_t> references;
        references.reserve(ent->entries.size());
        for (const auto& entry : ent->entries) {
            if (entry.indexLong < 0 || entry.name.empty() || !isSafeDxfRecordText(entry.name)
                || entry.entryHandle == 0u || entry.entryHandle == DRW::NoHandle)
                return failDxfWrite();
            const auto target = m_referenceResolver ? resolveReference(entry.entryHandle)
                                                   : remapObjectHandle(entry.entryHandle);
            if (target == 0u || target == DRW::NoHandle)
                return failDxfWrite();
            references.push_back(target);
        }
        if (!reserveHandle(handle))
            return failDxfWrite();
        RecordStateScope state(*this, ent);
        DxfWriterRecordScope record(*writer);
        if (!writer->writeString(0, "LAYER_INDEX")
            || !writer->writeString(5, toHexStr(handle))
            || !writeTableEntryAppData(*ent))
            return failDxfWrite();
        writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
        if (!writer->writeString(100, "AcDbIndex")
            || !writer->writeDouble(40, timestamp)
            || !writer->writeString(100, "AcDbLayerIndex"))
            return failDxfWrite();
        for (std::size_t i = 0; i < ent->entries.size(); ++i) {
            const auto& entry = ent->entries[i];
            if (!writer->writeUtf8String(8, entry.name)
                || !writer->writeString(360, toHexStr(references[i]))
                || !writer->writeInt32(90, entry.indexLong))
                return failDxfWrite();
        }
        if ((!ent->extData.empty() && !writeExtData(ent->extData))
            || !preflightDxfWrite() || !bindDxfWriteSourceObjectHandle(ent->handle, handle)
            || !record.commit())
            return failDxfWrite();
        state.commit();
        return true;
    } catch (...) {
        return failDxfWrite();
    }
}

bool dxfRW::writeField(DRW_Field *ent) {
    if (version < LIBDXFRW_DXF_FIELD_MINIMUM_VERSION)
        return leaveOutUnsupportedDxfWrite("FIELD");
    if (!preflightDxfWrite())
        return false;
    if (ent == nullptr || writer == nullptr) {
        m_writeError = true;
        return false;
    }
    // A representability refusal happens before record emission. Keep the
    // writer usable so callers can correct the FIELD and retry.
    if (!canWriteDxfField(version, *ent))
        return false;
    if (!preflightTableEntry(ent))
        return false;

    try {
    auto writeString = [this](int code, const std::string& value) {
        return writer->writeString(code, value);
    };
    auto writeUtf8String = [this](int code, const UTF8STRING& value) {
        return writer->writeUtf8String(code, value);
    };
    const std::uint32_t sourceHandle = ent->handle;
    const std::uint32_t emittedHandle = remapObjectHandle(sourceHandle);
    const auto remapHandle = [this](std::uint32_t handle) {
        return m_referenceResolver ? resolveReference(handle)
                                   : remapObjectHandle(handle);
    };
    DRW_CadValue fieldValue = ent->m_value;
    if (version > DRW::AC1018 && fieldValue.m_formatString.empty())
        fieldValue.m_formatString = ent->m_formatString;
    const auto hasValidOutputReference = [&remapHandle](std::uint32_t source) {
        if (source == 0u || source == DRW::NoHandle)
            return false;
        const std::uint32_t emitted = remapHandle(source);
        return emitted != 0u && emitted != DRW::NoHandle;
    };
    const auto hasValidFieldValueReference =
        [&hasValidOutputReference, this](const DRW_CadValue& value) {
            if (value.m_dataType != 64
                || dxfFieldValuePayloadIsSuppressed(this->version, value))
                return true;
            const std::uint32_t source = value.m_handle != 0u
                ? value.m_handle
                : (value.m_value.type() == DRW_Variant::INTEGER
                    && value.m_value.i_val() > 0
                    ? static_cast<std::uint32_t>(value.m_value.i_val())
                    : 0u);
            return hasValidOutputReference(source);
        };
    if (!std::all_of(ent->m_childHandles.begin(), ent->m_childHandles.end(),
                     hasValidOutputReference)
        || !std::all_of(ent->m_objectHandles.begin(),
                        ent->m_objectHandles.end(),
                        hasValidOutputReference)
        || !hasValidFieldValueReference(fieldValue)
        || !std::all_of(ent->m_childValues.begin(), ent->m_childValues.end(),
                        [&hasValidFieldValueReference](
                            const DRW_Field::ChildValue& child) {
                            return hasValidFieldValueReference(child.m_value);
                        }))
        return false;

    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    bool written = writeString(0, "FIELD")
        && writeString(5, toHexStr(emittedHandle));
    if (version > DRW::AC1014) {
        written = written && writeString(
            330, ent->parentHandle != 0
                ? toHexStr(remapHandle(
                    static_cast<std::uint32_t>(ent->parentHandle)))
                : "C");
    }
    if (!writeTableEntryAppData(*ent))
        return false;
    const bool mtextContent = ent->m_evaluatorId == "_text";
    written = written && writeString(100, "AcDbField")
        && writeUtf8String(1, ent->m_evaluatorId)
        && (mtextContent
            ? writer->writeUtf8MTextChunks(ent->m_fieldCode, 3, 2, 250u, 250u)
            : writeUtf8String(2, ent->m_fieldCode));
    if (version <= DRW::AC1018 && !ent->m_formatString.empty())
        written = written && writeUtf8String(4, ent->m_formatString);
    written = written && writer->writeInt32(
        90, static_cast<int>(ent->m_childHandles.size()));
    for (std::uint32_t child : ent->m_childHandles)
        written = written && writeString(360, toHexStr(remapHandle(child)));
    written = written && writer->writeInt32(
        97, static_cast<int>(ent->m_objectHandles.size()));
    for (std::uint32_t object : ent->m_objectHandles)
        written = written && writeString(331, toHexStr(remapHandle(object)));
    written = written
        && writer->writeInt32(91, ent->m_evaluationOptionFlags)
        && writer->writeInt32(92, ent->m_filingOptionFlags)
        && writer->writeInt32(94, ent->m_fieldStateFlags)
        && writer->writeInt32(95, ent->m_evaluationStatusFlags)
        && writer->writeInt32(96, ent->m_evaluationErrorCode)
        && writeUtf8String(300, ent->m_evaluationErrorMessage)
        && writer->writeInt32(93, static_cast<int>(ent->m_childValues.size()));

    auto writeChildValue = [this, &remapHandle](
            const DRW_Field::ChildValue &child) {
        return writer->writeUtf8String(6, child.m_key)
            && writeDxfFieldValue(writer.get(), version, child.m_value,
                                  remapHandle);
    };
    for (const DRW_Field::ChildValue &child : ent->m_childValues)
        written = written && writeChildValue(child);

    if (dxfFieldValueHasData(fieldValue)) {
        written = written && writeUtf8String(7, "ACFD_FIELD_VALUE")
            && writeDxfFieldValue(writer.get(), version, fieldValue,
                                  remapHandle, mtextContent);
    }

    written = written
        && (mtextContent
            ? writer->writeUtf8MTextChunks(ent->m_valueString, 9, 301, 250u, 250u)
            : writeUtf8String(301, ent->m_valueString))
        && writer->writeInt32(98, ent->m_valueStringLength);
    if (!written || (!ent->extData.empty() && !writeExtData(ent->extData))) {
        return false;
    }
    if (!bindDxfWriteSourceObjectHandle(sourceHandle, emittedHandle))
        return false;
    const std::size_t mutationCheckpoint = m_dxfWriteMutations.size();
    if (m_recordStateScopeDepth != 0)
        m_dxfWriteMutations.push_back({
            DxfWriteMutationKind::WrittenDxfFieldSourceHandleInsert,
            {}, sourceHandle, 0, false});
    if (!m_writtenDxfFieldSourceHandles.insert(sourceHandle).second) {
        m_dxfWriteMutations.resize(mutationCheckpoint);
        return false;
    }
    if (!record.commit())
        return false;
    state.commit();
    return true;
    } catch (...) {
        return false;
    }
}

bool dxfRW::writeFieldList(DRW_FieldList *ent) {
    if (version < LIBDXFRW_DXF_FIELD_MINIMUM_VERSION)
        return leaveOutUnsupportedDxfWrite("FIELDLIST");
    if (!preflightTableEntry(ent))
        return false;
    if (ent == nullptr || writer == nullptr || !canWriteDxfFieldList(*ent)) {
        m_writeError = true;
        return false;
    }
    const auto remapFieldReference = [this](std::uint32_t source) {
        return m_referenceResolver ? resolveReference(source)
                                   : remapObjectHandle(source);
    };
    const auto hasValidOutputReference = [&remapFieldReference](
            std::uint32_t source) {
        if (source == 0u || source == DRW::NoHandle)
            return false;
        const std::uint32_t emitted = remapFieldReference(source);
        return emitted != 0u && emitted != DRW::NoHandle;
    };
    if (!std::all_of(ent->m_fieldHandles.begin(), ent->m_fieldHandles.end(),
                     hasValidOutputReference))
        return failDxfWrite();

    auto writeString = [this](int code, const std::string& value) {
        return writer->writeString(code, value);
    };
    const std::uint32_t sourceHandle = ent->handle;
    const std::uint32_t emittedHandle = remapObjectHandle(sourceHandle);
    try {
    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    bool written = writeString(0, "FIELDLIST")
        && writeString(5, toHexStr(emittedHandle));
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    if (!written || writer->hasWriteError() || !writeTableEntryAppData(*ent))
        return false;
    written = written && writeString(100, "AcDbIdSet")
        && writer->writeInt32(90, static_cast<int>(ent->m_fieldHandles.size()));
    if (written && ent->m_unknown != 0)
        written = writer->writeBool(290, true);
    for (std::uint32_t field : ent->m_fieldHandles)
        written = written && writeString(330, toHexStr(remapFieldReference(field)));
    written = written && writeString(100, "AcDbFieldList");
    if (!written || (!ent->extData.empty() && !writeExtData(ent->extData))) {
        return false;
    }
    if (!bindDxfWriteSourceObjectHandle(sourceHandle, emittedHandle)
        || !record.commit())
        return false;
    state.commit();
    return true;
    } catch (...) {
        return false;
    }
}

bool dxfRW::writeMLeaderStyle(DRW_MLeaderStyle *ent) {
    if (version < DRW::AC1021)
        return rejectUnsupportedDxfWrite("MLEADERSTYLE");
    if (!preflightTableEntry(ent))
        return false;
    const bool hasR2010AttachmentData = ent->attachmentDirection != 0
        || ent->topAttachment != 0 || ent->bottomAttachment != 0;
    // ODA §20.4.87 assigns group 179 to R2010+ and expects value 2. Older
    // DXF targets omit the field and therefore can represent only that default.
    // Autodesk's MLeaderStyle API allows -1 (unlimited) or values >= 2.
    // Keep the library's existing 0 default representable for compatibility.
    if (!DRW_MLeaderStyle::isValidDxfIntegerValue(170, ent->contentType)
        || !DRW_MLeaderStyle::isValidDxfIntegerValue(171, ent->drawMLeaderOrder)
        || !DRW_MLeaderStyle::isValidDxfIntegerValue(172, ent->drawLeaderOrder)
        || !DRW_MLeaderStyle::isValidDxfIntegerValue(173, ent->leaderType)
        || !DRW_MLeaderStyle::isValidDxfIntegerValue(90, ent->maxLeaderPoints)
        || !DRW_MLeaderStyle::isValidDxfIntegerValue(92, ent->leaderLineWeight)
        || ent->leftAttachment > 8 || ent->rightAttachment > 8
        || !DRW_MLeaderStyle::isValidDxfIntegerValue(175, ent->textAngleType)
        || !DRW_MLeaderStyle::isValidDxfIntegerValue(176, ent->textAlignmentType)
        || !DRW_MLeaderStyle::isValidDxfIntegerValue(177, ent->blockConnectionType)
        || !DRW_MLeaderStyle::isValidDxfIntegerValue(271, ent->attachmentDirection)
        || !DRW_MLeaderStyle::isValidDxfIntegerValue(272, ent->bottomAttachment)
        || !DRW_MLeaderStyle::isValidDxfIntegerValue(273, ent->topAttachment)
        || ent->styleVersion != 2
        || (version < DRW::AC1024 && hasR2010AttachmentData))
        return failDxfWrite();
    // MLEADERSTYLE stores colors as packed raw-color group values. Preserve
    // the scalar compatibility form and map the documented C0-C3 color
    // methods; CMC names, flags and reserved indices have no field here.
    const auto encodeColor = [](
            int scalar, std::int32_t rgb24, const UTF8STRING& name,
            const UTF8STRING& bookName, std::uint8_t sourceMethod,
            std::uint8_t flags, std::uint16_t reservedIndex,
            bool metadataPresent, std::int32_t& raw) {
        if (!name.empty() || !bookName.empty() || flags != 0u
            || reservedIndex != 0u
            || (metadataPresent && sourceMethod == 0u))
            return false;
        return dxfMLeaderColor::encodeDxf(
            {scalar, rgb24, sourceMethod}, raw);
    };
    std::int32_t leaderColorRaw = 0;
    std::int32_t textColorRaw = 0;
    std::int32_t blockColorRaw = 0;
    if (!encodeColor(
            ent->leaderColor, ent->leaderColorRgb, ent->leaderColorName,
            ent->leaderColorBookName, ent->leaderColorDwgMethod,
            ent->leaderColorDwgFlags, ent->leaderColorDwgIndex,
            ent->leaderColorDwgMetadataPresent, leaderColorRaw)
        || !encodeColor(
            ent->textColor, ent->textColorRgb, ent->textColorName,
            ent->textColorBookName, ent->textColorDwgMethod,
            ent->textColorDwgFlags, ent->textColorDwgIndex,
            ent->textColorDwgMetadataPresent, textColorRaw)
        || !encodeColor(
            ent->blockColor, ent->blockColorRgb, ent->blockColorName,
            ent->blockColorBookName, ent->blockColorDwgMethod,
            ent->blockColorDwgFlags, ent->blockColorDwgIndex,
            ent->blockColorDwgMetadataPresent, blockColorRaw)) {
        recordOperationDiagnostic(
            DRW::OperationPhase::Tables,
            DRW::OperationCause::ValidationFailure,
            "unrepresentable-mleaderstyle-dxf-cmc-color",
            "MLEADERSTYLE DXF color is outside the packed C0-C3 raw-color forms or carries unrepresentable CMC names, flags, or reserved indices",
            0, false, ent->handle, ent->handle != DRW::NoHandle);
        return failDxfWrite();
    }
    const std::uint32_t emittedHandle = remapObjectHandle(ent->handle);
    if (ent->handle == 0 || ent->handle == DRW::NoHandle
        || emittedHandle == 0 || emittedHandle == DRW::NoHandle)
        return failDxfWrite();
    const auto remappedReference = [this](std::uint32_t source,
                                          std::uint32_t& emitted) {
        if (source == 0) {
            emitted = 0;
            return true;
        }
        emitted = remapObjectHandle(source);
        return emitted != 0 && emitted != DRW::NoHandle;
    };
    std::uint32_t leaderLineTypeHandle = 0;
    std::uint32_t arrowHeadBlockHandle = 0;
    std::uint32_t textStyleHandle = 0;
    std::uint32_t blockHandle = 0;
    if (!remappedReference(ent->leaderLineTypeHandle.ref,
                           leaderLineTypeHandle)
        || !remappedReference(ent->arrowHeadBlockHandle.ref,
                              arrowHeadBlockHandle)
        || !remappedReference(ent->textStyleHandle.ref, textStyleHandle)
        || !remappedReference(ent->blockHandle.ref, blockHandle))
        return failDxfWrite();

    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    writer->writeString(0, "MLEADERSTYLE");
    writer->writeString(5, toHexStr(emittedHandle));
    if (!writeTableEntryAppData(*ent))
        return false;
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    writer->writeString(100, "AcDbMLeaderStyle");
    if (version >= DRW::AC1024)
        writer->writeInt16(179, ent->styleVersion);
    writer->writeInt16(170, ent->contentType);
    writer->writeInt16(171, ent->drawMLeaderOrder);
    writer->writeInt16(172, ent->drawLeaderOrder);
    writer->writeInt32(90, ent->maxLeaderPoints);
    writer->writeDouble(40, ent->firstSegmentAngle);
    writer->writeDouble(41, ent->secondSegmentAngle);
    writer->writeInt16(173, ent->leaderType);
    writer->writeInt32(91, leaderColorRaw);
    if (leaderLineTypeHandle != 0)
        writer->writeString(340, toHexStr(leaderLineTypeHandle));
    writer->writeInt32(92, ent->leaderLineWeight);
    writer->writeBool(290, ent->landingEnabled);
    writer->writeDouble(42, ent->landingGap);
    writer->writeBool(291, ent->autoIncludeLanding);
    writer->writeDouble(43, ent->landingDistance);
    writer->writeUtf8String(3, ent->description);
    if (arrowHeadBlockHandle != 0)
        writer->writeString(341, toHexStr(arrowHeadBlockHandle));
    writer->writeDouble(44, ent->arrowHeadSize);
    writer->writeUtf8String(300, ent->textDefault);
    if (textStyleHandle != 0)
        writer->writeString(342, toHexStr(textStyleHandle));
    writer->writeInt16(174, ent->leftAttachment);
    writer->writeInt16(178, ent->rightAttachment);
    writer->writeInt16(175, ent->textAngleType);
    writer->writeInt16(176, ent->textAlignmentType);
    writer->writeInt32(93, textColorRaw);
    writer->writeDouble(45, ent->textHeight);
    writer->writeBool(292, ent->textFrameEnabled);
    writer->writeBool(297, ent->alwaysAlignTextLeft);
    writer->writeDouble(46, ent->alignSpace);
    if (blockHandle != 0)
        writer->writeString(343, toHexStr(blockHandle));
    writer->writeInt32(94, blockColorRaw);
    writer->writeDouble(47, ent->blockScale.x);
    writer->writeDouble(49, ent->blockScale.y);
    writer->writeDouble(140, ent->blockScale.z);
    writer->writeBool(293, ent->blockScaleEnabled);
    writer->writeDouble(141, ent->blockRotation);
    writer->writeBool(294, ent->blockRotationEnabled);
    writer->writeInt16(177, ent->blockConnectionType);
    writer->writeDouble(142, ent->scaleFactor);
    writer->writeBool(295, ent->propertyChanged);
    writer->writeBool(296, ent->isAnnotative);
    writer->writeDouble(143, ent->breakSize);
    if (version >= DRW::AC1024) {
        writer->writeInt16(271, ent->attachmentDirection);
        if (ent->topAttachment != 0)
            writer->writeInt16(273, ent->topAttachment);
        if (ent->bottomAttachment != 0)
            writer->writeInt16(272, ent->bottomAttachment);
    }
    if (version >= DRW::AC1027)
        writer->writeBool(298, ent->textExtended);
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    if (writer->hasWriteError()
        || !bindDxfWriteSourceObjectHandle(ent->handle, emittedHandle)
        || !record.commit())
        return false;
    state.commit();
    return true;
}

bool dxfRW::writeMLineStyle(DRW_MLineStyle *ent) {
    const auto colorIsAci = [](int color, int color24, std::uint8_t method,
                               std::uint8_t flags,
                               const UTF8STRING& name,
                               const UTF8STRING& bookName,
                               std::uint16_t rawDwgIndex) {
        if (color24 != -1 || flags != 0 || !name.empty() || !bookName.empty()
            || rawDwgIndex != 0u)
            return false;
        const std::uint8_t expectedMethod = color == 0 ? dwgColor::BYBLOCK
            : color == 256 ? dwgColor::BYLAYER
            : color >= 1 && color <= 255 ? dwgColor::ACIS : 0;
        return expectedMethod != 0
            && (method == 0 || method == expectedMethod);
    };
    if (!preflightTableEntry(ent) || ent->handle == 0
        || ent->elements.size()
                > static_cast<std::size_t>(std::numeric_limits<std::int16_t>::max())
        || !std::isfinite(ent->startAngle) || !std::isfinite(ent->endAngle)
        || !colorIsAci(ent->fillColor, ent->fillColor24,
                       ent->fillColorMethod, ent->fillColorFlags,
                       ent->fillColorName,
                       ent->fillColorBookName,
                       ent->fillColorDwgIndex)
        || std::any_of(ent->elements.cbegin(), ent->elements.cend(),
            [&colorIsAci](const DRW_MLineElement& element) {
                return !std::isfinite(element.offset)
                    || !colorIsAci(element.color, element.color24,
                                   element.colorMethod, element.colorFlags,
                                   element.colorName,
                                   element.colorBookName,
                                   element.colorDwgIndex);
            }))
        return failDxfWrite();

    const std::uint32_t handle = remapObjectHandle(ent->handle);
    if (handle == 0 || isDxfFixedOutputHandle(handle)
        || !reserveHandle(handle))
        return failDxfWrite();

    std::vector<std::string_view> lineTypeNames;
    try {
        lineTypeNames.reserve(ent->elements.size());
        for (const DRW_MLineElement& element : ent->elements) {
            std::string_view lineType = element.linetype;
            std::size_t matchingLineTypes = 0;
            std::uint32_t matchedHandle = 0;
            const std::string requestedName = dxfSymbolNameKey(lineType);
            const std::uint32_t requestedHandle = element.linetypeHandle == 0
                ? 0 : remapObjectHandle(element.linetypeHandle);
            for (const auto& outputLineType : m_writingContext.lineTypesMap) {
                const bool matchesName = !requestedName.empty()
                    && dxfSymbolNameKey(outputLineType.first) == requestedName;
                const bool matchesHandle = requestedHandle != 0
                    && outputLineType.second == requestedHandle;
                if (!matchesName && !matchesHandle)
                    continue;
                ++matchingLineTypes;
                matchedHandle = outputLineType.second;
                if (lineType.empty())
                    lineType = outputLineType.first;
                if (element.linetypeHandle != 0
                    && !matchesHandle)
                    return failDxfWrite();
                if (!requestedName.empty() && !matchesName)
                    return failDxfWrite();
            }
            // These rows are emitted directly by writeTables, so they do not
            // appear in lineTypesMap. Resolve their names to the fixed output
            // identities used by that table, while still rejecting a
            // conflicting explicit handle.
            if (matchingLineTypes == 0 && !requestedName.empty()) {
                const std::uint32_t canonical = requestedName == "BYBLOCK" ? 0x14u
                    : requestedName == "BYLAYER" ? 0x15u
                    : requestedName == "CONTINUOUS" ? 0x16u : 0u;
                if (canonical != 0u
                    && (element.linetypeHandle == 0u
                        || (version > DRW::AC1009 && requestedHandle == canonical))) {
                    matchingLineTypes = 1u;
                    matchedHandle = canonical;
                }
            }
            if (lineType.empty()) {
                // The pre-R2018 MLINESTYLE index has defined values for the
                // built-in linetypes. Preserve those known meanings; ordinary
                // table indices still need a source-bound name, and a handle
                // cannot be inferred from this field.
                if (element.linetypeHandle != 0)
                    return failDxfWrite();
                switch (element.linetypeIndex) {
                case -1: // API-created value with no source index.
                case 32767:
                    lineType = "BYLAYER";
                    break;
                case 32766:
                    lineType = "BYBLOCK";
                    break;
                case 0:
                    lineType = "CONTINUOUS";
                    break;
                default:
                    DRW_DBG("DXF MLINESTYLE unresolved DWG linetype index=");
                    DRW_DBG(element.linetypeIndex); DRW_DBG("\n");
                    return failDxfWrite();
                }
            } else if (matchingLineTypes != 1
                       || (requestedHandle != 0
                           && matchedHandle != requestedHandle)) {
                return failDxfWrite();
            }
            if (!isSafeDxfRecordText(lineType))
                return failDxfWrite();
            // The entity, writing-context map, and static BYLAYER spelling
            // all outlive this synchronous emission. Keep resolved names as
            // views rather than cloning each name into a staging vector.
            lineTypeNames.push_back(lineType);
        }
    } catch (...) {
        return failDxfWrite();
    }

    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    if (!writer->writeString(0, "MLINESTYLE")
        || !writer->writeString(5, toHexStr(handle)))
        return false;
    if (!writeTableEntryAppData(*ent))
        return false;
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    writer->writeString(100, "AcDbMlineStyle");
    writer->writeUtf8String(2, ent->name);
    writer->writeInt16(70, ent->flags);
    writer->writeUtf8String(3, ent->description);
    writer->writeInt16(62, ent->fillColor);
    writer->writeDouble(51, ent->startAngle);
    writer->writeDouble(52, ent->endAngle);
    writer->writeInt16(71, static_cast<int>(ent->elements.size()));
    for (std::size_t i = 0; i < ent->elements.size(); ++i) {
        const DRW_MLineElement &el = ent->elements[i];
        writer->writeDouble(49, el.offset);
        writer->writeInt16(62, el.color);
        writer->writeUtf8String(6, lineTypeNames[i]);
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    if (!preflightDxfWrite() || writer->hasWriteError()
        || !bindDxfWriteSourceObjectHandle(ent->handle, handle)
        || !record.commit())
        return failDxfWrite();
    state.commit();
    return true;
}

bool dxfRW::writeWipeoutVariables(DRW_WipeoutVariables *ent) {
    if (ent == nullptr || writer == nullptr || ent->m_classVersion != 0
        || ent->m_displayFrame > 1u || !preflightTableEntry(ent))
        return false;
    const std::uint32_t sourceHandle = ent->handle;
    std::uint32_t emittedHandle = sourceHandle == 0u
        ? 0u : remapObjectHandle(sourceHandle);
    if (!drw_detail::validDxfObjectHandle(sourceHandle, emittedHandle))
        return failDxfWrite();
    RecordStateScope state(*this, ent);
    if (!reserveDxfObjectRecordHandle(sourceHandle, emittedHandle))
        return false;
    DxfWriterRecordScope record(*writer);
    writer->writeString(0, "WIPEOUTVARIABLES");
    writer->writeString(5, toHexStr(emittedHandle));
    if (!writeTableEntryAppData(*ent))
        return false;
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    writer->writeString(100, "AcDbWipeoutVariables");
    writer->writeInt32(90, ent->m_classVersion);
    writer->writeInt16(70, ent->m_displayFrame);
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return commitDxfObjectRecord(record, state, sourceHandle, emittedHandle);
}

bool dxfRW::writeMaterial(DRW_Material *ent) {
    if (version < DRW::AC1014 || !preflightTableEntry(ent)
        || ent->handle == 0 || ent->handle == DRW::NoHandle
        || !dxfMaterial::validBody(*ent))
        return failDxfWrite();
    const std::uint32_t handle = remapObjectHandle(ent->handle);
    if (handle == 0 || handle == DRW::NoHandle
        || isDxfFixedOutputHandle(handle) || !reserveHandle(handle)) {
        m_writeError = true;
        return false;
    }
    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    writer->writeString(0, "MATERIAL");
    writer->writeString(5, toHexStr(handle));
    if (!writeTableEntryAppData(*ent)) return false;
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    writer->writeString(100, "AcDbMaterial");
    if (!dxfMaterial::writeBody(*writer, *ent, binFile)) return failDxfWrite();
    if (!ent->extData.empty() && !writeExtData(ent->extData)) return false;
    if (!preflightDxfWrite()
        || !bindDxfWriteSourceObjectHandle(ent->handle, handle)
        || !record.commit()) {
        m_writeError = true;
        return false;
    }
    state.commit();
    return true;
}

bool dxfRW::writeBackground(DRW_Background *ent, const char *recordName) {
    if (!preflightTableEntry(ent) || writer == nullptr)
        return false;
    if (recordName == nullptr || *recordName == '\0')
        return failDxfWrite();
    const bool hasUnqualifiedAppDataHandle = std::any_of(
        ent->appData.begin(), ent->appData.end(),
        [](const std::list<DRW_Variant>& group) {
            return std::any_of(group.begin(), group.end(),
                [](const DRW_Variant& value) {
                    return value.code() == 1005
                        || isDxfTranslatedHandleCode(value.code());
                });
        });
    if (ent->xDictHandle != 0 || !ent->reactorHandles.empty()
        || hasUnqualifiedAppDataHandle)
        return failDxfWrite();
    std::uint32_t emittedSecondaryBackground = 0;
    std::uint32_t emittedSunHandle = 0;
    if (ent->m_kind == DRW_Background::Ibl
        && ent->m_secondaryBackgroundHandle != 0) {
        if (std::find(m_resolvedBackgroundHandles.begin(),
                      m_resolvedBackgroundHandles.end(),
                      ent->m_secondaryBackgroundHandle)
            == m_resolvedBackgroundHandles.end())
            return failDxfWrite();
        emittedSecondaryBackground = m_referenceResolver
            ? resolveReference(ent->m_secondaryBackgroundHandle)
            : remapObjectHandle(ent->m_secondaryBackgroundHandle);
        if (emittedSecondaryBackground == 0
            || emittedSecondaryBackground == DRW::NoHandle)
            return failDxfWrite();
    } else if (ent->m_kind == DRW_Background::Skylight
               && ent->m_sunHandle != 0) {
        if (version < DRW::AC1021
            || std::find(m_resolvedSunHandles.begin(),
                         m_resolvedSunHandles.end(), ent->m_sunHandle)
                == m_resolvedSunHandles.end())
            return failDxfWrite();
        emittedSunHandle = m_referenceResolver
            ? resolveReference(ent->m_sunHandle)
            : remapObjectHandle(ent->m_sunHandle);
        if (emittedSunHandle == 0 || emittedSunHandle == DRW::NoHandle)
            return failDxfWrite();
    }
    const std::uint32_t sourceHandle = ent->handle;
    std::uint32_t emittedHandle = sourceHandle == 0u
        ? 0u : remapObjectHandle(sourceHandle);
    if (!drw_detail::validDxfObjectHandle(sourceHandle, emittedHandle))
        return failDxfWrite();
    RecordStateScope state(*this, ent);
    if (!reserveDxfObjectRecordHandle(sourceHandle, emittedHandle))
        return false;
    DxfWriterRecordScope record(*writer);
    writer->writeString(0, recordName);
    writer->writeString(5, toHexStr(emittedHandle));
    if (!writeTableEntryAppData(*ent))
        return false;
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    switch (ent->m_kind) {
    case DRW_Background::Gradient:
        writer->writeString(100, "AcDbGradientBackground");
        break;
    case DRW_Background::GroundPlane:
        writer->writeString(100, "AcDbGroundPlaneBackground");
        break;
    case DRW_Background::Image:
        writer->writeString(100, "AcDbImageBackground");
        break;
    case DRW_Background::Ibl:
        writer->writeString(100, "AcDbIBLBackground");
        break;
    case DRW_Background::Skylight:
        writer->writeString(100, "AcDbSkyBackground");
        break;
    case DRW_Background::Solid:
    default:
        writer->writeString(100, "AcDbSolidBackground");
        break;
    }
    writer->writeInt32(90, ent->m_classVersion);
    switch (ent->m_kind) {
    case DRW_Background::Solid:
        writer->writeInt32(90, ent->m_solidColor);
        break;
    case DRW_Background::Gradient:
        writer->writeInt32(90, ent->m_colorTop);
        writer->writeInt32(91, ent->m_colorMiddle);
        writer->writeInt32(92, ent->m_colorBottom);
        writer->writeDouble(140, ent->m_horizon);
        writer->writeDouble(141, ent->m_height);
        writer->writeDouble(142, ent->m_rotation);
        break;
    case DRW_Background::GroundPlane:
        writer->writeInt32(90, ent->m_colorSkyZenith);
        writer->writeInt32(91, ent->m_colorSkyHorizon);
        writer->writeInt32(92, ent->m_colorUndergroundHorizon);
        writer->writeInt32(93, ent->m_colorUndergroundAzimuth);
        writer->writeInt32(94, ent->m_colorNear);
        writer->writeInt32(95, ent->m_colorFar);
        break;
    case DRW_Background::Image:
        writer->writeUtf8String(300, ent->m_fileName);
        writer->writeBool(290, ent->m_fitToScreen);
        writer->writeBool(291, ent->m_maintainAspect);
        writer->writeBool(292, ent->m_useTiling);
        writer->writeDouble(140, ent->m_offset.x);
        writer->writeDouble(141, ent->m_offset.y);
        writer->writeDouble(142, ent->m_scale.x);
        writer->writeDouble(143, ent->m_scale.y);
        break;
    case DRW_Background::Ibl:
        writer->writeBool(290, ent->m_enabled);
        writer->writeUtf8String(1, ent->m_iblName);
        writer->writeDouble(40, ent->m_rotation);
        writer->writeBool(290, ent->m_displayImage);
        if (ent->m_secondaryBackgroundHandle != 0)
            writer->writeString(340, toHexStr(
                static_cast<int>(emittedSecondaryBackground)));
        break;
    case DRW_Background::Skylight:
        if (ent->m_sunHandle != 0)
            writer->writeString(340, toHexStr(emittedSunHandle));
        break;
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    if (!preflightDxfWrite()
        || (sourceHandle != 0u
            && !bindDxfWriteSourceObjectHandle(sourceHandle, emittedHandle))
        || !record.commit()) {
        m_writeError = true;
        return false;
    }
    state.commit();
    return true;
}

bool dxfRW::writeLightList(DRW_LightList *ent) {
    // LIGHTLIST is present in Autodesk's 2007 DXF reference (AC1021). Its
    // first group-330 value inside {ACAD_REACTORS is a required pointer to the
    // ACAD_LIGHT named-object-dictionary entry, not a reactor.
    if (version < DRW::AC1021 || writer == nullptr
        || !preflightTableEntry(ent))
        return failDxfWrite();

    if (ent->m_lights.size() > DRW_LightList::kMaxLightCount
        || ent->m_lights.size() > static_cast<std::size_t>(
               std::numeric_limits<std::int32_t>::max())
        || ent->m_lightCount != ent->m_lights.size()
        || ent->m_classVersion > static_cast<std::uint32_t>(
               std::numeric_limits<std::int32_t>::max()))
        return failDxfWrite();

    try {
    // DRW_LightList's copy owns independent app-data, EED and member storage.
    // Take it before any resolver call; callback mutations stay caller-owned.
    std::unique_ptr<DRW_LightList> snapshot;
    if (m_referenceResolver) {
        snapshot = std::make_unique<DRW_LightList>(*ent);
        if (!sameDxfTableEntryApplicationData(*ent, *snapshot)) return failDxfWrite();
        ent = snapshot.get();
    }
    LightListResolverScope resolverScope(this);

    std::uint32_t sourceAcLightDictionary = 0u;
    if (!ent->getAcLightDictionaryHandle(sourceAcLightDictionary)
        || sourceAcLightDictionary == 0u
        || sourceAcLightDictionary == DRW::NoHandle)
        return failDxfWrite();

    const auto emittedReference = [this](std::uint32_t source) {
        if (source == 0u || source == DRW::NoHandle)
            return 0u;
        return m_referenceResolver ? resolveReference(source)
                                   : remapObjectHandle(source);
    };
    const auto isResolved = [](std::uint32_t emitted) {
        return emitted != 0u && emitted != DRW::NoHandle;
    };

    const std::uint32_t emittedAcLightDictionary =
        emittedReference(sourceAcLightDictionary);
    if (!isResolved(emittedAcLightDictionary))
        return failDxfWrite();

    if (static_cast<std::uint32_t>(ent->parentHandle) == DRW::NoHandle)
        return failDxfWrite();
    if (ent->parentHandle != 0
        && !isResolved(emittedReference(
            static_cast<std::uint32_t>(ent->parentHandle))))
        return failDxfWrite();
    if (ent->xDictHandle != 0u
        && !isResolved(emittedReference(ent->xDictHandle)))
        return failDxfWrite();

    // The first pointer in the ACAD_REACTORS group is the required dictionary
    // edge. Every following pointer must agree, in order, with the typed
    // reactor vector so neither duplicate nor missing references are hidden by
    // the retained application-data copy.
    bool foundReactorsGroup = false;
    std::size_t reactorIndex = 0u;
    const auto parseApplicationHandle = [](const DRW_Variant& value,
                                           std::uint32_t& handle) {
        if (value.type() == DRW_Variant::INTEGER) {
            handle = static_cast<std::uint32_t>(value.i_val());
            return handle != 0u;
        }
        if (value.type() != DRW_Variant::STRING || value.content.s == nullptr)
            return false;
        std::string_view text(*value.content.s);
        if (text.size() >= 2u && text[0] == '0'
            && (text[1] == 'x' || text[1] == 'X'))
            text.remove_prefix(2u);
        if (text.empty())
            return false;
        std::uint64_t parsed = 0u;
        if (!DxfHex::parse(text.data(), text.data() + text.size(), parsed)
            || parsed == 0u
            || parsed > std::numeric_limits<std::uint32_t>::max())
            return false;
        handle = static_cast<std::uint32_t>(parsed);
        return true;
    };
    for (const auto& group : ent->appData) {
        if (group.empty())
            continue;
        const DRW_Variant& opener = group.front();
        if (opener.code() != 102 || opener.type() != DRW_Variant::STRING
            || opener.content.s == nullptr)
            continue;
        std::string_view name(*opener.content.s);
        if (!name.empty() && name.front() == '{')
            name.remove_prefix(1u);
        if (name != "ACAD_REACTORS")
            continue;
        if (foundReactorsGroup)
            return failDxfWrite();
        foundReactorsGroup = true;

        int depth = 0;
        bool foundClosingMarker = false;
        std::size_t pointerIndex = 0u;
        for (const DRW_Variant& value : group) {
            if (value.code() == 102) {
                if (value.type() != DRW_Variant::STRING
                    || value.content.s == nullptr)
                    return failDxfWrite();
                const std::string& marker = *value.content.s;
                if (depth == 0) {
                    if (marker.empty() || marker == "}")
                        return failDxfWrite();
                    depth = 1;
                } else if (marker == "}") {
                    if (--depth != 0)
                        return failDxfWrite();
                    foundClosingMarker = true;
                } else if (!marker.empty() && marker.front() == '{') {
                    // The documented LIGHTLIST owner/reactor group has no
                    // nested app-data groups; preserve no ambiguous pointers.
                    return failDxfWrite();
                } else {
                    return failDxfWrite();
                }
                continue;
            }
            if (depth != 1 || value.code() != 330)
                continue;
            std::uint32_t source = 0u;
            if (!parseApplicationHandle(value, source))
                return failDxfWrite();
            if (pointerIndex == 0u) {
                if (source != sourceAcLightDictionary)
                    return failDxfWrite();
            } else {
                const std::size_t index = pointerIndex - 1u;
                if (index >= ent->reactorHandles.size()
                    || ent->reactorHandles[index] != source
                    || !isResolved(emittedReference(source)))
                    return failDxfWrite();
                ++reactorIndex;
            }
            ++pointerIndex;
        }
        if (!foundClosingMarker || depth != 0 || pointerIndex == 0u
            || reactorIndex != ent->reactorHandles.size())
            return failDxfWrite();
    }
    if (!foundReactorsGroup)
        return failDxfWrite();

    std::vector<std::uint32_t> emittedLightHandles;
    if (!DRW::reserve(emittedLightHandles,
                      static_cast<int>(ent->m_lights.size())))
        return failDxfWrite();
    for (const DRW_LightListEntry& light : ent->m_lights) {
        if (!isSafeDxfRecordText(light.m_name) || light.m_name.empty())
            return failDxfWrite();
        const std::uint32_t emitted = emittedReference(light.m_handle);
        if (!isResolved(emitted))
            return failDxfWrite();
        emittedLightHandles.push_back(emitted);
    }

    const std::uint32_t sourceHandle = ent->handle;
    std::uint32_t emittedHandle = sourceHandle == 0u
        ? 0u : remapObjectHandle(sourceHandle);
    if (sourceHandle == DRW::NoHandle
        || (sourceHandle != 0u
            && (!isResolved(emittedHandle)
                || isDxfFixedOutputHandle(emittedHandle))))
        return failDxfWrite();

    RecordStateScope state(*this, ent);
    if (sourceHandle == 0u) {
        if (!allocateDxfHandle(emittedHandle))
            return false;
    } else if (!reserveHandle(emittedHandle)) {
        return failDxfWrite();
    }

    DxfWriterRecordScope record(*writer);
    writer->writeString(0, "LIGHTLIST");
    writer->writeString(5, toHexStr(emittedHandle));
    if (!writeTableEntryAppData(*ent))
        return false;
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    if (m_writeError)
        return false;
    writer->writeString(100, "AcDbLightList");
    writer->writeInt32(90, static_cast<std::int32_t>(ent->m_classVersion));
    writer->writeInt32(90, static_cast<std::int32_t>(ent->m_lights.size()));
    for (std::size_t index = 0u; index < ent->m_lights.size(); ++index) {
        writer->writeString(5, toHexStr(emittedLightHandles[index]));
        writer->writeUtf8String(1, ent->m_lights[index].m_name);
    }
    if ((!ent->extData.empty() && !writeExtData(ent->extData))
        || writer->hasWriteError() || !preflightDxfWrite()
        || (sourceHandle != 0u
            && !bindDxfWriteSourceObjectHandle(sourceHandle, emittedHandle))
        || !record.commit())
        return failDxfWrite();
    state.commit();
    return true;
    } catch (...) {
        return failDxfWrite();
    }
}

bool dxfRW::writeSunStudy(DRW_SunStudy *ent) {
    if (!preflightTableEntry(ent) || writer == nullptr)
        return false;
    if (!ent->hasCompleteDxfArrays()
        || ent->m_dates.size() > DRW_SunStudy::kMaxDateCount
        || ent->m_hours.size() > DRW_SunStudy::kMaxHourCount
        || ent->m_outputType < std::numeric_limits<std::int16_t>::min()
        || ent->m_outputType > std::numeric_limits<std::int16_t>::max()
        || ent->m_shadePlotType < std::numeric_limits<std::int16_t>::min()
        || ent->m_shadePlotType > std::numeric_limits<std::int16_t>::max()
        || ent->m_viewportCount < std::numeric_limits<std::int16_t>::min()
        || ent->m_viewportCount > std::numeric_limits<std::int16_t>::max()
        || ent->m_rowCount < std::numeric_limits<std::int16_t>::min()
        || ent->m_rowCount > std::numeric_limits<std::int16_t>::max()
        || ent->m_columnCount < std::numeric_limits<std::int16_t>::min()
        || ent->m_columnCount > std::numeric_limits<std::int16_t>::max()
        || !std::isfinite(ent->m_spacing))
        return failDxfWrite();
    for (const DRW_SunStudyDate& date : ent->m_dates) {
        if (date.m_milliseconds < 0 || date.m_milliseconds % 1000 != 0)
            return failDxfWrite();
    }
    const auto emittedReference = [this](std::uint32_t source) {
        if (source == 0u)
            return 0u;
        return m_referenceResolver ? resolveReference(source)
                                   : remapObjectHandle(source);
    };
    const std::uint32_t pageSetupWizardHandle =
        emittedReference(ent->m_pageSetupWizardHandle);
    const std::uint32_t viewHandle = emittedReference(ent->m_viewHandle);
    const std::uint32_t visualStyleHandle =
        emittedReference(ent->m_visualStyleHandle);
    const std::uint32_t textStyleHandle =
        emittedReference(ent->m_textStyleHandle);
    const auto isResolvedOptional = [](std::uint32_t source,
                                       std::uint32_t emitted) {
        return source == 0u
            || (source != DRW::NoHandle && emitted != 0u
                && emitted != DRW::NoHandle);
    };
    if (!isResolvedOptional(ent->m_pageSetupWizardHandle,
                            pageSetupWizardHandle)
        || !isResolvedOptional(ent->m_viewHandle, viewHandle)
        || !isResolvedOptional(ent->m_visualStyleHandle, visualStyleHandle)
        || !isResolvedOptional(ent->m_textStyleHandle, textStyleHandle))
        return failDxfWrite();
    const std::uint32_t sourceHandle = ent->handle;
    std::uint32_t emittedHandle = sourceHandle == 0u
        ? 0u : remapObjectHandle(sourceHandle);
    if (!drw_detail::validDxfObjectHandle(sourceHandle, emittedHandle))
        return failDxfWrite();
    RecordStateScope state(*this, ent);
    if (!reserveDxfObjectRecordHandle(sourceHandle, emittedHandle))
        return false;
    DxfWriterRecordScope record(*writer);
    writer->writeString(0, "SUNSTUDY");
    writer->writeString(5, toHexStr(emittedHandle));
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    if (m_writeError)
        return false;
    if (!writeTableEntryAppData(*ent))
        return false;
    writer->writeString(100, "AcDbSunStudy");
    writer->writeInt32(90, ent->m_classVersion);
    writer->writeUtf8String(1, ent->m_setupName);
    writer->writeUtf8String(2, ent->m_description);
    writer->writeInt16(70, ent->m_outputType);
    if (ent->m_outputType == 0) {
        writer->writeBool(290, ent->m_useSubset);
        writer->writeUtf8String(3, ent->m_sheetSetName);
        writer->writeUtf8String(4, ent->m_sheetSubsetName);
    }
    writer->writeBool(291, ent->m_selectDatesFromCalendar);
    writer->writeInt32(91, static_cast<std::int32_t>(ent->m_dates.size()));
    for (const DRW_SunStudyDate& date : ent->m_dates) {
        writer->writeInt32(90, date.m_julianDay);
        writer->writeInt32(90, date.m_milliseconds / 1000);
    }
    writer->writeBool(292, ent->m_selectRangeOfDates);
    if (ent->m_selectRangeOfDates) {
        writer->writeInt32(93, ent->m_startTime);
        writer->writeInt32(94, ent->m_endTime);
        writer->writeInt32(95, ent->m_interval);
    }
    writer->writeInt16(73, static_cast<std::int16_t>(ent->m_hours.size()));
    for (bool hour : ent->m_hours)
        writer->writeBool(290, hour);
    writer->writeInt16(74, ent->m_shadePlotType);
    writer->writeInt16(75, ent->m_viewportCount);
    writer->writeInt16(76, ent->m_rowCount);
    writer->writeInt16(77, ent->m_columnCount);
    writer->writeDouble(40, ent->m_spacing);
    writer->writeBool(293, ent->m_lockViewports);
    writer->writeBool(294, ent->m_labelViewports);
    if (ent->m_pageSetupWizardHandle != 0)
        writer->writeString(340, toHexStr(pageSetupWizardHandle));
    if (ent->m_viewHandle != 0)
        writer->writeString(341, toHexStr(viewHandle));
    if (ent->m_visualStyleHandle != 0)
        writer->writeString(342, toHexStr(visualStyleHandle));
    if (ent->m_textStyleHandle != 0)
        writer->writeString(343, toHexStr(textStyleHandle));
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return commitDxfObjectRecord(record, state, sourceHandle, emittedHandle);
}

bool dxfRW::writeMotionPath(DRW_MotionPath *ent) {
    if (!preflightTableEntry(ent) || writer == nullptr)
        return false;
    const auto emittedReference = [this](std::uint32_t source) {
        if (source == 0u)
            return 0u;
        return m_referenceResolver ? resolveReference(source)
                                   : remapObjectHandle(source);
    };
    const std::uint32_t cameraPathHandle =
        emittedReference(ent->m_cameraPathHandle);
    const std::uint32_t targetPathHandle =
        emittedReference(ent->m_targetPathHandle);
    const std::uint32_t viewTableHandle =
        emittedReference(ent->m_viewTableHandle);
    const auto isResolvedOptional = [](std::uint32_t source,
                                       std::uint32_t emitted) {
        return source == 0u
            || (source != DRW::NoHandle && emitted != 0u
                && emitted != DRW::NoHandle);
    };
    if (!isResolvedOptional(ent->m_cameraPathHandle, cameraPathHandle)
        || !isResolvedOptional(ent->m_targetPathHandle, targetPathHandle)
        || !isResolvedOptional(ent->m_viewTableHandle, viewTableHandle))
        return failDxfWrite();
    const std::uint32_t sourceHandle = ent->handle;
    std::uint32_t emittedHandle = sourceHandle == 0u
        ? 0u : remapObjectHandle(sourceHandle);
    if (!drw_detail::validDxfObjectHandle(sourceHandle, emittedHandle))
        return failDxfWrite();
    RecordStateScope state(*this, ent);
    if (!reserveDxfObjectRecordHandle(sourceHandle, emittedHandle))
        return false;
    DxfWriterRecordScope record(*writer);
    writer->writeString(0, "MOTIONPATH");
    writer->writeString(5, toHexStr(emittedHandle));
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    if (m_writeError)
        return false;
    if (!writeTableEntryAppData(*ent))
        return false;
    writer->writeString(100, "AcDbMotionPath");
    writer->writeInt32(90, ent->m_classVersion);
    writer->writeString(340, toHexStr(cameraPathHandle));
    writer->writeString(340, toHexStr(targetPathHandle));
    writer->writeString(340, toHexStr(viewTableHandle));
    writer->writeInt32(90, ent->m_frames);
    writer->writeInt32(90, ent->m_frameRate);
    writer->writeBool(290, ent->m_cornerDeceleration);
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return commitDxfObjectRecord(record, state, sourceHandle, emittedHandle);
}

bool dxfRW::writeCurvePath(DRW_CurvePath *ent) {
    if (!preflightTableEntry(ent) || writer == nullptr)
        return false;
    const std::uint32_t entityHandle = ent->m_entityHandle == 0u
        ? 0u
        : (m_referenceResolver ? resolveReference(ent->m_entityHandle)
                               : remapObjectHandle(ent->m_entityHandle));
    if (ent->m_entityHandle != 0u
        && (ent->m_entityHandle == DRW::NoHandle
            || entityHandle == 0u || entityHandle == DRW::NoHandle))
        return failDxfWrite();
    const std::uint32_t sourceHandle = ent->handle;
    std::uint32_t emittedHandle = sourceHandle == 0u
        ? 0u : remapObjectHandle(sourceHandle);
    if (!drw_detail::validDxfObjectHandle(sourceHandle, emittedHandle))
        return failDxfWrite();
    RecordStateScope state(*this, ent);
    if (!reserveDxfObjectRecordHandle(sourceHandle, emittedHandle))
        return false;
    DxfWriterRecordScope record(*writer);
    writer->writeString(0, "ACDBCURVEPATH");
    writer->writeString(5, toHexStr(emittedHandle));
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    if (m_writeError)
        return false;
    if (!writeTableEntryAppData(*ent))
        return false;
    writer->writeString(100, "AcDbCurvePath");
    writer->writeInt32(90, ent->m_classVersion);
    writer->writeString(340, toHexStr(entityHandle));
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return commitDxfObjectRecord(record, state, sourceHandle, emittedHandle);
}

bool dxfRW::writePointPath(DRW_PointPath *ent) {
    if (!preflightTableEntry(ent) || writer == nullptr)
        return false;
    const std::uint32_t sourceHandle = ent->handle;
    std::uint32_t emittedHandle = sourceHandle == 0u
        ? 0u : remapObjectHandle(sourceHandle);
    if (!drw_detail::validDxfObjectHandle(sourceHandle, emittedHandle))
        return failDxfWrite();
    RecordStateScope state(*this, ent);
    if (!reserveDxfObjectRecordHandle(sourceHandle, emittedHandle))
        return false;
    DxfWriterRecordScope record(*writer);
    writer->writeString(0, "ACDBPOINTPATH");
    writer->writeString(5, toHexStr(emittedHandle));
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    if (!writeTableEntryAppData(*ent))
        return false;
    writer->writeString(100, "AcDbPointPath");
    writer->writeInt32(90, ent->m_classVersion);
    writer->writeDouble(10, ent->m_point.x);
    writer->writeDouble(20, ent->m_point.y);
    writer->writeDouble(30, ent->m_point.z);
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return commitDxfObjectRecord(record, state, sourceHandle, emittedHandle);
}

bool dxfRW::writeObjectPtr(DRW_ObjectPtr *ent) {
    if (!preflightTableEntry(ent) || writer == nullptr)
        return false;
    const std::uint32_t sourceHandle = ent->handle;
    std::uint32_t emittedHandle = sourceHandle == 0u
        ? 0u : remapObjectHandle(sourceHandle);
    if (!drw_detail::validDxfObjectHandle(sourceHandle, emittedHandle))
        return failDxfWrite();
    RecordStateScope state(*this, ent);
    if (!reserveDxfObjectRecordHandle(sourceHandle, emittedHandle))
        return false;
    DxfWriterRecordScope record(*writer);
    writer->writeString(0, "OBJECTPTR");
    writer->writeString(5, toHexStr(emittedHandle));
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    if (!writeTableEntryAppData(*ent))
        return false;
    writer->writeString(100, "AcDbObjectPtr");
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return commitDxfObjectRecord(record, state, sourceHandle, emittedHandle);
}

bool dxfRW::writePartialViewingIndex(DRW_PartialViewingIndex *ent) {
    if (!preflightTableEntry(ent) || writer == nullptr)
        return false;
    if (ent->m_entries.size() > DRW_PartialViewingIndex::kMaxEntryCount)
        return failDxfWrite();

    const std::uint32_t sourceHandle = ent->handle;
    std::uint32_t emittedHandle = sourceHandle == 0u
        ? 0u : remapObjectHandle(sourceHandle);
    if (!drw_detail::validDxfObjectHandle(sourceHandle, emittedHandle))
        return failDxfWrite();

    std::vector<std::uint32_t> emittedTargets;
    try {
        emittedTargets.reserve(ent->m_entries.size());
        for (const DRW_PartialViewingIndexEntry& entry : ent->m_entries) {
            if (!std::isfinite(entry.extentsMin.x)
                || !std::isfinite(entry.extentsMin.y)
                || !std::isfinite(entry.extentsMin.z)
                || !std::isfinite(entry.extentsMax.x)
                || !std::isfinite(entry.extentsMax.y)
                || !std::isfinite(entry.extentsMax.z)
                || entry.objectHandle == 0u
                || entry.objectHandle == DRW::NoHandle)
                return failDxfWrite();

            const std::uint32_t target = m_referenceResolver
                ? resolveReference(entry.objectHandle)
                : remapObjectHandle(entry.objectHandle);
            if (target == 0u || target == DRW::NoHandle
                || m_writingContext.ambiguousSourceHandles.count(
                       entry.objectHandle) != 0u
                || writer->recordHandleCount(target) != 1u)
                return failDxfWrite();

            const auto entity =
                m_writingContext.sourceHandleToMintedMap.find(
                    entry.objectHandle);
            const auto object =
                m_writingContext.sourceHandleToWrittenObjectMap.find(
                    entry.objectHandle);
            const auto table =
                m_writingContext.sourceHandleToWrittenTableMap.find(
                    entry.objectHandle);
            const bool isWrittenEntity =
                m_writingContext.writtenSourceEntityHandles.count(
                    entry.objectHandle) == 1u
                && entity != m_writingContext.sourceHandleToMintedMap.end()
                && entity->second == target;
            const bool isWrittenObject =
                object != m_writingContext.sourceHandleToWrittenObjectMap.end()
                && object->second == target;
            const bool isWrittenTable =
                table != m_writingContext.sourceHandleToWrittenTableMap.end()
                && table->second == target;
            if (!isWrittenEntity && !isWrittenObject && !isWrittenTable)
                return failDxfWrite();
            emittedTargets.push_back(target);
        }
    } catch (...) {
        return failDxfWrite();
    }

    RecordStateScope state(*this, ent);
    if (sourceHandle == 0u) {
        if (!allocateDxfHandle(emittedHandle))
            return false;
    } else if (!reserveHandle(emittedHandle)) {
        return failDxfWrite();
    }

    DxfWriterRecordScope record(*writer);
    writer->writeString(0, "PARTIALVIEWINGINDEX");
    writer->writeString(5, toHexStr(emittedHandle));
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    if (!writeTableEntryAppData(*ent))
        return false;
    writer->writeString(100, "AcDbPartialViewingIndex");
    for (std::size_t i = 0; i < ent->m_entries.size(); ++i) {
        const DRW_PartialViewingIndexEntry& entry = ent->m_entries[i];
        writer->writeDouble(10, entry.extentsMin.x);
        writer->writeDouble(20, entry.extentsMin.y);
        writer->writeDouble(30, entry.extentsMin.z);
        writer->writeDouble(11, entry.extentsMax.x);
        writer->writeDouble(21, entry.extentsMax.y);
        writer->writeDouble(31, entry.extentsMax.z);
        writer->writeString(340, toHexStr(emittedTargets[i]));
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return commitDxfObjectRecord(record, state, sourceHandle, emittedHandle);
}

bool dxfRW::writeRenderSettings(DRW_RenderSettings *ent,
                                const char *recordName) {
    const bool preset = ent != nullptr
        && (ent->m_kind == DRW_RenderSettings::RapidRT
            || ent->m_kind == DRW_RenderSettings::MentalRay);
    const auto profile = ent ? dxfRenderSettings::presetProfile(*ent)
        : dxfRenderSettings::PresetProfile::Unavailable;
    const bool base = profile == dxfRenderSettings::PresetProfile::Base;
    if (preset && (!dxfRenderSettings::presetProjectionMatches(*ent, profile)
        || recordName == nullptr
        || (ent->m_kind == DRW_RenderSettings::RapidRT
            ? !(dxfKeywordEquals(recordName, "RAPIDRTRENDERSETTINGS")
                || dxfKeywordEquals(recordName, "ACDBRAPIDRTRENDERSETTINGS"))
            : !(dxfKeywordEquals(recordName, "MENTALRAYRENDERSETTINGS")
                || dxfKeywordEquals(recordName, "ACDBMENTALRAYRENDERSETTINGS")))))
        return failDxfWrite();
    if(base&&(!dxfRenderSettings::presetProjectionMatches(*ent,profile)||!recordName
        ||!(dxfKeywordEquals(recordName,"RENDERSETTINGS")||dxfKeywordEquals(recordName,"ACDBRENDERSETTINGS"))))return failDxfWrite();
    if (!preflightTableEntry(ent))
        return false;
    if (recordName == nullptr || *recordName == '\0')
        return failDxfWrite();
    const std::uint32_t sourceHandle = ent->handle;
    std::uint32_t emittedHandle = sourceHandle == 0u
        ? 0u : remapObjectHandle(sourceHandle);
    if (!drw_detail::validDxfObjectHandle(sourceHandle, emittedHandle))
        return failDxfWrite();
    RecordStateScope state(*this, ent);
    if (!reserveDxfObjectRecordHandle(sourceHandle, emittedHandle))
        return false;
    DxfWriterRecordScope record(*writer);
    writer->writeString(0, recordName);
    writer->writeString(5, toHexStr(emittedHandle));
    if (!writeTableEntryAppData(*ent))
        return false;
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    const bool globalWitness = version == DRW::AC1024
        && dxfRenderSettings::isAc1024GlobalWitness(*ent)
        && (dxfKeywordEquals(recordName, "RENDERGLOBAL")
            || dxfKeywordEquals(recordName, "ACDBRENDERGLOBAL"));
    if (globalWitness) {
        dxfRenderSettings::writeAc1024GlobalWitness(*writer, *ent);
    } else if (preset || base) {
        dxfRenderSettings::writePresetBody(*writer, *ent, profile);
    } else {
        switch (ent->m_kind) {
        case DRW_RenderSettings::Global:
            writer->writeString(100, "AcDbRenderGlobal"); break;
        case DRW_RenderSettings::Environment:
            writer->writeString(100, "AcDbRenderEnvironment"); break;
        case DRW_RenderSettings::Entry:
            writer->writeString(100, "AcDbRenderEntry"); break;
        case DRW_RenderSettings::RapidRT:
            writer->writeString(100, "AcDbRapidRTRenderSettings"); break;
        case DRW_RenderSettings::MentalRay:
            writer->writeString(100, "AcDbMentalRayRenderSettings"); break;
        case DRW_RenderSettings::Settings:
        default:
            writer->writeString(100, "AcDbRenderSettings"); break;
        }
        const bool hasVectors = !ent->m_longs.empty()
            || !ent->m_strings.empty() || !ent->m_bools.empty()
            || !ent->m_shorts.empty() || !ent->m_bytes.empty()
            || !ent->m_doubles.empty();
        if (hasVectors) {
            for (std::int32_t value : ent->m_longs)
                writer->writeInt32(90, value);
            for (const UTF8STRING &value : ent->m_strings)
                writer->writeUtf8String(1, value);
            for (bool value : ent->m_bools) writer->writeBool(290, value);
            for (std::int32_t value : ent->m_shorts)
                writer->writeInt16(70, value);
            for (std::int32_t value : ent->m_bytes)
                writer->writeInt16(280, value);
            for (double value : ent->m_doubles)
                writer->writeDouble(40, value);
        } else {
            writer->writeInt32(90, ent->m_classVersion);
            writer->writeUtf8String(1, ent->m_name);
        }
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return commitDxfObjectRecord(record, state, sourceHandle, emittedHandle);
}

bool dxfRW::writeSection(DRW_Section *ent, const char *recordName) {
    if (!preflightTableEntry(ent) || writer == nullptr)
        return false;
    if (recordName == nullptr || *recordName == '\0')
        return failDxfWrite();
    std::vector<std::uint32_t> emittedSectionHandles;
    std::vector<std::vector<std::uint32_t>> emittedSourceHandles;
    std::vector<std::uint32_t> emittedDestinationBlockHandles;
    std::uint32_t emittedFlatDestinationBlockHandle = 0u;
    const auto resolveSectionPointer = [this](std::uint32_t sourceHandle,
                                               std::uint32_t& emittedHandle) {
        if (sourceHandle == 0u) {
            emittedHandle = 0u;
            return true;
        }
        if (sourceHandle == DRW::NoHandle)
            return false;
        emittedHandle = m_referenceResolver
            ? resolveReference(sourceHandle)
            : remapObjectHandle(sourceHandle);
        return emittedHandle != 0u && emittedHandle != DRW::NoHandle;
    };
    if (ent->m_kind == DRW_Section::Manager) {
        if (ent->m_sectionCount < 0
            || ent->m_sectionCount > DRW_Section::kMaxSectionCount
            || ent->m_sectionHandles.size()
                != static_cast<std::size_t>(ent->m_sectionCount))
            return failDxfWrite();
        try {
            emittedSectionHandles.reserve(ent->m_sectionHandles.size());
            for (const std::uint32_t sourceHandle : ent->m_sectionHandles) {
                std::uint32_t emittedHandle = 0u;
                if (!resolveSectionPointer(sourceHandle, emittedHandle)
                    || emittedHandle == 0u)
                    return failDxfWrite();
                emittedSectionHandles.push_back(emittedHandle);
            }
        } catch (...) {
            return failDxfWrite();
        }
    } else if (ent->m_kind == DRW_Section::Settings) {
        try {
            if (ent->m_types.empty()) {
                if (!resolveSectionPointer(ent->m_destinationBlockHandle,
                                           emittedFlatDestinationBlockHandle))
                    return failDxfWrite();
            } else {
                emittedSourceHandles.reserve(ent->m_types.size());
                emittedDestinationBlockHandles.reserve(ent->m_types.size());
                for (const DRW_SectionTypeSettings& type : ent->m_types) {
                    if (type.m_sourceHandles.size()
                        > static_cast<std::size_t>(
                              DRW_Section::kMaxSectionSourceCount))
                        return failDxfWrite();
                    std::vector<std::uint32_t> resolvedSources;
                    resolvedSources.reserve(type.m_sourceHandles.size());
                    for (const std::uint32_t sourceHandle :
                         type.m_sourceHandles) {
                        std::uint32_t emittedHandle = 0u;
                        if (!resolveSectionPointer(sourceHandle, emittedHandle))
                            return failDxfWrite();
                        resolvedSources.push_back(emittedHandle);
                    }
                    std::uint32_t emittedDestination = 0u;
                    if (!resolveSectionPointer(type.m_destinationBlockHandle,
                                               emittedDestination))
                        return failDxfWrite();
                    emittedSourceHandles.push_back(std::move(resolvedSources));
                    emittedDestinationBlockHandles.push_back(
                        emittedDestination);
                }
            }
        } catch (...) {
            return failDxfWrite();
        }
    }
    const auto geometryColorIsProjectable = [](
            const DRW_SectionGeometrySettings& geometry) {
        const std::int32_t scalar = geometry.m_color;
        const bool hasRgb = geometry.m_hasRgbColor
            || geometry.m_rgbColor != 0;
        const std::int32_t rgb = hasRgb ? geometry.m_rgbColor : -1;
        const std::uint8_t canonicalMethod = hasRgb
            ? static_cast<std::uint8_t>(dwgColor::RGB)
            : scalar == 256 ? static_cast<std::uint8_t>(dwgColor::BYLAYER)
            : scalar == 0 ? static_cast<std::uint8_t>(dwgColor::BYBLOCK)
            : scalar >= 1 && scalar <= 255
                  ? static_cast<std::uint8_t>(dwgColor::ACI)
                  : 0u;
        if (scalar < 0 || scalar > 256
            || (hasRgb && (scalar != 256 || rgb < 0 || rgb > 0x00FFFFFF))
            || hasRgb
            || (geometry.m_colorMethod != 0u
                && geometry.m_colorMethod != canonicalMethod)
            || geometry.m_colorRawIndex != 0u
            || (geometry.m_colorFlags & ~0x03u) != 0u
            || geometry.m_colorFlags != 0u
            || !geometry.m_colorName.empty()
            || !geometry.m_colorBookName.empty())
            return false;
        return true;
    };
    if (ent->m_kind == DRW_Section::Settings) {
        if (ent->m_types.size()
                > static_cast<std::size_t>(DRW_Section::kMaxSectionTypeCount))
            return failDxfWrite();
        for (const DRW_SectionTypeSettings& type : ent->m_types) {
            if (type.m_geometry.size()
                    > static_cast<std::size_t>(DRW_Section::kMaxSectionGeometryCount)
                || !std::all_of(type.m_geometry.cbegin(),
                                type.m_geometry.cend(),
                                geometryColorIsProjectable))
                return failDxfWrite();
        }
    }

    const std::uint32_t sourceHandle = ent->handle;
    std::uint32_t emittedHandle = 0u;
    RecordStateScope state(*this, ent);
    if (sourceHandle != 0u && sourceHandle != DRW::NoHandle) {
        emittedHandle = remapObjectHandle(sourceHandle);
        if (emittedHandle == 0u || emittedHandle == DRW::NoHandle
            || isDxfFixedOutputHandle(emittedHandle)
            || !reserveHandle(emittedHandle))
            return failDxfWrite();
    } else if (!allocateDxfHandle(emittedHandle)) {
        return false;
    }
    DxfWriterRecordScope record(*writer);
    writer->writeString(0, recordName);
    writer->writeString(5, toHexStr(emittedHandle));
    if (!writeTableEntryAppData(*ent))
        return false;
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    if (ent->m_kind == DRW_Section::Manager) {
        writer->writeString(100, "AcDbSectionManager");
        writer->writeInt16(70, ent->m_isLive ? 1 : 0);
        writer->writeInt32(90, ent->m_sectionCount);
        for (const std::uint32_t handle : emittedSectionHandles)
            writer->writeString(330, toHexStr(handle));
    } else {
        writer->writeString(100, "AcDbSectionSettings");
        if (ent->m_types.empty()) {
            writer->writeInt32(90, ent->m_classVersion);
            writer->writeInt32(91, ent->m_sectionType);
            writer->writeInt32(91, ent->m_generationOptions);
            if (emittedFlatDestinationBlockHandle != 0u)
                writer->writeString(331, toHexStr(
                    emittedFlatDestinationBlockHandle));
        } else {
            writer->writeInt32(90, ent->m_currentType);
            writer->writeInt32(91, static_cast<int>(ent->m_types.size()));
            for (std::size_t typeIndex = 0;
                 typeIndex < ent->m_types.size(); ++typeIndex) {
                const DRW_SectionTypeSettings& type = ent->m_types[typeIndex];
                writer->writeUtf8String(1, "SectionTypeSettings");
                writer->writeInt32(90, type.m_type);
                writer->writeInt32(91, type.m_generation);
                const std::size_t sourceCount =
                    emittedSourceHandles[typeIndex].size();
                writer->writeInt32(92, static_cast<int>(sourceCount));
                for (const std::uint32_t handle :
                     emittedSourceHandles[typeIndex])
                    writer->writeString(330, toHexStr(handle));
                const std::uint32_t destinationHandle =
                    emittedDestinationBlockHandles[typeIndex];
                if (destinationHandle != 0u)
                    writer->writeString(331, toHexStr(
                        destinationHandle));
                writer->writeUtf8String(1, type.m_destinationFile);
                const std::size_t geometryCount = std::min(
                    type.m_geometry.size(),
                    static_cast<std::size_t>(DRW_Section::kMaxSectionGeometryCount));
                writer->writeInt32(93, static_cast<int>(geometryCount));
                for (std::size_t i = 0; i < geometryCount; ++i) {
                    const DRW_SectionGeometrySettings& geometry = type.m_geometry[i];
                    writer->writeUtf8String(2, "SectionGeometrySettings");
                    writer->writeInt32(90, geometry.m_numGeometries);
                    writer->writeInt32(91, geometry.m_hexIndex);
                    writer->writeInt32(92, geometry.m_flags);
                    writer->writeInt16(63, geometry.m_color);
                    writer->writeUtf8String(8, geometry.m_layer);
                    writer->writeUtf8String(6, geometry.m_lineType);
                    writer->writeDouble(40, geometry.m_lineTypeScale);
                    writer->writeUtf8String(1, geometry.m_plotStyle);
                    writer->writeInt16(370, geometry.m_lineWeight);
                    writer->writeInt16(70, geometry.m_faceTransparency);
                    writer->writeInt16(71, geometry.m_edgeTransparency);
                    writer->writeInt16(72, geometry.m_hatchType);
                    writer->writeUtf8String(2, geometry.m_hatchPattern);
                    writer->writeDouble(41, geometry.m_hatchAngle);
                    writer->writeDouble(42, geometry.m_hatchSpacing);
                    writer->writeDouble(43, geometry.m_hatchScale);
                    writer->writeUtf8String(3, "SectionGeometrySettingsEnd");
                }
                writer->writeUtf8String(3, "SectionTypeSettingsEnd");
            }
        }
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    if (writer->hasWriteError() || !preflightDxfWrite()
        || ((sourceHandle != 0u && sourceHandle != DRW::NoHandle)
            && !bindDxfWriteSourceObjectHandle(sourceHandle, emittedHandle))
        || !record.commit())
        return failDxfWrite();
    state.commit();
    return true;
}

bool dxfRW::writeDbColor(DRW_DbColor *ent, const char *recordName) {
    if (!preflightTableEntry(ent))
        return false;
    if (recordName == nullptr || *recordName == '\0')
        return failDxfWrite();
    const bool writeColorIndex = ent->rgb < 0 || ent->hasDxfColorIndex();
    // AcDbColor's CMC index is an ACI value: 0 is BYBLOCK, 1..255 are
    // indexed colors, and 256 is BYLAYER. Keep DXF input tolerant, but do
    // not publish values outside that documented domain.
    if (writeColorIndex && ent->colorIndex > 256u)
        return failDxfWrite();
    const std::uint32_t sourceHandle = ent->handle;
    std::uint32_t emittedHandle = sourceHandle == 0u
        ? 0u : remapObjectHandle(sourceHandle);
    if (!drw_detail::validDxfObjectHandle(sourceHandle, emittedHandle))
        return failDxfWrite();
    RecordStateScope state(*this, ent);
    if (!reserveDxfObjectRecordHandle(sourceHandle, emittedHandle))
        return false;
    DxfWriterRecordScope record(*writer);
    writer->writeString(0, recordName);
    writer->writeString(5, toHexStr(emittedHandle));
    if (!writeTableEntryAppData(*ent))
        return false;
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    writer->writeString(100, "AcDbColor");
    if (writeColorIndex)
        writer->writeInt16(62, static_cast<int>(ent->colorIndex));
    if (ent->rgb >= 0)
        writer->writeInt32(420, ent->rgb);
    if (!ent->bookName.empty() || !ent->name.empty()) {
        const UTF8STRING value = ent->bookName.empty()
            ? ent->name
            : ent->bookName + "$" + ent->name;
        writer->writeUtf8String(430, value);
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return commitDxfObjectRecord(record, state, sourceHandle, emittedHandle);
}
