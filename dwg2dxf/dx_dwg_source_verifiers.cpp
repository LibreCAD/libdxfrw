// SPDX-License-Identifier: GPL-2.0-or-later
#include "dx_dwg_source_verifiers.h"
#include "intern/dwgreader.h"
#include "intern/dwgbuffer.h"
#include "intern/dwg_fixed_handles.h"
#include "intern/dwg_ac1024_planar_line_wire.h"
#include "intern/dx_raster_dwg_wire.h"
#include "intern/dwgsafety.h"
#include "intern/drw_textcodec.h"
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>

namespace dxDwgSourceVerifiers {

namespace {
class PlanarLineVerifier final : public DRW_Line {
public:
    static bool matches(const DRW_Line &line,
                        const DRW_DwgAc1024PlanarSource &source,
                        const DRW_DwgFramePublication &publication) noexcept;
};

bool PlanarLineVerifier::matches(
    const DRW_Line &line, const DRW_DwgAc1024PlanarSource &source,
    const DRW_DwgFramePublication &publication) noexcept {
    // Use the inherited member pointers on the original LINE. Copying the
    // record here would allocate before the verifier checks its bounds.
    const auto ltFlags = line.*&PlanarLineVerifier::ltFlags;
    const auto &layerH = line.*&PlanarLineVerifier::layerH;
    const auto &lTypeH = line.*&PlanarLineVerifier::lTypeH;
    using dx_raster_wire::detail::Bits;
    const bool implicit = source.body && source.body->size() == 45u
        && source.bodyBitSize == 31u;
    const bool implicitByLayer = implicit && ltFlags == 0u;
    const bool implicitContinuous = implicit && ltFlags == 2u;
    if (source.kind != DRW_DwgAc1024PlanarSource::Kind::Line ||
        source.line != &line || source.blockRecord || !source.body ||
        source.handle == DRW::NoHandle || source.handle != line.handle ||
        (!implicit && (source.body->size() != 47u || source.bodyBitSize != 47u)) ||
        (source.offsetSpace != DRW_DwgFrameOffsetSpace::PhysicalFile &&
         source.offsetSpace != DRW_DwgFrameOffsetSpace::DecodedBuffer) ||
        publication.m_version != DRW::AC1024 || !publication.m_hasSourceLocation ||
        publication.m_handle != line.handle || publication.m_sourceOffset != source.offset ||
        publication.m_sourceMapOrdinal != source.ordinal ||
        publication.m_sourceOffsetSpace != source.offsetSpace ||
        publication.m_encodedType != 19 || publication.m_resolvedType != 19 ||
        !publication.m_isEntity || publication.m_isCustomClass ||
        !publication.m_recordName.empty() || !publication.m_className.empty() ||
        publication.m_classStreamOrdinal || !publication.m_controlHandles.empty() ||
        publication.m_carrier != DRW_DwgFramePublication::Carrier::Typed ||
        !publication.m_commonHandleDataValidated ||
        publication.m_commonLinkEvidence != DRW_DwgCommonLinkEvidence::ValidatedAbsent ||
        publication.m_parentHandle != DRW::NoHandle || publication.m_numReactors != 0 ||
        !publication.m_reactorHandles.empty() || publication.m_xDictFlag != 0u ||
        publication.m_xDictHandle != DRW::NoHandle)
        return false;
    if (line.eType != DRW::LINE || line.parentHandle != DRW::NoHandle ||
        line.space != DRW::ModelSpace || !line.hasDwgCommonLinkTail() ||
        line.dwgReactorCount() != 0 || !line.reactorHandles.empty() ||
        line.dwgXDictionaryFlag() != 0u || line.xDictHandle != DRW::NoHandle ||
        !line.extData.empty() || !line.appData.empty() ||
        !line.pendingAppIdResolutions.empty() || !line.pendingLayerRefResolutions.empty() ||
        !(line.*&PlanarLineVerifier::dwgEedAppIdWriteRefs).empty() ||
        !(line.*&PlanarLineVerifier::dwgEedLayerWriteRefs).empty() ||
        !line.proxyGraphics.empty() || line.numProxyGraph != 0 ||
        line.hasDataStorageBinaryData() || line.hasDataStorageRecord || line.dataStorageHandle ||
        !line.dataStorageHandleKey.empty() || !line.dataStorageData.empty() ||
        line.dataStorageSegmentIndex || line.dataStorageSchemaIndex ||
        line.hasDataStoragePayloadMarker || line.dataStoragePayloadMarkerOffset ||
        line.dataStoragePayloadMarkerLength || !line.dataStoragePayloadMarkerSection.empty() ||
        (line.*&PlanarLineVerifier::ownerHandle) ||
        layerH.ref != DRW::DwgLayer0Handle || layerH.ref64 != DRW::DwgLayer0Handle ||
        layerH.code != DRW::DwgHardPointer || layerH.rawCode != DRW::DwgHardPointer ||
        layerH.size != 1u ||
        (implicit ? (lTypeH.ref != 0u || lTypeH.ref64 != 0u ||
                            lTypeH.code != 0u || lTypeH.rawCode != 0u || lTypeH.size != 0u)
                         : (lTypeH.ref != DRW::DwgLtypeByLayerHandle ||
                            lTypeH.ref64 != DRW::DwgLtypeByLayerHandle ||
                            lTypeH.code != DRW::DwgHardPointer ||
                            lTypeH.rawCode != DRW::DwgHardPointer || lTypeH.size != 1u)) ||
        line.layer != "0" || line.lineType != (implicitContinuous ? "CONTINUOUS" : "BYLAYER") ||
        line.color != DRW::ColorByLayer || line.color24 != -1 || !line.colorName.empty() ||
        line.lWeight != DRW_LW_Conv::widthByLayer || line.ltypeScale != 1.0 || !line.visible ||
        line.transparency != DRW::Opaque || line.shadow != DRW::CastAndReceieveShadows ||
        line.material != DRW::MaterialByLayer || line.plotStyle != DRW::DefaultPlotStyle ||
        ltFlags != (implicitByLayer ? 0u : implicitContinuous ? 2u : 3u) ||
        (line.*&PlanarLineVerifier::plotFlags) != 0u ||
        (line.*&PlanarLineVerifier::materialFlag) != 0u ||
        (line.*&PlanarLineVerifier::shadowFlag) != 0u ||
        (line.*&PlanarLineVerifier::hasFullVisualStyle) ||
        (line.*&PlanarLineVerifier::hasFaceVisualStyle) ||
        (line.*&PlanarLineVerifier::hasEdgeVisualStyle) ||
        line.shadowHandle || line.fullVisualStyleHandle ||
        line.faceVisualStyleHandle || line.edgeVisualStyleHandle ||
        line.hasDwgAcDbColorHandle() || line.dwgAcDbColorHandle() || line.haveExtrusion ||
        (line.*&PlanarLineVerifier::nextEntLink) || (line.*&PlanarLineVerifier::prevEntLink) ||
        line.xAxisAngle != 0.0 || std::signbit(line.xAxisAngle) ||
        line.thickness != 0.0 || std::signbit(line.thickness) ||
        line.basePoint.z != 0.0 || std::signbit(line.basePoint.z) ||
        line.secPoint.z != 0.0 || std::signbit(line.secPoint.z) || line.extPoint.x != 0.0 ||
        std::signbit(line.extPoint.x) || line.extPoint.y != 0.0 || std::signbit(line.extPoint.y) ||
        line.extPoint.z != 1.0)
        return false;
    const auto *bytes = source.body->data();
    Bits footer{bytes, 328u, 329u};
    const auto handleEnd = implicit ? 353u : 369u;
    Bits padding{bytes, handleEnd, handleEnd + 7u};
    if (footer.take(1u) != 0u || padding.take(7u) != 0u || !footer.good || !padding.good)
        return false;
    dwg_ac1024_planar_line_wire::Geometry geometry;
    if (!dwg_ac1024_planar_line_wire::matches(
            Bits{bytes, 0u, 328u}, Bits{bytes, 329u, handleEnd}, line.handle, true, &geometry,
            implicitByLayer, implicitContinuous))
        return false;
    const auto sameDouble = [](double a, double b) noexcept {
        return std::memcmp(&a, &b, sizeof(a)) == 0;
    };
    return sameDouble(line.basePoint.x, geometry.startX) && sameDouble(line.secPoint.x, geometry.endX) &&
           sameDouble(line.basePoint.y, geometry.startY) && sameDouble(line.secPoint.y, geometry.endY);
}

} // namespace

static bool matchesAc1024LayerControlFrameImpl(
    const DRW_DwgAc1024LayerControlSource &source,
    const DRW_DwgFramePublication &publication, bool missingDictionary) noexcept {
  constexpr std::size_t maxBodyBytes = 4096u;
  const auto &raw = source.m_raw;
  if (raw.m_version != DRW::AC1024
      || raw.m_objectType != DRW::DwgLayerControlObjectType
      || raw.m_handle == 0u || raw.m_handle == DRW::NoHandle
      || raw.m_isEntity || raw.m_isCustomClass || raw.m_hasClassDefinition
      || raw.m_hasDataStorage || raw.m_typedPayloadValidated
      || !raw.m_recordName.empty() || !raw.m_className.empty() || !raw.m_classAppName.empty()
      || raw.m_parentHandle != DRW::NoHandle || raw.m_blockOwnerHandle != DRW::NoHandle
      || raw.m_numReactors != 0 || !raw.m_reactorHandles.empty()
      || raw.m_commonHandleDataValidated
      || raw.m_commonLinkEvidence != DRW_DwgCommonLinkEvidence::Unknown
      || (missingDictionary ? (raw.m_xDictFlag > 1u || raw.m_xDictHandle != 0u)
                            : (raw.m_xDictFlag != 0u || raw.m_xDictHandle == 0u
                               || raw.m_xDictHandle == DRW::NoHandle))
      || raw.m_rawBytes.empty()
      || raw.m_rawBytes.size() > maxBodyBytes || raw.m_rawBytes.size() != raw.m_objectSize
      || raw.m_objectOffset != source.m_sourceOffset
      || raw.m_bodyBitSize >= static_cast<std::uint64_t>(raw.m_objectSize) * 8u
      || (source.m_sourceOffsetSpace != DRW_DwgFrameOffsetSpace::PhysicalFile
          && source.m_sourceOffsetSpace != DRW_DwgFrameOffsetSpace::DecodedBuffer))
    return false;
  if (publication.m_version != raw.m_version || publication.m_handle != raw.m_handle
      || !publication.m_hasSourceLocation || publication.m_sourceOffset != source.m_sourceOffset
      || publication.m_sourceMapOrdinal != source.m_sourceMapOrdinal
      || publication.m_sourceOffsetSpace != source.m_sourceOffsetSpace
      || publication.m_encodedType != raw.m_objectType
      || publication.m_resolvedType != raw.m_objectType
      || publication.m_isEntity || publication.m_isCustomClass
      || publication.m_recordName != "LAYER_CONTROL" || !publication.m_className.empty()
      || publication.m_classStreamOrdinal.has_value()
      || publication.m_carrier != DRW_DwgFramePublication::Carrier::Control
      || publication.m_commonLinkEvidence != DRW_DwgCommonLinkEvidence::NotApplicable
      || publication.m_commonHandleDataValidated
      || publication.m_parentHandle != DRW::NoHandle
      || publication.m_numReactors != 0 || !publication.m_reactorHandles.empty()
      || publication.m_xDictFlag != raw.m_xDictFlag
      || publication.m_xDictHandle != raw.m_xDictHandle
      || publication.m_controlHandles.size()
          > static_cast<std::size_t>(dwgSafety::MaxOwnedObjectCount))
    return false;
  try {
    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1024, false);
    codec.resetAccumulatedDecodeIssues();
    dwgBuffer body(raw.m_rawBytes.data(), raw.m_rawBytes.size(), &codec);
    dwgBuffer type = body.forkIndependent();
    if (type.getObjType(DRW::AC1024) != DRW::DwgLayerControlObjectType || !type.isGood())
      return false;
    DRW_ObjControl parsed;
    if (!parsed.parseDwg(DRW::AC1024, &body, raw.m_bodyBitSize) || !body.isGood()
        || codec.accumulatedDecodeIssues() != 0u || parsed.handle != raw.m_handle
        || parsed.reactorCount() != 0 || !parsed.reactorHandles.empty()
        || parsed.extensionDictionaryFlag() != raw.m_xDictFlag || parsed.xDictHandle != raw.m_xDictHandle
        || parsed.hasDataStorageBinaryData() || !parsed.appData.empty() || !parsed.extData.empty()
        || !parsed.pendingAppIdResolutions.empty() || !parsed.pendingLayerRefResolutions.empty()
        || parsed.orderedHandleSlots != publication.m_controlHandles
        || parsed.orderedHandleRoles.size() != publication.m_controlHandles.size())
      return false;
    // Independently inspect the raw role nibbles: the ordinary control
    // parser retains the xdictionary value but does not validate its role.
    dwgBuffer handles(raw.m_rawBytes.data(), raw.m_rawBytes.size(), &codec);
    const std::uint64_t total = static_cast<std::uint64_t>(raw.m_rawBytes.size()) * 8u;
    const std::uint64_t start = total - raw.m_bodyBitSize;
    if (!handles.setPosition(start >> 3u)) return false;
    handles.setBitPos(static_cast<std::uint8_t>(start & 7u));
    const dwgHandle owner = handles.getHandle();
    if (!handles.isGood() || owner.code != DRW::DwgSoftPointer
        || owner.size != 0u || owner.ref != 0u
        || owner.ref64 != 0u || owner.rawCode != DRW::DwgSoftPointer)
      return false;
    if (raw.m_xDictFlag == 0u) {
      const dwgHandle dictionary = handles.getHandle();
      if (!handles.isGood() || dictionary.code != DRW::DwgHardOwnership
          || dictionary.rawCode != DRW::DwgHardOwnership
          || dictionary.ref != raw.m_xDictHandle || dictionary.ref64 != raw.m_xDictHandle)
        return false;
    }
    for (std::size_t i = 0u;
         i < publication.m_controlHandles.size(); ++i) {
      const std::uint32_t expected = publication.m_controlHandles[i];
      if (expected == 0u || expected == DRW::NoHandle
          || parsed.orderedHandleRoles[i] != DRW::DwgSoftOwnership)
        return false;
      const dwgHandle layer = handles.getHandle();
      if (!handles.isGood() || layer.code != DRW::DwgSoftOwnership
          || layer.rawCode != DRW::DwgSoftOwnership
          || layer.ref != expected || layer.ref64 != expected)
        return false;
    }
    const std::uint64_t end = static_cast<std::uint64_t>(handles.getPosition()) * 8u
        + handles.getBitPos();
    return handles.isGood() && end <= total && total - end <= 7u;
  } catch (...) {
    return false;
  }
}

bool matchesAc1024PlanarDwgSourceExact(
    const DRW_Line &line, const DRW_DwgAc1024PlanarSource &source,
    const DRW_DwgFramePublication &publication) noexcept {
    return PlanarLineVerifier::matches(line, source, publication);
}

bool matchesAc1024LayerControlFrame(
    const DRW_DwgAc1024LayerControlSource &source,
    const DRW_DwgFramePublication &publication) noexcept {
    return matchesAc1024LayerControlFrameImpl(source, publication, false);
}

bool matchesAc1024LayerControlWithoutDictionaryFrame(
    const DRW_DwgAc1024LayerControlSource &source,
    const DRW_DwgFramePublication &publication) noexcept {
    return matchesAc1024LayerControlFrameImpl(source, publication, true);
}

} // namespace dxDwgSourceVerifiers
