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
#include "libdxfrw_detail.h"
#include "intern/dxfwriter.h"
#include "intern/dwgsafety.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace {
bool writeAssocActionPrefix(dxfWriter& writer, const DRW_AssociativeObject& object,
                            const std::string& network) {
    return writer.writeString(100, "AcDbAssocAction")
        && writer.writeInt32(90, static_cast<int>(object.m_classVersion))
        && writer.writeInt32(90, object.m_geometryStatus)
        && writer.writeString(330, network)
        && writer.writeString(360, "0")
        && writer.writeInt32(90, object.m_actionIndex)
        && writer.writeInt32(90, object.m_maxDependencyIndex)
        && writer.writeInt32(90, 0);
}
} // namespace

namespace {
bool canWriteDxfDimensionAssociation(
    const DRW_DimensionAssociation& association){
    if ((association.m_associativityFlags & ~0x0Fu) != 0
        || association.m_osnapRefs.size() > 4
        || association.m_hasUnrepresentableDetail)
        return false;

    std::size_t activeSlots = 0;
    for (std::uint32_t flag = 1; flag <= 8; flag <<= 1) {
        if ((association.m_associativityFlags & flag) != 0)
            ++activeSlots;
    }
    return activeSlots == association.m_osnapRefs.size()
        && std::all_of(association.m_osnapRefs.begin(),
                       association.m_osnapRefs.end(),
                       [](const DRW_DimensionAssociationOsnapRef& ref) {
                           const bool pointMaskValid =
                               ref.m_dxfPointComponentMask == 0
                               || ref.m_dxfPointComponentMask == 0x07u;
                           const bool pointStateValid =
                               pointMaskValid
                               && (ref.m_dxfPointComponentMask != 0x07u
                                   || ref.m_hasOsnapPoint)
                               && (!ref.m_hasOsnapPoint
                                   || (std::isfinite(ref.m_osnapPoint.x)
                                       && std::isfinite(ref.m_osnapPoint.y)
                                       && std::isfinite(ref.m_osnapPoint.z)));
                           const bool subentTypeValid =
                               !ref.m_hasSubentType
                               || (ref.m_subentType
                                       >= std::numeric_limits<std::int16_t>::min()
                                   && ref.m_subentType
                                       <= std::numeric_limits<std::int16_t>::max());
                           const bool lastPointRefValid =
                               !ref.m_hasLastPointRef
                               || ref.m_lastPointRef == 0
                               || ref.m_lastPointRef == 1;
                           const bool intersectionType =
                               ref.m_objectOsnapType == 6u
                               || ref.m_objectOsnapType == 11u;
                           const bool intersectionStateValid =
                               intersectionType
                                   ? ref.m_hasIntersectionObjectHandle
                                       && ref.m_intersectionObjectHandle != 0
                                       && ref.m_objectHandle != 0
                                       && (!ref.m_hasIntersectionSubentType
                                           || (ref.m_intersectionSubentType
                                                   >= std::numeric_limits<std::int16_t>::min()
                                               && ref.m_intersectionSubentType
                                                   <= std::numeric_limits<std::int16_t>::max()))
                                   : !ref.m_hasIntersectionObjectHandle
                                       && !ref.m_hasIntersectionSubentType
                                       && !ref.m_hasIntersectionGsMarker;
                           const bool xrefStringStateValid =
                               (ref.m_hasXrefObjectHandleString
                                   || ref.m_xrefObjectHandleString.empty())
                               && (ref.m_hasIntersectionXrefObjectHandleString
                                   || ref.m_intersectionXrefObjectHandleString.empty());
                           const bool objectHandlesStateValid =
                               ref.m_objectHandles.size()
                                   <= dwgSafety::MaxOwnedObjectCount
                               && (ref.m_objectHandles.empty()
                                   || (ref.m_objectHandles.front()
                                           == ref.m_objectHandle
                                       && std::all_of(
                                           ref.m_objectHandles.begin(),
                                           ref.m_objectHandles.end(),
                                           [](std::uint32_t handle) {
                                               return handle != 0
                                                   && handle != DRW::NoHandle;
                                           })));
                           return ref.m_className == "AcDbOsnapPointRef"
                               && ref.m_objectOsnapType <= 13u
                               && objectHandlesStateValid
                               && pointStateValid
                               && subentTypeValid
                               && lastPointRefValid
                               && intersectionStateValid
                               && xrefStringStateValid
                               && (!ref.m_hasNearParameter
                                   || std::isfinite(ref.m_nearParameter));
                       });
}
}

bool dxfRW::writeDimensionAssociation(DRW_DimensionAssociation *ent) {
    if (!preflightTableEntry(ent)
        || ent == nullptr || writer == nullptr
        || !canWriteDxfDimensionAssociation(*ent)) {
        m_writeError = true;
        return false;
    }

    RecordStateScope state(*this, ent);

    const std::uint32_t sourceHandle = ent->handle;
    const std::uint32_t emittedHandle = sourceHandle == 0
        ? 0 : remapObjectHandle(sourceHandle);
    const std::uint32_t sourceOwner =
        static_cast<std::uint32_t>(ent->parentHandle);
    const std::uint32_t emittedOwner = sourceOwner == 0
        ? 0 : remapObjectHandle(sourceOwner);
    const auto resolveAssociationReference = [this](std::uint32_t source) {
        return m_referenceResolver
            ? resolveReference(source) : remapObjectHandle(source);
    };
    const bool hasEntityWriteGraph =
        !m_writingContext.sourceHandleToMintedMap.empty();
    const auto hasUniqueWrittenEntityOutput = [this](std::uint32_t output) {
        if (output == 0 || output == DRW::NoHandle)
            return false;
        std::size_t matches = 0;
        for (const auto& binding :
             m_writingContext.sourceHandleToMintedMap) {
            if (binding.second != output
                || m_writingContext.writtenSourceEntityHandles.count(
                       binding.first) != 1
                || m_writingContext.ambiguousSourceHandles.count(
                       binding.first) != 0)
                continue;
            if (++matches > 1)
                return false;
        }
        return matches == 1;
    };
    const auto associationReferenceIsClosed =
        [this, hasEntityWriteGraph, &hasUniqueWrittenEntityOutput](
            std::uint32_t source, std::uint32_t output) {
            if (source == 0 || !hasEntityWriteGraph)
                return true;
            if (m_referenceResolver)
                return hasUniqueWrittenEntityOutput(output);
            if (m_writingContext.ambiguousSourceHandles.count(source) != 0
                || m_writingContext.writtenSourceEntityHandles.count(source)
                    != 1)
                return false;
            const auto binding =
                m_writingContext.sourceHandleToMintedMap.find(source);
            return binding !=
                       m_writingContext.sourceHandleToMintedMap.end()
                && binding->second == output
                && remapObjectHandle(source) == output
                && hasUniqueWrittenEntityOutput(output);
        };
    std::uint32_t emittedDimension = 0;
    std::vector<std::vector<std::uint32_t>> sourceOsnapHandles;
    std::vector<std::vector<std::uint32_t>> emittedOsnapHandles;
    std::array<std::uint32_t, 4> emittedIntersectionHandles {{0, 0, 0, 0}};
    try {
        sourceOsnapHandles.resize(ent->m_osnapRefs.size());
        emittedOsnapHandles.resize(ent->m_osnapRefs.size());
        if (ent->m_dimensionHandle != 0)
            emittedDimension = resolveAssociationReference(
                ent->m_dimensionHandle);
        for (std::size_t i = 0; i < ent->m_osnapRefs.size(); ++i) {
            const DRW_DimensionAssociationOsnapRef& ref =
                ent->m_osnapRefs[i];
            if (ref.m_objectHandles.empty()) {
                if (ref.m_objectHandle != 0)
                    sourceOsnapHandles[i].push_back(ref.m_objectHandle);
            } else {
                sourceOsnapHandles[i] = ref.m_objectHandles;
            }
            for (std::uint32_t source : sourceOsnapHandles[i]) {
                const std::uint32_t emitted =
                    resolveAssociationReference(source);
                emittedOsnapHandles[i].push_back(emitted);
            }
            if (ref.m_hasIntersectionObjectHandle
                && ref.m_intersectionObjectHandle != 0)
                emittedIntersectionHandles[i] = resolveAssociationReference(
                    ref.m_intersectionObjectHandle);
        }
    } catch (...) {
        return failDxfWrite();
    }
    if ((sourceHandle != 0 && emittedHandle == 0)
        || (sourceOwner != 0 && emittedOwner == 0)
        || (ent->m_dimensionHandle != 0
            && (emittedDimension == 0
                || !associationReferenceIsClosed(
                    ent->m_dimensionHandle, emittedDimension))))
        return failDxfWrite();
    for (std::size_t i = 0; i < ent->m_osnapRefs.size(); ++i) {
        const DRW_DimensionAssociationOsnapRef& ref = ent->m_osnapRefs[i];
        for (std::size_t j = 0; j < sourceOsnapHandles[i].size(); ++j) {
            if (emittedOsnapHandles[i][j] == 0
                || !associationReferenceIsClosed(
                    sourceOsnapHandles[i][j], emittedOsnapHandles[i][j]))
                return failDxfWrite();
        }
        if (ref.m_hasIntersectionObjectHandle
            && (emittedIntersectionHandles[i] == 0
                || !associationReferenceIsClosed(
                    ref.m_intersectionObjectHandle,
                    emittedIntersectionHandles[i])))
            return failDxfWrite();
    }

    DxfWriterRecordScope record(*writer);

    auto writeString = [this](int code, const std::string& value) {
        return writer->writeString(code, value);
    };
    auto writeUtf8String = [this](int code, const UTF8STRING& value) {
        return writer->writeUtf8String(code, value);
    };
    bool written = writeString(0, "DIMASSOC")
        && writeString(5, toHexStr(emittedHandle));
    if (version > DRW::AC1014) {
        written = written && writeString(
            330, sourceOwner != 0
                ? toHexStr(emittedOwner)
                : "C");
    }
    if (!written || !writeTableEntryAppData(*ent))
        return failDxfWrite();
    written = written && writeString(100, "AcDbDimAssoc");
    if (ent->m_dimensionHandle != 0)
        written = written && writeString(330, toHexStr(emittedDimension));
    written = written
        && writer->writeInt32(90, static_cast<int>(ent->m_associativityFlags))
        && writer->writeInt16(70, ent->m_isTransSpace ? 1 : 0)
        && writer->writeInt16(71, static_cast<int>(ent->m_rotatedDimensionType));
    for (std::size_t i = 0; i < ent->m_osnapRefs.size(); ++i) {
        const DRW_DimensionAssociationOsnapRef &ref = ent->m_osnapRefs[i];
        written = written && writeUtf8String(1, ref.m_className)
            && writer->writeInt16(72, static_cast<int>(ref.m_objectOsnapType));
        for (std::uint32_t objectHandle : emittedOsnapHandles[i])
            written = written
                && writeString(331, toHexStr(objectHandle));
        if (ref.m_hasSubentType)
            written = written && writer->writeInt16(
                73, static_cast<int>(ref.m_subentType));
        if (ref.m_hasGsMarker)
            written = written && writer->writeInt32(91, ref.m_gsMarker);
        if (ref.m_hasXrefObjectHandleString)
            written = written && writeString(301, ref.m_xrefObjectHandleString);
        if (ref.m_hasNearParameter)
            written = written && writer->writeDouble(40, ref.m_nearParameter);
        if (ref.m_hasOsnapPoint) {
            written = written && writer->writeDouble(10, ref.m_osnapPoint.x)
                && writer->writeDouble(20, ref.m_osnapPoint.y)
                && writer->writeDouble(30, ref.m_osnapPoint.z);
        }
        if (ref.m_hasIntersectionObjectHandle)
            written = written && writeString(
                332, toHexStr(emittedIntersectionHandles[i]));
        if (ref.m_hasIntersectionSubentType)
            written = written && writer->writeInt16(
                74, static_cast<int>(ref.m_intersectionSubentType));
        if (ref.m_hasIntersectionGsMarker)
            written = written && writer->writeInt32(
                92, ref.m_intersectionGsMarker);
        if (ref.m_hasIntersectionXrefObjectHandleString)
            written = written && writeString(
                302, ref.m_intersectionXrefObjectHandleString);
        if (ref.m_hasLastPointRef)
            written = written && writer->writeInt16(
                75, static_cast<int>(ref.m_lastPointRef));
    }
    if (!written || (!ent->extData.empty() && !writeExtData(ent->extData))) {
        return failDxfWrite();
    }
    if (!preflightDxfWrite()
        || (sourceHandle != 0u
            && !bindDxfWriteSourceObjectHandle(sourceHandle, emittedHandle))
        || !record.commit())
        return failDxfWrite();
    state.commit();
    return true;
}

bool dxfRW::writeAssociativeDependency(DRW_AssociativeObject *ent) {
    if (!preflightTableEntry(ent) || ent == nullptr || writer == nullptr
        || version != DRW::AC1024 || !ent->m_dependencyFieldsParsed
        || !ent->m_dependencyWireComplete
        || ent->handle == 0 || ent->handle == DRW::NoHandle
        || ent->m_classVersion > 3u
        || (ent->m_writeDependencyHandle != 0u
            && ent->m_dependencyNodeHandle != 0u
            && ent->m_writeDependencyHandle != ent->m_dependencyNodeHandle)
        || (!ent->m_dependencyNamePresent
            && !ent->m_dependencyName.empty()))
        return failDxfWrite();

    const char* recordName = nullptr;
    const bool geomDependency = dxfKeywordEquals(
        ent->m_recordName, "ACDBASSOCGEOMDEPENDENCY");
    const bool edgeSubentity = geomDependency
        && ent->m_geomPersistentSubentityClassName
            == "AcDbAssocEdgePersSubentId";
    const bool singleEdgeSubentity = geomDependency
        && ent->m_geomPersistentSubentityClassName
            == "AcDbAssocSingleEdgePersSubentId";
    const bool valueDependency = dxfKeywordEquals(
        ent->m_recordName, "ACDBASSOCVALUEDEPENDENCY");
    if (dxfKeywordEquals(ent->m_recordName, "ACDBASSOCDEPENDENCY"))
        recordName = "ACDBASSOCDEPENDENCY";
    else if (dxfKeywordEquals(ent->m_recordName,
                              "ACDBASSOCVALUEDEPENDENCY"))
        recordName = "ACDBASSOCVALUEDEPENDENCY";
    else if (geomDependency
             && ent->m_geomDependencyFieldsParsed
             && ent->m_geomClassVersion == 0
             && ((singleEdgeSubentity
                  && !ent->m_geomPersistentSubentityFieldsParsed
                  && ent->m_geomPersistentSubentityClassVersion == 0
                  && ent->m_geomPersistentSubentityIndex1 == 0
                  && ent->m_geomPersistentSubentityIndex2 == 0)
                 || (edgeSubentity
                     && ent->m_geomPersistentSubentityFieldsParsed
                     && ent->m_geomPersistentSubentityClassVersion >= 0
                     && ent->m_geomPersistentSubentityClassVersion
                         <= std::numeric_limits<std::uint16_t>::max())))
        recordName = "ACDBASSOCGEOMDEPENDENCY";
    else
        return failDxfWrite();

    if (valueDependency
        && (!ent->m_valueDependencyFieldsParsed
            || ent->m_valueDependencyClassVersion != 0
            || (ent->m_valueDependencyValueCode == 40
                ? ent->m_valueDependencyValueKind
                    != DRW_AssociativeObject::EvalVariantKind::Real
                    || !std::isfinite(
                        ent->m_valueDependencyValueReal)
                : ent->m_valueDependencyValueCode == 90
                    ? ent->m_valueDependencyValueKind
                        != DRW_AssociativeObject::EvalVariantKind::Int32
                    : true)))
        return failDxfWrite();

    const std::uint32_t sourceHandle = ent->handle;
    const std::uint32_t emittedHandle = remapObjectHandle(sourceHandle);
    const std::uint32_t sourceOwner =
        static_cast<std::uint32_t>(ent->parentHandle);
    const std::uint32_t sourceNodeHandle =
        ent->m_dependencyNodeHandle != 0u
            ? ent->m_dependencyNodeHandle
            : ent->m_writeDependencyHandle;
    if (emittedHandle == 0u || emittedHandle == DRW::NoHandle
        || isDxfFixedOutputHandle(emittedHandle)
        || (sourceOwner != 0u
            && (remapObjectHandle(sourceOwner) == 0u
                || remapObjectHandle(sourceOwner) == DRW::NoHandle)))
        return failDxfWrite();

    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    if (!reserveHandle(emittedHandle)
        || !bindDxfWriteSourceObjectHandle(sourceHandle, emittedHandle))
        return failDxfWrite();

    const auto remapReference = [this](std::uint32_t source,
                                       std::uint32_t& emitted) {
        emitted = source == 0u
            ? 0u
            : (m_referenceResolver ? resolveReference(source)
                                   : remapObjectHandle(source));
        return source == 0u
            || (emitted != 0u && emitted != DRW::NoHandle);
    };
    std::uint32_t emittedDependencyHandle = 0u;
    std::uint32_t emittedReadDependencyHandle = 0u;
    std::uint32_t emittedNodeHandle = 0u;
    std::uint32_t emittedDependencyBodyHandle = 0u;
    try {
        if (!remapReference(ent->m_dependencyHandle,
                            emittedDependencyHandle)
            || !remapReference(ent->m_readDependencyHandle,
                               emittedReadDependencyHandle)
            || !remapReference(sourceNodeHandle, emittedNodeHandle)
            || !remapReference(ent->m_dependencyBodyHandle,
                               emittedDependencyBodyHandle))
            return failDxfWrite();
    } catch (...) {
        return failDxfWrite();
    }

    if (!writer->writeString(0, recordName)
        || !writer->writeString(5, toHexStr(emittedHandle)))
        return failDxfWrite();
    writeObjectOwner(sourceOwner);
    if (writer->hasWriteError() || !writeTableEntryAppData(*ent)
        || !writer->writeString(100, "AcDbAssocDependency")
        || !writer->writeInt32(90, static_cast<int>(ent->m_classVersion))
        || !writer->writeInt32(90, ent->m_status)
        || !writer->writeBool(290, ent->m_dependencyIsRead)
        || !writer->writeBool(290, ent->m_dependencyIsWrite)
        || !writer->writeBool(290, ent->m_dependencyIsAttachedToObject)
        || !writer->writeBool(
               290, ent->m_dependencyIsDelegatingToOwningAction)
        || !writer->writeInt32(90, ent->m_dependencyOrder)
        || !writer->writeString(330,
                                toHexStr(emittedDependencyHandle))
        || !writer->writeBool(290, ent->m_dependencyNamePresent))
        return failDxfWrite();
    if (ent->m_dependencyNamePresent
        && !writer->writeUtf8String(1, ent->m_dependencyName))
        return failDxfWrite();
    if (!writer->writeString(330, toHexStr(emittedReadDependencyHandle))
        || !writer->writeString(330, toHexStr(emittedNodeHandle))
        || !writer->writeString(360,
                                toHexStr(emittedDependencyBodyHandle))
        || !writer->writeInt32(90, ent->m_dependencyBodyId))
        return failDxfWrite();
    if (valueDependency
        && (!writer->writeString(100, "AcDbAssocValueDependency")
            || !writer->writeInt32(
                90, ent->m_valueDependencyClassVersion)
            || !writer->writeUtf8String(1, ent->m_valueDependencyName)
            || (ent->m_valueDependencyValueCode == 40
                ? !writer->writeDouble(
                    40, ent->m_valueDependencyValueReal)
                : !writer->writeInt32(
                    90, ent->m_valueDependencyValueInt32))))
        return failDxfWrite();
    if (geomDependency) {
        const bool wroteSubentityPrefix =
            writer->writeString(100, "AcDbAssocGeomDependency")
            && writer->writeInt32(90, ent->m_geomClassVersion)
            && writer->writeBool(290, ent->m_geomEnabled)
            && writer->writeString(100, "AcDbAssocPersSubentId")
            && writer->writeUtf8String(
                1, ent->m_geomPersistentSubentityClassName);
        const bool wroteSubentityTail = edgeSubentity
            ? wroteSubentityPrefix
                && writer->writeInt32(
                    90, ent->m_geomPersistentSubentityClassVersion)
                && writer->writeInt32(
                    90, ent->m_geomPersistentSubentityIndex1)
                && writer->writeInt32(
                    90, ent->m_geomPersistentSubentityIndex2)
            : wroteSubentityPrefix;
        if (!wroteSubentityTail
            || !writer->writeBool(
                290, ent->m_geomDependentOnCompoundObject))
            return failDxfWrite();
    }
    if ((!ent->extData.empty() && !writeExtData(ent->extData))
        || !preflightDxfWrite() || !record.commit())
        return failDxfWrite();

    state.commit();
    return true;
}

bool dxfRW::writeAssociativeDependencyBody(DRW_AssociativeObject *ent) {
    const bool recordNameMatches = ent != nullptr
        && (dxfKeywordEquals(ent->m_recordName,
                             "ACDBASSOCDIMDEPENDENCYBODY")
            || dxfKeywordEquals(ent->m_recordName,
                                "ASSOCDIMDEPENDENCYBODY"));
    if (!preflightTableEntry(ent) || ent == nullptr || writer == nullptr
        || version != DRW::AC1024 || !recordNameMatches
        || !ent->m_dimensionDependencyBodyParsed
        || ent->m_dependencyBodyVersion != 1u
        || ent->m_dimBaseVersion != 1u || ent->m_classVersion != 1u
        || ent->name.size() > DRW::kMaxDxfBinaryPayloadBytes
        || ent->handle == 0u || ent->handle == DRW::NoHandle
        || static_cast<std::uint32_t>(ent->parentHandle) == DRW::NoHandle
        || ent->m_prefixStatuses.size() != 1u) {
        return failDxfWrite();
    }

    const DRW_AssociativePrefixStatus& bodyStatus =
        ent->m_prefixStatuses.front();
    if (bodyStatus.m_kind
            != DRW_AssociativePrefixStatus::Kind::AcDbAssocDependencyBody
        || bodyStatus.m_status
            != DRW_AssociativePrefixStatus::ParseStatus::Complete
        || bodyStatus.m_bitSize == 0u
        || bodyStatus.m_classVersion != 1u
        || bodyStatus.m_decodedHandleCount != 0u
        || bodyStatus.m_decodedValueCount != 4u
        || bodyStatus.m_decodedCountValue != 0) {
        return failDxfWrite();
    }

    const std::uint32_t sourceHandle = ent->handle;
    const std::uint32_t emittedHandle = remapObjectHandle(sourceHandle);
    const std::uint32_t sourceOwner =
        static_cast<std::uint32_t>(ent->parentHandle);
    if (emittedHandle == 0u || emittedHandle == DRW::NoHandle
        || isDxfFixedOutputHandle(emittedHandle)
        || (sourceOwner != 0u
            && (remapObjectHandle(sourceOwner) == 0u
                || remapObjectHandle(sourceOwner) == DRW::NoHandle)))
        return failDxfWrite();

    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    if (!reserveHandle(emittedHandle)
        || !bindDxfWriteSourceObjectHandle(sourceHandle, emittedHandle))
        return failDxfWrite();

    if (!writer->writeString(0, "ASSOCDIMDEPENDENCYBODY")
        || !writer->writeString(5, toHexStr(emittedHandle)))
        return failDxfWrite();
    writeObjectOwner(sourceOwner);
    if (writer->hasWriteError() || !writeTableEntryAppData(*ent)
        || !writer->writeString(100, "AcDbAssocDependencyBody")
        || !writer->writeInt32(
            90, static_cast<int>(ent->m_dependencyBodyVersion))
        || !writer->writeString(
            100, "AcDbImpAssocDimDependencyBodyBase")
        || !writer->writeInt32(90, static_cast<int>(ent->m_dimBaseVersion))
        || !writer->writeUtf8String(1, ent->name)
        || !writer->writeString(100, "AcDbAssocDimDependencyBody")
        || !writer->writeInt32(90, static_cast<int>(ent->m_classVersion))
        || (!ent->extData.empty() && !writeExtData(ent->extData))
        || !preflightDxfWrite() || !record.commit())
        return failDxfWrite();

    state.commit();
    return true;
}

bool dxfRW::writeAssociativeNetwork(DRW_AssociativeObject *ent) {
    constexpr std::size_t kMaxAssociativeReferences = 100000u;
    const auto failAt = [this](const char* stage) {
        DRW_DBG("dxfRW::writeAssociativeNetwork failure: ");
        DRW_DBG(stage);
        DRW_DBG("\n");
        return failDxfWrite();
    };
    if (!preflightTableEntry(ent) || ent == nullptr || writer == nullptr)
        return failAt("table-entry preflight");
    if (version != DRW::AC1024)
        return failAt("target version");
    if (!dxfKeywordEquals(ent->m_recordName, "ACDBASSOCNETWORK"))
        return failAt("record type");
    if (!ent->m_networkFieldsParsed || ent->m_classVersion != 1u
        || ent->m_networkVersion != 0)
        return failAt("network/action header");
    if (ent->m_actionBodyHandle != 0u || ent->m_maxDependencyIndex != 0
        || !ent->m_dependencies.empty()
        || !ent->m_ownedParams.empty()
        || !ent->m_ownedActions.empty()
        || ent->m_valueParamCount != 0u || ent->m_valueParamsParsed
        || ent->m_actionParamPrefixParsed
        || ent->m_singleDependencyActionParamParsed
        || ent->m_compoundActionParamParsed)
        return failAt("unsupported action state");
    if (ent->m_actions.size() > kMaxAssociativeReferences
        || ent->reactorHandles.size() > kMaxAssociativeReferences
        || !ent->appData.empty() || ent->xDictHandle != 0u
        || ent->m_prefixStatuses.size() != 2u)
        return failAt("network record profile");

    const DRW_AssociativePrefixStatus& actionStatus =
        ent->m_prefixStatuses[0];
    const DRW_AssociativePrefixStatus& networkStatus =
        ent->m_prefixStatuses[1];
    if (actionStatus.m_kind
            != DRW_AssociativePrefixStatus::Kind::AcDbAssocAction
        || actionStatus.m_status
            != DRW_AssociativePrefixStatus::ParseStatus::Complete
        || actionStatus.m_classVersion != 1u
        || actionStatus.m_decodedHandleCount != 2u
        || actionStatus.m_decodedValueCount != 0u
        || actionStatus.m_decodedCountValue != 0
        || networkStatus.m_kind
            != DRW_AssociativePrefixStatus::Kind::AcDbAssocNetwork
        || networkStatus.m_status
            != DRW_AssociativePrefixStatus::ParseStatus::Complete
        || networkStatus.m_classVersion != 1u
        || networkStatus.m_decodedHandleCount != ent->m_actions.size()
        || networkStatus.m_decodedValueCount != 0u
        || networkStatus.m_decodedCountValue
            != static_cast<std::int32_t>(ent->m_actions.size()))
        return failAt("prefix statuses");

    const std::uint32_t sourceHandle = ent->handle;
    const std::uint32_t sourceOwner =
        static_cast<std::uint32_t>(ent->parentHandle);
    if (sourceHandle == 0u || sourceHandle == DRW::NoHandle
        || sourceOwner == DRW::NoHandle)
        return failAt("source identity");

    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    try {
        const std::uint32_t emittedHandle = remapObjectHandle(sourceHandle);
        const std::uint32_t emittedOwner = sourceOwner == 0u
            ? 0u : remapObjectHandle(sourceOwner);
        if (emittedHandle == 0u || emittedHandle == DRW::NoHandle
            || isDxfFixedOutputHandle(emittedHandle)
            || (sourceOwner != 0u
                && (emittedOwner == 0u
                    || emittedOwner == DRW::NoHandle))
            || !reserveHandle(emittedHandle)
            || !bindDxfWriteSourceObjectHandle(sourceHandle,
                                                emittedHandle))
            return failAt("planned identity binding");

        const auto remapReference = [this](std::uint32_t source,
                                           std::uint32_t& emitted) {
            emitted = source == 0u
                ? 0u : (m_referenceResolver ? resolveReference(source)
                                            : remapObjectHandle(source));
            return source == 0u
                || (emitted != 0u && emitted != DRW::NoHandle);
        };
        std::uint32_t emittedOwningNetwork = 0u;
        if (!remapReference(ent->m_owningNetworkHandle,
                            emittedOwningNetwork))
            return failAt("owning-network reference");

        std::vector<std::uint32_t> emittedReactors;
        emittedReactors.reserve(ent->reactorHandles.size());
        for (const std::uint32_t reactor : ent->reactorHandles) {
            std::uint32_t emittedReactor = 0u;
            if (!remapReference(reactor, emittedReactor)
                || emittedReactor == 0u)
                return failAt("reactor reference");
            emittedReactors.push_back(emittedReactor);
        }

        std::vector<std::uint32_t> emittedActions;
        emittedActions.reserve(ent->m_actions.size());
        for (const DRW_AssociativeHandleRef& action : ent->m_actions) {
            std::uint32_t emittedAction = 0u;
            if (!remapReference(action.m_handle, emittedAction))
                return failAt("action reference");
            emittedActions.push_back(emittedAction);
        }

        if (!writer->writeString(0, "ACDBASSOCNETWORK")
            || !writer->writeString(5, toHexStr(emittedHandle)))
            return failAt("record header");
        if (!emittedReactors.empty()) {
            if (!writer->writeString(102, "{ACAD_REACTORS"))
                return failAt("reactor group open");
            for (const std::uint32_t reactor : emittedReactors) {
                if (!writer->writeString(330, toHexStr(reactor)))
                    return failAt("reactor handle");
            }
            if (!writer->writeString(102, "}"))
                return failAt("reactor group close");
        }
        if (!writer->writeString(330, sourceOwner == 0u
                    ? "C" : toHexStr(emittedOwner))
            || !writeAssocActionPrefix(*writer, *ent, toHexStr(emittedOwningNetwork))
            || !writer->writeString(100, "AcDbAssocNetwork")
            || !writer->writeInt32(90, ent->m_networkVersion)
            || !writer->writeInt32(90, ent->m_networkActionIndex)
            || !writer->writeInt32(90,
                                   static_cast<int>(emittedActions.size())))
            return failAt("action and network body");
        for (std::size_t i = 0; i < emittedActions.size(); ++i) {
            const int code = ent->m_actions[i].m_isOwned ? 360 : 330;
            if (!writer->writeString(code, toHexStr(emittedActions[i])))
                return failAt("network action handle");
        }
        if (!writer->writeInt32(90, 0)
            || (!ent->extData.empty() && !writeExtData(ent->extData))
            || !preflightDxfWrite() || !record.commit())
            return failAt("body completion");
    } catch (...) {
        return failAt("exception");
    }

    state.commit();
    return true;
}

bool dxfRW::writeAssociativeVariable(DRW_AssociativeObject *ent) {
    constexpr std::size_t kMaxAssociativeReferences = 100000u;
    const auto validString = [](const UTF8STRING& value) {
        return value.size() <= DRW::kMaxDxfBinaryPayloadBytes;
    };
    if (!preflightTableEntry(ent) || ent == nullptr || writer == nullptr
        || version != DRW::AC1024
        || !dxfKeywordEquals(ent->m_recordName, "ACDBASSOCVARIABLE")
        || !ent->m_associativeVariableFieldsParsed
        || !ent->m_associativeVariableWireComplete
        || !ent->m_variableOwnedDependenciesParsed
        || ent->m_variableOwnedDependencies.size() > 1u
        || ent->m_variableSuffixMarkerPresent
            != !ent->m_variableOwnedDependencies.empty()
        || (ent->m_variableSuffixMarkerPresent
            && ent->m_variableSuffixMarker != 0)
        || !ent->m_variableValueParsed
        || ent->m_variableClassVersion != 2
        || ent->m_classVersion != 1u
        || ent->m_owningNetworkHandle == 0u
        || ent->m_maxDependencyIndex < 0
        || static_cast<std::size_t>(ent->m_maxDependencyIndex)
            > kMaxAssociativeReferences
        || ent->m_actionBodyHandle != 0u
        || !ent->m_dependencies.empty()
        || !ent->m_ownedParams.empty()
        || ent->m_valueParamCount != 0u || ent->m_valueParamsParsed
        || ent->m_actionParamPrefixParsed
        || ent->m_singleDependencyActionParamParsed
        || ent->m_compoundActionParamParsed
        || !ent->appData.empty() || ent->xDictHandle != 0u
        || ent->reactorHandles.size() > kMaxAssociativeReferences
        || !validString(ent->m_variableName)
        || !validString(ent->m_variableExpression)
        || !validString(ent->m_variableEvaluator)
        || !validString(ent->m_variableDescription)
        || !validString(ent->m_variableT78)
        || ent->handle == 0u || ent->handle == DRW::NoHandle
        || static_cast<std::uint32_t>(ent->parentHandle) == DRW::NoHandle
        || ent->m_prefixStatuses.size() != 2u) {
        return failDxfWrite();
    }

    const DRW_AssociativePrefixStatus& actionStatus =
        ent->m_prefixStatuses[0];
    const DRW_AssociativePrefixStatus& variableStatus =
        ent->m_prefixStatuses[1];
    const std::size_t ownedDependencyCount =
        ent->m_variableOwnedDependencies.size();
    const bool ownedDependencyRefsValid = std::all_of(
        ent->m_variableOwnedDependencies.begin(),
        ent->m_variableOwnedDependencies.end(),
        [ent](const DRW_AssociativeHandleRef& reference) {
            return reference.m_isOwned && reference.m_handle != 0u
                && reference.m_handle != DRW::NoHandle
                && reference.m_handle != ent->handle;
        });
    if (actionStatus.m_kind
            != DRW_AssociativePrefixStatus::Kind::AcDbAssocAction
        || actionStatus.m_status
            != DRW_AssociativePrefixStatus::ParseStatus::Complete
        || actionStatus.m_classVersion != 1u
        || actionStatus.m_decodedHandleCount != 2u
        || actionStatus.m_decodedValueCount != 0u
        || actionStatus.m_decodedCountValue != 0
        || variableStatus.m_kind
            != DRW_AssociativePrefixStatus::Kind::AcDbAssocVariable
        || variableStatus.m_status
            != DRW_AssociativePrefixStatus::ParseStatus::Complete
        || variableStatus.m_classVersion != 2u
        || variableStatus.m_decodedHandleCount != ownedDependencyCount
        || variableStatus.m_decodedValueCount != 10u
        || variableStatus.m_decodedCountValue
            != static_cast<std::int32_t>(ownedDependencyCount)
        || !ownedDependencyRefsValid
        || (ent->m_variableValueCode == 40
            && (ent->m_variableValueKind
                    != DRW_AssociativeObject::EvalVariantKind::Real
                || !std::isfinite(ent->m_variableValueReal)))
        || (ent->m_variableValueCode == 90
            && ent->m_variableValueKind
                != DRW_AssociativeObject::EvalVariantKind::Int32)
        || (ent->m_variableValueCode != 40
            && ent->m_variableValueCode != 90)) {
        return failDxfWrite();
    }

    const std::uint32_t sourceHandle = ent->handle;
    const std::uint32_t sourceOwner =
        static_cast<std::uint32_t>(ent->parentHandle);
    const std::uint32_t emittedHandle = remapObjectHandle(sourceHandle);
    const auto remapReference = [this](std::uint32_t source,
                                       std::uint32_t& emitted) {
        emitted = source == 0u
            ? 0u : (m_referenceResolver ? resolveReference(source)
                                        : remapObjectHandle(source));
        return source == 0u
            || (emitted != 0u && emitted != DRW::NoHandle);
    };
    std::uint32_t emittedOwner = 0u;
    std::uint32_t emittedNetwork = 0u;
    std::vector<std::uint32_t> emittedReactors;
    try {
        if (sourceOwner != 0u
            && !remapReference(sourceOwner, emittedOwner))
            return failDxfWrite();
        if (!remapReference(ent->m_owningNetworkHandle, emittedNetwork)
            || emittedNetwork == 0u)
            return failDxfWrite();
        emittedReactors.reserve(ent->reactorHandles.size());
        for (const std::uint32_t reactor : ent->reactorHandles) {
            std::uint32_t emittedReactor = 0u;
            if (!remapReference(reactor, emittedReactor)
                || emittedReactor == 0u)
                return failDxfWrite();
            emittedReactors.push_back(emittedReactor);
        }
    } catch (...) {
        return failDxfWrite();
    }
    if (emittedHandle == 0u || emittedHandle == DRW::NoHandle
        || isDxfFixedOutputHandle(emittedHandle)
        || (sourceOwner != 0u
            && (emittedOwner == 0u || emittedOwner == DRW::NoHandle)))
        return failDxfWrite();

    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    if (!reserveHandle(emittedHandle)
        || !bindDxfWriteSourceObjectHandle(sourceHandle, emittedHandle)) {
        return failDxfWrite();
    }

    if (!writer->writeString(0, "ACDBASSOCVARIABLE")
        || !writer->writeString(5, toHexStr(emittedHandle))) {
        return failDxfWrite();
    }
    if (!emittedReactors.empty()) {
        if (!writer->writeString(102, "{ACAD_REACTORS"))
            return failDxfWrite();
        for (const std::uint32_t reactor : emittedReactors) {
            if (!writer->writeString(330, toHexStr(reactor)))
                return failDxfWrite();
        }
        if (!writer->writeString(102, "}"))
            return failDxfWrite();
    }
    if (!writer->writeString(330,
                             sourceOwner == 0u ? "C" : toHexStr(emittedOwner))) {
        return failDxfWrite();
    }
    if (writer->hasWriteError() || !writeTableEntryAppData(*ent, false))
        return failDxfWrite();
    if (!writeAssocActionPrefix(*writer, *ent, toHexStr(emittedNetwork)))
        return failDxfWrite();
    if (!writer->writeString(100, "AcDbAssocVariable")
        || !writer->writeInt32(90, ent->m_variableClassVersion)
        || !writer->writeUtf8String(1, ent->m_variableName)
        || !writer->writeUtf8String(1, ent->m_variableExpression)
        || !writer->writeUtf8String(1, ent->m_variableEvaluator)
        || !writer->writeUtf8String(1, ent->m_variableDescription)
        || !writer->writeInt16(70, ent->m_variableValueCode)) {
        return failDxfWrite();
    }
    if ((ent->m_variableValueCode == 40
            && !writer->writeDouble(40, ent->m_variableValueReal))
        || (ent->m_variableValueCode == 90
            && !writer->writeInt32(90, ent->m_variableValueInt32))
        || !writer->writeBool(290, ent->m_variableHasT78)
        || !writer->writeUtf8String(1, ent->m_variableT78)
        || !writer->writeBool(290, ent->m_variableB290)
        || (!ent->extData.empty() && !writeExtData(ent->extData))
        || !preflightDxfWrite() || !record.commit()) {
        return failDxfWrite();
    }

    state.commit();
    return true;
}
