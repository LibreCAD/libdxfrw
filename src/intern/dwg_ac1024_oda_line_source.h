// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef DWG_AC1024_ODA_LINE_SOURCE_H
#define DWG_AC1024_ODA_LINE_SOURCE_H

#include "dwg_ac1024_planar_line_wire.h"
#include "drw_interface.h"
#include <cmath>
#include <cstring>
#include <typeinfo>

// A private producer-profile physical observation. The caller must separately
// authenticate expectedLayer against the source LAYER table and read session.
// A successful match is not an owner, HEADER, graph or output qualification.
namespace dwg_ac1024_oda_line_source {
inline bool matches(const DRW_DwgAc1024PlanarSource& source,
                    const DRW_DwgFramePublication& publication,
                    std::uint32_t expectedLayer) noexcept {
    using dx_raster_wire::detail::Bits;
    if (source.kind != DRW_DwgAc1024PlanarSource::Kind::Line || !source.line
        || source.blockRecord || !source.body || source.body->size() != 44u
        || source.bodyBitSize != 23u || !expectedLayer || expectedLayer > 0xffu
        || source.handle == DRW::NoHandle || source.line->handle != source.handle
        || (source.offsetSpace != DRW_DwgFrameOffsetSpace::PhysicalFile
            && source.offsetSpace != DRW_DwgFrameOffsetSpace::DecodedBuffer)
        || publication.m_version != DRW::AC1024 || !publication.m_hasSourceLocation
        || publication.m_handle != source.handle || publication.m_sourceOffset != source.offset
        || publication.m_sourceMapOrdinal != source.ordinal
        || publication.m_sourceOffsetSpace != source.offsetSpace
        || publication.m_encodedType != 19 || publication.m_resolvedType != 19
        || !publication.m_isEntity || publication.m_isCustomClass
        || !publication.m_recordName.empty() || !publication.m_className.empty()
        || publication.m_classStreamOrdinal || !publication.m_controlHandles.empty()
        || publication.m_carrier != DRW_DwgFramePublication::Carrier::Typed
        || !publication.m_commonHandleDataValidated
        || publication.m_commonLinkEvidence != DRW_DwgCommonLinkEvidence::ValidatedAbsent
        || publication.m_parentHandle != DRW::NoHandle || publication.m_numReactors != 0
        || !publication.m_reactorHandles.empty() || publication.m_xDictFlag != 1u
        || publication.m_xDictHandle != DRW::NoHandle) return false;
    const DRW_Line& line = *source.line;
    if (typeid(line) != typeid(DRW_Line) || line.eType != DRW::LINE
        || line.parentHandle != DRW::NoHandle || line.space != DRW::ModelSpace
        || !line.hasDwgCommonLinkTail() || line.dwgReactorCount() != 0
        || line.dwgXDictionaryFlag() != 1u || line.xDictHandle != DRW::NoHandle
        || !line.reactorHandles.empty() || !line.extData.empty() || !line.appData.empty()
        || !line.pendingAppIdResolutions.empty() || !line.pendingLayerRefResolutions.empty()
        || line.dwgLayerHandle() != expectedLayer || line.dwgLayerHandle64() != expectedLayer
        || line.dwgLayerHandleRole() != DRW::DwgHardPointer || line.dwgLinetypeHandle() != 0u
        || line.layer != "0" || line.lineType != "CONTINUOUS"
        || line.color != DRW::ColorByLayer || line.color24 != -1 || !line.colorName.empty()
        || line.lWeight != DRW_LW_Conv::widthByLayer || line.ltypeScale != 1.0 || !line.visible
        || line.transparency != DRW::Opaque || line.shadow != DRW::CastAndReceieveShadows
        || line.material != DRW::MaterialByLayer || line.plotStyle != DRW::DefaultPlotStyle
        || line.shadowHandle || line.fullVisualStyleHandle || line.faceVisualStyleHandle
        || line.edgeVisualStyleHandle || line.hasDwgAcDbColorHandle() || line.dwgAcDbColorHandle()
        || line.haveExtrusion || line.hasDataStorageRecord || line.hasDataStorageBinaryData()
        || line.dataStorageHandle || !line.dataStorageHandleKey.empty() || !line.dataStorageData.empty()
        || line.dataStorageSegmentIndex || line.dataStorageSchemaIndex || line.hasDataStoragePayloadMarker
        || line.dataStoragePayloadMarkerOffset || line.dataStoragePayloadMarkerLength
        || !line.dataStoragePayloadMarkerSection.empty() || line.numProxyGraph || !line.proxyGraphics.empty()
        || line.xAxisAngle != 0.0 || std::signbit(line.xAxisAngle)
        || line.thickness != 0.0 || std::signbit(line.thickness)
        || line.basePoint.z != 0.0 || std::signbit(line.basePoint.z)
        || line.secPoint.z != 0.0 || std::signbit(line.secPoint.z)
        || line.extPoint.x != 0.0 || std::signbit(line.extPoint.x)
        || line.extPoint.y != 0.0 || std::signbit(line.extPoint.y) || line.extPoint.z != 1.0)
        return false;
    const auto* bytes = source.body->data();
    Bits footer{bytes,328u,329u}, padding{bytes,345u,352u};
    if (footer.take(1u) != 0u || padding.take(7u) != 0u || !footer.good || !padding.good) return false;
    dwg_ac1024_planar_line_wire::Geometry geometry;
    if (!dwg_ac1024_planar_line_wire::matches(Bits{bytes,0u,328u},Bits{bytes,329u,345u},
            source.handle,true,&geometry,false,true,true,expectedLayer)) return false;
    const auto same = [](double a,double b) noexcept {return std::memcmp(&a,&b,sizeof(a))==0;};
    return same(line.basePoint.x,geometry.startX) && same(line.basePoint.y,geometry.startY)
        && same(line.secPoint.x,geometry.endX) && same(line.secPoint.y,geometry.endY);
}
} // namespace dwg_ac1024_oda_line_source
#endif
