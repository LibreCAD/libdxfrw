/******************************************************************************
**  libDXFrw - Library to read/write DXF files (ascii & binary)              **
**                                                                           **
**  Copyright (C) 2026 LibreCAD (librecad.org)                                **
**  Copyright (C) 2026 Dongxu Li (github.com/dxli)                            **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/

#include "dwgwriter15_preamble.h"
#include "../objects/drw_objects_detail.h"
#line 53

using drw_detail::blockInsertReferenceKey;
using drw_detail::canonicalHandleTailMatches;
using drw_detail::emitRecordPreamble;
using drw_detail::isReplayableCustomRawEntity;
using drw_detail::isReplayableFixedModelerBodyRawEntity;
using drw_detail::makeHardOwner;
using drw_detail::makeSoftPointer;
using drw_detail::rawBlockOwnerHandle;
namespace reservedHandle = drw_detail::reservedHandle;

namespace {

bool isCompoundEntityChild(const DRW_Entity& entity) {
    return dynamic_cast<const DRW_Attrib*>(&entity) != nullptr
        || dynamic_cast<const DRW_SeqEnd*>(&entity) != nullptr
        || dynamic_cast<const DRW_Vertex*>(&entity) != nullptr;
}

// The same mapping validates both a plan's type and its concrete callback.
bool isLegacyBasicEntity(DRW::ETYPE type, const DRW_Entity* entity = nullptr) {
    switch (type) {
    case DRW::E3DFACE: return entity == nullptr || typeid(*entity) == typeid(DRW_3Dface);
    case DRW::ARC: return entity == nullptr || typeid(*entity) == typeid(DRW_Arc);
    case DRW::CIRCLE: return entity == nullptr || typeid(*entity) == typeid(DRW_Circle);
    case DRW::ELLIPSE: return entity == nullptr || typeid(*entity) == typeid(DRW_Ellipse);
    case DRW::LINE: return entity == nullptr || typeid(*entity) == typeid(DRW_Line);
    case DRW::POINT: return entity == nullptr || typeid(*entity) == typeid(DRW_Point);
    case DRW::RAY: return entity == nullptr || typeid(*entity) == typeid(DRW_Ray);
    case DRW::SOLID: return entity == nullptr || typeid(*entity) == typeid(DRW_Solid);
    case DRW::XLINE: return entity == nullptr || typeid(*entity) == typeid(DRW_Xline);
    default: return false;
    }
}

std::uint16_t underlayDefinitionClassNum(
    const DRW_UnderlayDefinition& definition) {
    switch (definition.kind) {
    case DRW_UnderlayDefinition::DGN:
        return DRW_UnderlayDefinition::kDwgClassNumDgn;
    case DRW_UnderlayDefinition::DWF:
        return DRW_UnderlayDefinition::kDwgClassNumDwf;
    case DRW_UnderlayDefinition::PDF:
        return DRW_UnderlayDefinition::kDwgClassNumPdf;
    default:
        return 0;
    }
}

} // namespace

bool dwgWriter15::isLegacyBasicEntityType(DRW::ETYPE type) noexcept {
    return isLegacyBasicEntity(type);
}

// GEODATA (AcDbGeoData, custom class 506) - class registration required.
// Standard preamble + DRW_GeoData::encodeDwg sandwich. Encoder writes its own
// common-handle prefix into hb (the preamble does not) plus several
// variable-text fields into sb.
bool dwgWriter15::emitGeoDataObject(
    std::uint32_t handle, const DRW_GeoData& geoData,
    const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
    const std::vector<DRW_Entity::PendingHandleRef>& layerRefs) {
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbGeoData", "GEODATA",
                             DRW_GeoData::kDwgClassNum),
            handle, m_objectStrings, m_objectHandles, sb, hb,
            geoData.reactorCount(), geoData.extensionDictionaryFlag(),
            geoData.hasDataStorageBinaryData(), &geoData.extData, &appIdRefs,
            &layerRefs, fileCodePageId())) {
        return false;
    }
    if (!geoData.encodeDwg(m_version, &body, sb, hb))
        return false;

    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writeGeoData(const DRW_GeoData& geoData) {
    // PR 13f — broaden gate from AC1021+ to AC1015+.  Encoder is
    // version-clean (only the standard sb/hb = version > AC1018 split-
    // buffer routing).  Parser mirrors the same shape.
    if (m_version < DRW::AC1015
        || geoData.reactorHandles.size() > dwgSafety::MaxReactorCount
        || geoData.extensionDictionaryFlag() > 1)
        return false;
    if (geoData.m_version >= 2
        && (geoData.m_coordinatesType < 0 || geoData.m_coordinatesType > 3))
        return false;
    if ((geoData.m_version == 1
            && geoData.m_scaleEstimationMethod != 1)
        || ((geoData.m_version == 2 || geoData.m_version == 3)
            && (geoData.m_scaleEstimationMethod < 1
                || geoData.m_scaleEstimationMethod > 4)))
        return false;
    if ((geoData.m_version == 2 || geoData.m_version == 3)
        && (geoData.m_horizontalUnits < 0 || geoData.m_horizontalUnits > 24
            || geoData.m_verticalUnits < 0 || geoData.m_verticalUnits > 24))
        return false;

    return writeTypedObject(geoData, DRW::AC1015,
                            &dwgWriter::registerGeoDataObjectClass,
                            &dwgWriter15::emitGeoDataObject);
}

// SPATIAL_FILTER (AcDbSpatialFilter, custom class 507) — class registration
// required.  Standard preamble + DRW_SpatialFilter::encodeDwg sandwich.
// Encoder writes its own common-handle prefix into hb; body fields are
// pure numeric (no strings), so strBuf is unused.
bool dwgWriter15::emitSpatialFilterObject(std::uint32_t handle,
                                          const DRW_SpatialFilter& filter,
                                          const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
                                          const std::vector<DRW_Entity::PendingHandleRef>& layerRefs) {
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbSpatialFilter", "SPATIAL_FILTER",
                             DRW_SpatialFilter::kDwgClassNum),
            handle, m_objectStrings, m_objectHandles, sb, hb,
            filter.reactorCount(), filter.extensionDictionaryFlag(),
            filter.hasDataStorageBinaryData(), &filter.extData, &appIdRefs,
            &layerRefs, fileCodePageId())) {
        return false;
    }
    DRW_UNUSED(sb);
    if (!filter.encodeDwg(m_version, &body, nullptr, hb))
        return false;

    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writeSpatialFilter(const DRW_SpatialFilter& filter) {
    // PR 13f — broaden gate from AC1021+ to AC1015+.  Encoder is
    // version-clean (only the standard hb = version > AC1018 split-buffer
    // routing).  Parser mirrors the same shape.
    if (m_version < DRW::AC1015
        || filter.reactorHandles.size() > dwgSafety::MaxReactorCount
        || filter.extensionDictionaryFlag() > 1)
        return false;

    return writeTypedObject(filter, DRW::AC1015,
                            &dwgWriter::registerSpatialFilterObjectClass,
                            &dwgWriter15::emitSpatialFilterObject);
}

// SCALE (AcDbScale, custom class 508) — class registration required.  The
// SCALE encoder writes body fields only; the wrapper emits the common handle
// prefix (parentHandle + reactors + xdic) in the handle stream.  PR 8d.2a.
bool dwgWriter15::emitScaleObject(
    std::uint32_t handle, const DRW_Scale& scale,
    const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
    const std::vector<DRW_Entity::PendingHandleRef>& layerRefs) {
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbScale", "SCALE", DRW_Scale::kDwgClassNum),
            handle, m_objectStrings, m_objectHandles, sb, hb,
            scale.reactorCount(), scale.extensionDictionaryFlag(),
            scale.hasDataStorageBinaryData(), &scale.extData, &appIdRefs,
            &layerRefs, fileCodePageId())) {
        return false;
    }
    if (!scale.encodeDwg(m_version, &body, sb))
        return false;

    hb->putHandle(makeSoftPointer(static_cast<std::uint32_t>(scale.parentHandle)));
    for (std::int32_t i = 0; i < scale.reactorCount(); ++i) {
        const std::uint32_t reactor =
            static_cast<std::size_t>(i) < scale.reactorHandles.size()
                ? scale.reactorHandles[static_cast<std::size_t>(i)] : 0u;
        hb->putHandle(makeSoftPointer(reactor));
    }
    if (scale.extensionDictionaryFlag() != 1)
        hb->putHandle(makeHardOwner(scale.xDictHandle));
    finishObject();
    return !objectWriteFailed();
}

    // PR 13g — broaden gate from AC1021+ to AC1015+.  Encoder is
    // version-clean (body-only emit; common handle prefix written by
    // emitScaleObject itself).
bool dwgWriter15::writeScale(const DRW_Scale& scale) {
    return writeTypedObject(scale, DRW::AC1015,
                            &dwgWriter::registerScaleObjectClass,
                            &dwgWriter15::emitScaleObject);
}

// IDBUFFER (AcDbIdBuffer, custom class 509) — class registration required.
// Standard preamble + DRW_IDBuffer::encodeDwg sandwich.  Encoder owns its
// common-handle prefix + object-id handles in hb.  PR 8d.2a.
bool dwgWriter15::emitIDBufferObject(
    std::uint32_t handle, const DRW_IDBuffer& idBuffer,
    const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
    const std::vector<DRW_Entity::PendingHandleRef>& layerRefs) {
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbIdBuffer", "IDBUFFER",
                             DRW_IDBuffer::kDwgClassNum),
            handle, m_objectStrings, m_objectHandles, sb, hb,
            idBuffer.reactorCount(), idBuffer.extensionDictionaryFlag(),
            idBuffer.hasDataStorageBinaryData(), &idBuffer.extData,
            &appIdRefs, &layerRefs, fileCodePageId())) {
        return false;
    }
    DRW_UNUSED(sb);
    if (!idBuffer.encodeDwg(m_version, &body, nullptr, hb))
        return false;
    if (m_writingExactIdBuffer)
        body.putBit(0u); // ODA §20.1: absent strings immediately precede the handle stream.

    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writeIDBuffer(const DRW_IDBuffer& idBuffer) {
    const auto write = [this](const DRW_IDBuffer& value) {
        return writeTypedObject(value, DRW::AC1015,
                                &dwgWriter::registerIDBufferObjectClass,
                                &dwgWriter15::emitIDBufferObject);
    };
    // ODA §§20.1 and 20.4.79: the selected model-space graph has no
    // extension dictionary. Record that absence in the preamble rather
    // than emitting a null reference between the owner and member list.
    const bool exact = (m_version == DRW::AC1021 || m_version == DRW::AC1024
                        || m_version == DRW::AC1032)
        && idBuffer.parentHandle == DRW::DwgModelSpaceBlockRecordHandle
        && idBuffer.classVersion == 0 && idBuffer.extData.empty()
        && idBuffer.appData.empty() && idBuffer.reactorHandles.empty()
        && idBuffer.extensionDictionaryFlag() <= 1u && idBuffer.xDictHandle == 0u
        && !idBuffer.hasDataStorageBinaryData()
        && idBuffer.objIds.size() <= DRW_IDBuffer::kMaxObjectIds
        && std::all_of(idBuffer.objIds.begin(), idBuffer.objIds.end(),
            [](std::uint32_t handle) { return handle != 0u && handle != DRW::NoHandle; });
    if (!exact) return write(idBuffer);

    struct ExactIdBufferScope {
        bool& active;
        bool previous;
        ~ExactIdBufferScope() { active = previous; }
    } scope{m_writingExactIdBuffer, m_writingExactIdBuffer};
    m_writingExactIdBuffer = true;
    if (idBuffer.extensionDictionaryFlag() == 1u) return write(idBuffer);
    DRW_IDBuffer selected = idBuffer;
    selected.setDwgCommonObjectState(0, 1u, false);
    return write(selected);
}

// TABLEGEOMETRY (ODA 20.4.103) is available from R2007.
bool dwgWriter15::emitTableGeometryObject(
    std::uint32_t handle, const DRW_TableGeometry& geometry,
    const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
    const std::vector<DRW_Entity::PendingHandleRef>& layerRefs) {
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version, typedDwgClassNum("AcDbTableGeometry", "TABLEGEOMETRY", 530),
            handle, m_objectStrings, m_objectHandles, sb, hb,
            geometry.reactorCount(), geometry.extensionDictionaryFlag(),
            geometry.hasDataStorageBinaryData(), &geometry.extData,
            &appIdRefs, &layerRefs, fileCodePageId())
        || !geometry.encodeDwg(m_version, &body, sb, hb))
        return false;
    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writeTableGeometry(const DRW_TableGeometry& geometry) {
    return writeTypedObject(geometry, DRW::AC1021,
                            &dwgWriter::registerTableGeometryObjectClass,
                            &dwgWriter15::emitTableGeometryObject);
}

// LAYER_INDEX (AcDbLayerIndex, custom class 510) — class registration
// required.  Standard preamble + DRW_LayerIndex::encodeDwg sandwich.  Encoder
// writes entry names through sb (TV); per-entry handles + common prefix go
// to hb.  PR 8d.2a.
bool dwgWriter15::emitLayerIndexObject(
    std::uint32_t handle, const DRW_LayerIndex& layerIndex,
    const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
    const std::vector<DRW_Entity::PendingHandleRef>& layerRefs) {
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbLayerIndex", "LAYER_INDEX",
                             DRW_LayerIndex::kDwgClassNum),
            handle, m_objectStrings, m_objectHandles, sb, hb,
            layerIndex.reactorCount(), layerIndex.extensionDictionaryFlag(),
            layerIndex.hasDataStorageBinaryData(), &layerIndex.extData,
            &appIdRefs, &layerRefs, fileCodePageId())) {
        return false;
    }
    if (!layerIndex.encodeDwg(m_version, &body, sb, hb))
        return false;

    finishObject();
    return !objectWriteFailed();
}

    // PR 13g — broaden gate from AC1021+ to AC1015+.  Encoder is
    // version-clean (only the standard sb/hb = version > AC1018 split-
    // buffer routing).
bool dwgWriter15::writeLayerIndex(const DRW_LayerIndex& layerIndex) {
    return writeTypedObject(layerIndex, DRW::AC1015,
                            &dwgWriter::registerLayerIndexObjectClass,
                            &dwgWriter15::emitLayerIndexObject);
}

// SPATIAL_INDEX (AcDbSpatialIndex, custom class 511) — class registration
// required.  Standard preamble + DRW_SpatialIndex::encodeDwg sandwich.
// Encoder writes timestamps to the body and the common-handle prefix to hb
// (the latter only at R2007+; gated to AC1021+ anyway).  PR 8d.2a.
bool dwgWriter15::emitSpatialIndexObject(
    std::uint32_t handle, const DRW_SpatialIndex& spatialIndex,
    const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
    const std::vector<DRW_Entity::PendingHandleRef>& layerRefs) {
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbSpatialIndex", "SPATIAL_INDEX",
                             DRW_SpatialIndex::kDwgClassNum),
            handle, m_objectStrings, m_objectHandles, sb, hb,
            spatialIndex.reactorCount(), spatialIndex.extensionDictionaryFlag(),
            spatialIndex.hasDataStorageBinaryData(), &spatialIndex.extData,
            &appIdRefs, &layerRefs, fileCodePageId())) {
        return false;
    }
    DRW_UNUSED(sb);
    if (!spatialIndex.encodeDwg(m_version, &body, nullptr, hb))
        return false;

    finishObject();
    return !objectWriteFailed();
}

    // PR 13g — broaden gate from AC1021+ to AC1015+.  Encoder gates the
    // common handle prefix on `version > AC1018` (parser does the same),
    // so at AC1015/AC1018 the wrapper emits an opaque body and no handle
    // tail — matching the parser's expectation.
bool dwgWriter15::writeSpatialIndex(const DRW_SpatialIndex& spatialIndex) {
    return writeTypedObject(spatialIndex, DRW::AC1015,
                            &dwgWriter::registerSpatialIndexObjectClass,
                            &dwgWriter15::emitSpatialIndexObject);
}

// DICTIONARYVAR (AcDbDictionaryVar, custom class 512) — class registration
// required.  Standard preamble + DRW_DictionaryVar::encodeDwg sandwich.
// Encoder owns its common-handle prefix; the m_value string goes through
// sb at AC1018+.  PR 8d.2a.
bool dwgWriter15::emitDictionaryVarObject(
    std::uint32_t handle, const DRW_DictionaryVar& dictionaryVar,
    const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
    const std::vector<DRW_Entity::PendingHandleRef>& layerRefs) {
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbDictionaryVar", "DICTIONARYVAR",
                             DRW_DictionaryVar::kDwgClassNum),
            handle, m_objectStrings, m_objectHandles, sb, hb,
            dictionaryVar.reactorCount(),
            dictionaryVar.extensionDictionaryFlag(),
            dictionaryVar.hasDataStorageBinaryData(), &dictionaryVar.extData,
            &appIdRefs, &layerRefs, fileCodePageId())) {
        return false;
    }
    if (!drw_detail::encodeDictionaryVar(dictionaryVar, m_version, &body, sb, hb,
                                         m_version == DRW::AC1015))
        return false;

    finishObject();
    return !objectWriteFailed();
}

    // PR 13g — broaden gate from AC1021+ to AC1015+.  Encoder is
    // version-clean (only the standard sb/hb = version > AC1018 split-
    // buffer routing).
bool dwgWriter15::writeDictionaryVar(const DRW_DictionaryVar& dictionaryVar) {
    return writeTypedObject(dictionaryVar, DRW::AC1015,
                            &dwgWriter::registerDictionaryVarObjectClass,
                            &dwgWriter15::emitDictionaryVarObject);
}

// DICTIONARYWDFLT (AcDbDictionaryWithDefault, custom class 513) — class
// registration required.  The encoder delegates to
// DRW_Dictionary::encodeDwg for the body + per-entry handle list, then
// appends the single default-entry handle at the tail (mirroring its
// parser).  Standard preamble + encoder sandwich.  PR 8d.2b.
bool dwgWriter15::emitDictionaryWithDefaultObject(
    std::uint32_t handle, const DRW_DictionaryWithDefault& dictionary,
    const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
    const std::vector<DRW_Entity::PendingHandleRef>& layerRefs) {
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbDictionaryWithDefault",
                             "ACDBDICTIONARYWDFLT",
                             DRW_DictionaryWithDefault::kDwgClassNum),
            handle, m_objectStrings, m_objectHandles, sb, hb,
            dictionary.reactorCount(), dictionary.extensionDictionaryFlag(),
            dictionary.hasDataStorageBinaryData(), &dictionary.extData,
            &appIdRefs, &layerRefs, fileCodePageId())) {
        return false;
    }
    // ODA §§20.4.44–45. DICTIONARYWDFLT inherits both the extension
    // dictionary and item owner roles, including R2000 null slots.
    if (!dictionary.encodeDwgForWriter(m_version, &body, sb, hb, m_version == DRW::AC1015))
        return false;

    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writeDictionaryWithDefault(const DRW_DictionaryWithDefault& dictionary) {
    if (conflictsLegacyModelChainDictionary(dictionary)) { m_legacyModelChainConflict = true; return false; }
    if (conflictsDefaultDwgMaterialDictionary(dictionary, dictionary.m_defaultEntryHandle)) { m_defaultMaterialConflict = true; return false; }
    if (conflictsDefaultDwgPlotStyleDictionary(
            dictionary, dictionary.m_defaultEntryHandle, true))
        return false;
    // PR 13h — broaden gate from AC1021+ to AC1015+.  Encoder is
    // version-clean (delegates to DRW_Dictionary::encodeDwg, then
    // appends a single default-entry hard pointer at the tail).
    if (m_version < DRW::AC1015)
        return false;

    DRW_DictionaryWithDefault object = dictionary;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    object.handle = claimObjectHandle(object.handle);
    if (!registerDictionaryWithDefaultObjectClass(object.handle))
        return false;

    if (!emitDictionaryWithDefaultObject(object.handle, object, appIdRefs,
                                         layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    if (m_canonicalPlotTarget != 0u && object.m_defaultEntryHandle == m_canonicalPlotTarget) {
        const bool reactorProfile = m_version == DRW::AC1021
            || (m_version == DRW::AC1024 && m_writingDefaultPlotStyleGraph);
        const std::array<std::pair<std::uint8_t, std::uint64_t>, 3> expected{{
            {DRW::DwgSoftPointer, DRW::DwgNamedObjectsDictionaryHandle},
            {DRW::DwgSoftOwnership, m_canonicalPlotTarget},
            {DRW::DwgHardPointer, m_canonicalPlotTarget}}};
        const std::array<std::pair<std::uint8_t, std::uint64_t>, 4> expectedR2007{{
            expected[0], expected[0], expected[1], expected[2]}};
        const auto objectType = typedDwgClassNum(
            "AcDbDictionaryWithDefault", "ACDBDICTIONARYWDFLT",
            DRW_DictionaryWithDefault::kDwgClassNum);
        const bool rolesMatch = reactorProfile
            ? canonicalHandleTailMatches(m_lastDwgObjectFrame, m_version, object.handle,
                                         objectType, expectedR2007)
            : canonicalHandleTailMatches(m_lastDwgObjectFrame, m_version, object.handle,
                                         objectType, expected);
        const bool reactorsMatch = reactorProfile
            ? dictionary.reactorCount() == 1 && object.reactorCount() == 1
                && object.reactorHandles.size() == 1u
                && object.reactorHandles.front() == DRW::DwgNamedObjectsDictionaryHandle
            : dictionary.reactorCount() == 0 && object.reactorCount() == 0;
        if (m_canonicalPlotDictionarySeen
            || object.parentHandle != DRW::DwgNamedObjectsDictionaryHandle
            || object.m_entries.size() != 1u || object.m_entries.front().m_name != "Normal"
            || object.m_entries.front().m_handle != m_canonicalPlotTarget
            || object.cloning != 1 || object.hardOwner != 0 || !reactorsMatch
            || object.extensionDictionaryFlag() != 1u
            || object.xDictHandle != 0u || object.hasDataStorageBinaryData()
            || !object.appData.empty() || !object.extData.empty()
            || !object.pendingAppIdResolutions.empty() || !object.pendingLayerRefResolutions.empty()
            || !rolesMatch)
            return false;
        m_canonicalPlotDictionary = object.handle;
        m_canonicalPlotDictionarySeen = true;
    }
    return true;
}

// SORTENTSTABLE (AcDbSortentsTable, custom class 514) — class registration
// required.  Standard preamble + DRW_SortEntsTable::encodeDwg sandwich.
// Encoder inverts the usual "all handles in handle stream" convention: per-
// entry sort handles go inline in the body section BEFORE the common
// prefix; block-owner + entity handles follow in the handle stream.
// PR 8d.2b.
bool dwgWriter15::emitSortEntsTableObject(
    std::uint32_t handle, const DRW_SortEntsTable& sortEntsTable,
    const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
    const std::vector<DRW_Entity::PendingHandleRef>& layerRefs) {
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbSortentsTable", "SORTENTSTABLE",
                             DRW_SortEntsTable::kDwgClassNum),
            handle, m_objectStrings, m_objectHandles, sb, hb,
            sortEntsTable.reactorCount(),
            sortEntsTable.extensionDictionaryFlag(),
            sortEntsTable.hasDataStorageBinaryData(), &sortEntsTable.extData,
            &appIdRefs, &layerRefs, fileCodePageId())) {
        return false;
    }
    DRW_UNUSED(sb);
    if (!drw_detail::encodeSortEntsTable(sortEntsTable, m_version, &body, hb,
                                        m_version == DRW::AC1015))
        return false;

    finishObject();
    return !objectWriteFailed();
}

    // PR 13h — broaden gate from AC1021+ to AC1015+.  Encoder is
    // version-clean (inline sort handles in body, then standard hb =
    // version > AC1018 split-buffer routing for the common prefix +
    // block-owner + entity handles).
bool dwgWriter15::writeSortEntsTable(const DRW_SortEntsTable& sortEntsTable) {
    return writeTypedObject(sortEntsTable, DRW::AC1015,
                            &dwgWriter::registerSortEntsTableObjectClass,
                            &dwgWriter15::emitSortEntsTableObject);
}

// FIELDLIST (AcDbFieldList, custom class 515) — class registration
// required.  Standard preamble + DRW_FieldList::encodeDwg sandwich.
// Encoder owns common-handle prefix + per-field handle list in hb.  No
// strings.  PR 8d.2b.
bool dwgWriter15::emitFieldListObject(std::uint32_t handle,
                                      const DRW_FieldList& fieldList,
                                      const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
                                      const std::vector<DRW_Entity::PendingHandleRef>& layerRefs) {
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbFieldList", "FIELDLIST",
                             DRW_FieldList::kDwgClassNum),
            handle, m_objectStrings, m_objectHandles, sb, hb,
            fieldList.reactorCount(), fieldList.extensionDictionaryFlag(),
            fieldList.hasDataStorageBinaryData(), &fieldList.extData,
            &appIdRefs, &layerRefs, fileCodePageId())) {
        return false;
    }
    DRW_UNUSED(sb);
    if (!drw_detail::encodeFieldList(fieldList, m_version, &body, hb, m_version == DRW::AC1015))
        return false;

    finishObject();
    return !objectWriteFailed();
}

    // PR 13h — broaden gate from AC1021+ to AC1015+.  Encoder is
    // version-clean (no strings; only the standard hb = version > AC1018
    // split-buffer routing).
bool dwgWriter15::writeFieldList(const DRW_FieldList& fieldList) {
    return writeTypedObject(fieldList, DRW::AC1015,
                            &dwgWriter::registerFieldListObjectClass,
                            &dwgWriter15::emitFieldListObject);
}

// FIELD (AcDbField, custom class 516) — class registration required.
// Standard preamble + DRW_Field::encodeDwg sandwich.  Encoder writes
// evaluator/code/format/messages through sb (TV), CadValue + child values
// through buf+sb, and common-prefix + child handles + object handles
// inline through hb.  PR 8d.2b.
bool dwgWriter15::emitFieldObject(
    std::uint32_t handle, const DRW_Field& field,
    const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
    const std::vector<DRW_Entity::PendingHandleRef>& layerRefs) {
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbField", "FIELD", DRW_Field::kDwgClassNum),
            handle, m_objectStrings, m_objectHandles, sb, hb,
            field.reactorCount(), field.extensionDictionaryFlag(),
            field.hasDataStorageBinaryData(), &field.extData, &appIdRefs,
            &layerRefs, fileCodePageId())) {
        return false;
    }
    if (!drw_detail::encodeField(field, m_version, &body, sb, hb, m_version == DRW::AC1015))
        return false;

    finishObject();
    return !objectWriteFailed();
}

    // PR 13h — broaden gate from AC1021+ to AC1015+.  Encoder has a
    // `version < AC1021` branch for m_formatString, mirrored in the
    // parser, so the pre-R2007 path is exercised; nested CadValue /
    // child values go through writeCadValue/readCadValue (also
    // version-clean).
bool dwgWriter15::writeField(const DRW_Field& field) {
    return writeTypedObject(field, DRW::AC1015,
                            &dwgWriter::registerFieldObjectClass,
                            &dwgWriter15::emitFieldObject);
}

bool dwgWriter15::emitUnderlayDefinitionObject(
    std::uint32_t handle, const DRW_UnderlayDefinition& definition,
    const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
    const std::vector<DRW_Entity::PendingHandleRef>& layerRefs) {
    const std::uint16_t sourceClassNum = underlayDefinitionClassNum(definition);
    if (sourceClassNum == 0)
        return false;
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum(
                definition.kind == DRW_UnderlayDefinition::DGN
                    ? "AcDbDgnDefinition"
                    : definition.kind == DRW_UnderlayDefinition::DWF
                        ? "AcDbDwfDefinition"
                        : "AcDbPdfDefinition",
                definition.kind == DRW_UnderlayDefinition::DGN
                    ? "DGNDEFINITION"
                    : definition.kind == DRW_UnderlayDefinition::DWF
                        ? "DWFDEFINITION"
                        : "PDFDEFINITION",
                sourceClassNum),
            handle, m_objectStrings, m_objectHandles, sb, hb,
            definition.reactorCount(), definition.extensionDictionaryFlag(),
            definition.hasDataStorageBinaryData(), &definition.extData,
            &appIdRefs, &layerRefs, fileCodePageId())) {
        return false;
    }
    if (!definition.encodeDwg(m_version, &body, sb, hb))
        return false;

    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writeUnderlayDefinition(
    const DRW_UnderlayDefinition& definition) {
    if (m_version < DRW::AC1015
        || definition.reactorHandles.size() > dwgSafety::MaxReactorCount
        || definition.xDictFlag > 1
        || underlayDefinitionClassNum(definition) == 0)
        return false;

    DRW_UnderlayDefinition object = definition;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    object.handle = claimObjectHandle(object.handle);
    if (!registerUnderlayDefinitionObjectClass(object.kind, object.handle))
        return false;

    if (!emitUnderlayDefinitionObject(object.handle, object, appIdRefs,
                                      layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    return true;
}

bool dwgWriter15::writeSection(const DRW_Section& section) {
    if (m_version < DRW::AC1021 || section.hasDataStorageBinaryData())
        return false;

    DRW_Section object = section;
    if ((object.m_kind != DRW_Section::Manager
         && object.m_kind != DRW_Section::Settings)
        || !prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    object.handle = claimObjectHandle(object.handle);
    if (!registerSectionObjectClass(object.m_kind, object.handle))
        return false;
    dwgBufferW& body = beginObject(object.handle);
    dwgBufferW *sb = nullptr;
    dwgBufferW *hb = nullptr;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum(
                object.m_kind == DRW_Section::Manager
                    ? "AcDbSectionManager" : "AcDbSectionSettings",
                object.m_kind == DRW_Section::Manager
                    ? "SECTION_MANAGER" : "SECTION_SETTINGS",
                object.m_kind == DRW_Section::Manager
                    ? DRW_Section::kDwgClassNumManager
                    : DRW_Section::kDwgClassNumSettings),
            object.handle, m_objectStrings, m_objectHandles, sb, hb,
            object.reactorCount(), object.extensionDictionaryFlag(),
            object.hasDataStorageBinaryData(), &object.extData, &appIdRefs,
            &layerRefs, fileCodePageId())
        || !object.encodeDwg(m_version, &body, sb, hb)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writeBackground(const DRW_Background& background) {
    const int kind = static_cast<int>(background.m_kind);
    if (m_version < DRW::AC1015
        || kind < static_cast<int>(DRW_Background::Solid)
        || kind > static_cast<int>(DRW_Background::Skylight)
        || background.reactorHandles.size() > dwgSafety::MaxReactorCount
        || background.extensionDictionaryFlag() > 1
        || background.hasDataStorageBinaryData())
        return false;

    DRW_Background object = background;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    object.handle = claimObjectHandle(object.handle);
    if (!registerBackgroundObjectClass(object.m_kind, object.handle))
        return false;

    const char* className = "AcDbSolidBackground";
    const char* recordName = "SOLIDBACKGROUND";
    std::uint16_t fallbackClassNum = DRW_Background::kDwgClassNumSolid;
    switch (object.m_kind) {
    case DRW_Background::Gradient:
        className = "AcDbGradientBackground";
        recordName = "GRADIENTBACKGROUND";
        fallbackClassNum = DRW_Background::kDwgClassNumGradient;
        break;
    case DRW_Background::GroundPlane:
        className = "AcDbGroundPlaneBackground";
        recordName = "GROUNDPLANEBACKGROUND";
        fallbackClassNum = DRW_Background::kDwgClassNumGroundPlane;
        break;
    case DRW_Background::Image:
        className = "AcDbImageBackground";
        recordName = "IMAGEBACKGROUND";
        fallbackClassNum = DRW_Background::kDwgClassNumImage;
        break;
    case DRW_Background::Ibl:
        className = "AcDbIBLBackground";
        recordName = "IBLBACKGROUND";
        fallbackClassNum = DRW_Background::kDwgClassNumIbl;
        break;
    case DRW_Background::Skylight:
        className = "AcDbSkyBackground";
        recordName = "SKYLIGHTBACKGROUND";
        fallbackClassNum = DRW_Background::kDwgClassNumSkylight;
        break;
    case DRW_Background::Solid:
        break;
    }

    dwgBufferW& body = beginObject(object.handle);
    dwgBufferW *sb = nullptr;
    dwgBufferW *hb = nullptr;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum(className, recordName, fallbackClassNum),
            object.handle, m_objectStrings, m_objectHandles, sb, hb,
            object.reactorCount(), object.extensionDictionaryFlag(),
            object.hasDataStorageBinaryData(), &object.extData, &appIdRefs,
            &layerRefs, fileCodePageId())
        || !object.encodeDwg(m_version, &body, sb, hb)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writeSunStudy(const DRW_SunStudy& study) {
    if (m_version < DRW::AC1015 || study.hasDataStorageBinaryData()
        || !study.hasCompleteDxfArrays())
        return false;

    DRW_SunStudy object = study;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    object.handle = claimObjectHandle(object.handle);
    if (!registerSunStudyObjectClass(object.handle))
        return false;

    dwgBufferW& body = beginObject(object.handle);
    dwgBufferW *sb = nullptr;
    dwgBufferW *hb = nullptr;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbSunStudy", "SUNSTUDY",
                             DRW_SunStudy::kDwgClassNum),
            object.handle,
            m_objectStrings, m_objectHandles, sb, hb,
            object.reactorCount(), object.extensionDictionaryFlag(),
            object.hasDataStorageBinaryData(), &object.extData, &appIdRefs,
            &layerRefs, fileCodePageId())
        || !object.encodeDwg(m_version, &body, sb, hb)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writeMotionPath(const DRW_MotionPath& path) {
    if (m_version < DRW::AC1015
        || path.reactorHandles.size() > dwgSafety::MaxReactorCount
        || path.extensionDictionaryFlag() > 1
        || path.hasDataStorageBinaryData())
        return false;

    DRW_MotionPath object = path;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    object.handle = claimObjectHandle(object.handle);
    if (!registerMotionPathObjectClass(object.handle))
        return false;

    dwgBufferW& body = beginObject(object.handle);
    dwgBufferW *sb = nullptr;
    dwgBufferW *hb = nullptr;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbMotionPath", "MOTIONPATH",
                             DRW_MotionPath::kDwgClassNum),
            object.handle, m_objectStrings, m_objectHandles, sb, hb,
            object.reactorCount(), object.extensionDictionaryFlag(),
            object.hasDataStorageBinaryData(), &object.extData, &appIdRefs,
            &layerRefs, fileCodePageId())
        || !object.encodeDwg(m_version, &body, sb, hb)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writeCurvePath(const DRW_CurvePath& path) {
    if (m_version < DRW::AC1015
        || path.reactorHandles.size() > dwgSafety::MaxReactorCount
        || path.extensionDictionaryFlag() > 1
        || path.hasDataStorageBinaryData())
        return false;

    DRW_CurvePath object = path;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    object.handle = claimObjectHandle(object.handle);
    if (!registerCurvePathObjectClass(object.handle))
        return false;

    dwgBufferW& body = beginObject(object.handle);
    dwgBufferW *sb = nullptr;
    dwgBufferW *hb = nullptr;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbCurvePath", "CURVEPATH",
                             DRW_CurvePath::kDwgClassNum),
            object.handle, m_objectStrings, m_objectHandles, sb, hb,
            object.reactorCount(), object.extensionDictionaryFlag(),
            object.hasDataStorageBinaryData(), &object.extData, &appIdRefs,
            &layerRefs, fileCodePageId())
        || !object.encodeDwg(m_version, &body, sb, hb)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writePointPath(const DRW_PointPath& path) {
    if (m_version < DRW::AC1015
        || path.reactorHandles.size() > dwgSafety::MaxReactorCount
        || path.extensionDictionaryFlag() > 1
        || path.hasDataStorageBinaryData())
        return false;

    DRW_PointPath object = path;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    object.handle = claimObjectHandle(object.handle);
    if (!registerPointPathObjectClass(object.handle))
        return false;

    dwgBufferW& body = beginObject(object.handle);
    dwgBufferW *sb = nullptr;
    dwgBufferW *hb = nullptr;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbPointPath", "POINTPATH",
                             DRW_PointPath::kDwgClassNum),
            object.handle, m_objectStrings, m_objectHandles, sb, hb,
            object.reactorCount(), object.extensionDictionaryFlag(),
            object.hasDataStorageBinaryData(), &object.extData, &appIdRefs,
            &layerRefs, fileCodePageId())
        || !object.encodeDwg(m_version, &body, sb, hb)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writeObjectPtr(const DRW_ObjectPtr& objectPtr) {
    if (m_version < DRW::AC1015 || objectPtr.hasDataStorageBinaryData())
        return false;

    DRW_ObjectPtr object = objectPtr;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    object.handle = claimObjectHandle(object.handle);
    if (!registerObjectPtrObjectClass(object.handle))
        return false;

    dwgBufferW& body = beginObject(object.handle);
    dwgBufferW *sb = nullptr;
    dwgBufferW *hb = nullptr;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("CAseDLPNTableRecord", "OBJECT_PTR",
                             DRW_ObjectPtr::kDwgClassNum),
            object.handle, m_objectStrings, m_objectHandles, sb, hb,
            object.reactorCount(), object.extensionDictionaryFlag(),
            object.hasDataStorageBinaryData(), &object.extData, &appIdRefs,
            &layerRefs, fileCodePageId())
        || !object.encodeDwg(m_version, &body, sb, hb)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writePartialViewingIndex(
    const DRW_PartialViewingIndex& index) {
    if (m_version < DRW::AC1015 || index.hasDataStorageBinaryData())
        return false;

    DRW_PartialViewingIndex object = index;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    object.handle = claimObjectHandle(object.handle);
    if (!registerPartialViewingIndexObjectClass(object.handle))
        return false;

    dwgBufferW& body = beginObject(object.handle);
    dwgBufferW *sb = nullptr;
    dwgBufferW *hb = nullptr;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbPartialViewingIndex", "PARTIAL_VIEWING_INDEX",
                             DRW_PartialViewingIndex::kDwgClassNum),
            object.handle, m_objectStrings, m_objectHandles, sb, hb,
            object.reactorCount(), object.extensionDictionaryFlag(),
            object.hasDataStorageBinaryData(), &object.extData, &appIdRefs,
            &layerRefs, fileCodePageId())
        || !object.encodeDwg(m_version, &body, sb, hb)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writeRenderSettings(const DRW_RenderSettings& settings) {
    if (m_version < DRW::AC1015 || settings.hasDataStorageBinaryData())
        return false;

    DRW_RenderSettings object = settings;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    object.handle = claimObjectHandle(object.handle);
    if (!registerRenderSettingsObjectClass(object.m_kind, object.handle))
        return false;

    const char *className = nullptr;
    const char *recordName = nullptr;
    std::uint16_t fallbackClassNum = 0;
    switch (object.m_kind) {
    case DRW_RenderSettings::Settings:
        className = "AcDbRenderSettings";
        recordName = "RENDERSETTINGS";
        fallbackClassNum = DRW_RenderSettings::kDwgClassNumSettings;
        break;
    case DRW_RenderSettings::MentalRay:
        className = "AcDbMentalRayRenderSettings";
        recordName = "MENTALRAYRENDERSETTINGS";
        fallbackClassNum = DRW_RenderSettings::kDwgClassNumMentalRay;
        break;
    case DRW_RenderSettings::RapidRT:
        className = "AcDbRapidRTRenderSettings";
        recordName = "RAPIDRTRENDERSETTINGS";
        fallbackClassNum = DRW_RenderSettings::kDwgClassNumRapidRT;
        break;
    case DRW_RenderSettings::Entry:
        className = "AcDbRenderEntry";
        recordName = "RENDERENTRY";
        fallbackClassNum = DRW_RenderSettings::kDwgClassNumEntry;
        break;
    case DRW_RenderSettings::Environment:
        className = "AcDbRenderEnvironment";
        recordName = "RENDERENVIRONMENT";
        fallbackClassNum = DRW_RenderSettings::kDwgClassNumEnvironment;
        break;
    case DRW_RenderSettings::Global:
        className = "AcDbRenderGlobal";
        recordName = "RENDERGLOBAL";
        fallbackClassNum = DRW_RenderSettings::kDwgClassNumGlobal;
        break;
    default:
        return false;
    }

    dwgBufferW& body = beginObject(object.handle);
    dwgBufferW *sb = nullptr;
    dwgBufferW *hb = nullptr;
    // When the R2004+ missing flag is clear, RENDERENTRY still has the
    // hard-owner slot even when its target is null (ODA §20.1).
    const bool typedNullXdict = m_version == DRW::AC1015
        || object.m_kind == DRW_RenderSettings::Entry;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum(className, recordName, fallbackClassNum),
            object.handle, m_objectStrings, m_objectHandles, sb, hb,
            object.reactorCount(), object.extensionDictionaryFlag(),
            object.hasDataStorageBinaryData(), &object.extData, &appIdRefs,
            &layerRefs, fileCodePageId())
        || !drw_detail::encodeRenderSettings(object, m_version, &body, sb, hb,
                                            typedNullXdict)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writeVisualStyle(const DRW_VisualStyle& style) {
    if (m_version < DRW::AC1015 || style.hasDataStorageBinaryData())
        return false;

    DRW_VisualStyle object = style;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    object.handle = claimObjectHandle(object.handle);
    if (!registerVisualStyleObjectClass(object.handle))
        return false;

    dwgBufferW& body = beginObject(object.handle);
    dwgBufferW *sb = nullptr;
    dwgBufferW *hb = nullptr;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbVisualStyle", "VISUALSTYLE",
                             DRW_VisualStyle::kDwgClassNum),
            object.handle, m_objectStrings, m_objectHandles, sb, hb,
            object.reactorCount(), object.extensionDictionaryFlag(),
            object.hasDataStorageBinaryData(), &object.extData, &appIdRefs,
            &layerRefs, fileCodePageId())
        || !drw_detail::encodeVisualStyle(object, m_version, &body, sb, hb,
                                         m_version == DRW::AC1015)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    finishObject();
    return !objectWriteFailed();
}

// --- add*() methods: register user table records for deferred emission -----

std::uint32_t dwgWriter15::addLType(const DRW_LType& lt) {
    if (m_dwgTableRecordsComplete)
        return 0;
    std::string upper = toUpperCase(lt.name);
    if (upper.empty())
        return 0;
    const auto existing = m_writingCtx.ltypeMap.find(upper);
    if (existing != m_writingCtx.ltypeMap.end()) {
        if (existing->second == reservedHandle::LTYPE_BYBLOCK) {
            m_ltypeByBlock = lt;
            m_haveLtypeByBlock = true;
        } else if (existing->second == reservedHandle::LTYPE_BYLAYER) {
            m_ltypeByLayer = lt;
            m_haveLtypeByLayer = true;
        } else if (existing->second == reservedHandle::LTYPE_CONTINUOUS) {
            m_ltypeContinuous = lt;
            m_haveLtypeContinuous = true;
        }
        return existing->second;
    }
    std::uint32_t h = claimObjectHandle();
    m_writingCtx.ltypeMap[upper] = h;
    m_pendingLTypes.emplace_back(h, lt);
    return h;
}

bool dwgWriter15::freezeCanonicalLayerNameMode() noexcept {
    std::uint32_t flags = 0u;
    if (m_header == nullptr || !m_header->encodeDwgHeaderFlags(flags)) return false;
    m_canonicalLayerExtendedNames = (flags & 0x0800u) != 0u;
    m_canonicalLayerNameModeFrozen = true;
    return true;
}

bool dwgWriter15::canonicalLayerNameValid(const std::string& name) const noexcept {
    if (!m_canonicalLayerNameModeFrozen) return false;
    const std::size_t maximum = m_canonicalLayerExtendedNames ? 255u : 31u;
    if (name.empty() || name.size() > maximum || name.front() == ' '
        || name.back() == ' ') return false;
    for (const unsigned char c : name) {
        const bool alphanumeric = (c >= 'A' && c <= 'Z')
            || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
        if (c >= 'a' && c <= 'z'
            && std::toupper(c) != static_cast<int>(c - 'a' + 'A')) return false;
        if (alphanumeric || c == '_' || c == '-' || c == '$') continue;
        if (!m_canonicalLayerExtendedNames || c < 0x20u || c > 0x7eu
            || std::strchr("<>/\\\":;?*|=',`", c) != nullptr) return false;
    }
    return true;
}

bool dwgWriter15::canonicalLayerNameAvailable(const std::string& name) const {
    const std::string upper = toUpperCase(name);
    if (upper == "0") return !m_haveLayer0;
    return m_writingCtx.layerMap.find(upper) == m_writingCtx.layerMap.end();
}

bool dwgWriter15::bindCanonicalLayer(std::uint32_t layer, std::uint32_t plot) {
    if ((m_version != DRW::AC1021 && m_version != DRW::AC1024
         && m_version != DRW::AC1027) || m_dwgTableRecordsComplete
        || layer == 0u || layer == DRW::NoHandle || plot == 0u || plot == DRW::NoHandle
        || (m_canonicalPlotTarget != 0u && m_canonicalPlotTarget != plot)
        || m_canonicalLayerHandles.size() >= dwgSafety::MaxOwnedObjectCount)
        return false;
    const auto pos = std::lower_bound(m_canonicalLayerHandles.begin(),
                                      m_canonicalLayerHandles.end(), layer);
    if (pos != m_canonicalLayerHandles.end() && *pos == layer) return false;
    try {
        m_canonicalLayerHandles.insert(pos, layer);
        m_canonicalPlotTarget = plot;
        return true;
    } catch (...) { return false; }
}

std::uint32_t dwgWriter15::addLayer(const DRW_Layer& lay) {
    if (m_dwgTableRecordsComplete)
        return 0;
    std::string upper = toUpperCase(lay.name);
    if (upper == "0") {
        // "0" is the reserved layer at fixed handle 0x12; keep its real data
        // (plot flag, color, linetype, ...) so it is emitted faithfully rather
        // than as a default stub. Do not add it to m_pendingLayers (avoids a
        // duplicate record at a second handle).
        m_layer0 = lay;
        m_haveLayer0 = true;
        return DRW::DwgLayer0Handle;
    }
    if (upper.empty())
        return 0;
    if (const auto existing = m_writingCtx.layerMap.find(upper);
        existing != m_writingCtx.layerMap.end())
        return existing->second;
    std::uint32_t h = claimObjectHandle();
    m_writingCtx.layerMap[upper] = h;
    m_pendingLayers.emplace_back(h, lay);
    return h;
}

dwgWriter15::StyleTargetKind dwgWriter15::styleTargetKind(std::uint32_t handle) const noexcept {
    if (handle == DRW::DwgStandardTextStyleHandle)
        return (m_haveStandardStyle && (m_standardStyle.flags & 1) != 0)
            ? StyleTargetKind::Shape : StyleTargetKind::Text;
    // Pending STYLE records are appended using monotonic m_handles.next();
    // rollback restores a prior vector without reusing allocated handles.
    const auto it = std::lower_bound(m_pendingStyles.cbegin(), m_pendingStyles.cend(), handle,
        [](const auto& item, std::uint32_t value) { return item.first < value; });
    if (it == m_pendingStyles.cend() || it->first != handle)
        return StyleTargetKind::Unknown;
    return (it->second.flags & 1) != 0 ? StyleTargetKind::Shape : StyleTargetKind::Text;
}

bool dwgWriter15::targetsWrongStyleKind(const DRW_Entity& entity) const noexcept {
    const auto textTargetsShape = [this](const DRW_Text& text) {
        return styleTargetKind(text.styleH.ref) == StyleTargetKind::Shape;
    };
    if (const auto* text = dynamic_cast<const DRW_Text*>(&entity)) {
        // ARCALIGNEDTEXT serializes a name, not its inherited STYLE handle.
        if (dynamic_cast<const DRW_ArcAlignedText*>(text) == nullptr && textTargetsShape(*text))
            return true;
        const auto* attr = dynamic_cast<const DRW_Attrib*>(text);
        if (attr && m_version >= DRW::AC1032 && attr->m_attributeType > 1u
            && attr->mtext && textTargetsShape(*attr->mtext)) return true;
    }
    if (const auto* marker = dynamic_cast<const DRW_GeoPositionMarker*>(&entity)) {
        if (m_version >= DRW::AC1032 && marker->m_enableFrameText
            && marker->mtext && textTargetsShape(*marker->mtext)) return true;
    }
    const auto* shape = dynamic_cast<const DRW_Shape*>(&entity);
    return shape && styleTargetKind(shape->m_shapeFileHandle) == StyleTargetKind::Text;
}

std::uint32_t dwgWriter15::addTextstyle(const DRW_Textstyle& ts) {
    if (m_dwgTableRecordsComplete)
        return 0;
    std::string upper = toUpperCase(ts.name);
    if (upper.empty()) {
        // Shape-file STYLE records are addressed by handle and may share an
        // empty name. Keep each distinct; unnamed text styles remain invalid.
        if ((ts.flags & 1) == 0)
            return 0;
        const std::uint32_t handle = claimObjectHandle();
        m_pendingStyles.emplace_back(handle, ts);
        return handle;
    }
    const auto existing = m_writingCtx.styleMap.find(upper);
    if (existing != m_writingCtx.styleMap.end()) {
        const bool shapeStyle = (ts.flags & 1) != 0;
        if ((existing->second == DRW::DwgStandardTextStyleHandle && shapeStyle)
            || (styleTargetKind(existing->second) == StyleTargetKind::Shape) != shapeStyle)
            return 0;
        if (existing->second == DRW::DwgStandardTextStyleHandle) {
            m_standardStyle = ts;
            m_haveStandardStyle = true;
        }
        return existing->second;
    }
    std::uint32_t h = claimObjectHandle();
    m_writingCtx.styleMap[upper] = h;
    m_pendingStyles.emplace_back(h, ts);
    return h;
}

bool dwgWriter15::addUcs(DRW_UCS& ucs) {
    if (m_dwgTableRecordsComplete)
        return false;
    std::string upper = toUpperCase(ucs.name);
    if (upper.empty())
        return false;
    const auto existing = m_writingCtx.ucsMap.find(upper);
    if (existing != m_writingCtx.ucsMap.end()) {
        ucs.handle = existing->second;
        return true;
    }
    std::uint32_t h = claimObjectHandle();
    ucs.handle = h;
    m_writingCtx.ucsMap[upper] = h;
    m_pendingUcs.emplace_back(h, ucs);
    return true;
}

bool dwgWriter15::addView(DRW_View& view) {
    if (m_dwgTableRecordsComplete)
        return false;
    std::string upper = toUpperCase(view.name);
    if (upper.empty())
        return false;
    const auto existing = m_writingCtx.viewMap.find(upper);
    if (existing != m_writingCtx.viewMap.end()) {
        view.handle = existing->second;
        return true;
    }
    // Duplicate names are discarded above; check selected records before
    // changing the caller's handle or staging the base-type copy.
    if (!drwHasEncodableDwgViewTwist(view)) {
        markObjectWriteFailure();
        return false;
    }
    std::uint32_t h = claimObjectHandle();
    view.handle = h;
    m_writingCtx.viewMap[upper] = h;
    m_pendingViews.emplace_back(h, view);
    return true;
}

bool dwgWriter15::addVport(DRW_Vport& vp) {
    if (m_dwgTableRecordsComplete)
        return false;
    std::string upper = toUpperCase(vp.name);
    if (upper.empty())
        return false;

    const auto existing = m_writingCtx.vportMap.find(upper);
    // Non-active duplicates are ignored by the existing admission contract.
    // Validate only records that will actually be emitted, before changing the
    // caller's handle/owner; addVport stores a base copy even for subclasses.
    if ((existing == m_writingCtx.vportMap.end()
         || existing->second == DRW_Vport::kDwgActiveHandle)
        && !drwHasEncodableDwgVportAngles(vp)) {
        markObjectWriteFailure();
        return false;
    }
    // Every VPORT table record is owned by the fixed VPORT control object;
    // source-file ownership is not part of the output namespace.
    vp.parentHandle = DRW_Vport::kDwgControlHandle;
    if (existing != m_writingCtx.vportMap.end()) {
        vp.handle = existing->second;
        if (existing->second == DRW_Vport::kDwgActiveHandle) {
            m_activeVport = vp;
            m_haveActiveVport = true;
        }
        return true;
    }
    std::uint32_t h = claimObjectHandle();
    vp.handle = h;
    m_writingCtx.vportMap[upper] = h;
    m_pendingVports.emplace_back(h, vp);
    return true;
}

bool dwgWriter15::addViewportEntityHeader(
    DRW_ViewportEntityHeader& header) {
    if (m_version < DRW::AC1015 || m_dwgTableRecordsComplete
        || (m_version > DRW::AC1024
            && header.hasDataStorageBinaryData()))
        return false;

    if (header.reactorHandles.size() > dwgSafety::MaxReactorCount
        || header.extensionDictionaryFlag() > 1) {
        return false;
    }
    header.handle = claimObjectHandle(header.handle);

    if (!ensurePendingViewportEntityHeaderIndex())
        return false;
    if (m_pendingViewportEntityHeaderHandles.find(header.handle)
        != m_pendingViewportEntityHeaderHandles.end()) {
        return true;
    }

    const auto inserted =
        m_pendingViewportEntityHeaderHandles.insert(header.handle);
    try {
        m_pendingViewportEntityHeaders.emplace_back(header.handle,
                                                    header);
    } catch (...) {
        m_pendingViewportEntityHeaderHandles.erase(inserted.first);
        throw;
    }
    return true;
}

std::uint32_t dwgWriter15::addDimstyle(const DRW_Dimstyle& ds) {
    if (m_dwgTableRecordsComplete)
        return 0;
    std::string upper = toUpperCase(ds.name);
    if (upper.empty())
        return 0;
    if (const auto existing = m_writingCtx.dimstyleMap.find(upper);
        existing != m_writingCtx.dimstyleMap.end()) {
        if (existing->second == DRW::DwgStandardDimstyleHandle) {
            m_standardDimstyle = ds;
            m_haveStandardDimstyle = true;
        }
        return existing->second;
    }
    std::uint32_t h = claimObjectHandle();
    m_writingCtx.dimstyleMap[upper] = h;
    m_pendingDimstyles.emplace_back(h, ds);
    return h;
}

std::uint32_t dwgWriter15::addAppId(const DRW_AppId& ai) {
    if (m_dwgTableRecordsComplete)
        return 0;
    std::string upper = toUpperCase(ai.name);
    if (upper.empty())
        return 0;
    if (const auto existing = m_writingCtx.appidMap.find(upper);
        existing != m_writingCtx.appidMap.end())
        return existing->second;
    std::uint32_t h = claimObjectHandle();
    m_writingCtx.appidMap[upper] = h;
    m_pendingAppIds.emplace_back(h, ai);
    return h;
}

std::uint32_t dwgWriter15::findAppIdHandle(const std::string& name) const {
    if (name.empty())
        return 0;
    const auto appId = m_writingCtx.appidMap.find(toUpperCase(name));
    return appId == m_writingCtx.appidMap.end() ? 0u : appId->second;
}

bool dwgWriter15::collectPendingTableEedAppIds() {
    const auto collect = [this](const DRW_TableEntry& entry) {
        for (const DRW_Variant* value : entry.extData) {
            if (value == nullptr)
                return false;
            if (value->code() != 1001)
                continue;
            if (value->type() != DRW_Variant::STRING
                || value->content.s == nullptr || value->content.s->empty()) {
                return false;
            }
            DRW_AppId appId;
            appId.name = *value->content.s;
            if (addAppId(appId) == 0)
                return false;
        }
        return true;
    };
    const auto collectAll = [&collect](const auto& entries) {
        for (const auto& entry : entries) {
            if (!collect(entry.second))
                return false;
        }
        return true;
    };

    return (!m_haveLayer0 || collect(m_layer0))
        && (!m_haveLtypeByBlock || collect(m_ltypeByBlock))
        && (!m_haveLtypeByLayer || collect(m_ltypeByLayer))
        && (!m_haveLtypeContinuous || collect(m_ltypeContinuous))
        && (!m_haveStandardStyle || collect(m_standardStyle))
        && (!m_haveActiveVport || collect(m_activeVport))
        && (!m_haveStandardDimstyle || collect(m_standardDimstyle))
        && collectAll(m_pendingLTypes)
        && collectAll(m_pendingLayers)
        && collectAll(m_pendingStyles)
        && collectAll(m_pendingUcs)
        && collectAll(m_pendingViews)
        && collectAll(m_pendingVports)
        && collectAll(m_pendingViewportEntityHeaders)
        && collectAll(m_pendingDimstyles)
        && [&]() {
            const std::size_t appIdCount = m_pendingAppIds.size();
            for (std::size_t index = 0; index < appIdCount; ++index) {
                const DRW_AppId appId = m_pendingAppIds[index].second;
                if (!collect(appId))
                    return false;
            }
            return true;
        }();
}

bool dwgWriter15::prepareEntityEed(DRW_Entity& entity) {
    entity.dwgEedCodePage = fileCodePageId();
    return prepareDwgEedRefs(m_version, entity.extData, m_writingCtx,
                              entity.dwgEedAppIdWriteRefs,
                              entity.dwgEedLayerWriteRefs);
}

bool dwgWriter15::prepareTableEntryEed(
    const DRW_TableEntry& entry,
    std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
    std::vector<DRW_Entity::PendingHandleRef>& layerRefs) const {
    appIdRefs.clear();
    layerRefs.clear();
    if (!entry.pendingAppIdResolutions.empty()
        || !entry.pendingLayerRefResolutions.empty()
        || !hasOnlyRepresentedTableAppData(entry))
        return false;
    return prepareDwgEedRefs(m_version, entry.extData, m_writingCtx, appIdRefs,
                              layerRefs);
}

void dwgWriter15::prepareBlockOwnedEntity(DRW_Entity& entity) {
    if (auto* insert = dynamic_cast<DRW_Insert*>(&entity)) {
        if (insert->blockRecH.ref == 0 && !insert->name.empty()) {
            const auto block = m_userBlockHandles.find(toUpperCase(insert->name));
            if (block != m_userBlockHandles.end())
                insert->blockRecH.ref = block->second;
        }
    }
    if (entity.parentHandle == DRW::NoHandle) {
        if (m_activeUserBlockRecordHandle != 0)
            entity.parentHandle = m_activeUserBlockRecordHandle;
    } else if (m_activeUserBlockRecordHandle == 0
               && (entity.parentHandle == reservedHandle::BLOCK_MODEL_SPACE
                   || entity.parentHandle == reservedHandle::BLOCK_PAPER_SPACE)) {
        // Modelspace/paperspace entities are indexed by their BLOCK_RECORD,
        // but their common entity header uses ownerless entmode 2/1.
        entity.parentHandle = DRW::NoHandle;
    }
}

bool dwgWriter15::canRecordBlockOwnedEntity(const DRW_Entity& entity) const {
    if (entity.parentHandle == DRW::NoHandle)
        return true;

    const bool isCompoundChild = isCompoundEntityChild(entity);
    if (isCompoundChild && m_activeUserBlockRecordHandle != 0)
        return true;

    const PendingUserBlock* owner = findUserBlock(entity.parentHandle);
    if (owner == nullptr) {
        return isCompoundChild;
    }
    return m_activeUserBlockRecordHandle == 0
        || m_activeUserBlockRecordHandle == entity.parentHandle;
}

bool dwgWriter15::recordBlockOwnedEntity(const DRW_Entity& entity,
                                        std::uint32_t *ownerHandleOut) {
    if (m_blockOwnedEntityHandles.size()
        >= dwgSafety::MaxDwgReadObjectCount)
        return false;
    std::vector<std::uint32_t>* handles = nullptr;
    std::uint32_t ownerHandle = DRW::NoHandle;
    const bool isCompoundChild = isCompoundEntityChild(entity);
    if (isCompoundChild && m_activeUserBlockRecordHandle != 0) {
        PendingUserBlock* owner = findUserBlock(
            m_activeUserBlockRecordHandle);
        if (owner == nullptr)
            return false;
        handles = &owner->entityHandles;
        ownerHandle = owner->blockRecordHandle;
    } else if (entity.parentHandle == DRW::NoHandle
               || (isCompoundChild
                   && findUserBlock(entity.parentHandle) == nullptr)) {
        handles = entity.space == DRW::PaperSpace
            ? &m_paperSpaceEntityHandles : &m_modelSpaceEntityHandles;
        ownerHandle = entity.space == DRW::PaperSpace
            ? reservedHandle::BLOCK_PAPER_SPACE
            : reservedHandle::BLOCK_MODEL_SPACE;
    } else {
        PendingUserBlock* owner = findUserBlock(entity.parentHandle);
        if (owner == nullptr
            || (m_activeUserBlockRecordHandle != 0
                && m_activeUserBlockRecordHandle != entity.parentHandle))
            return false;
        handles = &owner->entityHandles;
        ownerHandle = owner->blockRecordHandle;
    }

    const auto inserted = m_blockOwnedEntityHandles.insert(
        std::make_pair(ownerHandle, entity.handle));
    if (!inserted.second)
        return false;
    try {
        handles->push_back(entity.handle);
    } catch (...) {
        m_blockOwnedEntityHandles.erase(inserted.first);
        throw;
    }
    if (ownerHandleOut != nullptr)
        *ownerHandleOut = ownerHandle;
    m_dwgGroupMemberTargetHandles.clear();
    m_dwgGroupMemberTargetIndexReady = false;
    return true;
}

bool dwgWriter15::recordBlockInsertReference(const DRW_Entity& entity) {
    if (m_version <= DRW::AC1014)
        return true;

    const auto* insert = dynamic_cast<const DRW_Insert*>(&entity);
    if (insert == nullptr)
        return true;
    if (insert->blockRecH.ref == DRW::NoHandle)
        return false;

    std::vector<std::uint32_t>* handles = nullptr;
    std::uint32_t ownerHandle = insert->blockRecH.ref;
    if (insert->blockRecH.ref == reservedHandle::BLOCK_MODEL_SPACE) {
        handles = &m_modelSpaceInsertHandles;
    } else if (insert->blockRecH.ref == reservedHandle::BLOCK_PAPER_SPACE) {
        handles = &m_paperSpaceInsertHandles;
    } else {
        PendingUserBlock* owner = findUserBlock(insert->blockRecH.ref);
        if (owner == nullptr)
            return false;
        handles = &owner->insertHandles;
    }

    if (handles->size() >= dwgSafety::MaxOwnedObjectCount
        || m_blockInsertReferenceHandles.size()
               >= dwgSafety::MaxDwgReadObjectCount)
        return false;
    const auto inserted = m_blockInsertReferenceHandles.insert(
        blockInsertReferenceKey(ownerHandle, entity.handle));
    if (!inserted.second)
        return false;
    try {
        handles->push_back(entity.handle);
    } catch (...) {
        m_blockInsertReferenceHandles.erase(inserted.first);
        throw;
    }
    return true;
}

bool dwgWriter15::canRecordRawBlockOwnedEntity(
    const DRW_UnsupportedObject& object) const {
    if (!isReplayableCustomRawEntity(object)
        && !isReplayableFixedModelerBodyRawEntity(object))
        return false;
    if (m_blockOwnedEntityHandles.size()
        >= dwgSafety::MaxDwgReadObjectCount)
        return false;
    if (object.m_blockOwnerHandle != DRW::NoHandle
        && object.m_parentHandle == DRW::NoHandle
        && object.m_blockOwnerHandle != reservedHandle::BLOCK_MODEL_SPACE
        && object.m_blockOwnerHandle != reservedHandle::BLOCK_PAPER_SPACE)
        return false;
    const std::uint32_t blockOwnerHandle = rawBlockOwnerHandle(object);
    if (blockOwnerHandle == reservedHandle::BLOCK_MODEL_SPACE
        || blockOwnerHandle == reservedHandle::BLOCK_PAPER_SPACE) {
        return m_blockOwnedEntityHandles.find(
            std::make_pair(blockOwnerHandle, object.m_handle))
            == m_blockOwnedEntityHandles.end();
    }
    if (blockOwnerHandle == DRW::NoHandle)
        return m_blockOwnedEntityHandles.find(std::make_pair(
            reservedHandle::BLOCK_MODEL_SPACE, object.m_handle))
            == m_blockOwnedEntityHandles.end();
    if (findUserBlock(blockOwnerHandle) == nullptr)
        return false;
    return m_blockOwnedEntityHandles.find(
        std::make_pair(blockOwnerHandle, object.m_handle))
        == m_blockOwnedEntityHandles.end();
}

bool dwgWriter15::recordRawBlockOwnedEntity(
    const DRW_UnsupportedObject& object) {
    if (!canRecordRawBlockOwnedEntity(object))
        return false;
    const std::uint32_t blockOwnerHandle = rawBlockOwnerHandle(object);
    if (blockOwnerHandle == reservedHandle::BLOCK_MODEL_SPACE
        || blockOwnerHandle == reservedHandle::BLOCK_PAPER_SPACE
        || blockOwnerHandle == DRW::NoHandle) {
        const std::uint32_t ownerHandle =
            blockOwnerHandle == reservedHandle::BLOCK_PAPER_SPACE
                ? reservedHandle::BLOCK_PAPER_SPACE
                : reservedHandle::BLOCK_MODEL_SPACE;
        auto& handles = blockOwnerHandle == reservedHandle::BLOCK_PAPER_SPACE
            ? m_paperSpaceEntityHandles : m_modelSpaceEntityHandles;
        const auto inserted = m_blockOwnedEntityHandles.insert(
            std::make_pair(ownerHandle, object.m_handle));
        if (!inserted.second)
            return false;
        try {
            handles.push_back(object.m_handle);
        } catch (...) {
            m_blockOwnedEntityHandles.erase(inserted.first);
            throw;
        }
        return true;
    }
    PendingUserBlock* owner = findUserBlock(blockOwnerHandle);
    if (owner == nullptr)
        return false;
    const auto inserted = m_blockOwnedEntityHandles.insert(
        std::make_pair(blockOwnerHandle, object.m_handle));
    if (!inserted.second)
        return false;
    try {
        owner->entityHandles.push_back(object.m_handle);
    } catch (...) {
        m_blockOwnedEntityHandles.erase(inserted.first);
        throw;
    }
    return true;
}

dwgWriter15::ScopedEntityDimensionStyle::~ScopedEntityDimensionStyle() {
    if (dimension != nullptr)
        dimension->dimStyleH = original;
}

bool dwgWriter15::resolveEntityDimensionStyle(
        DRW_Entity& entity, ScopedEntityDimensionStyle& restore) {
    auto* dimension = dynamic_cast<DRW_Dimension*>(&entity);
    if (dimension == nullptr)
        return true;
    const auto& handle = dimension->dimStyleH;
    if (handle.ref64 != 0u && handle.ref64 != handle.ref)
        return false;
    if (handle.ref != 0u) {
        // Preserve unresolved explicit handles used for drawing replay. An
        // emitted table record at that identity must actually be a DIMSTYLE.
        if (!m_dwgTableRecordsComplete
            || m_emittedDwgTableRecordHandles.count(handle.ref) == 0u
            || handle.ref == DRW::DwgStandardDimstyleHandle)
            return true;
        const auto record = std::lower_bound(m_pendingDimstyles.cbegin(),
            m_pendingDimstyles.cend(), handle.ref,
            [](const auto& row, std::uint32_t target) { return row.first < target; });
        return record != m_pendingDimstyles.cend() && record->first == handle.ref;
    }
    if (dimension->style.empty())
        return true;
    const auto named = m_writingCtx.dimstyleMap.find(toUpperCase(dimension->style));
    if (named == m_writingCtx.dimstyleMap.end())
        return true;
    if (m_dwgTableRecordsComplete
        && m_emittedDwgTableRecordHandles.count(named->second) != 1u)
        return false;
    restore.dimension = dimension;
    restore.original = handle;
    dimension->dimStyleH.ref = named->second;
    return true;
}

bool dwgWriter15::resolveEntityLayer(DRW_Entity &entity) {
    // A retained wide identity cannot be represented by the entity encoder.
    const std::uint32_t target = entity.layerH.ref;
    if (entity.layerH.ref64 != 0u && entity.layerH.ref64 != target)
        return false;
    if (target == 0u) {
        const auto row = m_writingCtx.layerMap.find(toUpperCase(entity.layer));
        entity.layerH.ref = row != m_writingCtx.layerMap.end()
            ? row->second : DRW::DwgLayer0Handle;
        return true;
    }
    if (!m_dwgTableRecordsComplete)
        return true;
    if (m_emittedDwgTableRecordHandles.count(target) != 1u)
        return false;
    if (target == DRW::DwgLayer0Handle)
        return true;
    // addLayer appends records in the allocator's handle order.
    const auto row = std::lower_bound(m_pendingLayers.cbegin(), m_pendingLayers.cend(), target,
        [](const auto& entry, std::uint32_t handle) { return entry.first < handle; });
    return row != m_pendingLayers.cend() && row->first == target;
}

dwgWriter15::ScopedEntityLinetype::ScopedEntityLinetype(DRW_Entity &value) noexcept
    : entity(value), handle(value.lTypeH), flags(value.ltFlags) {}

dwgWriter15::ScopedEntityLinetype::~ScopedEntityLinetype() {
    entity.lTypeH = handle;
    entity.ltFlags = flags;
}

bool dwgWriter15::resolveEntityLinetype(DRW_Entity &entity) {
    // The entity encoder emits a 32-bit hard-pointer handle. Refuse a
    // retained wide or inconsistent value rather than silently truncating it.
    if (entity.lTypeH.ref64 != 0u && entity.lTypeH.ref64 != entity.lTypeH.ref)
        return false;
    const auto lineTypeName = toUpperCase(entity.lineType);
    const bool special = lineTypeName.empty() || lineTypeName == "BYLAYER"
        || lineTypeName == "BYBLOCK" || lineTypeName == "CONTINUOUS";
    if (entity.lTypeH.ref == 0 && !special) {
        const auto it = m_writingCtx.ltypeMap.find(lineTypeName);
        if (it == m_writingCtx.ltypeMap.end() || it->second == 0u)
            return false;
        entity.lTypeH.ref = it->second;
    }
    // Flag 11 requires a non-null LTYPE reference.  A missing named record
    // or stale flag cannot be represented without inventing a line pattern.
    if (entity.ltFlags == 3u && entity.lTypeH.ref == 0u)
        return false;
    // A caller-supplied handle is explicit even when a parsed built-in flag
    // or display name is still present. Preserve that identity for replay.
    if (entity.lTypeH.ref != 0) {
        if (m_dwgTableRecordsComplete) {
            const std::uint32_t target = entity.lTypeH.ref;
            const bool builtin = target == DRW::DwgLtypeByBlockHandle
                || target == DRW::DwgLtypeByLayerHandle
                || target == DRW::DwgLtypeContinuousHandle;
            if (!builtin) {
                // addLType appends records in the allocator's handle order.
                const auto row = std::lower_bound(m_pendingLTypes.cbegin(),
                    m_pendingLTypes.cend(), target,
                    [](const auto& entry, std::uint32_t handle) {
                        return entry.first < handle;
                    });
                if (row == m_pendingLTypes.cend() || row->first != target)
                    return false;
            }
            if (m_emittedDwgTableRecordHandles.count(target) != 1u)
                return false;
        }
        entity.ltFlags = 3;
    } else if (entity.ltFlags == 0) {
        if (lineTypeName == "BYBLOCK")
            entity.ltFlags = 1;
        else if (lineTypeName == "CONTINUOUS")
            entity.ltFlags = 2;
    }
    return true;
}

// Compound parents need their identity before their children are encoded.
// Apply the same R2000 owner boundary as for single-frame entities.
std::uint32_t dwgWriter15::nextEntityHandle(const DRW_Entity& entity) {
    const auto handle = m_handles.next();
    if (m_version != DRW::AC1015 || m_legacyModelChainActive
        || !hasEmittedDwgObjectHandle(handle - 1u))
        return handle;

    auto owner = m_activeUserBlockRecordHandle;
    if (!owner && entity.parentHandle && findUserBlock(entity.parentHandle))
        owner = entity.parentHandle;
    if (!owner)
        owner = entity.space == DRW::PaperSpace ? reservedHandle::BLOCK_PAPER_SPACE
                                                : reservedHandle::BLOCK_MODEL_SPACE;
    return m_blockOwnedEntityHandles.count({owner, handle - 1u}) ? handle : m_handles.next();
}

bool dwgWriter15::encodeEntity(DRW_Entity *ent) {
    return encodeEntityWithSurface(ent, nullptr);
}

bool dwgWriter15::encodeEntityWithSurface(DRW_Entity* ent, DRW_Polyline* surface) {

    const bool modernPolylineChild = m_version == DRW::AC1018 && ent != nullptr
        && m_ac1021PolylineChildPermit == ent
        && (dynamic_cast<DRW_Vertex*>(ent) != nullptr
            || dynamic_cast<DRW_SeqEnd*>(ent) != nullptr);
    if (modernPolylineChild)
        m_ac1021PolylineChildPermit = nullptr;
    if (m_legacyModelChainActive && ent != nullptr && m_blockControlEmitted) {
        m_legacyModelChainConflict = true;
        return false;
    }
    if (ent == nullptr || objectWriteFailed() || m_blockControlEmitted)
        return false;
    std::uint32_t legacyPrevious = 0, legacyNext = 0;
    const auto polylineChild = m_legacyPolylineChildOwners.find(ent->handle);
    const auto insertChild = m_legacyInsertChildOwners.find(ent->handle);
    const bool isPolylineChild = m_legacyModelChainActive
        && polylineChild != m_legacyPolylineChildOwners.end();
    const bool isInsertChild = m_legacyModelChainActive
        && insertChild != m_legacyInsertChildOwners.end();
    const bool plannedChild = isPolylineChild || isInsertChild;
    if (m_legacyModelChainActive) {
        if (m_activeUserBlockRecordHandle != 0) {
            const PendingUserBlock* block = findUserBlock(m_activeUserBlockRecordHandle);
            const std::size_t index = block != nullptr ? block->entityHandles.size() : 0u;
            const bool supported = (ent->eType == DRW::LINE && typeid(*ent) == typeid(DRW_Line))
                || (ent->eType == DRW::CIRCLE && typeid(*ent) == typeid(DRW_Circle))
                || (ent->eType == DRW::ARC && typeid(*ent) == typeid(DRW_Arc));
            if (m_legacyModelChainConflict || plannedChild || block == nullptr
                || m_activeUserBlockRecordHandle != m_legacyEmptyBlock.blockRecordHandle
                || index >= m_legacyBlockContent.size() || !supported
                || ent->handle != m_legacyBlockContent[index].handle
                || ent->eType != m_legacyBlockContent[index].type
                || (ent->parentHandle != DRW::NoHandle
                    && ent->parentHandle != m_activeUserBlockRecordHandle)
                || ent->space != DRW::ModelSpace || hasEmittedDwgObjectHandle(ent->handle)) {
                m_legacyModelChainConflict = true;
                return false;
            }
            if (index != 0u) legacyPrevious = m_legacyBlockContent[index - 1u].handle;
            if (index + 1u < m_legacyBlockContent.size()) legacyNext = m_legacyBlockContent[index + 1u].handle;
        } else if (plannedChild) {
            const auto& child = isPolylineChild ? polylineChild->second : insertChild->second;
            const auto parent = child.first;
            const auto* polyline = isPolylineChild ? legacyPolylinePlan(parent) : nullptr;
            const auto* insert = isInsertChild ? legacyInsertPlan(parent) : nullptr;
            const auto* handles = polyline ? &polyline->vertexHandles
                : insert ? &insert->attributeHandles : nullptr;
            const std::size_t index = child.second;
            const bool isEnd = handles != nullptr && index == handles->size();
            const bool supported = isEnd
                ? ent->eType == DRW::SEQEND && typeid(*ent) == typeid(DRW_SeqEnd)
                : isPolylineChild
                    ? ent->eType == DRW::VERTEX && typeid(*ent) == typeid(DRW_Vertex)
                    : ent->eType == DRW::ATTRIB && typeid(*ent) == typeid(DRW_Attrib);
            if (m_legacyModelChainConflict || (isPolylineChild ? !m_legacyPolylineWriting : !m_legacyInsertWriting)
                || handles == nullptr || index > handles->size() || !supported
                || ent->parentHandle != parent || ent->space != DRW::ModelSpace
                || m_modelSpaceEntityHandles.empty() || m_modelSpaceEntityHandles.back() != parent
                || !hasEmittedDwgObjectHandle(parent) || hasEmittedDwgObjectHandle(ent->handle)
                || (index != 0u && !hasEmittedDwgObjectHandle((*handles)[index - 1u]))) {
                m_legacyModelChainConflict = true;
                return false;
            }
            if (!isEnd) {
                if (index != 0u) legacyPrevious = (*handles)[index - 1u];
                if (index + 1u < handles->size()) legacyNext = (*handles)[index + 1u];
            }
        } else {
            const std::size_t index = m_modelSpaceEntityHandles.size();
            const PendingUserBlock* contentBlock = m_legacyBlockContent.empty()
                ? nullptr : findUserBlock(m_legacyEmptyBlock.blockRecordHandle);
            const bool supportedConcreteType = isLegacyBasicEntity(ent->eType, ent)
                || (ent->eType == DRW::POLYLINE && typeid(*ent) == typeid(DRW_Polyline)
                    && m_legacyPolylineWriting && legacyPolylinePlan(ent->handle) != nullptr)
                || (ent->eType == DRW::INSERT && typeid(*ent) == typeid(DRW_Insert)
                    && m_legacyInsertWriting && legacyInsertPlan(ent->handle) != nullptr);
            const auto priorHandle = index == 0u || index > m_legacyModelChain.size()
                ? 0u : m_legacyModelChain[index - 1u].handle;
            const auto* priorPolyline = legacyPolylinePlan(priorHandle);
            const auto* priorInsert = legacyInsertPlan(priorHandle);
            if (m_legacyModelChainConflict
                || (!m_legacyBlockContent.empty()
                    && (contentBlock == nullptr || contentBlock->entityHandles.size() != m_legacyBlockContent.size()))
                || index >= m_legacyModelChain.size()
                || ent->handle != m_legacyModelChain[index].handle
                || ent->eType != m_legacyModelChain[index].type || !supportedConcreteType
                || (priorPolyline != nullptr && !hasEmittedDwgObjectHandle(priorPolyline->seqendHandle))
                || (priorInsert != nullptr && !hasEmittedDwgObjectHandle(priorInsert->seqendHandle))
                || ent->parentHandle != DRW::NoHandle || ent->space != DRW::ModelSpace) {
                m_legacyModelChainConflict = true;
                return false;
            }
            if (index != 0u) legacyPrevious = m_legacyModelChain[index - 1u].handle;
            if (index + 1u < m_legacyModelChain.size()) legacyNext = m_legacyModelChain[index + 1u].handle;
        }
    }

    if (targetsWrongStyleKind(*ent))
        return false;
    ScopedEntityDimensionStyle dimensionStyle;
    if (!resolveEntityDimensionStyle(*ent, dimensionStyle)) {
        markObjectWriteFailure();
        return false;
    }

    // The case-folding allocation must happen before writer or caller state
    // changes so an allocation failure permits an unchanged retry.
    DRW_Text* resolvedText = nullptr;
    std::uint32_t resolvedTextStyle = 0u;
    if (ent != nullptr && ent->eType == DRW::TEXT
        && dynamic_cast<DRW_RText*>(ent) == nullptr
        && dynamic_cast<DRW_ArcAlignedText*>(ent) == nullptr
        && dynamic_cast<DRW_Attrib*>(ent) == nullptr
        && dynamic_cast<DRW_MText*>(ent) == nullptr) {
        auto* text = dynamic_cast<DRW_Text*>(ent);
        if (text != nullptr && text->styleH.ref == 0u && text->styleH.ref64 == 0u
            && !text->style.empty()) {
            const auto styleIt = m_writingCtx.styleMap.find(toUpperCase(text->style));
            if (styleIt != m_writingCtx.styleMap.end()) {
                if (styleTargetKind(styleIt->second) == StyleTargetKind::Shape)
                    return false;
                resolvedText = text;
                resolvedTextStyle = styleIt->second;
            }
        }
    }

    m_lastEntityWriteCheckpointValid = false;
    m_lastEntityWriteUsesCompoundCheckpoint = false;
    m_lastEntityCompoundCheckpoint = {};
    EntityFrameCheckpoint checkpoint = checkpointEntityFrame();
    CompoundWriteCheckpoint classCheckpoint;
    bool hasClassCheckpoint = false;
    bool frameStarted = false;
    const auto fail = [this, &checkpoint, &classCheckpoint,
                       &hasClassCheckpoint, &frameStarted]() {
        if (hasClassCheckpoint)
            rollbackCompoundWrite(classCheckpoint);
        else
            rollbackEntityFrame(checkpoint, frameStarted);
        return false;
    };

    if (!prepareEntityEed(*ent)) {
        m_entityEedWriteFailure = !ent->extData.empty();
        return fail();
    }
    // Honor caller-set handles (round-trip preservation); allocate a
    // fresh one only when ent->handle is zero.  Either way, reserve
    // the handle in the allocator so a later next() can't return it
    // for a different entity.
    std::uint32_t handle = ent->handle;
    if (handle == 0) {
        handle = nextEntityHandle(*ent);
        ent->handle = handle;
    } else {
        m_handles.reserve(handle);
    }
    // Entity encoders normally write fixed object types.  If a caller has
    // explicitly associated this handle with a custom class instance, keep
    // the comprehensive rollback path for finishObject()'s class ledger.
    if (m_dwgClassInstanceHandleOwners.find(handle)
        != m_dwgClassInstanceHandleOwners.end()) {
        classCheckpoint = checkpointCompoundWrite();
        hasClassCheckpoint = true;
    }
    if (!resolveEntityLayer(*ent)) {
        (void)fail();
        markObjectWriteFailure();
        return false;
    }
    // BYLAYER/BYBLOCK/CONTINUOUS are common-header flags, not named LTYPE
    // references. Resolving them to table rows would turn the implicit state
    // into an explicit handle (and can change the encoded linetype semantics).
    ScopedEntityLinetype linetypeScope(*ent);
    if (!resolveEntityLinetype(*ent)) {
        (void)fail();
        markObjectWriteFailure();
        return false;
    }
    if (ent->eType == DRW::MLINE) {
        auto *mline = dynamic_cast<DRW_MLine *>(ent);
        if (mline != nullptr && mline->styleHandle == 0 && !mline->styleName.empty()) {
            auto styleIt = m_writingCtx.mlineStyleMap.find(toUpperCase(mline->styleName));
            if (styleIt != m_writingCtx.mlineStyleMap.end())
                mline->styleHandle = styleIt->second;
        }
    }
    // Resolve a TEXT style name only when the caller did not supply a
    // handle. The handle is drawing-local, so restore caller state on every
    // return, including exceptions and failed staged writes.
    struct ScopedTextStyleHandle {
        DRW_Text* text{nullptr};
        dwgHandle original{};
        ~ScopedTextStyleHandle() { if (text != nullptr) text->styleH = original; }
    } textStyleScope;
    if (resolvedText != nullptr) {
        textStyleScope.text = resolvedText;
        textStyleScope.original = resolvedText->styleH;
        resolvedText->styleH.ref = resolvedTextStyle;
    }
    prepareBlockOwnedEntity(*ent);
    // R2000+ INSERT records must identify an existing BLOCK_RECORD. The
    // legacy name-only representation is retained for R14 and earlier, but
    // silently emitting a zero target in modern DWG would orphan the INSERT.
    if (m_version > DRW::AC1014) {
        const auto* insert = dynamic_cast<const DRW_Insert*>(ent);
        if (insert != nullptr && insert->blockRecH.ref == DRW::NoHandle)
            return fail();
    }
    if (!canRecordBlockOwnedEntity(*ent))
        return fail();

    struct PlannedFrameScope {
        bool& flag;
        bool previous;
        PlannedFrameScope(bool& value, bool active) : flag(value), previous(value) { if (active) flag = true; }
        ~PlannedFrameScope() { flag = previous; }
    } plannedFrame(m_legacyPlannedFrameWriting, m_legacyModelChainActive);
    frameStarted = true;
    dwgBufferW& body = beginObject(handle);
    bool ok = false;
    if (m_version > DRW::AC1018) {
        m_objectStrings.reset();
        m_objectHandles.reset();
        ok = ent->encodeDwg(m_version, &body, /*bs=*/0,
                             &m_objectStrings, &m_objectHandles);
    } else if (m_version > DRW::AC1014) {
        m_objectHandles.reset();
        ScopedDwgLegacyEntityLinks links(
            m_legacyModelChainActive ? &body : nullptr,
            m_legacyModelChainActive ? &m_objectHandles : nullptr,
            legacyPrevious, legacyNext);
        ok = surface != nullptr
            ? surface->encodeDwgWithVertexRoles(m_version, &body, &m_objectHandles, true)
            : ent->encodeDwg(m_version, &body, /*bs=*/0, nullptr, &m_objectHandles);
    } else {
        ok = ent->encodeDwg(m_version, &body, /*bs=*/0);
    }
    if (!ok) {
        if (!ent->extData.empty())
            m_entityEedWriteFailure = true;
        return fail();
    }
    finishObject();

    if (objectWriteFailed())
        return fail();

    if (!plannedChild && !modernPolylineChild && !recordBlockOwnedEntity(*ent, &checkpoint.blockOwnerHandle))
        return fail();
    checkpoint.entityHandle = ent->handle;
    checkpoint.blockOwnedEntityRecorded = !plannedChild && !modernPolylineChild;
    if (!recordBlockInsertReference(*ent))
        return fail();
    if (const auto* insert = dynamic_cast<const DRW_Insert*>(ent)) {
        checkpoint.insertOwnerHandle = insert->blockRecH.ref;
        checkpoint.blockInsertReferenceRecorded = m_version > DRW::AC1014;
    }

    m_lastEntityFrameCheckpoint = checkpoint;
    if (hasClassCheckpoint) {
        m_lastEntityCompoundCheckpoint = std::move(classCheckpoint);
        m_lastEntityWriteUsesCompoundCheckpoint = true;
    }
    m_lastEntityWriteCheckpointValid = true;
    return true;
}
