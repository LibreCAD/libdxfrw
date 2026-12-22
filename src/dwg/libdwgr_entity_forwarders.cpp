/******************************************************************************
**  libDXFrw - Library to read/write DXF files (ascii & binary)              **
**                                                                           **
**  Copyright (C) 2011-2015 José F. Soriano, rallazz@gmail.com               **
**  Copyright (C) 2026 LibreCAD (librecad.org)                                **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/


#include "libdwgr_detail.h"

using drw_detail::DwgFrameExceptionScope;

// Simple forwarders share the exception boundary in encodeEntityForWrite.
// Guarded facades retain their own boundary around admission and publication.

bool dwgRW::writePoint(DRW_Point *ent) {
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeLine(DRW_Line *ent) {
    return encodeEntityForWrite(ent);
}

bool dwgRW::write3DLine(DRW_3DLine *ent) {
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeCircle(DRW_Circle *ent) {
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeArc(DRW_Arc *ent) {
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeEllipse(DRW_Ellipse *ent) {
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeText(DRW_Text *ent) {
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeRText(DRW_RText *ent) {
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeArcAlignedText(DRW_ArcAlignedText *ent) {
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeLWPolyline(DRW_LWPolyline *ent) {
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeRay(DRW_Ray *ent) {
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeXline(DRW_Xline *ent) {
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeTrace(DRW_Trace *ent) {
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeSolid(DRW_Solid *ent) {
    return encodeEntityForWrite(ent);
}

bool dwgRW::write3dface(DRW_3Dface *ent) {
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeMText(DRW_MText *ent) {
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeSpline(DRW_Spline *ent) {
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeHelix(DRW_Helix *ent) {
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeDimension(DRW_Dimension *ent) {
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeTolerance(DRW_Tolerance *ent) {
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeLight(DRW_Light *ent) {
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeCamera(DRW_Camera *ent) {
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeGeoPositionMarker(DRW_GeoPositionMarker *ent) {
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeSectionObject(DRW_SectionObject *ent) {
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeMLine(DRW_MLine *ent) {
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeLeader(DRW_Leader *ent) {
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeMLeader(DRW_MLeader *ent) {
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeViewport(DRW_Viewport *ent) {
    return encodeEntityForWrite(ent);
}

// SHAPE passthrough (no native LibreCAD entity).
bool dwgRW::writeShape(DRW_Shape *ent) {
    return encodeEntityForWrite(ent);
}

// OLE2FRAME passthrough (opaque payload preserved by encodeDwg).
bool dwgRW::writeOle2Frame(DRW_Ole2Frame *ent) {
    return encodeEntityForWrite(ent);
}

// Legacy OLEFRAME retains its bounded opaque payload for same-version replay.
bool dwgRW::writeOleFrame(DRW_OleFrame *ent) {
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeAttdef(DRW_Attdef *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (writer == nullptr || !writer->hasActiveBlockContent()) {
        markDwgWriteFailure();
        return recordWriteResult(WriteSkipKind::Entity, false);
    }
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeHatch(DRW_Hatch *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    const bool written = encodeEntityForWrite(ent);
    // A gradient is a semantic color payload, not an optional decoration. If
    // its supported CMC projection fails, fail the whole staged DWG write so
    // an adapter cannot publish the rest of the drawing with the HATCH
    // silently omitted. Non-gradient entity skip behavior remains unchanged.
    if (!written && ent != nullptr && ent->isGradient != 0)
        markDwgWriteFailure();
    return written;
}

bool dwgRW::writeMPolygon(DRW_MPolygon *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    const bool written = encodeEntityForWrite(ent);
    const bool hasFillColorState = ent != nullptr
        && (ent->fillColorAci < 0 || ent->fillColorAci > 256
            || ent->fillColorRgb != -1
            || !ent->fillColorName.empty()
            || !ent->fillColorBookName.empty());
    if (!written && ent != nullptr
        && (ent->isGradient != 0 || hasFillColorState))
        // Do not publish an otherwise successful drawing after an MPOLYGON's
        // required fill-color state was refused (e.g. a legacy target cannot
        // represent CMC names/RGB, or its scalar/RGB pair is inconsistent).
        markDwgWriteFailure();
    return written;
}

bool dwgRW::writeUnderlay(DRW_Underlay *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (ent == nullptr)
        return recordWriteResult(WriteSkipKind::Entity, false);
    // Entity custom class must be in CLASSES before the body is encoded.
    if (!registerUnderlayEntityClass(ent->kind))
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    return encodeEntityForWrite(ent);
}
