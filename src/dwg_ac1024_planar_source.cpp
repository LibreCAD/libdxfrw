// SPDX-License-Identifier: GPL-2.0-or-later
#include "drw_entities.h"
#include "drw_interface.h"
#include "drw_objects.h"
#include "intern/drw_textcodec.h"
#include "intern/dwgbuffer.h"
#include "intern/dwg_ac1024_planar_line_wire.h"
#include "intern/dwg_ac1024_space_block_wire.h"
#include "intern/dwg_fixed_handles.h"
#include "intern/dx_raster_dwg_wire.h"
#include <algorithm>
#include <cmath>
#include <cstring>

bool DRW_Line::matchesAc1024PlanarDwgSourceExact(
    const DRW_DwgAc1024PlanarSource &source,
    const DRW_DwgFramePublication &publication) const noexcept {
    using dx_raster_wire::detail::Bits;
    const bool implicit = source.body && source.body->size() == 45u
        && source.bodyBitSize == 31u;
    const bool implicitByLayer = implicit && ltFlags == 0u;
    const bool implicitContinuous = implicit && ltFlags == 2u;
    if (source.kind != DRW_DwgAc1024PlanarSource::Kind::Line ||
        source.line != this || source.blockRecord || !source.body ||
        source.handle == DRW::NoHandle || source.handle != handle ||
        (!implicit && (source.body->size() != 47u || source.bodyBitSize != 47u)) ||
        (source.offsetSpace != DRW_DwgFrameOffsetSpace::PhysicalFile &&
         source.offsetSpace != DRW_DwgFrameOffsetSpace::DecodedBuffer) ||
        publication.m_version != DRW::AC1024 || !publication.m_hasSourceLocation ||
        publication.m_handle != handle || publication.m_sourceOffset != source.offset ||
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
    if (eType != DRW::LINE || parentHandle != DRW::NoHandle ||
        space != DRW::ModelSpace || !hasDwgCommonLinkTail() || numReactors != 0 ||
        !reactorHandles.empty() || xDictFlag != 0u || xDictHandle != DRW::NoHandle ||
        !extData.empty() || !appData.empty() || !pendingAppIdResolutions.empty() ||
        !pendingLayerRefResolutions.empty() || !dwgEedAppIdWriteRefs.empty() ||
        !dwgEedLayerWriteRefs.empty() || !proxyGraphics.empty() || numProxyGraph != 0 ||
        hasDataStorageBinaryData() || hasDataStorageRecord || dataStorageHandle ||
        !dataStorageHandleKey.empty() || !dataStorageData.empty() || dataStorageSegmentIndex ||
        dataStorageSchemaIndex || hasDataStoragePayloadMarker || dataStoragePayloadMarkerOffset ||
        dataStoragePayloadMarkerLength || !dataStoragePayloadMarkerSection.empty() || ownerHandle ||
        layerH.ref != DRW::DwgLayer0Handle || layerH.ref64 != DRW::DwgLayer0Handle ||
        layerH.code != DRW::DwgHardPointer || layerH.rawCode != DRW::DwgHardPointer ||
        layerH.size != 1u ||
        (implicit ? (lTypeH.ref != 0u || lTypeH.ref64 != 0u ||
                            lTypeH.code != 0u || lTypeH.rawCode != 0u || lTypeH.size != 0u)
                         : (lTypeH.ref != DRW::DwgLtypeByLayerHandle ||
                            lTypeH.ref64 != DRW::DwgLtypeByLayerHandle ||
                            lTypeH.code != DRW::DwgHardPointer ||
                            lTypeH.rawCode != DRW::DwgHardPointer || lTypeH.size != 1u)) ||
        layer != "0" || lineType != (implicitContinuous ? "CONTINUOUS" : "BYLAYER") ||
        color != DRW::ColorByLayer || color24 != -1 || !colorName.empty() ||
        lWeight != DRW_LW_Conv::widthByLayer || ltypeScale != 1.0 || !visible ||
        transparency != DRW::Opaque || shadow != DRW::CastAndReceieveShadows ||
        material != DRW::MaterialByLayer || plotStyle != DRW::DefaultPlotStyle ||
        ltFlags != (implicitByLayer ? 0u : implicitContinuous ? 2u : 3u) || plotFlags != 0u || materialFlag != 0u || shadowFlag != 0u ||
        hasFullVisualStyle || hasFaceVisualStyle || hasEdgeVisualStyle ||
        shadowHandle || fullVisualStyleHandle || faceVisualStyleHandle || edgeVisualStyleHandle ||
        hasAcDbColorH || acDbColorHandle || haveExtrusion || nextEntLink || prevEntLink ||
        xAxisAngle != 0.0 || std::signbit(xAxisAngle) ||
        thickness != 0.0 || std::signbit(thickness) ||
        basePoint.z != 0.0 || std::signbit(basePoint.z) ||
        secPoint.z != 0.0 || std::signbit(secPoint.z) || extPoint.x != 0.0 ||
        std::signbit(extPoint.x) || extPoint.y != 0.0 || std::signbit(extPoint.y) ||
        extPoint.z != 1.0)
        return false;
    const auto *bytes = source.body->data();
    Bits footer{bytes, 328u, 329u};
    const auto handleEnd = implicit ? 353u : 369u;
    Bits padding{bytes, handleEnd, handleEnd + 7u};
    if (footer.take(1u) != 0u || padding.take(7u) != 0u || !footer.good || !padding.good)
        return false;
    dwg_ac1024_planar_line_wire::Geometry geometry;
    if (!dwg_ac1024_planar_line_wire::matches(
            Bits{bytes, 0u, 328u}, Bits{bytes, 329u, handleEnd}, handle, true, &geometry,
            implicitByLayer, implicitContinuous))
        return false;
    const auto sameDouble = [](double a, double b) noexcept {
        return std::memcmp(&a, &b, sizeof(a)) == 0;
    };
    return sameDouble(basePoint.x, geometry.startX) && sameDouble(secPoint.x, geometry.endX) &&
           sameDouble(basePoint.y, geometry.startY) && sameDouble(secPoint.y, geometry.endY);
}

DRW_DwgAc1024BlockNameProfile DRW_Block_Record::inspectAc1024DwgSourceName(
    const DRW_DwgAc1024PlanarSource &source,
    const DRW_DwgFramePublication &publication) const noexcept {
    using Profile = DRW_DwgAc1024BlockNameProfile;
    using dx_raster_wire::detail::Bits;
    const auto fail = Profile::Unmatched;
    if (source.kind != DRW_DwgAc1024PlanarSource::Kind::BlockRecord ||
        source.blockRecord != this || source.line || !source.body ||
        handle == DRW::NoHandle || handle != source.handle || tType != DRW::BLOCK_RECORD ||
        (source.offsetSpace != DRW_DwgFrameOffsetSpace::PhysicalFile &&
         source.offsetSpace != DRW_DwgFrameOffsetSpace::DecodedBuffer) ||
        publication.m_version != DRW::AC1024 || !publication.m_hasSourceLocation ||
        publication.m_handle != handle || publication.m_sourceOffset != source.offset ||
        publication.m_sourceMapOrdinal != source.ordinal ||
        publication.m_sourceOffsetSpace != source.offsetSpace ||
        publication.m_encodedType != DRW::DwgBlockRecordObjectType ||
        publication.m_resolvedType != DRW::DwgBlockRecordObjectType ||
        publication.m_isEntity || publication.m_isCustomClass ||
        publication.m_recordName != "block record" || !publication.m_className.empty() ||
        publication.m_classStreamOrdinal || !publication.m_controlHandles.empty() ||
        publication.m_carrier != DRW_DwgFramePublication::Carrier::Typed)
        return fail;
    const bool model = name == "*Model_Space";
    const bool paper = name == "*Paper_Space";
    if (!model && !paper) return fail;

    Profile profile = fail;
    std::uint32_t dataEnd = 0u, stringStart = 0u;
    // These exact pre-string prefixes are observed controls, not a claim to
    // classify arbitrary BLOCK_HEADER bodies. The self value is checked
    // separately below, so its one-byte payload may differ.
    bool prefixExplicit = false;
    if (model && source.body->size() == 51u && source.bodyBitSize == 88u) {
        profile = Profile::TerminatedSixZeroTail; dataEnd = 320u; stringStart = 75u;
        prefixExplicit = true;
    } else if (paper && source.body->size() == 48u && source.bodyBitSize == 72u) {
        profile = Profile::TerminatedSixZeroTail; dataEnd = 312u; stringStart = 67u;
        prefixExplicit = true;
    } else if (model && source.body->size() == 51u && source.bodyBitSize == 110u) {
        profile = Profile::UnterminatedNoTail; dataEnd = 298u; stringStart = 75u;
    } else if (paper && source.body->size() == 47u && source.bodyBitSize == 86u) {
        profile = Profile::UnterminatedNoTail; dataEnd = 290u; stringStart = 67u;
    } else if (model && source.body->size() == 49u && source.bodyBitSize == 94u) {
        profile = Profile::UnterminatedNoTail; dataEnd = 298u; stringStart = 75u;
        prefixExplicit = true;
    } else if (paper && source.body->size() == 46u && source.bodyBitSize == 78u) {
        profile = Profile::UnterminatedNoTail; dataEnd = 290u; stringStart = 67u;
        prefixExplicit = true;
    } else return fail;
    if (source.body->size() * 8u - source.bodyBitSize != dataEnd) return fail;
    const auto *bytes = source.body->data();
    Bits prefix{bytes, 0u, stringStart};
    const auto tag = prefix.take(2u);
    const auto type = tag == 0u ? prefix.take(8u) : 0u;
    const auto self = dx_raster_wire::detail::handle(prefix, 0u, 0u, true);
    if (!prefix.good || tag != 0u || type != DRW::DwgBlockRecordObjectType ||
        self.length != 1u || self.value != handle || prefix.pos != 26u)
        return fail;
    if (!dwg_ac1024_space_block_wire::matchesPrefix(bytes, stringStart,
            model, prefixExplicit, true)) return fail;
    try {
        dwgBuffer buffer(bytes, source.body->size());
        std::uint64_t start = 0u, end = 0u;
        if (!buffer.getR2007StringStreamBounds(dataEnd, start, end) ||
            start != stringStart || end != dataEnd - 17u)
            return fail;
        Bits footer{bytes, dataEnd - 17u, dataEnd};
        const auto expectedSize = profile == Profile::TerminatedSixZeroTail ? 228u : 206u;
        if (footer.little(2u) != expectedSize || footer.take(1u) != 1u || !footer.good)
            return fail;
        Bits strings{bytes, stringStart, dataEnd - 17u};
        const bool terminated = profile == Profile::TerminatedSixZeroTail;
        if (strings.take(2u) != 1u || strings.take(8u) != (terminated ? 13u : 12u))
            return fail;
        for (const char c : name)
            if (strings.little(2u) != static_cast<unsigned char>(c)) return fail;
        if ((terminated && strings.little(2u) != 0u) ||
            strings.take(2u) != 2u || strings.take(2u) != 2u ||
            (terminated && strings.take(6u) != 0u) || !strings.good || strings.pos != strings.end)
            return fail;
        return profile;
    } catch (...) { return fail; }
}

bool DRW_Block_Record::matchesAc1024DwgObservedRecord(
    const DRW_DwgAc1024PlanarSource &source,
    const DRW_DwgFramePublication &publication) const noexcept {
    using Profile = DRW_DwgAc1024BlockNameProfile;
    using dx_raster_wire::detail::Bits;
    if (!source.body || source.body->size() > 51u || !extData.empty() ||
        !appData.empty() || !reactorHandles.empty() || !pendingAppIdResolutions.empty() ||
        !pendingLayerRefResolutions.empty() || !previewData.empty() ||
        !insertHandles.empty() || entMap.size() > 1u || m_dwgHandleFieldSpans.size() > 6u ||
        !std::all_of(m_dwgHandleFieldSpans.begin(), m_dwgHandleFieldSpans.end(),
                     [](const DRW_DwgSubrecordRange &span) { return span.m_name.size() <= 16u; }))
        return false;
    const auto profile = inspectAc1024DwgSourceName(source, publication);
    if (profile == Profile::Unmatched) return false;
    const bool terminated = profile == Profile::TerminatedSixZeroTail;
    const bool model = name == "*Model_Space";
    const bool explicitXdict = terminated ||
        (model ? source.body->size() == 49u : source.body->size() == 46u);
    if (!hasDwgCommonLinkTail() || !publication.m_commonHandleDataValidated ||
        publication.m_commonLinkEvidence != DRW_DwgCommonLinkEvidence::Validated ||
        parentHandle == DRW::NoHandle || publication.m_parentHandle != parentHandle ||
        reactorCount() != 0 || publication.m_numReactors != 0 ||
        !publication.m_reactorHandles.empty() || extensionDictionaryFlag() != (explicitXdict ? 0u : 1u) ||
        publication.m_xDictFlag != extensionDictionaryFlag() || xDictHandle != DRW::NoHandle ||
        publication.m_xDictHandle != DRW::NoHandle || hasDataStorageBinaryData() ||
        entMap.size() != (model ? 1u : 0u) || block == DRW::NoHandle || endBlock == DRW::NoHandle ||
        (model && entMap.front() == DRW::NoHandle) ||
        (explicitXdict ? layoutHandle != DRW::NoHandle : layoutHandle == DRW::NoHandle))
        return false;
    try {
        // Reuse the ordinary typed decoder; the separate fixed-span checks
        // below close its intentionally permissive pre-handle/handle ends.
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        codec.resetAccumulatedDecodeIssues();
        dwgBuffer body(source.body->data(), source.body->size(), &codec);
        DRW_Block_Record parsed;
        if (!parsed.parseDwg(DRW::AC1024, &body, source.bodyBitSize) || !body.isGood() ||
            codec.accumulatedDecodeIssues() != 0u)
            return false;
        const auto sameDouble = [](double a, double b) noexcept {
            return std::memcmp(&a, &b, sizeof(a)) == 0;
        };
        const auto sameHandle = [](const dwgHandle &a, const dwgHandle &b) noexcept {
            return a.code == b.code && a.rawCode == b.rawCode && a.size == b.size &&
                   a.ref == b.ref && a.ref64 == b.ref64;
        };
        if (parsed.tType != tType || parsed.handle != handle || parsed.parentHandle != parentHandle ||
            !parsed.extData.empty() || !parsed.appData.empty() ||
            !parsed.pendingAppIdResolutions.empty() || !parsed.pendingLayerRefResolutions.empty() ||
            parsed.name != name || parsed.flags != flags || parsed.xrefUnloaded != xrefUnloaded ||
            parsed.xrefIndex != xrefIndex || !sameDouble(parsed.basePoint.x, basePoint.x) ||
            !sameDouble(parsed.basePoint.y, basePoint.y) || !sameDouble(parsed.basePoint.z, basePoint.z) ||
            parsed.xrefPath != xrefPath || parsed.description != description ||
            parsed.previewData != previewData || parsed.insUnits != insUnits ||
            parsed.canExplode != canExplode || parsed.blockScaling != blockScaling ||
            parsed.layoutHandle != layoutHandle || !sameHandle(parsed.xrefBlockHandle, xrefBlockHandle) ||
            parsed.insertCount != insertCount || parsed.insertHandles != insertHandles ||
            parsed.block != block || parsed.endBlock != endBlock || parsed.entMap != entMap ||
            parsed.firstEH != firstEH || parsed.lastEH != lastEH ||
            parsed.reactorHandles != reactorHandles || parsed.reactorCount() != reactorCount() ||
            parsed.xDictHandle != xDictHandle || parsed.extensionDictionaryFlag() != extensionDictionaryFlag() ||
            parsed.hasDataStorageBinaryData() != hasDataStorageBinaryData() ||
            parsed.oType != oType || parsed.objSize != objSize ||
            parsed.handleStreamBitSize != handleStreamBitSize ||
            parsed.m_dwgHandleFieldSpans.size() != m_dwgHandleFieldSpans.size())
            return false;
        for (std::size_t i = 0; i < m_dwgHandleFieldSpans.size(); ++i) {
            const auto &a = parsed.m_dwgHandleFieldSpans[i], &b = m_dwgHandleFieldSpans[i];
            if (a.m_name != b.m_name || a.m_startBit != b.m_startBit || a.m_bitSize != b.m_bitSize ||
                a.m_version != b.m_version || a.m_count != b.m_count ||
                a.m_parseComplete != b.m_parseComplete || a.m_rawHandleCode != b.m_rawHandleCode)
                return false;
        }
        const auto total = static_cast<std::uint32_t>(source.body->size() * 8u);
        Bits refs{source.body->data(), total - source.bodyBitSize, total};
        const auto token = [&](std::uint8_t role, std::uint8_t size, std::uint32_t expected) {
            const auto value = dx_raster_wire::detail::handle(refs, role, handle);
            return refs.good && value.role == role && value.length == size && value.value == expected;
        };
        if (!token(DRW::DwgSoftPointer, 1u, parentHandle) ||
            (explicitXdict && !token(DRW::DwgHardOwnership, 0u, 0u)) ||
            !token(DRW::DwgHardPointer, 0u, 0u) ||
            !token(DRW::DwgHardOwnership, 1u, block) ||
            (model && !token(DRW::DwgHardOwnership, explicitXdict ? 1u : 2u, entMap.front())) ||
            !token(DRW::DwgHardOwnership, 1u, endBlock) ||
            !token(DRW::DwgHardPointer, explicitXdict ? 0u : 2u, layoutHandle))
            return false;
        const auto padding = refs.end - refs.pos;
        return padding == (terminated ? 0u : 6u) && refs.take(padding) == 0u && refs.good;
    } catch (...) { return false; }
}
