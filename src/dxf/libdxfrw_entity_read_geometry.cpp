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


#include "libdxfrw_detail.h"

bool dxfRW::processLWPolyline() {
    DRW_DBG("dxfRW::processLWPolyline");
    int code;
    DRW_LWPolyline pl;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!pl.validateDxf())
                return setError(DRW::BAD_CODE_PARSED);
            if (applyExt)
                pl.applyExtrusion();
            iface->addLWPolyline(pl);
            return true;  //found new entity or ENDSEC, terminate
        }

        if (!pl.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processPolyline() {
    DRW_DBG("dxfRW::processPolyline");
    int code;
    DRW_Polyline pl;
    dxfCompound::Decoder decoder(pl);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            const DxfEntityBoundary boundary = setEntityBoundary(code);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (boundary != DxfEntityBoundary::NextEntity
                || (!dxfKeywordEquals(nextentity, "VERTEX")
                    && !dxfKeywordEquals(nextentity, "SEQEND"))) {
                // POLYLINE owns a VERTEX...SEQEND chain.  A section or block
                // boundary before SEQEND is a truncated child sequence; do
                // not publish the parent with partial geometry.
                return setError(DRW::BAD_READ_ENTITIES);
            }
            // An empty linked sequence still owns its SEQEND. Do not invent a
            // vertex (or accept a section/block boundary in place of the footer).
            if (dxfKeywordEquals(nextentity, "VERTEX") && !processVertex(&pl))
                return false;
            if (!dxfKeywordEquals(nextentity, "SEQEND"))
                return setError(DRW::BAD_READ_ENTITIES);
            pl.seqEndEntity = std::make_shared<DRW_SeqEnd>();
            if (consumeEntityFooter(pl.seqEndEntity.get())
                    == DxfEntityBoundary::Error
                || !acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!decoder.finish())
                return setError(DRW::BAD_CODE_PARSED);
            if (applyExt)
                pl.applyExtrusion();
            iface->addPolyline(pl);
            return true;
        }

        if (!decoder.parseCode(code, reader)) { //parseCode just initialize the members of pl
            return setError(DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processVertex(DRW_Polyline *pl) {
    DRW_DBG("dxfRW::processVertex");
    int code;
    auto v = std::make_shared<DRW_Vertex>();
    dxfCompound::Decoder decoder(*v);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if(0 == code)  {
            const DxfEntityBoundary boundary = setEntityBoundary(code);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (boundary != DxfEntityBoundary::NextEntity)
                return setError(DRW::BAD_READ_ENTITIES);
            // POLYFACE face locations are geometrically irrelevant; their
            // signed indices define the primitive. Tolerate omitted/partial
            // ignored coordinates consistently, including a face-first file.
            // Coordinate children retain the existing paired-X/Y read policy.
            if (!decoder.finish(pl))
                return setError(DRW::BAD_CODE_PARSED);
            if (dxfKeywordEquals(nextentity, "SEQEND")) {
                pl->appendVertex(v);
                return true;  //found SEQEND no more vertex, terminate
            }
            if (dxfKeywordEquals(nextentity, "VERTEX")){
                pl->appendVertex(v);
                v = std::make_shared<DRW_Vertex>(); //another vertex
                decoder.reset(*v);
                continue;
            }
            return setError(DRW::BAD_READ_ENTITIES);
        }

        if (!decoder.parseCode(code, reader)) { //the members of v are reinitialized here
            return setError(DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processTolerance() {
    DRW_DBG("dxfRW::processTolerance");
    int code;
    DRW_Tolerance tol;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            iface->addTolerance(tol);
            return true;  //found new entity or ENDSEC, terminate
        }

        if (!tol.parseCode(code, reader)) {
            return setError(DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processText() {
    DRW_DBG("dxfRW::processText");
    int code;
    DRW_Text txt;
    bool hasText = false;
    bool hasInsertionX = false;
    bool hasInsertionY = false;
    bool hasHeight = false;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!hasText || !hasInsertionX || !hasInsertionY || !hasHeight)
                return setError(DRW::BAD_CODE_PARSED);
            if (applyExt)
                txt.applyExtrusion();
            iface->addText(txt);
            return true;  //found new entity or ENDSEC, terminate
        }

        hasText = hasText || code == 1;
        hasInsertionX = hasInsertionX || code == 10;
        hasInsertionY = hasInsertionY || code == 20;
        hasHeight = hasHeight || code == 40;

        if (!txt.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processMText() {
    DRW_DBG("dxfRW::processMText");
    int code;
    DRW_MText txt;
    bool hasText = false;
    bool hasInsertionX = false;
    bool hasInsertionY = false;
    bool hasHeight = false;
    // A legacy MTEXT column run reuses 48 (common linetype scale) and 50
    // (MTEXT rotation). Keep the ordered run outside the base MTEXT model.
    // Only the explicitly scoped, canonical order is decoded here.
    DRW_MTextLegacyColumns columns;
    std::shared_ptr<DRW_MTextLegacyColumns::Source> columnSource;
    bool inMTextSubclass = false, inEmbeddedObject = false, legacyColumns = false;
    bool sawSubclassMarker = false;
    bool preTypeColumnField = false;
    unsigned seenColumns = 0u;
    int remainingHeights = -1;
    constexpr unsigned requiredColumns = 0x3fu; // 75,76,78,79,48,49
    constexpr std::size_t maxColumnGroups = 4103u;
    const auto appendColumn = [&](int groupCode, double value) {
        if (!std::isfinite(value))
            return false;
        if (!columnSource) {
            columnSource = std::make_shared<DRW_MTextLegacyColumns::Source>();
            columnSource->retainedLease = std::make_shared<DxfReadRetainedLease>(reader->retainedByteBudget());
        }
        if (columnSource->groups.size() >= maxColumnGroups) return false;
        const std::size_t previous = sizeof(DRW_MTextLegacyColumns::Source)
            + columnSource->groups.size() * sizeof(DRW_MTextLegacyColumns::Group);
        if (!columnSource->retainedLease->resizeTo(previous + sizeof(DRW_MTextLegacyColumns::Group)))
            return false;
        try {
            columnSource->groups.push_back({groupCode, value});
        } catch (...) {
            (void)columnSource->retainedLease->resizeTo(previous);
            throw;
        }
        return true;
    };
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!hasText || !hasInsertionX || !hasInsertionY || !hasHeight)
                return setError(DRW::BAD_CODE_PARSED);
            if (legacyColumns && (remainingHeights > 0 || seenColumns != requiredColumns))
                return setError(DRW::BAD_CODE_PARSED);
            if (!txt.finalizeDxfColumnObject())
                return setError(DRW::BAD_CODE_PARSED);
            txt.updateAngle();
            if (legacyColumns) {
                columnSource->version = reader->getSourceVersion();
                columnSource->binary = reader->isBinary();
                columns.columnSource = std::move(columnSource);
                static_cast<DRW_MText&>(columns) = std::move(txt);
                iface->addMText(columns);
            } else {
                iface->addMText(txt);
            }
            return true;  //found new entity or ENDSEC, terminate
        }

        if (legacyColumns && remainingHeights > 0 && code != 50)
            return setError(DRW::BAD_CODE_PARSED);
        if (code == 100) {
            const auto marker = reader->getStringView();
            sawSubclassMarker = true;
            inMTextSubclass = marker == "AcDbMText";
        } else if (code == 101 && reader->getStringView() == "Embedded Object") {
            if (legacyColumns) return setError(DRW::BAD_CODE_PARSED);
            inEmbeddedObject = true;
        } else if (code >= 1000) {
            if (legacyColumns && remainingHeights > 0)
                return setError(DRW::BAD_CODE_PARSED);
            inMTextSubclass = false;
            inEmbeddedObject = false;
        }
        if (!inEmbeddedObject && inMTextSubclass && !legacyColumns
            && (code == 76 || code == 78 || code == 79 || code == 48 || code == 49))
            preTypeColumnField = true;
        if (!inEmbeddedObject && inMTextSubclass && code == 75 && !legacyColumns) {
            if (preTypeColumnField) return setError(DRW::BAD_CODE_PARSED);
            legacyColumns = true;
        }
        if (legacyColumns && !inEmbeddedObject && inMTextSubclass) {
            unsigned bit = 0u;
            if (code == 75) bit = 0x01u;
            else if (code == 76) bit = 0x02u;
            else if (code == 78) bit = 0x04u;
            else if (code == 79) bit = 0x08u;
            else if (code == 48) bit = 0x10u;
            else if (code == 49) bit = 0x20u;
            if (bit != 0u) {
                if ((seenColumns & bit) != 0u || remainingHeights >= 0)
                    return setError(DRW::BAD_CODE_PARSED);
                const double value = bit <= 0x08u ? static_cast<double>(reader->getInt32()) : reader->getDouble();
                if ((code == 75 && (value < 0 || value > 2))
                    || (code == 76 && (value < 0 || value > 4096))
                    || ((code == 78 || code == 79) && value != 0 && value != 1)
                    || !appendColumn(code, value)) return setError(DRW::BAD_CODE_PARSED);
                seenColumns |= bit;
                continue;
            }
            if (code == 50) {
                const double value = reader->getDouble();
                if (seenColumns != requiredColumns || !appendColumn(code, value))
                    return setError(DRW::BAD_CODE_PARSED);
                if (remainingHeights < 0) {
                    if (value < 1.0 || value > 4096.0 || std::floor(value) != value)
                        return setError(DRW::BAD_CODE_PARSED);
                    remainingHeights = static_cast<int>(value);
                } else if (remainingHeights == 0) {
                    return setError(DRW::BAD_CODE_PARSED);
                } else {
                    --remainingHeights;
                }
                continue;
            }
        } else if (!inEmbeddedObject && !sawSubclassMarker && code == 75) {
            return setError(DRW::BAD_CODE_PARSED);
        }

        hasText = hasText || code == 1 || code == 3;
        hasInsertionX = hasInsertionX || code == 10;
        hasInsertionY = hasInsertionY || code == 20;
        hasHeight = hasHeight || code == 40;

        if (!txt.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processRText() {
    DRW_DBG("dxfRW::processRText");
    int code;
    DRW_RText txt;
    bool hasText = false;
    bool hasInsertionX = false;
    bool hasInsertionY = false;
    bool hasHeight = false;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!hasText || !hasInsertionX || !hasInsertionY || !hasHeight)
                return setError(DRW::BAD_CODE_PARSED);
            iface->addText(txt);
            return true;  //found new entity or ENDSEC, terminate
        }

        hasText = hasText || code == 1;
        hasInsertionX = hasInsertionX || code == 10;
        hasInsertionY = hasInsertionY || code == 20;
        hasHeight = hasHeight || code == 40;

        if (!txt.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processCamera() {
    DRW_DBG("dxfRW::processCamera");
    int code;
    DRW_Camera camera;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (code == 0) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            iface->addCamera(camera);
            return true;
        }
        if (!camera.parseCode(code, reader))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processLight() {
    DRW_DBG("dxfRW::processLight");
    int code;
    DRW_Light light;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (code == 0) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            iface->addLight(light);
            return true;
        }
        if (!light.parseCode(code, reader))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processGeoPositionMarker() {
    DRW_DBG("dxfRW::processGeoPositionMarker");
    int code;
    DRW_GeoPositionMarker marker;
    DRW_RawDxfObject raw;
    bool readingEmbeddedMText = false;
    bool embeddedBaseXSeen = false;
    bool embeddedBaseYSeen = false;
    bool embeddedHeightSeen = false;
    bool embeddedTextSeen = false;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (code == 0) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (marker.m_enableFrameText != (marker.mtext != nullptr)
                || (marker.mtext != nullptr
                    && (!embeddedBaseXSeen || !embeddedBaseYSeen
                        || !embeddedHeightSeen || !embeddedTextSeen)))
                return setError(DRW::BAD_CODE_PARSED);
            if (marker.mtext != nullptr)
                marker.mtext->updateAngle();
            if (!validateCapturedRawDxfObject(raw, binFile, reader->classifierProfile()))
                return setError(DRW::BAD_CODE_PARSED);
            marker.handle = raw.handle;
            marker.parentHandle = raw.parentHandle;
            iface->addGeoPositionMarker(marker);
            iface->addRawDxfEntity(raw);
            return true;
        }

        if (code == 101 && reader->getStringView() == "Embedded Object") {
            if (readingEmbeddedMText || marker.mtext != nullptr
                || !captureRawGroup(raw, code, /*validateHandles=*/true))
                return setError(DRW::BAD_CODE_PARSED);
            try {
                marker.mtext = std::make_unique<DRW_MText>();
            } catch (...) {
                return setError(DRW::BAD_CODE_PARSED);
            }
            marker.mtext->m_dxfOrientationScope.mode =
                DRW_MText::DxfOrientationScope::Mode::EmbeddedAttributeMText;
            readingEmbeddedMText = true;
            continue;
        }

        // Embedded MTEXT uses ordinary entity group codes after its 101
        // marker. XDATA is the outer GEO marker tail in the supported profile;
        // the complete source record remains available for raw replay.
        if (readingEmbeddedMText
            && ((code == 100
                 && reader->getStringView() == "AcDbGeoPositionMarker")
                || code >= 1000))
            readingEmbeddedMText = false;
        if (readingEmbeddedMText) {
            if (!captureRawGroup(raw, code, /*validateHandles=*/true))
                return setError(DRW::BAD_CODE_PARSED);
            switch (code) {
            case 10:
                if (embeddedBaseXSeen)
                    return setError(DRW::BAD_CODE_PARSED);
                embeddedBaseXSeen = true;
                break;
            case 20:
                if (embeddedBaseYSeen)
                    return setError(DRW::BAD_CODE_PARSED);
                embeddedBaseYSeen = true;
                break;
            case 40:
                if (embeddedHeightSeen)
                    return setError(DRW::BAD_CODE_PARSED);
                embeddedHeightSeen = true;
                break;
            case 1:
            case 3:
                embeddedTextSeen = true;
                break;
            default:
                break;
            }
            if (!marker.mtext->parseCode(code, reader))
                return setError(DRW::BAD_CODE_PARSED);
            continue;
        }

        if (code == 102) {
            if (!captureRawDxfApplicationGroup(raw, marker))
                return setError(DRW::BAD_CODE_PARSED);
            continue;
        }
        if (!captureRawGroup(raw, code, /*validateHandles=*/true)
            || raw.groups.empty()
            || !marker.parseDxfVariant(raw.groups.back())) {
            return setError(DRW::BAD_CODE_PARSED);
        }
    }
    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processSectionObject() {
    DRW_DBG("dxfRW::processSectionObject");
    int code;
    DRW_SectionObject section;
    DRW_RawDxfObject raw;
    bool inSectionBody = false;
    bool hasRawOnlyColor = false;
    struct VertexCursor {
        std::size_t count = 0u;
        int expected = 0;
        unsigned mask = 0u;
        bool countSeen = false;
    } vertices, backVertices;
    const auto complete = [](const VertexCursor& cursor) {
        return (cursor.mask == 0u || (cursor.mask & 2u) != 0u)
            && (!cursor.countSeen
                || cursor.count == static_cast<std::size_t>(cursor.expected));
    };
    const auto coordinate = [this](VertexCursor& cursor, unsigned component) {
        if (!std::isfinite(reader->getDouble()))
            return false;
        if (component == 1u) {
            if ((cursor.mask != 0u && (cursor.mask & 2u) == 0u)
                || cursor.count >= DRW_SectionObject::kMaxVertices)
                return false;
            ++cursor.count;
            cursor.mask = 1u;
            return true;
        }
        if ((cursor.mask & 1u) == 0u || (cursor.mask & component) != 0u)
            return false;
        cursor.mask |= component;
        return true;
    };
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (code == 0) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!complete(vertices) || !complete(backVertices)
                || section.m_verts.size() != vertices.count
                || section.m_blVerts.size() != backVertices.count
                || section.m_verts.size() > DRW_SectionObject::kMaxVertices
                || section.m_blVerts.size() > DRW_SectionObject::kMaxVertices)
                return setError(DRW::BAD_CODE_PARSED);
            if (!validateCapturedRawDxfObject(raw, binFile, reader->classifierProfile()))
                return setError(DRW::BAD_CODE_PARSED);
            if (hasRawOnlyColor) {
                const auto* policy = dynamic_cast<const DRW_DxfSectionObjectRaw411Policy*>(iface);
                if (policy == nullptr || !policy->wantsDxfSectionObjectRaw411Only()) {
                    recordOperationDiagnostic(
                        DRW::OperationPhase::Entities,
                        DRW::OperationCause::ValidationFailure,
                        "sectionobject-411-raw-only",
                        "SECTIONOBJECT group 411 requires the explicit raw-only callback policy; its typed color projection is incomplete",
                        0, false, section.handle, section.handle != DRW::NoHandle);
                    return setError(DRW::BAD_CODE_PARSED);
                }
                iface->addRawDxfEntity(raw);
                return true;
            }
            iface->addSectionObject(section);
            iface->addRawDxfEntity(raw);
            return true;
        }
        if (code == 100)
            inSectionBody = reader->getStringView() == "AcDbSection";
        if (code == 411 && inSectionBody)
            hasRawOnlyColor = true;
        if (inSectionBody && (code == 92 || code == 93)) {
            VertexCursor& cursor = code == 92 ? vertices : backVertices;
            const int count = reader->getInt32();
            if (cursor.countSeen || count < 0
                || static_cast<std::size_t>(count) > DRW_SectionObject::kMaxVertices
                || !captureRawGroup(raw, code, /*validateHandles=*/true))
                return setError(DRW::BAD_CODE_PARSED);
            cursor.expected = count;
            cursor.countSeen = true;
            continue;
        }
        if (inSectionBody) {
            VertexCursor* cursor = nullptr;
            unsigned component = 0u;
            if (code == 11 || code == 21 || code == 31) {
                cursor = &vertices;
                component = code == 11 ? 1u : code == 21 ? 2u : 4u;
            } else if (code == 12 || code == 22 || code == 32) {
                cursor = &backVertices;
                component = code == 12 ? 1u : code == 22 ? 2u : 4u;
            }
            if (cursor != nullptr && !coordinate(*cursor, component))
                return setError(DRW::BAD_CODE_PARSED);
        }
        if (!captureAndParseRawDxfGroup(raw, code, section))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processArcAlignedText() {
    DRW_DBG("dxfRW::processArcAlignedText");
    int code;
    DRW_ArcAlignedText txt;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            txt.applyArcApproximation();
            iface->addText(txt);
            return true;  //found new entity or ENDSEC, terminate
        }

        if (!txt.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processHatch() {
    DRW_DBG("dxfRW::processHatch");
    int code;
    DRW_Hatch hatch;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!hatch.validateDxf())
                return setError(DRW::BAD_CODE_PARSED);
            iface->addHatch(&hatch);
            return true;  //found new entity or ENDSEC, terminate
        }

        if (!hatch.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
}
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processSpline() {
    DRW_DBG("dxfRW::processSpline");
    int code;
    DRW_Spline sp;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!sp.validateDxf())
                return setError(DRW::BAD_CODE_PARSED);
            iface->addSpline(&sp);
            return true;  //found new entity or ENDSEC, terminate
        }

        if (!sp.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
}
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processHelix() {
    DRW_DBG("dxfRW::processHelix");
    int code;
    DRW_Helix helix;
    bool hasHelixSubclass = false;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            // The spline base data cannot establish an AcDbHelix record.
            if (!hasHelixSubclass || !helix.validateDxf())
                return setError(DRW::BAD_CODE_PARSED);
            iface->addHelix(&helix);
            return true;
        }

        if (code == 100 && reader->getStringView() == "AcDbHelix")
            hasHelixSubclass = true;
        if (!helix.parseCode(code, reader)) {
            return setError(DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}
