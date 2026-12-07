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

#include "dwgwriter15.h"
#include "dwgtemplate.h"
#include "dxf_hex.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <map>
#include <new>
#include <type_traits>
#include <typeinfo>
#include <set>

#include "../drw_base.h"
#include "../drw_datastorage.h"
#include "../drw_entities.h"
#include "../drw_objects.h"
#include "drw_dbg.h"
#include "drw_reserve.h"
#include "dwgbuffer.h"
#include "dwgbufferw.h"
#include "dwg_header_time.h"
#include "dwg_appdata.h"
#include "dwg_default_material.h"
#include "dwg_fixed_handles.h"
#include "dwgobjectframe.h"
#include "dwgreader.h"
#include "dwgsafety.h"
#include "dwgutil.h"
#include "sabheader.h"

bool drwHasEncodableDwgVportAngles(const DRW_Vport& entity) noexcept;
bool drwHasEncodableDwgViewTwist(const DRW_View& entity) noexcept;

#include "dwgwriter15_detail.h"

using drw_detail::canonicalHandleTailMatches;
using drw_detail::emitRecordPreamble;
using drw_detail::makeSoftPointer;
namespace reservedHandle = drw_detail::reservedHandle;

bool dwgWriter15::writeAcDbPlaceholder(
    const DRW_AcDbPlaceholder& placeholder) {
    // ACDBPLACEHOLDER (ODA fixed type 80) is universally available since
    // R2000.  Encoder is version-clean — only the standard string/handle
    // split-buffer routing on `version > AC1018` (no AC1018+-only fields).
    // PR 13d broadened the writer gate from AC1021+ to AC1015+ in step
    // with the filter-side `canWriteFixedTypeObjects` dispatch.
    if (m_version < DRW::AC1015
        || placeholder.reactorHandles.size() > dwgSafety::MaxReactorCount
        || placeholder.xDictFlag > 1)
        return false;

    DRW_AcDbPlaceholder object = placeholder;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    if (object.handle == 0) {
        object.handle = m_handles.next();
    } else {
        m_handles.reserve(object.handle);
    }
    const std::uint8_t effectiveXDictFlag = m_version > DRW::AC1015
        ? object.extensionDictionaryFlag() : 0;
    object.setDwgCommonObjectState(
        static_cast<std::int32_t>(object.reactorHandles.size()),
        effectiveXDictFlag, object.hasDataStorageBinaryData());
    if (!emitAcDbPlaceholderObject(object.handle, object, appIdRefs,
                                   layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    if (m_canonicalPlotTarget != 0u && object.handle == m_canonicalPlotTarget) {
        const bool reactorProfile = m_version == DRW::AC1021
            || (m_version == DRW::AC1024 && m_writingDefaultPlotStyleGraph);
        const std::array<std::pair<std::uint8_t, std::uint64_t>, 1> expected{{
            {DRW::DwgSoftPointer, object.parentHandle}}};
        const std::array<std::pair<std::uint8_t, std::uint64_t>, 2> expectedR2007{{
            expected[0], {DRW::DwgSoftPointer, object.parentHandle}}};
        const bool rolesMatch = reactorProfile
            ? canonicalHandleTailMatches(m_lastDwgObjectFrame, m_version, object.handle,
                                         dwgObjType::ACDBPLACEHOLDER, expectedR2007)
            : canonicalHandleTailMatches(m_lastDwgObjectFrame, m_version, object.handle,
                                         dwgObjType::ACDBPLACEHOLDER, expected);
        const bool reactorsMatch = reactorProfile
            ? placeholder.reactorCount() == 1 && object.reactorCount() == 1
                && object.reactorHandles.size() == 1u
                && object.reactorHandles.front() == object.parentHandle
            : placeholder.reactorCount() == 0 && object.reactorCount() == 0;
        if (m_canonicalPlaceholderSeen || !reactorsMatch
            || object.extensionDictionaryFlag() != 1u || object.xDictHandle != 0u
            || object.hasDataStorageBinaryData() || !object.appData.empty()
            || !object.extData.empty() || !object.pendingAppIdResolutions.empty()
            || !object.pendingLayerRefResolutions.empty() || !rolesMatch)
            return false;
        m_canonicalPlaceholderOwner = object.parentHandle;
        m_canonicalPlaceholderSeen = true;
    }
    return true;
}

bool dwgWriter15::writeVbaProject(const DRW_VbaProject& project) {
    if (m_version < DRW::AC1015
        || project.m_data.size() > dwgSafety::MaxBufferSize
        || project.m_dataSize != project.m_data.size()
        || project.extensionDictionaryFlag() > 1
        || project.reactorHandles.size() > dwgSafety::MaxReactorCount
        || project.hasDataStorageBinaryData()) {
        return false;
    }

    DRW_VbaProject object = project;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    if (object.handle == 0)
        object.handle = m_handles.next();
    else
        m_handles.reserve(object.handle);
    if (!emitVbaProjectObject(object.handle, object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    return true;
}

bool dwgWriter15::writeDbColor(const DRW_DbColor& color) {
    if (m_version < DRW::AC1018
        || color.reactorHandles.size() > dwgSafety::MaxReactorCount
        || color.extensionDictionaryFlag() > 1)
        return false;

    DRW_DbColor object = color;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    if (object.handle == 0)
        object.handle = m_handles.next();
    else
        m_handles.reserve(object.handle);
    dwgBufferW& body = beginObject(object.handle);
    dwgBufferW *sb, *hb;
    const std::uint16_t classNum = typedDwgClassNum(
        "AcDbColor", "DBCOLOR", DRW_DbColor::kDwgClassNum);
    if (!emitRecordPreamble(
            body, m_version, classNum, object.handle, m_objectStrings,
            m_objectHandles, sb, hb, object.reactorCount(),
            object.extensionDictionaryFlag(), object.hasDataStorageBinaryData(),
            &object.extData, &appIdRefs, &layerRefs, fileCodePageId())
        || !object.encodeDwg(m_version, &body, sb, hb)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writeDimensionAssociation(
    const DRW_DimensionAssociation& association) {
    if (m_version < DRW::AC1021
        || association.reactorHandles.size() > dwgSafety::MaxReactorCount
        || association.extensionDictionaryFlag() > 1)
        return false;

    DRW_DimensionAssociation object = association;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    if (object.handle == 0)
        object.handle = m_handles.next();
    else
        m_handles.reserve(object.handle);
    if (!registerDimensionAssociationObjectClass(object.handle))
        return false;

    dwgBufferW& body = beginObject(object.handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbDimAssoc", "DIMASSOC",
                             DRW_DimensionAssociation::kDwgClassNum),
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

bool dwgWriter15::writeEvaluationGraph(const DRW_EvaluationGraph& graph) {
    if (m_version < DRW::AC1021
        || graph.reactorHandles.size() > dwgSafety::MaxReactorCount
        || graph.extensionDictionaryFlag() > 1)
        return false;

    DRW_EvaluationGraph object = graph;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    if (object.handle == 0)
        object.handle = m_handles.next();
    else
        m_handles.reserve(object.handle);
    if (!registerEvaluationGraphObjectClass(object.handle))
        return false;

    dwgBufferW& body = beginObject(object.handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbEvalGraph", "ACAD_EVALUATION_GRAPH",
                             DRW_EvaluationGraph::kDwgClassNum),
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

bool dwgWriter15::emitBlockRepresentationDataObject(
    std::uint32_t handle, const DRW_BlockRepresentationData& data,
    const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
    const std::vector<DRW_Entity::PendingHandleRef>& layerRefs) {
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb = nullptr;
    dwgBufferW *hb = nullptr;
    if (!emitRecordPreamble(
            body, m_version, dwgObjType::BLOCKREPRESENTATION, handle,
            m_objectStrings, m_objectHandles, sb, hb, data.reactorCount(),
            data.extensionDictionaryFlag(), data.hasDataStorageBinaryData(),
            &data.extData, &appIdRefs, &layerRefs, fileCodePageId())) {
        return false;
    }
    if (!data.encodeDwg(m_version, &body, sb, hb))
        return false;
    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writeBlockRepresentationData(
    const DRW_BlockRepresentationData& data) {
    if (m_version < DRW::AC1015
        || data.reactorHandles.size() > dwgSafety::MaxReactorCount
        || data.extensionDictionaryFlag() > 1
        || data.hasDataStorageBinaryData())
        return false;

    DRW_BlockRepresentationData object = data;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    if (object.handle == 0)
        object.handle = m_handles.next();
    else
        m_handles.reserve(object.handle);

    if (!emitBlockRepresentationDataObject(object.handle, object, appIdRefs,
                                           layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    return true;
}

bool dwgWriter15::emitSunObject(
    std::uint32_t handle, const DRW_Sun& sun,
    const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
    const std::vector<DRW_Entity::PendingHandleRef>& layerRefs) {
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbSun", "SUN", DRW_Sun::kDwgClassNum),
            handle, m_objectStrings, m_objectHandles, sb, hb,
            sun.reactorCount(), sun.extensionDictionaryFlag(),
            sun.hasDataStorageBinaryData(), &sun.extData, &appIdRefs,
            &layerRefs, fileCodePageId())) {
        return false;
    }
    if (!sun.encodeDwg(m_version, &body, hb, sb))
        return false;

    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writeSun(const DRW_Sun& sun) {
    if (m_version < DRW::AC1021
        || sun.reactorHandles.size() > dwgSafety::MaxReactorCount
        || sun.xDictFlag > 1 || sun.hasDataStorageBinaryData())
        return false;

    DRW_Sun object = sun;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    if (object.handle == 0) {
        object.handle = m_handles.next();
    } else {
        m_handles.reserve(object.handle);
    }
    if (!registerSunObjectClass(object.handle))
        return false;

    if (!emitSunObject(object.handle, object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    return true;
}

bool dwgWriter15::emitTvDevicePropertiesObject(
    std::uint32_t handle, const DRW_TvDeviceProperties& properties,
    const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
    const std::vector<DRW_Entity::PendingHandleRef>& layerRefs) {
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb = nullptr;
    dwgBufferW *hb = nullptr;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbTvDeviceProperties", "TVDEVICEPROPERTIES",
                             DRW_TvDeviceProperties::kDwgClassNum),
            handle, m_objectStrings, m_objectHandles, sb, hb,
            properties.reactorCount(), properties.extensionDictionaryFlag(),
            properties.hasDataStorageBinaryData(), &properties.extData,
            &appIdRefs, &layerRefs, fileCodePageId())) {
        return false;
    }
    if (!properties.encodeDwg(m_version, &body, sb, hb))
        return false;
    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writeTvDeviceProperties(
    const DRW_TvDeviceProperties& properties) {
    if (m_version < DRW::AC1015
        || properties.reactorHandles.size() > dwgSafety::MaxReactorCount
        || properties.xDictFlag > 1)
        return false;

    DRW_TvDeviceProperties object = properties;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    if (object.handle == 0)
        object.handle = m_handles.next();
    else
        m_handles.reserve(object.handle);
    if (!registerTvDevicePropertiesObjectClass(object.handle))
        return false;

    if (!emitTvDevicePropertiesObject(object.handle, object, appIdRefs,
                                      layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    return true;
}

bool dwgWriter15::writeVxControl(const DRW_VxControl& control) {
    if (m_version < DRW::AC1015
        || control.recordHandles.size() > dwgSafety::MaxReactorCount
        || control.reactorHandles.size() > dwgSafety::MaxReactorCount
        || (control.hasDwgRawData()
            && control.dwgRawDataVersion() != DRW::UNKNOWNV
            && control.dwgRawDataVersion() != m_version))
        return false;

    DRW_VxControl object = control;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    if (object.handle == 0)
        object.handle = m_handles.next();
    else
        m_handles.reserve(object.handle);
    if (!registerVxControlObjectClass(object.handle))
        return false;

    const std::uint8_t effectiveXDictFlag = m_version > DRW::AC1015
        ? object.extensionDictionaryFlag() : 0;
    object.setDwgCommonObjectState(
        static_cast<std::int32_t>(object.reactorHandles.size()),
        effectiveXDictFlag, object.hasDataStorageBinaryData());

    dwgBufferW& body = beginObject(object.handle);
    dwgBufferW *sb = nullptr;
    dwgBufferW *hb = nullptr;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbVxControl", "VXCONTROL",
                             DRW_VxControl::kDwgClassNum),
            object.handle, m_objectStrings, m_objectHandles, sb, hb,
            static_cast<std::int32_t>(object.reactorHandles.size()),
            effectiveXDictFlag, object.hasDataStorageBinaryData(),
            &object.extData, &appIdRefs, &layerRefs, fileCodePageId())) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    if (!object.encodeDwg(m_version, &body, sb, hb)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    finishObject();
    if (objectWriteFailed()) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    return true;
}

bool dwgWriter15::writeVxTableRecord(const DRW_VxTableRecord& record) {
    if (m_version < DRW::AC1015
        || record.reactorHandles.size() > dwgSafety::MaxReactorCount
        || (record.hasDwgRawData()
            && record.dwgRawDataVersion() != DRW::UNKNOWNV
            && record.dwgRawDataVersion() != m_version))
        return false;

    DRW_VxTableRecord object = record;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    if (object.handle == 0)
        object.handle = m_handles.next();
    else
        m_handles.reserve(object.handle);
    if (!registerVxTableRecordObjectClass(object.handle))
        return false;

    const std::uint8_t effectiveXDictFlag = m_version > DRW::AC1015
        ? object.extensionDictionaryFlag() : 0;
    object.setDwgCommonObjectState(
        static_cast<std::int32_t>(object.reactorHandles.size()),
        effectiveXDictFlag, object.hasDataStorageBinaryData());

    dwgBufferW& body = beginObject(object.handle);
    dwgBufferW *sb = nullptr;
    dwgBufferW *hb = nullptr;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbVxTableRecord", "VXTABLERECORD",
                             DRW_VxTableRecord::kDwgClassNum),
            object.handle, m_objectStrings, m_objectHandles, sb, hb,
            static_cast<std::int32_t>(object.reactorHandles.size()),
            effectiveXDictFlag, object.hasDataStorageBinaryData(),
            &object.extData, &appIdRefs, &layerRefs, fileCodePageId())) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    if (!object.encodeDwg(m_version, &body, sb, hb)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    finishObject();
    if (objectWriteFailed()) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    return true;
}

bool dwgWriter15::emitMLeaderStyleObject(std::uint32_t handle,
                                         const DRW_MLeaderStyle& style,
                                         const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
                                         const std::vector<DRW_Entity::PendingHandleRef>& layerRefs) {
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbMLeaderStyle", "MLEADERSTYLE",
                             DRW_MLeaderStyle::kDwgClassNum),
            handle, m_objectStrings, m_objectHandles, sb, hb,
            style.reactorCount(), style.extensionDictionaryFlag(),
            style.hasDataStorageBinaryData(), &style.extData, &appIdRefs,
            &layerRefs, fileCodePageId())) {
        return false;
    }
    if (!style.encodeDwg(m_version, &body, sb, hb))
        return false;

    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writeMLeaderStyle(const DRW_MLeaderStyle& style) {
    return writeTypedObject(style, DRW::AC1015,
                            &dwgWriter::registerMLeaderStyleObjectClass,
                            &dwgWriter15::emitMLeaderStyleObject);
}

bool dwgWriter15::emitTableStyleObject(std::uint32_t handle,
                                       const DRW_TableStyle& style,
                                       const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
                                       const std::vector<DRW_Entity::PendingHandleRef>& layerRefs) {
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb = nullptr;
    dwgBufferW *hb = nullptr;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbTableStyle", "TABLESTYLE",
                             DRW_TableStyle::kDwgClassNum),
            handle, m_objectStrings, m_objectHandles, sb, hb,
            style.reactorCount(), style.extensionDictionaryFlag(),
            style.hasDataStorageBinaryData(), &style.extData, &appIdRefs,
            &layerRefs, fileCodePageId())) {
        return false;
    }
    if (!style.encodeDwg(m_version, &body, sb, hb))
        return false;

    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writeTableStyle(const DRW_TableStyle& style) {
    if (m_version < DRW::AC1015
        || (m_version > DRW::AC1021
            && m_version != DRW::AC1024 && m_version != DRW::AC1027
            && m_version != DRW::AC1032))
        return false;

    DRW_TableStyle object = style;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    if (object.handle == 0)
        object.handle = m_handles.next();
    else
        m_handles.reserve(object.handle);
    if (!registerTableStyleObjectClass(object.handle))
        return false;

    EmittedDwgTableStyle emittedStyle;
    try {
        emittedStyle.handle = object.handle;
        emittedStyle.parentHandle = object.parentHandle;
        emittedStyle.name = object.m_name;
        m_emittedDwgTableStyles.reserve(
            m_emittedDwgTableStyles.size() + 1u);
    } catch (...) {
        return false;
    }

    if (!emitTableStyleObject(object.handle, object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    m_emittedDwgTableStyles.push_back(std::move(emittedStyle));
    return true;
}

bool dwgWriter15::emitCellStyleMapObject(
    std::uint32_t handle, const DRW_CellStyleMap& styleMap,
    const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
    const std::vector<DRW_Entity::PendingHandleRef>& layerRefs) {
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbCellStyleMap", "CELLSTYLEMAP", 0),
            handle, m_objectStrings, m_objectHandles, sb, hb,
            styleMap.reactorCount(), styleMap.extensionDictionaryFlag(),
            styleMap.hasDataStorageBinaryData(), &styleMap.extData,
            &appIdRefs, &layerRefs, fileCodePageId())) {
        return false;
    }
    if (!styleMap.encodeDwg(m_version, &body, sb, hb))
        return false;

    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writeCellStyleMap(
    const DRW_CellStyleMap& styleMap) {
    // ODA v5.4.1 defines this object starting in R2007. Later versions stay
    // gated until their class/graph compatibility is independently traced.
    if (m_version != DRW::AC1021)
        return false;
    return writeTypedObject(
        styleMap, DRW::AC1021,
        &dwgWriter::registerCellStyleMapObjectClass,
        &dwgWriter15::emitCellStyleMapObject);
}

bool dwgWriter15::emitTableContentObject(
    std::uint32_t handle, const DRW_TableContentObject& content,
    const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
    const std::vector<DRW_Entity::PendingHandleRef>& layerRefs) {
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbTableContent", "TABLECONTENT", 0),
            handle, m_objectStrings, m_objectHandles, sb, hb,
            content.reactorCount(), content.extensionDictionaryFlag(),
            content.hasDataStorageBinaryData(), &content.extData,
            &appIdRefs, &layerRefs, fileCodePageId()))
        return false;
    if (!content.encodeDwg(m_version, &body, sb, hb))
        return false;
    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writeTableContent(const DRW_TableContentObject& content) {
    // ODA §20.4.97: this standalone frame belongs to R21. R24+ puts the
    // content inside TABLE and needs the enclosing entity/graph writer.
    if (m_version != DRW::AC1021)
        return false;
    return writeTypedObject(
        content, DRW::AC1021,
        &dwgWriter::registerTableContentObjectClass,
        &dwgWriter15::emitTableContentObject);
}

bool dwgWriter15::emitMaterialObject(
    std::uint32_t handle, const DRW_Material& material,
    const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
    const std::vector<DRW_Entity::PendingHandleRef>& layerRefs) {
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbMaterial", "MATERIAL",
                             DRW_Material::kDwgClassNum),
            handle, m_objectStrings, m_objectHandles, sb, hb,
            material.reactorCount(), material.extensionDictionaryFlag(),
            material.hasDataStorageBinaryData(), &material.extData,
            &appIdRefs, &layerRefs, fileCodePageId())) {
        return false;
    }
    if (!material.encodeDwg(m_version, &body, sb, hb))
        return false;
    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writeMaterial(const DRW_Material& material) {
    if (defaultDwgMaterialGraphActive()) { m_defaultMaterialConflict = true; return false; }
    DRW_Material object = material;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    if (object.handle == 0) {
        object.handle = m_handles.next();
    } else {
        m_handles.reserve(object.handle);
    }
    if (!registerMaterialObjectClass(object.handle))
        return false;

    if (!emitMaterialObject(object.handle, object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    return true;
}

bool dwgWriter15::emitLightListObject(
    std::uint32_t handle, const DRW_LightList& lightList,
    const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
    const std::vector<DRW_Entity::PendingHandleRef>& layerRefs) {
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbLightList", "LIGHTLIST", 0), handle,
            m_objectStrings, m_objectHandles, sb, hb,
            lightList.reactorCount(), lightList.extensionDictionaryFlag(),
            lightList.hasDataStorageBinaryData(), &lightList.extData,
            &appIdRefs, &layerRefs, fileCodePageId())) {
        return false;
    }
    if (!lightList.encodeDwg(m_version, &body, sb, hb))
        return false;
    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writeLightList(const DRW_LightList& lightList) {
    if (m_version < DRW::AC1015
        || lightList.m_lightCount > DRW_LightList::kMaxLightCount
        || lightList.m_lights.size()
            != static_cast<std::size_t>(lightList.m_lightCount)
        || lightList.m_classVersion > static_cast<std::uint32_t>(
            std::numeric_limits<std::int32_t>::max())) {
        return false;
    }

    DRW_LightList object = lightList;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    if (object.handle == 0) {
        object.handle = m_handles.next();
    } else {
        m_handles.reserve(object.handle);
    }
    if (!registerLightListObjectClass(object.handle))
        return false;

    if (!emitLightListObject(object.handle, object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    return true;
}

// DICTIONARY (ODA fixed type 42) — no class registration required.  Uses the
// standard preamble + DRW_Dictionary::encodeDwg sandwich, mirroring the
// SUN / PLACEHOLDER native-writer pattern.  Per-entry string handles live
// in sb so the AC1018+ split-buffer convention applies.
bool dwgWriter15::emitDictionaryObject(
    std::uint32_t handle, const DRW_Dictionary& dictionary,
    const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
    const std::vector<DRW_Entity::PendingHandleRef>& layerRefs,
    bool typedLegacyNulls) {
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version, dwgObjType::DICTIONARY, handle,
            m_objectStrings, m_objectHandles,
            sb, hb, dictionary.reactorCount(),
            dictionary.extensionDictionaryFlag(),
            dictionary.hasDataStorageBinaryData(), &dictionary.extData,
            &appIdRefs, &layerRefs, fileCodePageId())) {
        return false;
    }
    if (!dictionary.encodeDwgImpl(m_version, &body, sb, hb, false,
                                  typedLegacyNulls))
        return false;

    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::conflictsDefaultDwgPlotStyleDictionary(
    const DRW_Dictionary& dictionary, std::uint32_t defaultEntry,
    bool withDefault) const noexcept {
    if (m_defaultPlotStyleDictionaryHandle == 0)
        return false;
    if (withDefault && m_writingDefaultPlotStyleGraph
        && dictionary.handle == m_defaultPlotStyleDictionaryHandle)
        return false;
    if (dictionary.handle == m_defaultPlotStyleDictionaryHandle
        || dictionary.handle == m_defaultPlotStylePlaceholderHandle
        || defaultEntry == m_defaultPlotStyleDictionaryHandle
        || defaultEntry == m_defaultPlotStylePlaceholderHandle)
        return true;
    for (const auto& entry : dictionary.m_entries)
        if (entry.m_handle == m_defaultPlotStyleDictionaryHandle
            || entry.m_handle == m_defaultPlotStylePlaceholderHandle)
            return true;
    return false;
}

bool dwgWriter15::conflictsDefaultDwgMaterialDictionary(
    const DRW_Dictionary& dictionary, std::uint32_t defaultEntry) const noexcept {
    if (!defaultDwgMaterialGraphActive()) return false;
    if (m_writingDefaultMaterialGraph && dictionary.handle == m_defaultMaterialHandles[0])
        return false;
    const auto protectedHandle = [this](std::uint32_t h) {
        return h != 0 && std::find(m_defaultMaterialHandles.begin(),
            m_defaultMaterialHandles.end(), h) != m_defaultMaterialHandles.end();
    };
    if (protectedHandle(dictionary.handle) || protectedHandle(dictionary.parentHandle)
        || protectedHandle(defaultEntry)) return true;
    for (const auto& entry : dictionary.m_entries)
        if (protectedHandle(entry.m_handle)) return true;
    return false;
}

bool dwgWriter15::conflictsLegacyModelChainDictionary(
    const DRW_Dictionary& dictionary) const noexcept {
    if (!m_legacyModelChainActive) return false;
    if (isLegacyModelChainHandle(dictionary.handle)
        || isLegacyModelChainHandle(static_cast<std::uint32_t>(dictionary.parentHandle)))
        return true;
    for (const auto& entry : dictionary.m_entries)
        if (isLegacyModelChainHandle(entry.m_handle)) return true;
    return false;
}

bool dwgWriter15::writeDictionary(const DRW_Dictionary& dictionary) {
    if (conflictsLegacyModelChainDictionary(dictionary)) { m_legacyModelChainConflict = true; return false; }
    if (conflictsDefaultDwgMaterialDictionary(dictionary)) { m_defaultMaterialConflict = true; return false; }
    if (conflictsDefaultDwgPlotStyleDictionary(dictionary))
        return false;
    if (dictionary.handle == DRW::DwgNamedObjectsDictionaryHandle
        || dictionary.handle == DRW::DwgAcadGroupDictionaryHandle) {
        return false;
    }
    DRW_Dictionary object = dictionary;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    if (object.handle == 0) {
        object.handle = m_handles.next();
    } else {
        m_handles.reserve(object.handle);
    }

    const auto layoutDictionaryRegistration = std::find_if(
        m_pendingDwgNamedObjectDictionaryEntries.cbegin(),
        m_pendingDwgNamedObjectDictionaryEntries.cend(),
        [](const DRW::DwgNamedObjectDictionaryEntry& entry) {
            return entry.name == "ACAD_LAYOUT";
        });
    const bool capturesLayoutDictionary =
        layoutDictionaryRegistration
            != m_pendingDwgNamedObjectDictionaryEntries.cend()
        && layoutDictionaryRegistration->childHandle == object.handle;
    const bool capturesRegisteredDictionary = std::any_of(
        m_pendingDwgNamedObjectDictionaryEntries.cbegin(),
        m_pendingDwgNamedObjectDictionaryEntries.cend(),
        [&object](const DRW::DwgNamedObjectDictionaryEntry& entry) {
            return entry.childHandle == object.handle;
        });
    const bool capturesEmptyExtension = m_version == DRW::AC1018
        && typeid(dictionary) == typeid(DRW_Dictionary)
        && !capturesRegisteredDictionary
        && object.handle != 0u && object.handle != DRW::NoHandle
        && object.parentHandle != 0u && object.parentHandle != DRW::NoHandle
        && object.handle != object.parentHandle && object.m_entries.empty()
        && object.hasCompleteDwgEntries() && object.name.empty()
        && object.flags == 0 && object.extData.empty() && object.appData.empty()
        && object.reactorHandles.empty() && object.reactorCount() == 0
        && object.xDictHandle == 0u && !object.hasDataStorageBinaryData()
        && !object.hasDwgCommonLinkTail()
        && object.pendingAppIdResolutions.empty()
        && object.pendingLayerRefResolutions.empty();
    if (capturesEmptyExtension) {
        try {
            m_emittedEmptyExtensionDictionaries.reserve(
                m_emittedEmptyExtensionDictionaries.size() + 1u);
        } catch (...) {
            return false;
        }
    }
    EmittedDwgDictionary emittedDwgDictionary;
    EmittedLayoutDictionary emittedLayoutDictionary;
    if (capturesRegisteredDictionary) {
        try {
            emittedDwgDictionary.handle = object.handle;
            emittedDwgDictionary.parentHandle = object.parentHandle;
            emittedDwgDictionary.cloning = object.cloning;
            emittedDwgDictionary.hardOwner = object.hardOwner;
            emittedDwgDictionary.entries.reserve(object.m_entries.size());
            for (const DRW_Dictionary::Entry& entry : object.m_entries)
                emittedDwgDictionary.entries.push_back(
                    {entry.m_name, entry.m_handle});
            m_emittedDwgDictionaries.reserve(
                m_emittedDwgDictionaries.size() + 1u);
        } catch (...) {
            return false;
        }
    }
    if (capturesLayoutDictionary) {
        if (!m_emittedLayoutDictionaries.empty())
            return false;
        emittedLayoutDictionary.handle = object.handle;
        emittedLayoutDictionary.parentHandle = object.parentHandle;
        try {
            emittedLayoutDictionary.entries.reserve(object.m_entries.size());
            for (const DRW_Dictionary::Entry& entry : object.m_entries)
                emittedLayoutDictionary.entries.push_back(
                    {entry.m_name, entry.m_handle});
            m_emittedLayoutDictionaries.reserve(
                m_emittedLayoutDictionaries.size() + 1u);
        } catch (...) {
            return false;
        }
    }
    if (!emitDictionaryObject(object.handle, object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    if (capturesRegisteredDictionary)
        m_emittedDwgDictionaries.push_back(std::move(emittedDwgDictionary));
    if (capturesEmptyExtension)
        m_emittedEmptyExtensionDictionaries.push_back(
            {object.handle, object.parentHandle});
    if (capturesLayoutDictionary)
        m_emittedLayoutDictionaries.push_back(
            std::move(emittedLayoutDictionary));
    return true;
}

bool dwgWriter15::hasEmittedDwgDictionary(std::uint32_t handle) const {
    return handle != 0u && handle != DRW::NoHandle
        && std::any_of(m_emittedDwgDictionaries.cbegin(),
                       m_emittedDwgDictionaries.cend(),
                       [handle](const EmittedDwgDictionary& dictionary) {
                           return dictionary.handle == handle;
                       });
}

void dwgWriter15::recordRejectedDwgHandle(std::uint32_t handle) noexcept {
    if (handle == 0u || handle == DRW::NoHandle)
        return;
    try {
        if (m_rejectedDwgObjectHandles.size() >= 100000u) {
            m_rejectedDwgHandleOverflow = true;
            return;
        }
        m_rejectedDwgObjectHandles.push_back(handle);
    } catch (...) {
        m_rejectedDwgHandleOverflow = true;
    }
}

void dwgWriter15::restoreRejectedDwgHandles(std::size_t count,
                                             bool overflow) noexcept {
    if (count <= m_rejectedDwgObjectHandles.size())
        m_rejectedDwgObjectHandles.resize(count);
    m_rejectedDwgHandleOverflow = overflow;
}

// XRECORD (ODA fixed type 0x4f = 79) — no class registration required.
// XRECORD's encoder takes (buf, /*strBuf=*/nullptr, hb): strings are emitted
// inline as byte-counted data within the data section, so no separate
// string buffer is needed.
bool dwgWriter15::emitXRecordObject(std::uint32_t handle,
                                    const DRW_XRecord& xrecord,
                                    const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
                                    const std::vector<DRW_Entity::PendingHandleRef>& layerRefs) {
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version, dwgObjType::XRECORD, handle,
            m_objectStrings, m_objectHandles,
            sb, hb, xrecord.reactorCount(), xrecord.extensionDictionaryFlag(),
            xrecord.hasDataStorageBinaryData(), &xrecord.extData, &appIdRefs,
            &layerRefs, fileCodePageId())) {
        return false;
    }
    DRW_UNUSED(sb);
    if (!xrecord.encodeDwg(m_version, &body, nullptr, hb))
        return false;

    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writeXRecord(const DRW_XRecord& xrecord) {
    // Check before allocation, preamble emission, or deferred handle work.
    // Unknown application bytes cannot be converted or patched as typed data.
    if (!xrecord.canReplayDwgRawData(m_version))
        return false;
    DRW_XRecord object = xrecord;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    if (object.handle == 0) {
        object.handle = m_handles.next();
    } else {
        m_handles.reserve(object.handle);
    }
    if (!emitXRecordObject(object.handle, object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    return true;
}

bool dwgWriter15::emitPlotSettingsObject(
    std::uint32_t handle, const DRW_PlotSettings& plotSettings,
    const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
    const std::vector<DRW_Entity::PendingHandleRef>& layerRefs) {
    const std::uint16_t classNum = typedDwgClassNum(
        "AcDbPlotSettings", "PLOTSETTINGS", 0);
    if (classNum < 500)
        return false;

    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version, classNum, handle, m_objectStrings,
            m_objectHandles, sb, hb, plotSettings.reactorCount(),
            plotSettings.extensionDictionaryFlag(),
            plotSettings.hasDataStorageBinaryData(), &plotSettings.extData,
            &appIdRefs, &layerRefs, fileCodePageId())) {
        return false;
    }
    if (!plotSettings.encodeDwg(m_version, &body, sb, hb))
        return false;

    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writePlotSettings(
    const DRW_PlotSettings& plotSettings) {
    if (m_version < DRW::AC1015
        || plotSettings.reactorHandles.size() > dwgSafety::MaxReactorCount
        || plotSettings.extensionDictionaryFlag() > 1
        || plotSettings.hasDataStorageBinaryData())
        return false;

    DRW_PlotSettings object = plotSettings;
    const bool appendToDeferredDictionary =
        m_deferredPlotSettingsDictionary;
    if (appendToDeferredDictionary) {
        if (m_deferredPlotSettingsDictionaryEmitted
            || m_plotSettingsDictionaryHandle == 0
            || (object.parentHandle != 0
                && object.parentHandle != m_plotSettingsDictionaryHandle
                && object.parentHandle
                    != DRW::DwgNamedObjectsDictionaryHandle)
            || m_deferredPlotSettingsEntries.size()
                >= DRW_Dictionary::kMaxEntries)
            return false;
        object.parentHandle = m_plotSettingsDictionaryHandle;
    } else if (plotSettings.handle == 0
               && m_plotSettingsDictionaryHandle != 0) {
        // A handle-less object cannot be inserted into a caller-managed
        // dictionary: its dictionary entry needs the generated object handle.
        return false;
    }
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    if (object.handle == 0)
        object.handle = m_handles.next();
    else
        m_handles.reserve(object.handle);

    DRW_Dictionary::Entry deferredEntry;
    if (appendToDeferredDictionary) {
        std::string key;
        try {
            if (object.pageSetupName.empty()) {
                object.pageSetupName = "LIBDXFRW_PLOTSETTINGS_"
                    + std::to_string(object.handle);
            }
            key = toUpperCase(object.pageSetupName);
            for (const DRW_Dictionary::Entry& entry :
                 m_deferredPlotSettingsEntries) {
                if (toUpperCase(entry.m_name) == key)
                    return false;
            }
            m_deferredPlotSettingsEntries.reserve(
                m_deferredPlotSettingsEntries.size() + 1u);
            deferredEntry.m_name = object.pageSetupName;
        } catch (const std::exception&) {
            return false;
        }
        deferredEntry.m_handle = object.handle;
    }
    if (!emitPlotSettingsObject(object.handle, object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    const std::uint16_t classNumber = typedDwgClassNum(
        "AcDbPlotSettings", "PLOTSETTINGS", 0);
    bool classInstanceRecorded = false;
    if (plotSettings.handle != 0) {
        markDwgClassInstanceEmitted(object.handle);
        std::uint16_t emittedClassNumber = 0;
        classInstanceRecorded =
            getDwgClassInstanceClass(object.handle, emittedClassNumber)
            && emittedClassNumber == classNumber;
    } else {
        classInstanceRecorded = noteDwgClassInstanceEmitted(classNumber);
    }
    if (!classInstanceRecorded)
        return false;
    if (appendToDeferredDictionary)
        m_deferredPlotSettingsEntries.push_back(std::move(deferredEntry));
    return true;
}

bool dwgWriter15::rejectDefaultDwgMaterialFrameConflicts() {
    if (!defaultDwgMaterialGraphActive() || m_writingDefaultMaterialGraph) return false;
    const auto protectedHandle = [this](std::uint64_t h) {
        return h != 0 && std::find(m_defaultMaterialHandles.begin(),
            m_defaultMaterialHandles.end(), h) != m_defaultMaterialHandles.end();
    };
    bool conflict = protectedHandle(m_currentHandle);
    std::size_t queuedLayerMaterialReferences = 0u;
    const auto check = [this, &protectedHandle, &conflict,
                        &queuedLayerMaterialReferences](const dwgBufferW& buffer) {
        for (const auto& token : buffer.handleOccurrences()) {
            std::uint64_t target = token.reference;
            switch (token.code) {
            case 6: target = static_cast<std::uint64_t>(m_currentHandle) + 1u; break;
            case 8:
                if (m_currentHandle == 0) { conflict = true; continue; }
                target = m_currentHandle - 1u; break;
            case 10:
                if (target > std::numeric_limits<std::uint64_t>::max() - m_currentHandle) {
                    conflict = true; continue;
                }
                target += m_currentHandle; break;
            case 12:
                if (target > m_currentHandle) { conflict = true; continue; }
                target = m_currentHandle - target; break;
            case 14: target = m_currentHandle; break;
            case 9: case 11: case 13: case 15:
                conflict = true; continue; // unknown relative role cannot be bounded
            default: break;
            }
            if (!protectedHandle(target)) continue;
            const bool nodEdge = m_currentHandle == DRW::DwgNamedObjectsDictionaryHandle
                && token.reference == m_defaultMaterialHandles[0]
                && token.code == DRW::DwgSoftOwnership;
            const bool layerEdge = m_currentHandle == DRW::DwgLayer0Handle
                && token.reference == m_defaultMaterialHandles[3]
                && token.code == DRW::DwgHardPointer;
            // Selected layers are checked against their exact emitted tail
            // later. The older AC1024 route also permits its queued layers.
            const bool selectedCanonicalLayer = std::binary_search(
                m_canonicalLayerHandles.begin(), m_canonicalLayerHandles.end(),
                m_currentHandle);
            const bool queuedLayerEdge = &buffer == &m_objectHandles
                && token.reference == m_defaultMaterialHandles[3]
                && token.code == DRW::DwgHardPointer
                && (selectedCanonicalLayer
                    || (m_version == DRW::AC1024
                        && std::any_of(m_pendingLayers.begin(), m_pendingLayers.end(),
                            [this](const auto& layer) {
                                return layer.first == m_currentHandle
                                    && layer.second.materialHandle.ref == m_defaultMaterialHandles[3];
                            })));
            if (queuedLayerEdge && ++queuedLayerMaterialReferences != 1u)
                conflict = true;
            if (!nodEdge && !layerEdge && !queuedLayerEdge) conflict = true;
        }
    };
    check(m_objectBody); check(m_objectStrings); check(m_objectHandles);
    if (conflict) m_defaultMaterialConflict = true;
    return conflict;
}

bool dwgWriter15::emitDefaultDwgMaterial(std::size_t index) {
    if (index < 1 || index > 3 || !defaultDwgMaterialGraphActive()) return false;
    const std::array<drwDwgDefaultMaterial::Kind, 3> kinds{{
        drwDwgDefaultMaterial::Kind::ByBlock, drwDwgDefaultMaterial::Kind::ByLayer,
        drwDwgDefaultMaterial::Kind::Global}};
    dwgBufferW fields, strings;
    if (!drwDwgDefaultMaterial::build(m_version, kinds[index - 1], fields, strings))
        return false;
    dwgBufferW& body = beginObject(m_defaultMaterialHandles[index]);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(body, m_version,
            typedDwgClassNum("AcDbMaterial", "MATERIAL", 0),
            m_defaultMaterialHandles[index], m_objectStrings, m_objectHandles,
            sb, hb, 1, 1, false)) return false;
    const auto append = [](dwgBufferW& dst, const dwgBufferW& src) {
        for (std::uint64_t i = 0; i < src.bitCount(); ++i)
            dst.putBit((src.data()[static_cast<std::size_t>(i / 8u)]
                >> (7u - i % 8u)) & 1u);
    };
    append(body, fields);
    append(*sb, strings);
    hb->putHandle(makeSoftPointer(m_defaultMaterialHandles[0]));
    hb->putHandle(makeSoftPointer(m_defaultMaterialHandles[0]));
    if (!body.isGood() || !sb->isGood() || !hb->isGood()) return false;
    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::completeDeferredDwgObjects() {
    if (defaultDwgMaterialGraphActive() && !m_defaultMaterialGraphEmitted) {
        if (!m_dwgTableRecordsComplete || !m_dwgNamedObjectDictionaryComplete)
            return false;
        try {
            const CompoundWriteCheckpoint checkpoint = checkpointCompoundWrite();
            const auto fail = [this, &checkpoint] {
                try { rollbackCompoundWrite(checkpoint); }
                catch (...) { m_frameWriteError = true; }
                return false;
            };
            try {
                DRW_Dictionary dictionary;
                dictionary.handle = m_defaultMaterialHandles[0];
                dictionary.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
                dictionary.cloning = 1; dictionary.hardOwner = 0;
                dictionary.setDwgCommonObjectState(0, 1, false);
                dictionary.m_entries = {{"ByBlock", m_defaultMaterialHandles[1]},
                    {"ByLayer", m_defaultMaterialHandles[2]},
                    {"Global", m_defaultMaterialHandles[3]}};
                struct ScopedWrite {
                    bool& active;
                    explicit ScopedWrite(bool& value) : active(value) { active = true; }
                    ~ScopedWrite() { active = false; }
                };
                {
                    ScopedWrite scope(m_writingDefaultMaterialGraph);
                    if (!writeDictionary(dictionary)) return fail();
                    if (consumeWriteFailurePointForTest(kAfterDefaultMaterialDictionary))
                        throw std::bad_alloc();
                    for (std::size_t i = 1; i < m_defaultMaterialHandles.size(); ++i)
                        if (!emitDefaultDwgMaterial(i)) return fail();
                }
                m_defaultMaterialGraphEmitted = true;
            } catch (...) { return fail(); }
        } catch (...) { return false; }
    }

    if (m_defaultPlotStyleDictionaryHandle != 0 && !m_defaultPlotStyleGraphEmitted) {
        if (!m_dwgTableRecordsComplete || !m_dwgNamedObjectDictionaryComplete
            || m_defaultPlotStylePlaceholderHandle == 0)
            return false;
        try {
            const CompoundWriteCheckpoint checkpoint = checkpointCompoundWrite();
            const auto fail = [this, &checkpoint] {
                try {
                    rollbackCompoundWrite(checkpoint);
                } catch (...) {
                    // A rollback allocation failure cannot safely publish.
                    m_frameWriteError = true;
                }
                return false;
            };
            try {
                DRW_DictionaryWithDefault dictionary;
                dictionary.handle = m_defaultPlotStyleDictionaryHandle;
                dictionary.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
                dictionary.cloning = 1;
                dictionary.hardOwner = 0;
                const bool hasPersistentReactorProfile = m_version >= DRW::AC1015
                    && m_version <= DRW::AC1024;
                if (hasPersistentReactorProfile) {
                    dictionary.reactorHandles.push_back(
                        DRW::DwgNamedObjectsDictionaryHandle);
                }
                dictionary.setDwgCommonObjectState(
                    hasPersistentReactorProfile ? 1 : 0,
                    m_version >= DRW::AC1018 ? 1 : 0, false);
                dictionary.m_entries.push_back({"Normal", m_defaultPlotStylePlaceholderHandle});
                dictionary.m_defaultEntryHandle = m_defaultPlotStylePlaceholderHandle;
                DRW_AcDbPlaceholder placeholder;
                placeholder.handle = m_defaultPlotStylePlaceholderHandle;
                placeholder.parentHandle = m_defaultPlotStyleDictionaryHandle;
                if (hasPersistentReactorProfile)
                    placeholder.reactorHandles.push_back(dictionary.handle);
                placeholder.setDwgCommonObjectState(
                    hasPersistentReactorProfile ? 1 : 0,
                    m_version >= DRW::AC1018 ? 1 : 0, false);
                {
                    struct ScopedDefaultGraphWrite {
                        bool& active;
                        explicit ScopedDefaultGraphWrite(bool& flag) : active(flag) { active = true; }
                        ~ScopedDefaultGraphWrite() { active = false; }
                    } scope(m_writingDefaultPlotStyleGraph);
                    if (!writeDictionaryWithDefault(dictionary)) return fail();
                    if (consumeWriteFailurePointForTest(kAfterDefaultPlotStyleDictionary))
                        throw std::bad_alloc();
                    if (!writeAcDbPlaceholder(placeholder)) return fail();
                }
                m_defaultPlotStyleGraphEmitted = true;
            } catch (...) {
                return fail();
            }
        } catch (...) {
            // A checkpoint-copy failure occurs before graph frames are written.
            return false;
        }
    }
    if (!m_deferredPlotSettingsDictionary)
        return true;
    if (m_deferredPlotSettingsDictionaryEmitted)
        return true;
    if (!m_dwgTableRecordsComplete || !m_dwgNamedObjectDictionaryComplete
        || m_plotSettingsDictionaryHandle == 0
        || m_deferredPlotSettingsEntries.empty()
        || m_deferredPlotSettingsEntries.size()
            > DRW_Dictionary::kMaxEntries)
        return false;

    DRW_Dictionary dictionary;
    dictionary.handle = m_plotSettingsDictionaryHandle;
    dictionary.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
    dictionary.cloning = 1;
    dictionary.hardOwner = 1;
    try {
        dictionary.m_entries = m_deferredPlotSettingsEntries;
    } catch (const std::exception&) {
        return false;
    }

    const CompoundWriteCheckpoint checkpoint = checkpointCompoundWrite();
    if (!writeDictionary(dictionary)) {
        rollbackCompoundWrite(checkpoint);
        return false;
    }
    m_deferredPlotSettingsDictionaryEmitted = true;
    return true;
}

// LAYOUT (ODA fixed type 82, §20.4.84) — no class registration required.
// Encoder needs both string and handle buffers (AC1018+ split, inline
// pre-AC1018).
bool dwgWriter15::emitLayoutObject(std::uint32_t handle,
                                   const DRW_Layout& layout,
                                   const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
                                   const std::vector<DRW_Entity::PendingHandleRef>& layerRefs) {
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version, dwgObjType::LAYOUT, handle,
            m_objectStrings, m_objectHandles,
            sb, hb, layout.reactorCount(), layout.extensionDictionaryFlag(),
            layout.hasDataStorageBinaryData(), &layout.extData, &appIdRefs,
            &layerRefs, fileCodePageId())) {
        return false;
    }
    if (!layout.encodeDwg(m_version, &body, sb, hb))
        return false;

    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writeLayout(const DRW_Layout& layout) {
    if (layout.viewportCount < 0
        || layout.viewportCount > DRW_Layout::kMaxViewportCount
        || layout.viewportHandles.size()
            != static_cast<std::size_t>(layout.viewportCount)
        || m_emittedLayoutAssociations.size()
            >= dwgSafety::MaxDwgReadObjectCount)
        return false;
    DRW_Layout object = layout;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    const std::uint64_t associatedBlockRecord =
        object.paperSpaceBlockRecordHandle.ref64 != 0
            ? object.paperSpaceBlockRecordHandle.ref64
            : object.paperSpaceBlockRecordHandle.ref;
    if (associatedBlockRecord > std::numeric_limits<std::uint32_t>::max()
        || associatedBlockRecord == DRW::NoHandle
        || (object.paperSpaceBlockRecordHandle.ref != 0
            && object.paperSpaceBlockRecordHandle.ref
                   != associatedBlockRecord))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    if (object.handle == 0) {
        object.handle = m_handles.next();
    } else {
        m_handles.reserve(object.handle);
    }
    EmittedLayoutAssociation association;
    association.layoutHandle = object.handle;
    association.paperSpaceBlockRecordHandle =
        static_cast<std::uint32_t>(associatedBlockRecord);
    association.parentDictionaryHandle = object.parentHandle;
    try {
        association.name = object.name;
        m_emittedLayoutAssociations.reserve(
            m_emittedLayoutAssociations.size() + 1u);
    } catch (...) {
        return false;
    }
    if (!emitLayoutObject(object.handle, object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    m_emittedLayoutAssociations.push_back(std::move(association));
    return true;
}

bool dwgWriter15::validateDwgLayoutBlockAssociations(
    std::uint32_t& modelLayoutHandle,
    std::uint32_t& paperLayoutHandle) const {
    modelLayoutHandle = 0;
    paperLayoutHandle = 0;
    if (m_emittedLayoutAssociations.size()
        > dwgSafety::MaxDwgReadObjectCount)
        return false;

    std::vector<EmittedLayoutAssociation> layouts;
    try {
        layouts = m_emittedLayoutAssociations;
        std::sort(layouts.begin(), layouts.end(),
            [](const EmittedLayoutAssociation& left,
               const EmittedLayoutAssociation& right) {
                if (left.layoutHandle != right.layoutHandle)
                    return left.layoutHandle < right.layoutHandle;
                return left.paperSpaceBlockRecordHandle
                    < right.paperSpaceBlockRecordHandle;
            });
    } catch (...) {
        return false;
    }
    for (std::size_t index = 1; index < layouts.size(); ++index) {
        if (layouts[index - 1].layoutHandle == layouts[index].layoutHandle)
            return false;
    }

    std::uint32_t layoutDictionaryHandle = 0;
    for (const DRW::DwgNamedObjectDictionaryEntry& entry
         : m_pendingDwgNamedObjectDictionaryEntries) {
        if (entry.name != "ACAD_LAYOUT")
            continue;
        if (layoutDictionaryHandle != 0 || entry.childHandle == 0
            || entry.childHandle == DRW::NoHandle)
            return false;
        layoutDictionaryHandle = entry.childHandle;
    }

    if (layoutDictionaryHandle == 0) {
        if (!m_emittedLayoutDictionaries.empty())
            return false;
    } else {
        if (m_emittedLayoutDictionaries.size() != 1u)
            return false;
        const EmittedLayoutDictionary& dictionary =
            m_emittedLayoutDictionaries.front();
        if (dictionary.handle != layoutDictionaryHandle
            || dictionary.parentHandle != DRW::DwgNamedObjectsDictionaryHandle
            || dictionary.entries.size() != layouts.size())
            return false;

        std::set<std::string> names;
        std::set<std::uint32_t> childHandles;
        for (const DRW::DwgNamedObjectDictionaryEntry& entry
             : dictionary.entries) {
            if (entry.name.empty() || entry.childHandle == 0
                || entry.childHandle == DRW::NoHandle
                || !names.insert(entry.name).second
                || !childHandles.insert(entry.childHandle).second)
                return false;
            const auto layout = std::lower_bound(
                layouts.cbegin(), layouts.cend(), entry.childHandle,
                [](const EmittedLayoutAssociation& candidate,
                   std::uint32_t handle) {
                    return candidate.layoutHandle < handle;
                });
            if (layout == layouts.cend()
                || layout->layoutHandle != entry.childHandle
                || layout->name != entry.name
                || layout->parentDictionaryHandle != layoutDictionaryHandle)
                return false;
        }
    }

    for (std::size_t index = 0; index < layouts.size(); ++index) {
        const EmittedLayoutAssociation& layout = layouts[index];
        if (layout.layoutHandle == 0 || layout.layoutHandle == DRW::NoHandle)
            return false;
        const std::uint32_t blockRecordHandle =
            layout.paperSpaceBlockRecordHandle;
        if (blockRecordHandle == 0)
            continue;
        if (layoutDictionaryHandle == 0
            || layout.parentDictionaryHandle != layoutDictionaryHandle)
            return false;

        if (blockRecordHandle == reservedHandle::BLOCK_MODEL_SPACE) {
            if (modelLayoutHandle != 0)
                return false;
            modelLayoutHandle = layout.layoutHandle;
            continue;
        }
        if (blockRecordHandle == reservedHandle::BLOCK_PAPER_SPACE) {
            if (paperLayoutHandle != 0)
                return false;
            paperLayoutHandle = layout.layoutHandle;
            continue;
        }

        const PendingUserBlock* owner = findUserBlock(blockRecordHandle);
        if (owner == nullptr || owner->ownerKind != BlockOwnerKind::PaperLayout
            || owner->layoutHandle != layout.layoutHandle)
            return false;
    }

    for (const PendingUserBlock& owner : m_userBlocks) {
        if (owner.ownerKind != BlockOwnerKind::PaperLayout
            || owner.layoutHandle == 0)
            continue;
        const auto layout = std::lower_bound(
            layouts.cbegin(), layouts.cend(), owner.layoutHandle,
            [](const EmittedLayoutAssociation& candidate,
               std::uint32_t handle) {
                return candidate.layoutHandle < handle;
            });
        if (layout == layouts.cend() || layout->layoutHandle != owner.layoutHandle
            || layout->paperSpaceBlockRecordHandle
                != owner.blockRecordHandle
            || layoutDictionaryHandle == 0
            || layout->parentDictionaryHandle != layoutDictionaryHandle)
            return false;
    }
    return true;
}

// GROUP (ODA fixed type 72) — no class registration required.  Standard
// preamble + DRW_Group::encodeDwg sandwich.  description is the only
// string field (carried in sb for AC1018+ split); entityHandles live in
// the handle stream.  Mirrors the DICTIONARY / LAYOUT shape from PR 8b/8c.
bool dwgWriter15::emitGroupObject(std::uint32_t handle,
                                  const DRW_Group& group,
                                  const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
                                  const std::vector<DRW_Entity::PendingHandleRef>& layerRefs) {
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version, dwgObjType::GROUP, handle,
            m_objectStrings, m_objectHandles,
            sb, hb, group.reactorCount(), group.extensionDictionaryFlag(),
            group.hasDataStorageBinaryData(), &group.extData, &appIdRefs,
            &layerRefs, fileCodePageId())) {
        return false;
    }
    if (!group.encodeDwg(m_version, &body, sb, hb))
        return false;

    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::ensureDwgGroupMemberTargetIndex() {
    if (m_dwgGroupMemberTargetIndexReady)
        return true;

    if (m_blockOwnedEntityHandles.size()
        > dwgSafety::MaxDwgReadObjectCount)
        return false;

    std::vector<std::uint32_t> handles;
    try {
        handles.reserve(m_blockOwnedEntityHandles.size());
        for (const auto& ownerAndHandle : m_blockOwnedEntityHandles)
            handles.push_back(ownerAndHandle.second);
        std::sort(handles.begin(), handles.end());
    } catch (...) {
        return false;
    }
    handles.erase(std::unique(handles.begin(), handles.end()), handles.end());
    m_dwgGroupMemberTargetHandles.swap(handles);
    m_dwgGroupMemberTargetIndexReady = true;
    return true;
}

bool dwgWriter15::writeGroup(const DRW_Group& group) {
    if (!m_dwgGroupDictionaryComplete || group.handle == 0
        || group.handle == DRW::NoHandle
        || group.parentHandle != DRW::DwgAcadGroupDictionaryHandle
        || group.name.empty()) {
        return false;
    }
    if (!ensureEmittedDwgGroupEntryIndex()
        || !ensureEmittedDwgGroupFrameIndex()) {
        return false;
    }
    const auto registrationIndex = m_emittedDwgGroupEntryIndexes.find(
        group.handle);
    if (registrationIndex == m_emittedDwgGroupEntryIndexes.end()
        || registrationIndex->second
            >= m_emittedDwgGroupDictionaryEntries.size()
        || m_emittedDwgGroupDictionaryEntries[registrationIndex->second].name
            != group.name
        || m_emittedDwgGroupFrameHandles.find(group.handle)
            != m_emittedDwgGroupFrameHandles.end()) {
        return false;
    }
    const DRW::DwgNamedObjectDictionaryEntry& registration =
        m_emittedDwgGroupDictionaryEntries[registrationIndex->second];
    if (!ensureDwgGroupMemberTargetIndex())
        return false;
    std::set<std::uint32_t> memberHandles;
    bool usesQualifiedPolylineVertex = false;
    for (const std::uint32_t memberHandle : group.m_entityHandles) {
        const bool blockOwned = std::binary_search(m_dwgGroupMemberTargetHandles.cbegin(),
                                                   m_dwgGroupMemberTargetHandles.cend(),
                                                   memberHandle);
        const bool qualifiedVertex = !blockOwned && m_version == DRW::AC1021
            && m_ac1021PolylineGroupVertexIndex.count({memberHandle, group.handle}) == 1u;
        if (memberHandle == 0 || memberHandle == DRW::NoHandle
            || !memberHandles.insert(memberHandle).second
            || (!blockOwned && !qualifiedVertex)) {
            return false;
        }
        usesQualifiedPolylineVertex = usesQualifiedPolylineVertex || qualifiedVertex;
    }
    if (usesQualifiedPolylineVertex
        && (group.m_entityHandles.size() != 1u || !group.m_description.empty()
            || group.m_isUnnamed || !group.m_selectable || group.flags != 0
            || group.reactorHandles != std::vector<std::uint32_t>{group.parentHandle}
            || group.extensionDictionaryFlag() != 1u || group.xDictHandle != 0u
            || group.hasDataStorageBinaryData() || !group.appData.empty()
            || !group.extData.empty()))
        return false;

    DRW_Group object = group;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    if (object.handle == 0) {
        object.handle = m_handles.next();
    } else {
        m_handles.reserve(object.handle);
    }
    const auto frameResult = m_emittedDwgGroupFrameHandles.insert(group.handle);
    if (!frameResult.second)
        return false;
    try {
        m_emittedDwgGroupFrames.push_back(registration);
    } catch (const std::exception&) {
        m_emittedDwgGroupFrameHandles.erase(frameResult.first);
        return false;
    }
    struct ScopedVertexGroup {
        bool& slot;
        bool previous;
        ~ScopedVertexGroup() { slot = previous; }
    } groupScope{m_writingAc1021PolylineVertexGroup, m_writingAc1021PolylineVertexGroup};
    m_writingAc1021PolylineVertexGroup = usesQualifiedPolylineVertex;
    if (!emitGroupObject(object.handle, object, appIdRefs, layerRefs)) {
        m_emittedDwgGroupFrames.pop_back();
        m_emittedDwgGroupFrameHandles.erase(frameResult.first);
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    return true;
}

// MLINESTYLE (fixed object type 73) needs no CLASS registration. Record the
// emitted handle by style name so later MLINE entities can point at it.
bool dwgWriter15::emitMLineStyleObject(std::uint32_t handle,
                                       const DRW_MLineStyle& style,
                                       const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
                                       const std::vector<DRW_Entity::PendingHandleRef>& layerRefs) {
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version, dwgObjType::MLINESTYLE, handle,
            m_objectStrings, m_objectHandles,
            sb, hb, style.reactorCount(), style.extensionDictionaryFlag(),
            style.hasDataStorageBinaryData(), &style.extData, &appIdRefs,
            &layerRefs, fileCodePageId())) {
        return false;
    }
    if (!style.encodeDwg(m_version, &body, sb, hb))
        return false;

    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writeMLineStyle(const DRW_MLineStyle& style) {
    DRW_MLineStyle object = style;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    const std::string upper = toUpperCase(object.name);
    auto existing = m_writingCtx.mlineStyleMap.find(upper);
    if (!upper.empty() && existing != m_writingCtx.mlineStyleMap.end()) {
        if (object.handle == 0 || object.handle == existing->second) {
            if (!object.extData.empty()) {
                m_objectEedWriteFailure = true;
                return false;
            }
            return true;
        }
        return false; // A second identity with the same style name is ambiguous.
    }
    if (object.handle == 0) {
        object.handle = m_handles.next();
    } else {
        m_handles.reserve(object.handle);
    }
    for (DRW_MLineElement& element : object.elements) {
        if (element.linetypeHandle != 0 || element.linetype.empty())
            continue;
        auto lineTypeIt = m_writingCtx.ltypeMap.find(toUpperCase(element.linetype));
        if (lineTypeIt != m_writingCtx.ltypeMap.end())
            element.linetypeHandle = lineTypeIt->second;
    }
    if (!emitMLineStyleObject(object.handle, object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    if (!upper.empty())
        m_writingCtx.mlineStyleMap[upper] = object.handle;
    return true;
}

// RASTERVARIABLES (AcDbRasterVariables, custom class 505) — class
// registration required so the reader's CLASSES section dispatch can
// resolve the recordName back to DRW_RasterVariables::parseDwg. Standard
// preamble + DRW_RasterVariables::encodeDwg sandwich. Encoder ignores
// strBuf (no string fields), so pass nullptr to mirror parse semantics.
bool dwgWriter15::emitRasterVariablesObject(
    std::uint32_t handle, const DRW_RasterVariables& rasterVariables,
    const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
    const std::vector<DRW_Entity::PendingHandleRef>& layerRefs) {
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbRasterVariables", "RASTERVARIABLES",
                             DRW_RasterVariables::kDwgClassNum),
            handle, m_objectStrings, m_objectHandles, sb, hb,
            rasterVariables.reactorCount(),
            rasterVariables.extensionDictionaryFlag(),
            rasterVariables.hasDataStorageBinaryData(), &rasterVariables.extData,
            &appIdRefs, &layerRefs, fileCodePageId())) {
        return false;
    }
    DRW_UNUSED(sb);
    if (!rasterVariables.encodeDwg(m_version, &body, nullptr, hb))
        return false;

    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writeRasterVariables(
    const DRW_RasterVariables& rasterVariables) {
    // PR 13f — broaden gate from AC1021+ to AC1015+.  Encoder is
    // version-clean (only the standard hb = version > AC1018 split-buffer
    // routing).  Parser mirrors the same shape.  The matching class
    // registration in writeDwgClasses now gates on
    // canRegisterCustomClassObjects (≥AC1015).
    if (m_version < DRW::AC1015
        || rasterVariables.m_classVersion < 0
        || rasterVariables.m_classVersion > 10
        || (rasterVariables.m_imageFrame != 0
            && rasterVariables.m_imageFrame != 1)
        || (rasterVariables.m_imageQuality != 0
            && rasterVariables.m_imageQuality != 1)
        || rasterVariables.m_units < 0 || rasterVariables.m_units > 8)
        return false;

    DRW_RasterVariables object = rasterVariables;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    if (object.handle == 0) {
        object.handle = m_handles.next();
    } else {
        m_handles.reserve(object.handle);
    }
    if (!registerRasterVariablesObjectClass(object.handle))
        return false;

    if (!emitRasterVariablesObject(object.handle, object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    return true;
}

// WIPEOUTVARIABLES (AcDbWipeoutVariables, custom class 529). Body has one
// display-frame flag, then the common handle prefix in the object handle
// stream.
bool dwgWriter15::emitWipeoutVariablesObject(
    std::uint32_t handle, const DRW_WipeoutVariables& wipeoutVariables,
    const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
    const std::vector<DRW_Entity::PendingHandleRef>& layerRefs) {
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbWipeoutVariables", "WIPEOUTVARIABLES",
                             DRW_WipeoutVariables::kDwgClassNum),
            handle, m_objectStrings, m_objectHandles, sb, hb,
            wipeoutVariables.reactorCount(),
            wipeoutVariables.extensionDictionaryFlag(),
            wipeoutVariables.hasDataStorageBinaryData(),
            &wipeoutVariables.extData, &appIdRefs, &layerRefs,
            fileCodePageId())) {
        return false;
    }
    DRW_UNUSED(sb);
    if (!wipeoutVariables.encodeDwg(m_version, &body, nullptr, hb))
        return false;

    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writeWipeoutVariables(
    const DRW_WipeoutVariables& wipeoutVariables) {
    if (m_version < DRW::AC1015 || wipeoutVariables.m_displayFrame > 1u)
        return false;

    DRW_WipeoutVariables object = wipeoutVariables;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    if (object.handle == 0) {
        object.handle = m_handles.next();
    } else {
        m_handles.reserve(object.handle);
    }
    if (!registerWipeoutVariablesObjectClass(object.handle))
        return false;

    if (!emitWipeoutVariablesObject(object.handle, object, appIdRefs,
                                    layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    return true;
}

// IMAGEDEF (fixed type 102 / dwgObjType::IMAGEDEF) — no CLASSES entry.
// Inverts DRW_ImageDef::parseDwg; handle is assigned when the caller left it 0.
bool dwgWriter15::writeImageDef(DRW_ImageDef& imageDef) {
    if (imageDef.reactorHandles.size() > dwgSafety::MaxReactorCount
        || imageDef.extensionDictionaryFlag() > 1
        || (m_version > DRW::AC1024
            && imageDef.hasDataStorageBinaryData()))
        return false;
    if (!prepareDwgCommonObjectState(imageDef, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(imageDef, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !imageDef.extData.empty();
        return false;
    }
    if (imageDef.handle == 0) {
        imageDef.handle = m_handles.next();
    } else {
        m_handles.reserve(imageDef.handle);
    }
    dwgBufferW& body = beginObject(imageDef.handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version, /*typeCode=*/102, imageDef.handle,
            m_objectStrings, m_objectHandles, sb, hb,
            imageDef.reactorCount(), imageDef.extensionDictionaryFlag(),
            imageDef.hasDataStorageBinaryData(), &imageDef.extData,
            &appIdRefs, &layerRefs, fileCodePageId())) {
        m_objectEedWriteFailure = !imageDef.extData.empty();
        return false;
    }
    if (!imageDef.encodeDwg(m_version, &body, sb, hb))
        return false;
    finishObject();
    return !objectWriteFailed();
}

// IMAGEDEF_REACTOR (custom class 532). Body is class_version + common handles.
bool dwgWriter15::writeImageDefinitionReactor(
    DRW_ImageDefinitionReactor& reactor) {
    if (reactor.reactorHandles.size() > dwgSafety::MaxReactorCount
        || reactor.extensionDictionaryFlag() > 1
        || (m_version > DRW::AC1024
            && reactor.hasDataStorageBinaryData()))
        return false;
    if (!prepareDwgCommonObjectState(reactor, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(reactor, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !reactor.extData.empty();
        return false;
    }
    if (reactor.handle == 0) {
        reactor.handle = m_handles.next();
    } else {
        m_handles.reserve(reactor.handle);
    }
    if (!registerImageDefReactorObjectClass(reactor.handle))
        return false;
    dwgBufferW& body = beginObject(reactor.handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbRasterImageDefReactor", "IMAGEDEF_REACTOR",
                             DRW_ImageDefinitionReactor::kDwgClassNum),
            reactor.handle, m_objectStrings, m_objectHandles, sb, hb,
            reactor.reactorCount(), reactor.extensionDictionaryFlag(),
            reactor.hasDataStorageBinaryData(), &reactor.extData,
            &appIdRefs, &layerRefs, fileCodePageId())) {
        m_objectEedWriteFailure = !reactor.extData.empty();
        return false;
    }
    DRW_UNUSED(sb);
    if (!reactor.encodeDwg(m_version, &body, nullptr, hb))
        return false;
    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writePointCloudDef(DRW_PointCloudDef& definition) {
    if (m_version < DRW::AC1015
        || definition.reactorHandles.size() > dwgSafety::MaxReactorCount
        || definition.extensionDictionaryFlag() > 1)
        return false;
    if (!prepareDwgCommonObjectState(definition, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(definition, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !definition.extData.empty();
        return false;
    }
    if (definition.handle == 0)
        definition.handle = m_handles.next();
    else
        m_handles.reserve(definition.handle);
    if (!registerPointCloudDefObjectClass(definition.m_kind,
                                          definition.handle))
        return false;

    std::uint16_t classNum = DRW_PointCloudDef::kDwgClassNumDefinition;
    const char *className = "AcDbPointCloudDef";
    const char *recordName = "POINTCLOUDDEFINITION";
    switch (definition.m_kind) {
    case DRW_PointCloudDef::Definition:
        classNum = DRW_PointCloudDef::kDwgClassNumDefinition;
        break;
    case DRW_PointCloudDef::DefinitionEx:
        classNum = DRW_PointCloudDef::kDwgClassNumDefinitionEx;
        className = "AcDbPointCloudDefEx";
        recordName = "POINTCLOUDDEFINITIONEX";
        break;
    case DRW_PointCloudDef::Reactor:
        classNum = DRW_PointCloudDef::kDwgClassNumReactor;
        className = "AcDbPointCloudDefReactor";
        recordName = "POINTCLOUDDEFREACTOR";
        break;
    case DRW_PointCloudDef::ReactorEx:
        classNum = DRW_PointCloudDef::kDwgClassNumReactorEx;
        className = "AcDbPointCloudDefReactorEx";
        recordName = "POINTCLOUDDEFREACTOREX";
        break;
    }

    dwgBufferW& body = beginObject(definition.handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version, typedDwgClassNum(className, recordName, classNum),
            definition.handle, m_objectStrings, m_objectHandles, sb, hb,
            definition.reactorCount(), definition.extensionDictionaryFlag(),
            definition.hasDataStorageBinaryData(), &definition.extData,
            &appIdRefs, &layerRefs, fileCodePageId())) {
        m_objectEedWriteFailure = !definition.extData.empty();
        return false;
    }
    if (!definition.encodeDwg(m_version, &body, sb, hb))
        return false;
    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writeNavisworksModelDef(DRW_NavisworksModelDef& definition) {
    if (m_version < DRW::AC1015
        || definition.reactorHandles.size() > dwgSafety::MaxReactorCount
        || definition.extensionDictionaryFlag() > 1)
        return false;
    if (!prepareDwgCommonObjectState(definition, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(definition, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !definition.extData.empty();
        return false;
    }
    if (definition.handle == 0)
        definition.handle = m_handles.next();
    else
        m_handles.reserve(definition.handle);
    if (!registerNavisworksModelDefObjectClass(definition.handle))
        return false;

    dwgBufferW& body = beginObject(definition.handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbNavisworksModelDef", "NAVISWORKSMODELDEF",
                             DRW_NavisworksModelDef::kDwgClassNum),
            definition.handle, m_objectStrings, m_objectHandles, sb, hb,
            definition.reactorCount(), definition.extensionDictionaryFlag(),
            definition.hasDataStorageBinaryData(), &definition.extData,
            &appIdRefs, &layerRefs, fileCodePageId())) {
        m_objectEedWriteFailure = !definition.extData.empty();
        return false;
    }
    if (!definition.encodeDwg(m_version, &body, sb, hb))
        return false;
    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::writePointCloudColorMap(DRW_PointCloudColorMap& colorMap) {
    if (m_version < DRW::AC1015
        || colorMap.reactorHandles.size() > dwgSafety::MaxReactorCount
        || colorMap.extensionDictionaryFlag() > 1)
        return false;
    if (!prepareDwgCommonObjectState(colorMap, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(colorMap, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !colorMap.extData.empty();
        return false;
    }
    if (colorMap.handle == 0)
        colorMap.handle = m_handles.next();
    else
        m_handles.reserve(colorMap.handle);
    if (!registerPointCloudColorMapObjectClass(colorMap.handle))
        return false;

    dwgBufferW& body = beginObject(colorMap.handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version,
            typedDwgClassNum("AcDbPointCloudColorMap", "POINTCLOUDCOLORMAP",
                             DRW_PointCloudColorMap::kDwgClassNum),
            colorMap.handle, m_objectStrings, m_objectHandles, sb, hb,
            colorMap.reactorCount(), colorMap.extensionDictionaryFlag(),
            colorMap.hasDataStorageBinaryData(), &colorMap.extData,
            &appIdRefs, &layerRefs, fileCodePageId())) {
        m_objectEedWriteFailure = !colorMap.extData.empty();
        return false;
    }
    if (!colorMap.encodeDwg(m_version, &body, sb, hb))
        return false;
    finishObject();
    return !objectWriteFailed();
}
