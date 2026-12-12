/******************************************************************************
**  libDXFrw - Library to read/write DXF files (ascii & binary)              **
**                                                                           **
**  Copyright (C) 2016-2022 A. Stebich (librecad@mail.lordofbikes.de)        **
**  Copyright (C) 2011-2015 José F. Soriano, rallazz@gmail.com               **
**  Copyright (C) 2026 LibreCAD (librecad.org)                                **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <typeinfo>
#include <type_traits>
#include <utility>
#include <vector>
#include "drw_entities.h"
#include "drw_dxf_extrusion.h"
#include "intern/dxfreader.h"
#include "intern/dxf_hex.h"
#include "intern/dxfnumber.h"
#include "intern/dxfparserlimits.h"
#include "intern/dxfvalue.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/dxftransparency.h"
#include "intern/drw_textcodec.h"
#include "intern/drw_dbg.h"
#include "intern/drw_reserve.h"
#include "intern/dwg_fixed_handles.h"
#include "intern/dwg_tablecontent.h"
#include "intern/dwghatchboundary.h"
#include "intern/dwgreader.h"
#include "intern/dwgsafety.h"
#include "intern/dwg_appdata.h"


#include "drw_entities_detail.h"
#include "drw_entities_surfaces_detail.h"





bool DRW_ExtrudedSurface::parseCode(
        int code, const std::unique_ptr<dxfReader>& reader) {
    switch (code) {
    case 100: {
        const std::string_view marker = reader->getStringView();
        if (marker == "AcDbExtrudedSurface")
            m_dxfInSubtype = true;
        else if (marker == "AcDbModelerGeometry"
                 || marker == "AcDbSurface")
            m_dxfInSubtype = false;
        break;
    }
    case 90:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        {
            const std::int32_t value = reader->getInt32();
            if (value < 0)
                return false;
            if (!m_dxfClassIdSeen) {
                classId = static_cast<std::uint32_t>(value);
                m_dxfClassIdSeen = true;
            } else if (!m_dxfDataSizeSeen) {
                if (static_cast<std::size_t>(value) >
                    DRW::kMaxDxfBinaryPayloadBytes)
                    return false;
                m_dxfDeclaredDataSize = static_cast<std::uint32_t>(value);
                m_dxfDataSizeSeen = true;
            } else {
                return false;
            }
        }
        break;
    case 310:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        {
            const std::string_view hex = reader->getStringView();
            if ((hex.size() & 1u) != 0u)
                return false;
            const std::size_t byteCount = hex.size() / 2u;
            if ((m_dxfDataSizeSeen
                 && (dxfBinaryData.size() > m_dxfDeclaredDataSize
                     || byteCount > m_dxfDeclaredDataSize
                                        - dxfBinaryData.size()))
                || !appendHexBytesChecked(dxfBinaryData, hex,
                                          DRW::kMaxDxfBinaryPayloadBytes))
                return false;
        }
        break;
    case 10:
        sweepVector.x = reader->getDouble();
        break;
    case 20:
        sweepVector.y = reader->getDouble();
        break;
    case 30:
        sweepVector.z = reader->getDouble();
        break;
    case 11:
        referenceVector.x = reader->getDouble();
        break;
    case 21:
        referenceVector.y = reader->getDouble();
        break;
    case 31:
        referenceVector.z = reader->getDouble();
        break;
    case 40:
        if (m_dxfExtrudedTransformCount >= extrudedTransform.size())
            return false;
        extrudedTransform[m_dxfExtrudedTransformCount++] = reader->getDouble();
        break;
    case 41:
        // Code 41 is not part of the AcDbExtrudedSurface mapping. Keep an
        // unexpected value out of the common entity state.
        return false;
    case 42:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        draftAngle = reader->getDouble();
        break;
    case 43:
        draftStartDistance = reader->getDouble();
        break;
    case 44:
        draftEndDistance = reader->getDouble();
        break;
    case 45:
        twistAngle = reader->getDouble();
        break;
    case 46:
        if (m_dxfSweepTransformCount >= sweepEntityTransform.size())
            return false;
        sweepEntityTransform[m_dxfSweepTransformCount++] = reader->getDouble();
        break;
    case 47:
        if (m_dxfPathTransformCount >= pathEntityTransform.size())
            return false;
        pathEntityTransform[m_dxfPathTransformCount++] = reader->getDouble();
        break;
    case 48:
        scaleFactor = reader->getDouble();
        break;
    case 49:
        alignAngle = reader->getDouble();
        break;
    case 70:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        {
            const std::int32_t value = reader->getInt32();
            if (value < 0 || value > 3)
                return false;
            sweepAlignmentFlags = value;
        }
        break;
    case 71:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        {
            const std::int32_t value = reader->getInt32();
            if (value < 0
                || value > std::numeric_limits<std::int16_t>::max())
                return false;
            pathFlags = value;
        }
        break;
    case 290:
        if (!readDxfBool(reader, solid))
            return false;
        break;
    case 292:
        if (!readDxfBool(reader, alignStart))
            return false;
        break;
    case 293:
        if (!readDxfBool(reader, bank))
            return false;
        break;
    case 294:
        if (!readDxfBool(reader, basePointSet))
            return false;
        break;
    case 295:
        if (!readDxfBool(reader, sweepEntityTransformComputed))
            return false;
        break;
    case 296:
        if (!readDxfBool(reader, pathEntityTransformComputed))
            return false;
        break;
    default:
        return DRW_Surface::parseCode(code, reader);
    }
    return true;
}

bool DRW_ExtrudedSurface::finalizeDxf() const {
    return m_dxfInSubtype && m_dxfClassIdSeen
        && (!m_dxfDataSizeSeen
            || dxfBinaryData.size() == m_dxfDeclaredDataSize)
        && (m_dxfDataSizeSeen || dxfBinaryData.empty())
        && (m_dxfExtrudedTransformCount == 0
            || m_dxfExtrudedTransformCount == extrudedTransform.size())
        && (m_dxfSweepTransformCount == 0
            || m_dxfSweepTransformCount == sweepEntityTransform.size())
        && (m_dxfPathTransformCount == 0
            || m_dxfPathTransformCount == pathEntityTransform.size())
        && finiteSurfaceCoord(sweepVector)
        && finiteSurfaceCoord(referenceVector)
        && finiteSurfaceMatrix(extrudedTransform)
        && finiteSurfaceMatrix(sweepEntityTransform)
        && finiteSurfaceMatrix(pathEntityTransform)
        && std::isfinite(draftAngle) && std::isfinite(draftStartDistance)
        && std::isfinite(draftEndDistance) && std::isfinite(twistAngle)
        && std::isfinite(scaleFactor) && std::isfinite(alignAngle);
}

bool DRW_SweptSurface::parseCode(
        int code, const std::unique_ptr<dxfReader>& reader) {
    switch (code) {
    case 100: {
        const std::string_view marker = reader->getStringView();
        if (marker == "AcDbSweptSurface")
            m_dxfInSubtype = true;
        else if (marker == "AcDbModelerGeometry"
                 || marker == "AcDbSurface")
            m_dxfInSubtype = false;
        break;
    }
    case 90:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        m_dxfTypedFieldSeen = true;
        {
            const std::int32_t value = reader->getInt32();
            if (value < 0)
                return false;
            if (!m_dxfSweepEntityIdSeen) {
                sweepEntityId = static_cast<std::uint32_t>(value);
                m_dxfSweepEntityIdSeen = true;
            } else if (!m_dxfSweepDataSizeSeen) {
                if (static_cast<std::size_t>(value) >
                    DRW::kMaxDxfBinaryPayloadBytes)
                    return false;
                m_dxfSweepDataSize = static_cast<std::uint32_t>(value);
                m_dxfSweepDataSizeSeen = true;
            } else if (!m_dxfPathEntityIdSeen
                       && sweepData.size() == m_dxfSweepDataSize) {
                pathEntityId = static_cast<std::uint32_t>(value);
                m_dxfPathEntityIdSeen = true;
            } else if (!m_dxfPathDataSizeSeen
                       && m_dxfPathEntityIdSeen) {
                if (static_cast<std::size_t>(value) >
                    DRW::kMaxDxfBinaryPayloadBytes)
                    return false;
                m_dxfPathDataSize = static_cast<std::uint32_t>(value);
                m_dxfPathDataSizeSeen = true;
            } else {
                return false;
            }
        }
        break;
    case 91:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        if (m_dxfPathEntityIdSeen)
            return false;
        m_dxfTypedFieldSeen = true;
        {
            const std::int32_t value = reader->getInt32();
            if (value < 0
                || (m_dxfSweepDataSizeSeen
                    && sweepData.size() != m_dxfSweepDataSize))
                return false;
            pathEntityId = static_cast<std::uint32_t>(value);
            m_dxfPathEntityIdSeen = true;
        }
        break;
    case 310: {
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        m_dxfTypedFieldSeen = true;
        const std::string_view hex = reader->getStringView();
        if ((hex.size() & 1u) != 0u)
            return false;
        auto& destination = m_dxfPathEntityIdSeen ? pathData : sweepData;
        const bool hasDeclaredSize = m_dxfPathEntityIdSeen
            ? m_dxfPathDataSizeSeen : m_dxfSweepDataSizeSeen;
        const std::uint32_t declaredSize = m_dxfPathEntityIdSeen
            ? m_dxfPathDataSize : m_dxfSweepDataSize;
        const std::size_t byteCount = hex.size() / 2u;
        if (hasDeclaredSize
            && (destination.size() > declaredSize
                || byteCount > declaredSize - destination.size()))
            return false;
        if (!appendHexBytesChecked(destination, hex,
                                   DRW::kMaxDxfBinaryPayloadBytes))
            return false;
        break;
    }
    case 11:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        m_dxfTypedFieldSeen = true;
        referenceVector.x = reader->getDouble();
        break;
    case 21:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        m_dxfTypedFieldSeen = true;
        referenceVector.y = reader->getDouble();
        break;
    case 31:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        m_dxfTypedFieldSeen = true;
        referenceVector.z = reader->getDouble();
        break;
    case 40:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        m_dxfTypedFieldSeen = true;
        if (m_dxfSweepTransformCount >= sweepEntityTransformed.size())
            return false;
        sweepEntityTransformed[m_dxfSweepTransformCount++] = reader->getDouble();
        break;
    case 41:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        m_dxfTypedFieldSeen = true;
        if (m_dxfPathTransformCount >= pathEntityTransformed.size())
            return false;
        pathEntityTransformed[m_dxfPathTransformCount++] = reader->getDouble();
        break;
    case 42:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        m_dxfTypedFieldSeen = true;
        draftAngle = reader->getDouble();
        break;
    case 43:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        m_dxfTypedFieldSeen = true;
        draftStartDistance = reader->getDouble();
        break;
    case 44:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        m_dxfTypedFieldSeen = true;
        draftEndDistance = reader->getDouble();
        break;
    case 45:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        m_dxfTypedFieldSeen = true;
        twistAngle = reader->getDouble();
        break;
    case 46:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        m_dxfTypedFieldSeen = true;
        if (m_dxfSweepEntityTransformedCount >= sweepEntityTransform.size())
            return false;
        sweepEntityTransform[m_dxfSweepEntityTransformedCount++] =
            reader->getDouble();
        break;
    case 47:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        m_dxfTypedFieldSeen = true;
        if (m_dxfPathEntityTransformedCount >= pathEntityTransform.size())
            return false;
        pathEntityTransform[m_dxfPathEntityTransformedCount++] =
            reader->getDouble();
        break;
    case 48:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        m_dxfTypedFieldSeen = true;
        scaleFactor = reader->getDouble();
        break;
    case 49:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        m_dxfTypedFieldSeen = true;
        alignAngle = reader->getDouble();
        break;
    case 70:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        m_dxfTypedFieldSeen = true;
        {
            const std::int32_t value = reader->getInt32();
            if (value < 0 || value > 3)
                return false;
            sweepAlignmentFlags = value;
        }
        break;
    case 71:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        m_dxfTypedFieldSeen = true;
        {
            const std::int32_t value = reader->getInt32();
            if (value < 0
                || value > std::numeric_limits<std::int16_t>::max())
                return false;
            pathFlags = value;
        }
        break;
    case 290:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        m_dxfTypedFieldSeen = true;
        if (!readDxfBool(reader, solid))
            return false;
        break;
    case 292:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        m_dxfTypedFieldSeen = true;
        if (!readDxfBool(reader, alignStart))
            return false;
        break;
    case 293:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        m_dxfTypedFieldSeen = true;
        if (!readDxfBool(reader, bank))
            return false;
        break;
    case 294:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        m_dxfTypedFieldSeen = true;
        if (!readDxfBool(reader, basePointSet))
            return false;
        break;
    case 295:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        m_dxfTypedFieldSeen = true;
        if (!readDxfBool(reader, sweepEntityTransformComputed))
            return false;
        break;
    case 296:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        m_dxfTypedFieldSeen = true;
        if (!readDxfBool(reader, pathEntityTransformComputed))
            return false;
        break;
    default:
        return DRW_Surface::parseCode(code, reader);
    }
    return true;
}

bool DRW_SweptSurface::finalizeDxf() const {
    if (!m_dxfTypedFieldSeen)
        return true;
    return m_dxfInSubtype && m_dxfSweepEntityIdSeen
        && m_dxfPathEntityIdSeen
        && (!m_dxfSweepDataSizeSeen
            || sweepData.size() == m_dxfSweepDataSize)
        && (!m_dxfPathDataSizeSeen
            || pathData.size() == m_dxfPathDataSize)
        && (m_dxfSweepTransformCount == 0
            || m_dxfSweepTransformCount == sweepEntityTransformed.size())
        && (m_dxfPathTransformCount == 0
            || m_dxfPathTransformCount == pathEntityTransformed.size())
        && (m_dxfSweepEntityTransformedCount == 0
            || m_dxfSweepEntityTransformedCount == sweepEntityTransform.size())
        && (m_dxfPathEntityTransformedCount == 0
            || m_dxfPathEntityTransformedCount == pathEntityTransform.size())
        && finiteSurfaceCoord(referenceVector)
        && finiteSurfaceMatrix(sweepEntityTransformed)
        && finiteSurfaceMatrix(pathEntityTransformed)
        && finiteSurfaceMatrix(sweepEntityTransform)
        && finiteSurfaceMatrix(pathEntityTransform)
        && std::isfinite(draftAngle) && std::isfinite(draftStartDistance)
        && std::isfinite(draftEndDistance) && std::isfinite(twistAngle)
        && std::isfinite(scaleFactor) && std::isfinite(alignAngle);
}

bool DRW_LoftedSurface::parseCode(
        int code, const std::unique_ptr<dxfReader>& reader) {
    switch (code) {
    case 100: {
        const std::string_view marker = reader->getStringView();
        if (marker == "AcDbLoftedSurface")
            m_dxfInSubtype = true;
        else if (marker == "AcDbModelerGeometry"
                 || marker == "AcDbSurface")
            m_dxfInSubtype = false;
        break;
    }
    case 40:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        m_dxfTypedFieldSeen = true;
        if (m_dxfTransformCount >= loftEntityTransform.size())
            return false;
        loftEntityTransform[m_dxfTransformCount++] = reader->getDouble();
        break;
    case 70:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        m_dxfTypedFieldSeen = true;
        planeNormalLoftingType = reader->getInt32();
        break;
    case 41:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        m_dxfTypedFieldSeen = true;
        startDraftAngle = reader->getDouble();
        break;
    case 42:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        m_dxfTypedFieldSeen = true;
        endDraftAngle = reader->getDouble();
        break;
    case 43:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        m_dxfTypedFieldSeen = true;
        startDraftMagnitude = reader->getDouble();
        break;
    case 44:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        m_dxfTypedFieldSeen = true;
        endDraftMagnitude = reader->getDouble();
        break;
    case 90: {
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        if (m_dxfReferenceTokenCount >= kMaxReferenceTokenCount)
            return false;
        if (!reader->chargeTypedVariantNode())
            return false;
        const std::int32_t value = reader->getInt32();
        if (value < 0 || static_cast<std::size_t>(value)
                              > kMaxReferenceTokenCount)
            return false;
        m_dxfTypedFieldSeen = true;
        dxfReferenceData.emplace_back(90, value);
        ++m_dxfReferenceTokenCount;
        break;
    }
    case 310: {
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        if (m_dxfReferenceTokenCount >= kMaxReferenceTokenCount
            || !reader->chargeTypedVariantNode())
            return false;
        const std::string_view hex = reader->getStringView();
        if ((hex.size() & 1u) != 0u)
            return false;
        const std::size_t byteCount = hex.size() / 2u;
        if (byteCount > kMaxReferenceDataSize
            || m_dxfReferenceDataSize
                   > kMaxReferenceDataSize - byteCount)
            return false;
        std::vector<std::uint8_t> decoded;
        if (!decodeHexBytes(hex, decoded))
            return false;
        m_dxfTypedFieldSeen = true;
        dxfReferenceData.emplace_back(310, std::move(decoded));
        m_dxfReferenceDataSize += dxfReferenceData.back().binary()->size();
        ++m_dxfReferenceTokenCount;
        break;
    }
    case 290:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        if (!readDxfBool(reader, arcLengthParameterization))
            return false;
        m_dxfTypedFieldSeen = true;
        break;
    case 291:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        if (!readDxfBool(reader, noTwist))
            return false;
        m_dxfTypedFieldSeen = true;
        break;
    case 292:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        if (!readDxfBool(reader, alignDirection))
            return false;
        m_dxfTypedFieldSeen = true;
        break;
    case 293:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        if (!readDxfBool(reader, simpleSurfaces))
            return false;
        m_dxfTypedFieldSeen = true;
        break;
    case 294:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        if (!readDxfBool(reader, closedSurfaces))
            return false;
        m_dxfTypedFieldSeen = true;
        break;
    case 295:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        if (!readDxfBool(reader, solid))
            return false;
        m_dxfTypedFieldSeen = true;
        break;
    case 296:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        if (!readDxfBool(reader, ruledSurface))
            return false;
        m_dxfTypedFieldSeen = true;
        break;
    case 297:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        if (!readDxfBool(reader, virtualGuide))
            return false;
        m_dxfTypedFieldSeen = true;
        break;
    case 5:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        if (!reader->isValidHandleString())
            return false;
        m_dxfTypedFieldSeen = true;
        pathCurveHandle = reader->getHandleString();
        break;
    default:
        return DRW_Surface::parseCode(code, reader);
    }
    return true;
}

bool DRW_LoftedSurface::finalizeDxf() const {
    if (!m_dxfTypedFieldSeen)
        return true;
    return m_dxfInSubtype
        && (m_dxfTransformCount == 0
            || m_dxfTransformCount == loftEntityTransform.size())
        && finiteSurfaceMatrix(loftEntityTransform)
        && std::isfinite(startDraftAngle)
        && std::isfinite(endDraftAngle)
        && std::isfinite(startDraftMagnitude)
        && std::isfinite(endDraftMagnitude);
}

bool DRW_NurbsSurface::parseCode(
        int code, const std::unique_ptr<dxfReader>& reader) {
    switch (code) {
    case 100: {
        const std::string_view marker = reader->getStringView();
        if (marker == "AcDbNurbSurface")
            m_dxfInSubtype = true;
        else if (marker == "AcDbModelerGeometry"
                 || marker == "AcDbSurface")
            m_dxfInSubtype = false;
        break;
    }
    case 170:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        {
            const std::int32_t value = reader->getInt32();
            if (value < 0
                || value > std::numeric_limits<std::int16_t>::max())
                return false;
            short170 = static_cast<std::uint16_t>(value);
            m_dxfTypedFieldSeen = true;
        }
        break;
    case 290:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        if (!readDxfBool(reader, cvHullDisplay))
            return false;
        m_dxfTypedFieldSeen = true;
        break;
    case 10:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        uvec1.x = reader->getDouble();
        m_dxfCoordinateMask[0] |= 1;
        m_dxfTypedFieldSeen = true;
        break;
    case 20:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        uvec1.y = reader->getDouble();
        m_dxfCoordinateMask[0] |= 2;
        m_dxfTypedFieldSeen = true;
        break;
    case 30:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        uvec1.z = reader->getDouble();
        m_dxfCoordinateMask[0] |= 4;
        m_dxfTypedFieldSeen = true;
        break;
    case 11:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        vvec1.x = reader->getDouble();
        m_dxfCoordinateMask[1] |= 1;
        m_dxfTypedFieldSeen = true;
        break;
    case 21:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        vvec1.y = reader->getDouble();
        m_dxfCoordinateMask[1] |= 2;
        m_dxfTypedFieldSeen = true;
        break;
    case 31:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        vvec1.z = reader->getDouble();
        m_dxfCoordinateMask[1] |= 4;
        m_dxfTypedFieldSeen = true;
        break;
    case 12:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        uvec2.x = reader->getDouble();
        m_dxfCoordinateMask[2] |= 1;
        m_dxfTypedFieldSeen = true;
        break;
    case 22:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        uvec2.y = reader->getDouble();
        m_dxfCoordinateMask[2] |= 2;
        m_dxfTypedFieldSeen = true;
        break;
    case 32:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        uvec2.z = reader->getDouble();
        m_dxfCoordinateMask[2] |= 4;
        m_dxfTypedFieldSeen = true;
        break;
    case 13:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        vvec2.x = reader->getDouble();
        m_dxfCoordinateMask[3] |= 1;
        m_dxfTypedFieldSeen = true;
        break;
    case 23:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        vvec2.y = reader->getDouble();
        m_dxfCoordinateMask[3] |= 2;
        m_dxfTypedFieldSeen = true;
        break;
    case 33:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        vvec2.z = reader->getDouble();
        m_dxfCoordinateMask[3] |= 4;
        m_dxfTypedFieldSeen = true;
        break;
    default:
        return DRW_Surface::parseCode(code, reader);
    }
    return true;
}

bool DRW_NurbsSurface::finalizeDxf() const {
    if (!m_dxfTypedFieldSeen)
        return true;
    const bool coordinatesSeen = std::any_of(
        m_dxfCoordinateMask.begin(), m_dxfCoordinateMask.end(),
        [](std::uint8_t mask) { return mask != 0; });
    if (!m_dxfInSubtype
        || (coordinatesSeen && std::any_of(
                m_dxfCoordinateMask.begin(), m_dxfCoordinateMask.end(),
                [](std::uint8_t mask) { return mask != 7; }))) {
        return false;
    }
    return std::all_of(m_dxfCoordinateMask.begin(), m_dxfCoordinateMask.end(),
                       [](std::uint8_t mask) { return mask == 0 || mask == 7; })
        && std::isfinite(uvec1.x) && std::isfinite(uvec1.y)
        && std::isfinite(uvec1.z) && std::isfinite(vvec1.x)
        && std::isfinite(vvec1.y) && std::isfinite(vvec1.z)
        && std::isfinite(uvec2.x) && std::isfinite(uvec2.y)
        && std::isfinite(uvec2.z) && std::isfinite(vvec2.x)
        && std::isfinite(vvec2.y) && std::isfinite(vvec2.z);
}

bool DRW_RevolvedSurface::parseCode(
        int code, const std::unique_ptr<dxfReader>& reader) {
    switch (code) {
    case 100: {
        const std::string_view marker = reader->getStringView();
        if (marker == "AcDbRevolvedSurface")
            m_dxfInSubtype = true;
        else if (marker == "AcDbModelerGeometry"
                 || marker == "AcDbSurface")
            m_dxfInSubtype = false;
        break;
    }
    case 310:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        {
            const std::string_view hex = reader->getStringView();
            if ((hex.size() & 1u) != 0u)
                return false;
            const std::size_t byteCount = hex.size() / 2u;
            if ((m_dxfDataSizeSeen
                 && (dxfBinaryData.size() > m_dxfDeclaredDataSize
                     || byteCount > m_dxfDeclaredDataSize
                                        - dxfBinaryData.size()))
                || !appendHexBytesChecked(dxfBinaryData, hex,
                                          DRW::kMaxDxfBinaryPayloadBytes))
                return false;
        }
        break;
    case 90:
        if (!m_dxfInSubtype)
            return DRW_Surface::parseCode(code, reader);
        if (!m_dxfIdSeen) {
            const std::int32_t value = reader->getInt32();
            if (value < 0)
                return false;
            id = static_cast<std::uint32_t>(value);
            m_dxfIdSeen = true;
        } else {
            const std::int32_t value = reader->getInt32();
            if (value < 0 || static_cast<std::size_t>(value) >
                                 DRW::kMaxDxfBinaryPayloadBytes
                || m_dxfDataSizeSeen)
                return false;
            m_dxfDeclaredDataSize = static_cast<std::uint32_t>(value);
            m_dxfDataSizeSeen = true;
        }
        break;
    case 10:
        axisPoint.x = reader->getDouble();
        break;
    case 20:
        axisPoint.y = reader->getDouble();
        break;
    case 30:
        axisPoint.z = reader->getDouble();
        break;
    case 11:
        axisVector.x = reader->getDouble();
        break;
    case 21:
        axisVector.y = reader->getDouble();
        break;
    case 31:
        axisVector.z = reader->getDouble();
        break;
    case 40:
        revolveAngle = reader->getDouble();
        break;
    case 41:
        startAngle = reader->getDouble();
        break;
    case 42:
        if (m_dxfTransformCount >= transform.size())
            return false;
        transform[m_dxfTransformCount++] = reader->getDouble();
        break;
    case 43:
        draftAngle = reader->getDouble();
        break;
    case 44:
        draftStartDistance = reader->getDouble();
        break;
    case 45:
        draftEndDistance = reader->getDouble();
        break;
    case 46:
        twistAngle = reader->getDouble();
        break;
    case 290:
        if (!readDxfBool(reader, solid))
            return false;
        break;
    case 291:
        if (!readDxfBool(reader, closeToAxis))
            return false;
        break;
    default:
        return DRW_Surface::parseCode(code, reader);
    }
    return true;
}

bool DRW_RevolvedSurface::finalizeDxf() const {
    return m_dxfInSubtype && m_dxfIdSeen
        && (!m_dxfDataSizeSeen
            || dxfBinaryData.size() == m_dxfDeclaredDataSize)
        && (m_dxfDataSizeSeen || dxfBinaryData.empty())
        && (m_dxfTransformCount == 0
            || m_dxfTransformCount == transform.size())
        && finiteSurfaceCoord(axisPoint) && finiteSurfaceCoord(axisVector)
        && finiteSurfaceMatrix(transform)
        && std::isfinite(revolveAngle) && std::isfinite(startAngle)
        && std::isfinite(draftAngle) && std::isfinite(draftStartDistance)
        && std::isfinite(draftEndDistance) && std::isfinite(twistAngle);
}

void DRW_Surface::resetDwgState() {
    DRW_Entity::reset();
    uIsolines = 0;
    vIsolines = 0;
    modelerFormatVersion = 0;
    acisEmpty = false;
    acisVersion = 0;
    rawAcisData.clear();
    dxfPayloadChunks.clear();
    hasRawDwgBody = false;
    rawDwgBodyBitSize = 0;
    rawDwgBodyVersion = DRW::UNKNOWNV;
    crossSectionHandles.clear();
    guideCurveHandles.clear();
    dwgClassNum = 0;
    dwgPayloadDecoded = false;
    m_wireframe = DRW_AcisBrep();
    m_wireframeDecoded = false;

    const auto identity = [] {
        return std::array<double, DRW_ExtrudedSurface::kTransformSize>{
            1.0, 0.0, 0.0, 0.0,
            0.0, 1.0, 0.0, 0.0,
            0.0, 0.0, 1.0, 0.0,
            0.0, 0.0, 0.0, 1.0};
    };
    switch (eType) {
    case DRW::EXTRUDEDSURFACE: {
        auto *surface = static_cast<DRW_ExtrudedSurface *>(this);
        surface->classId = 0;
        surface->dxfBinaryData.clear();
        surface->sweepVector = DRW_Coord{0.0, 0.0, 0.0};
        surface->extrudedTransform = identity();
        surface->sweepEntityTransform = identity();
        surface->pathEntityTransform = identity();
        surface->draftAngle = 0.0;
        surface->draftStartDistance = 0.0;
        surface->draftEndDistance = 0.0;
        surface->twistAngle = 0.0;
        surface->scaleFactor = 0.0;
        surface->alignAngle = 0.0;
        surface->solid = false;
        surface->sweepAlignmentFlags = 0;
        surface->pathFlags = 0;
        surface->alignStart = false;
        surface->bank = false;
        surface->basePointSet = false;
        surface->sweepEntityTransformComputed = false;
        surface->pathEntityTransformComputed = false;
        surface->referenceVector = DRW_Coord{0.0, 0.0, 0.0};
        break;
    }
    case DRW::REVOLVEDSURFACE: {
        auto *surface = static_cast<DRW_RevolvedSurface *>(this);
        surface->classId = 0;
        surface->id = 0;
        surface->dxfBinaryData.clear();
        surface->axisPoint = DRW_Coord{0.0, 0.0, 0.0};
        surface->axisVector = DRW_Coord{0.0, 0.0, 0.0};
        surface->revolveAngle = 0.0;
        surface->startAngle = 0.0;
        surface->transform = identity();
        surface->draftAngle = 0.0;
        surface->draftStartDistance = 0.0;
        surface->draftEndDistance = 0.0;
        surface->twistAngle = 0.0;
        surface->solid = false;
        surface->closeToAxis = false;
        break;
    }
    case DRW::SWEPTSURFACE: {
        auto *surface = static_cast<DRW_SweptSurface *>(this);
        surface->classVersion = 0;
        surface->sweepEntityId = 0;
        surface->sweepData.clear();
        surface->pathEntityId = 0;
        surface->pathData.clear();
        surface->sweepEntityTransform = identity();
        surface->pathEntityTransform = identity();
        surface->draftAngle = 0.0;
        surface->draftStartDistance = 0.0;
        surface->draftEndDistance = 0.0;
        surface->twistAngle = 0.0;
        surface->scaleFactor = 1.0;
        surface->alignAngle = 0.0;
        surface->sweepEntityTransformed = identity();
        surface->pathEntityTransformed = identity();
        surface->solid = false;
        surface->sweepAlignmentFlags = 0;
        surface->pathFlags = 0;
        surface->alignStart = false;
        surface->bank = false;
        surface->basePointSet = false;
        surface->sweepEntityTransformComputed = false;
        surface->pathEntityTransformComputed = false;
        surface->referenceVector = DRW_Coord{0.0, 0.0, 0.0};
        break;
    }
    case DRW::LOFTEDSURFACE: {
        auto *surface = static_cast<DRW_LoftedSurface *>(this);
        surface->loftEntityTransform = identity();
        surface->planeNormalLoftingType = 0;
        surface->startDraftAngle = 0.0;
        surface->endDraftAngle = 0.0;
        surface->startDraftMagnitude = 0.0;
        surface->endDraftMagnitude = 0.0;
        surface->arcLengthParameterization = false;
        surface->noTwist = true;
        surface->alignDirection = true;
        surface->simpleSurfaces = true;
        surface->closedSurfaces = false;
        surface->solid = false;
        surface->ruledSurface = false;
        surface->virtualGuide = false;
        surface->numCrossSections = 0;
        surface->numGuideCurves = 0;
        surface->dxfReferenceData.clear();
        surface->pathCurveHandle = 0;
        break;
    }
    case DRW::NURBSURFACE: {
        auto *surface = static_cast<DRW_NurbsSurface *>(this);
        surface->short170 = 0;
        surface->cvHullDisplay = false;
        surface->uvec1 = DRW_Coord{0.0, 0.0, 0.0};
        surface->vvec1 = DRW_Coord{0.0, 0.0, 0.0};
        surface->uvec2 = DRW_Coord{0.0, 0.0, 0.0};
        surface->vvec2 = DRW_Coord{0.0, 0.0, 0.0};
        break;
    }
    default:
        break;
    }
}

bool DRW_Surface::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs) {
    resetDwgState();
    dwgBuffer *sourceBuf = buf;
    auto fail = [this, sourceBuf]() {
        if (sourceBuf != nullptr)
            sourceBuf->invalidate();
        resetDwgState();
        return false;
    };
    if (sourceBuf == nullptr)
        return fail();

    dwgBuffer bodyProbe = sourceBuf->forkIndependent();
    dwgBuffer stringProbe = sourceBuf->forkIndependent();
    dwgBuffer *stringStream = version > DRW::AC1018 ? &stringProbe : nullptr;
    if (!DRW_Entity::parseDwg(version, &bodyProbe, stringStream, bs))
        return fail();
    buf = &bodyProbe;
    const std::uint64_t bodyStartBit = currentDwgBit(buf);

    // Surface bodies are opaque here, but their bounded bytes still carry the
    // ACIS payload and must be available for rendering and metadata replay.
    std::uint64_t bodyEndBit = bodyStartBit;
    if (!entityBodyDataEndBit(
            stringStream != nullptr ? *stringStream : bodyProbe,
            version, objSize, bodyEndBit))
        return fail();
    if (bodyEndBit < bodyStartBit)
        return fail();
    if (bodyEndBit > bodyStartBit
        && bodyEndBit - bodyStartBit > std::numeric_limits<std::uint32_t>::max())
        return fail();
    hasRawDwgBody = bodyEndBit > bodyStartBit;
    rawDwgBodyBitSize = static_cast<std::uint32_t>(
        bodyEndBit >= bodyStartBit ? bodyEndBit - bodyStartBit : 0);
    rawDwgBodyVersion = version;
    dwgClassNum = oType >= 0 ? static_cast<std::uint16_t>(oType) : 0;
    dwgPayloadDecoded = false;
    crossSectionHandles.clear();
    guideCurveHandles.clear();
    if (bodyEndBit > bodyStartBit
        && !copyDwgBitRange(*buf, bodyStartBit, bodyEndBit, rawAcisData)) {
        return fail();
    }

    // When has_ds_data is set, the bounded body is an inline DataStorage/SAB
    // payload. Keep it opaque, matching the cross-project reader contract;
    // interpreting its bytes as subtype fields can fabricate counts and make
    // a valid surface fail while reading a nonexistent handle tail.
    if (bodyEndBit > bodyStartBit && !hasDsData) {
        SurfaceDwgPayloadInfo payload;
        if (readSurfaceDwgPayload(
                rawAcisData, bodyEndBit - bodyStartBit, version, eType,
                surfaceHasModelerFormatVersion(eType),
                surfaceModelerFormatVersionLimit(eType), payload)) {
            acisEmpty = payload.acisEmpty;
            acisVersion = payload.acisVersion;
            modelerFormatVersion = payload.modelerFormatVersion;
            uIsolines = payload.uIsolines;
            vIsolines = payload.vIsolines;
            if (payload.extrudedFieldsValid
                && eType == DRW::EXTRUDEDSURFACE) {
                auto *extruded = static_cast<DRW_ExtrudedSurface *>(this);
                extruded->sweepVector = payload.extrudedSweepVector;
                extruded->extrudedTransform = payload.extrudedTransform;
                extruded->sweepEntityTransform =
                    payload.extrudedSweepEntityTransform;
                extruded->pathEntityTransform =
                    payload.extrudedPathEntityTransform;
                extruded->draftAngle = payload.extrudedDraftAngle;
                extruded->draftStartDistance =
                    payload.extrudedDraftStartDistance;
                extruded->draftEndDistance = payload.extrudedDraftEndDistance;
                extruded->twistAngle = payload.extrudedTwistAngle;
                extruded->scaleFactor = payload.extrudedScaleFactor;
                extruded->alignAngle = payload.extrudedAlignAngle;
                extruded->solid = payload.extrudedSolid;
                extruded->sweepAlignmentFlags =
                    payload.extrudedSweepAlignmentFlags;
                extruded->pathFlags = payload.extrudedPathFlags;
                extruded->alignStart = payload.extrudedAlignStart;
                extruded->bank = payload.extrudedBank;
                extruded->basePointSet = payload.extrudedBasePointSet;
                extruded->sweepEntityTransformComputed =
                    payload.extrudedSweepEntityTransformComputed;
                extruded->pathEntityTransformComputed =
                    payload.extrudedPathEntityTransformComputed;
                extruded->referenceVector = payload.extrudedReferenceVector;
            }
            if (payload.sweptFieldsValid && eType == DRW::SWEPTSURFACE) {
                auto *swept = static_cast<DRW_SweptSurface *>(this);
                swept->classVersion = payload.sweptClassVersion;
                swept->sweepEntityId = payload.sweptEntityId;
                swept->sweepData = payload.sweptData;
                swept->pathEntityId = payload.sweptPathEntityId;
                swept->pathData = payload.sweptPathData;
                swept->sweepEntityTransform = payload.sweptEntityTransform;
                swept->pathEntityTransform = payload.sweptPathEntityTransform;
                swept->draftAngle = payload.sweptDraftAngle;
                swept->draftStartDistance = payload.sweptDraftStartDistance;
                swept->draftEndDistance = payload.sweptDraftEndDistance;
                swept->twistAngle = payload.sweptTwistAngle;
                swept->scaleFactor = payload.sweptScaleFactor;
                swept->alignAngle = payload.sweptAlignAngle;
                swept->solid = payload.sweptSolid;
                swept->sweepAlignmentFlags = payload.sweptAlignmentFlags;
                swept->pathFlags = payload.sweptPathFlags;
                swept->alignStart = payload.sweptAlignStart;
                swept->bank = payload.sweptBank;
                swept->basePointSet = payload.sweptBasePointSet;
                swept->sweepEntityTransformComputed =
                    payload.sweptEntityTransformComputed;
                swept->pathEntityTransformComputed =
                    payload.sweptPathEntityTransformComputed;
                swept->referenceVector = payload.sweptReferenceVector;
            }
            if (payload.loftedFieldsValid && eType == DRW::LOFTEDSURFACE) {
                auto *lofted = static_cast<DRW_LoftedSurface *>(this);
                lofted->loftEntityTransform = payload.loftedEntityTransform;
                lofted->planeNormalLoftingType =
                    payload.loftedPlaneNormalLoftingType;
                lofted->startDraftAngle = payload.loftedStartDraftAngle;
                lofted->endDraftAngle = payload.loftedEndDraftAngle;
                lofted->startDraftMagnitude =
                    payload.loftedStartDraftMagnitude;
                lofted->endDraftMagnitude = payload.loftedEndDraftMagnitude;
                lofted->arcLengthParameterization =
                    payload.loftedArcLengthParameterization;
                lofted->noTwist = payload.loftedNoTwist;
                lofted->alignDirection = payload.loftedAlignDirection;
                lofted->simpleSurfaces = payload.loftedSimpleSurfaces;
                lofted->closedSurfaces = payload.loftedClosedSurfaces;
                lofted->solid = payload.loftedSolid;
                lofted->ruledSurface = payload.loftedRuledSurface;
                lofted->virtualGuide = payload.loftedVirtualGuide;
                lofted->numCrossSections = payload.loftedNumCrossSections;
                lofted->numGuideCurves = payload.loftedNumGuideCurves;
            }
            if (payload.nurbsFieldsValid && eType == DRW::NURBSURFACE) {
                auto *nurbs = static_cast<DRW_NurbsSurface *>(this);
                nurbs->short170 = payload.nurbsShort170;
                nurbs->cvHullDisplay = payload.nurbsCvHullDisplay;
                nurbs->uvec1 = payload.nurbsUvec1;
                nurbs->vvec1 = payload.nurbsVvec1;
                nurbs->uvec2 = payload.nurbsUvec2;
                nurbs->vvec2 = payload.nurbsVvec2;
            }
            dwgPayloadDecoded = true;
            if (payload.revolvedFieldsValid
                && eType == DRW::REVOLVEDSURFACE) {
                auto *revolved = static_cast<DRW_RevolvedSurface *>(this);
                revolved->classId = payload.revolvedClassId;
                revolved->id = payload.revolvedId;
                revolved->axisPoint = payload.revolvedAxisPoint;
                revolved->axisVector = payload.revolvedAxisVector;
                revolved->revolveAngle = payload.revolvedAngle;
                revolved->startAngle = payload.revolvedStartAngle;
                revolved->transform = payload.revolvedTransform;
                revolved->draftAngle = payload.revolvedDraftAngle;
                revolved->draftStartDistance = payload.revolvedDraftStartDistance;
                revolved->draftEndDistance = payload.revolvedDraftEndDistance;
                revolved->twistAngle = payload.revolvedTwistAngle;
                revolved->solid = payload.revolvedSolid;
                revolved->closeToAxis = payload.revolvedCloseToAxis;
            }
        }
    }

    // R13-R2004 keep the handle stream inline; seek to the documented body
    // boundary before the common handle parser. R2007+ performs that seek in
    // parseDwgEntHandle() itself.
    dwgBuffer handleProbe = bodyProbe.forkIndependent();
    if (version <= DRW::AC1018 && bodyEndBit > bodyStartBit) {
        if (!handleProbe.setPosition(bodyEndBit >> 3))
            return fail();
        handleProbe.setBitPos(static_cast<std::uint8_t>(bodyEndBit & 7u));
        if (!handleProbe.isGood())
            return fail();
    }
    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs,
                               handleEndBit))
        return fail();
    if (!DRW_Entity::parseDwgEntHandle(version, &handleProbe, true,
                                       handleEndBit)
        || !handleProbe.isGood())
        return fail();
    std::vector<std::uint32_t> parsedCrossSectionHandles;
    std::vector<std::uint32_t> parsedGuideCurveHandles;
    std::uint32_t parsedPathCurveHandle = 0;
    const auto readHandleList = [&](std::int32_t count,
                                    std::vector<std::uint32_t>& values) {
        if (count < 0
            || count > static_cast<std::int32_t>(
                DRW_LoftedSurface::kMaxReferenceTokenCount)
            || !DRW::reserve(values, count))
            return false;
        for (std::int32_t i = 0; i < count; ++i) {
            dwgHandle value;
            if (!readBoundedDwgHandle(handleProbe, handleEndBit, handle, true,
                                      value))
                return false;
            values.push_back(value.ref);
        }
        return true;
    };
    if (eType == DRW::LOFTEDSURFACE && dwgPayloadDecoded) {
        auto *lofted = static_cast<DRW_LoftedSurface *>(this);
        if (!readHandleList(lofted->numCrossSections,
                            parsedCrossSectionHandles)
            || !readHandleList(lofted->numGuideCurves,
                               parsedGuideCurveHandles))
            return fail();
        dwgHandle pathCurve;
        if (!readBoundedDwgHandle(handleProbe, handleEndBit, handle, true,
                                  pathCurve))
            return fail();
        parsedPathCurveHandle = pathCurve.ref;
    }
    if (!handleProbe.isGood())
        return fail();
    crossSectionHandles = std::move(parsedCrossSectionHandles);
    guideCurveHandles = std::move(parsedGuideCurveHandles);
    if (eType == DRW::LOFTEDSURFACE)
        static_cast<DRW_LoftedSurface *>(this)->pathCurveHandle =
            parsedPathCurveHandle;
    *sourceBuf = handleProbe;
    return true;
}

bool DRW_Surface::encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs,
                             dwgBufferW *strBuf, dwgBufferW *handleBuf) {
    (void)bs;
    if (buf == nullptr || version < DRW::AC1021 || dwgClassNum == 0)
        return false;

    // The public discriminator selects the subtype-specific fields below.
    // Check it against the runtime object before any static_cast or common
    // body write, so a rejected callback can safely be corrected and retried
    // with the same handle. The historical base DRW_Surface plane profile is
    // still valid, alongside the concrete DRW_PlaneSurface subtype.
    bool runtimeTypeMatches = false;
    switch (eType) {
    case DRW::PLANESURFACE:
        runtimeTypeMatches = typeid(*this) == typeid(DRW_Surface)
            || dynamic_cast<const DRW_PlaneSurface *>(this) != nullptr;
        break;
    case DRW::EXTRUDEDSURFACE:
        runtimeTypeMatches = dynamic_cast<const DRW_ExtrudedSurface *>(this)
            != nullptr;
        break;
    case DRW::REVOLVEDSURFACE:
        runtimeTypeMatches = dynamic_cast<const DRW_RevolvedSurface *>(this)
            != nullptr;
        break;
    case DRW::SWEPTSURFACE:
        runtimeTypeMatches = dynamic_cast<const DRW_SweptSurface *>(this)
            != nullptr;
        break;
    case DRW::LOFTEDSURFACE:
        runtimeTypeMatches = dynamic_cast<const DRW_LoftedSurface *>(this)
            != nullptr;
        break;
    case DRW::NURBSURFACE:
        runtimeTypeMatches = dynamic_cast<const DRW_NurbsSurface *>(this)
            != nullptr;
        break;
    default:
        return false;
    }
    if (!runtimeTypeMatches)
        return false;

    const auto validBitShort = [](int value) {
        return value >= 0
            && value <= std::numeric_limits<std::uint16_t>::max();
    };
    const auto validCount = [](std::int32_t value, std::size_t limit) {
        return value >= 0 && static_cast<std::size_t>(value) <= limit;
    };
    const auto validTypedPayload = [&]() {
        if (!acisEmpty && !rawAcisData.empty())
            return false;
        if (surfaceHasModelerFormatVersion(eType)
            && (!validBitShort(modelerFormatVersion)
                || (eType == DRW::LOFTEDSURFACE
                    && modelerFormatVersion
                        > surfaceModelerFormatVersionLimit(eType))))
            return false;
        if (!validBitShort(uIsolines) || !validBitShort(vIsolines))
            return false;

        switch (eType) {
        case DRW::EXTRUDEDSURFACE: {
            const auto *surface = static_cast<const DRW_ExtrudedSurface *>(this);
            return std::isfinite(surface->draftAngle)
                && std::isfinite(surface->draftStartDistance)
                && std::isfinite(surface->draftEndDistance)
                && std::isfinite(surface->twistAngle)
                && std::isfinite(surface->scaleFactor)
                && std::isfinite(surface->alignAngle)
                && finiteSurfaceCoord(surface->referenceVector)
                && finiteSurfaceCoord(surface->sweepVector)
                && validBitShort(surface->sweepAlignmentFlags)
                && validBitShort(surface->pathFlags)
                && finiteSurfaceMatrix(surface->extrudedTransform)
                && finiteSurfaceMatrix(surface->sweepEntityTransform)
                && finiteSurfaceMatrix(surface->pathEntityTransform);
        }
        case DRW::LOFTEDSURFACE: {
            const auto *surface = static_cast<const DRW_LoftedSurface *>(this);
            return std::isfinite(surface->startDraftAngle)
                && std::isfinite(surface->endDraftAngle)
                && std::isfinite(surface->startDraftMagnitude)
                && std::isfinite(surface->endDraftMagnitude)
                && validCount(surface->numCrossSections,
                              DRW_LoftedSurface::kMaxReferenceTokenCount)
                && validCount(surface->numGuideCurves,
                              DRW_LoftedSurface::kMaxReferenceTokenCount)
                && surface->crossSectionHandles.size()
                    == static_cast<std::size_t>(surface->numCrossSections)
                && surface->guideCurveHandles.size()
                    == static_cast<std::size_t>(surface->numGuideCurves)
                && finiteSurfaceMatrix(surface->loftEntityTransform);
        }
        case DRW::REVOLVEDSURFACE: {
            const auto *surface = static_cast<const DRW_RevolvedSurface *>(this);
            return surface->classId <= std::numeric_limits<std::int32_t>::max()
                && surface->id <= std::numeric_limits<std::int32_t>::max()
                && finiteSurfaceCoord(surface->axisPoint)
                && finiteSurfaceCoord(surface->axisVector)
                && std::isfinite(surface->revolveAngle)
                && std::isfinite(surface->startAngle)
                && std::isfinite(surface->draftAngle)
                && std::isfinite(surface->draftStartDistance)
                && std::isfinite(surface->draftEndDistance)
                && std::isfinite(surface->twistAngle)
                && finiteSurfaceMatrix(surface->transform);
        }
        case DRW::SWEPTSURFACE: {
            const auto *surface = static_cast<const DRW_SweptSurface *>(this);
            return surface->classVersion <= 10
                && surface->sweepEntityId
                    <= std::numeric_limits<std::int32_t>::max()
                && surface->pathEntityId
                    <= std::numeric_limits<std::int32_t>::max()
                && surface->sweepData.size()
                    <= DRW_SweptSurface::kMaxSweepDataSize
                && surface->pathData.size()
                    <= DRW_SweptSurface::kMaxSweepDataSize
                && std::isfinite(surface->draftAngle)
                && std::isfinite(surface->draftStartDistance)
                && std::isfinite(surface->draftEndDistance)
                && std::isfinite(surface->twistAngle)
                && std::isfinite(surface->scaleFactor)
                && std::isfinite(surface->alignAngle)
                && finiteSurfaceCoord(surface->referenceVector)
                && validBitShort(surface->sweepAlignmentFlags)
                && validBitShort(surface->pathFlags)
                && finiteSurfaceMatrix(surface->sweepEntityTransform)
                && finiteSurfaceMatrix(surface->pathEntityTransform);
        }
        case DRW::NURBSURFACE:
            if (version < DRW::AC1027)
                return true;
            {
                const auto *surface = static_cast<const DRW_NurbsSurface *>(this);
                return finiteSurfaceCoord(surface->uvec1)
                    && finiteSurfaceCoord(surface->vvec1)
                    && finiteSurfaceCoord(surface->uvec2)
                    && finiteSurfaceCoord(surface->vvec2);
            }
        case DRW::PLANESURFACE:
            return true;
        default:
            return false;
        }
    };

    if (hasRawDwgBody && rawDwgBodyVersion == version) {
        if (rawDwgBodyBitSize == 0
            || rawDwgBodyBitSize > surfaceRawBitCapacity(rawAcisData))
            return false;
    } else if (!validTypedPayload()) {
        return false;
    }
    return encodeEntityDwgTransaction(
        oType, buf, strBuf, handleBuf,
        [&](dwgBufferW *body, dwgBufferW *strings,
            dwgBufferW *handles) {
        if (!encodeDwgCommon(version, body, strings))
            return false;

        if (hasRawDwgBody && rawDwgBodyVersion == version) {
            if (!putSurfaceRawBits(body, rawAcisData, rawDwgBodyBitSize))
                return false;
        } else {
            // DXF ACIS/SAB bytes are not the bit-packed DWG ACTION_3DSOLID body.
            // Do not place them directly into a DWG object. Native ACIS emission
            // remains a separate conversion step; empty modeler bodies are valid
            // and allow metadata-only surfaces to round-trip safely.
            if (!acisEmpty && !rawAcisData.empty())
                return false;
            body->putBit(1); // ACTION_3DSOLID: no ACIS body

            const bool hasModelerFormat = surfaceHasModelerFormatVersion(eType);
            if (hasModelerFormat) {
                if (modelerFormatVersion < 0
                    || modelerFormatVersion > 0xFFFF
                    || (eType == DRW::LOFTEDSURFACE && modelerFormatVersion > 3))
                    return false;
                body->putBitShort(static_cast<std::uint16_t>(modelerFormatVersion));
            }
            if (uIsolines < 0 || uIsolines > 0xFFFF
                || vIsolines < 0 || vIsolines > 0xFFFF)
                return false;
            body->putBitShort(static_cast<std::uint16_t>(uIsolines));
            body->putBitShort(static_cast<std::uint16_t>(vIsolines));

            auto putCoord = [&](const DRW_Coord& value) {
                if (!finiteSurfaceCoord(value))
                    return false;
                body->put3BitDouble(value);
                return true;
            };
            auto putBool = [&](bool value) { body->putBit(value ? 1 : 0); };
            auto putCount = [&](std::int32_t value, std::size_t limit) {
                return value >= 0 && static_cast<std::size_t>(value) <= limit;
            };

            switch (eType) {
            case DRW::EXTRUDEDSURFACE: {
                const auto *surface = static_cast<const DRW_ExtrudedSurface *>(this);
                if (!std::isfinite(surface->draftAngle)
                    || !std::isfinite(surface->draftStartDistance)
                    || !std::isfinite(surface->draftEndDistance)
                    || !std::isfinite(surface->twistAngle)
                    || !std::isfinite(surface->scaleFactor)
                    || !std::isfinite(surface->alignAngle)
                    || !finiteSurfaceCoord(surface->referenceVector)
                    || !finiteSurfaceCoord(surface->sweepVector)
                    || surface->sweepAlignmentFlags < 0
                    || surface->sweepAlignmentFlags > 0xFFFF
                    || surface->pathFlags < 0 || surface->pathFlags > 0xFFFF
                    || !finiteSurfaceMatrix(surface->sweepEntityTransform)
                    || !finiteSurfaceMatrix(surface->pathEntityTransform))
                    return false;
                body->putBitDouble(surface->draftAngle);
                body->putBitDouble(surface->draftStartDistance);
                body->putBitDouble(surface->draftEndDistance);
                body->putBitDouble(surface->twistAngle);
                body->putBitDouble(surface->scaleFactor);
                body->putBitDouble(surface->alignAngle);
                // The matrices were validated above; emit them in their specified
                // position after SweepOptions' scalar fields.
                for (double value : surface->sweepEntityTransform)
                    body->putBitDouble(value);
                for (double value : surface->pathEntityTransform)
                    body->putBitDouble(value);
                putBool(surface->solid);
                body->putBitShort(static_cast<std::uint16_t>(surface->sweepAlignmentFlags));
                body->putBitShort(static_cast<std::uint16_t>(surface->pathFlags));
                putBool(surface->alignStart);
                putBool(surface->bank);
                putBool(surface->basePointSet);
                putBool(surface->sweepEntityTransformComputed);
                putBool(surface->pathEntityTransformComputed);
                if (!finiteSurfaceCoord(surface->referenceVector)
                    || !finiteSurfaceCoord(surface->sweepVector)
                    || !finiteSurfaceMatrix(surface->extrudedTransform))
                    return false;
                putCoord(surface->referenceVector);
                putCoord(surface->sweepVector);
                for (double value : surface->extrudedTransform)
                    body->putBitDouble(value);
                break;
            }
            case DRW::LOFTEDSURFACE: {
                const auto *surface = static_cast<const DRW_LoftedSurface *>(this);
                if (!std::isfinite(surface->startDraftAngle)
                    || !std::isfinite(surface->endDraftAngle)
                    || !std::isfinite(surface->startDraftMagnitude)
                    || !std::isfinite(surface->endDraftMagnitude)
                    || !putCount(surface->numCrossSections,
                                 DRW_LoftedSurface::kMaxReferenceTokenCount)
                    || !putCount(surface->numGuideCurves,
                                 DRW_LoftedSurface::kMaxReferenceTokenCount)
                    || !finiteSurfaceMatrix(surface->loftEntityTransform))
                    return false;
                for (double value : surface->loftEntityTransform)
                    body->putBitDouble(value);
                body->putBitLong(surface->planeNormalLoftingType);
                body->putBitDouble(surface->startDraftAngle);
                body->putBitDouble(surface->endDraftAngle);
                body->putBitDouble(surface->startDraftMagnitude);
                body->putBitDouble(surface->endDraftMagnitude);
                putBool(surface->arcLengthParameterization);
                putBool(surface->noTwist);
                putBool(surface->alignDirection);
                putBool(surface->simpleSurfaces);
                putBool(surface->closedSurfaces);
                putBool(surface->solid);
                putBool(surface->ruledSurface);
                putBool(surface->virtualGuide);
                body->putBitShort(static_cast<std::uint16_t>(surface->numCrossSections));
                body->putBitShort(static_cast<std::uint16_t>(surface->numGuideCurves));
                break;
            }
            case DRW::REVOLVEDSURFACE: {
                const auto *surface = static_cast<const DRW_RevolvedSurface *>(this);
                if (surface->classId > std::numeric_limits<std::int32_t>::max()
                    || surface->id > std::numeric_limits<std::int32_t>::max()
                    || !finiteSurfaceCoord(surface->axisPoint)
                    || !finiteSurfaceCoord(surface->axisVector)
                    || !std::isfinite(surface->revolveAngle)
                    || !std::isfinite(surface->startAngle)
                    || !std::isfinite(surface->draftAngle)
                    || !std::isfinite(surface->draftStartDistance)
                    || !std::isfinite(surface->draftEndDistance)
                    || !std::isfinite(surface->twistAngle)
                    || !finiteSurfaceMatrix(surface->transform))
                    return false;
                body->putBitLong(static_cast<std::int32_t>(surface->classId));
                body->putBitLong(static_cast<std::int32_t>(surface->id));
                body->put3BitDouble(surface->axisPoint);
                body->put3BitDouble(surface->axisVector);
                body->putBitDouble(surface->revolveAngle);
                body->putBitDouble(surface->startAngle);
                for (double value : surface->transform)
                    body->putBitDouble(value);
                body->putBitDouble(surface->draftAngle);
                body->putBitDouble(surface->draftStartDistance);
                body->putBitDouble(surface->draftEndDistance);
                body->putBitDouble(surface->twistAngle);
                putBool(surface->solid);
                putBool(surface->closeToAxis);
                break;
            }
            case DRW::SWEPTSURFACE: {
                const auto *surface = static_cast<const DRW_SweptSurface *>(this);
                if (surface->classVersion > 10
                    || surface->sweepEntityId > std::numeric_limits<std::int32_t>::max()
                    || surface->pathEntityId > std::numeric_limits<std::int32_t>::max()
                    || surface->sweepData.size() > DRW_SweptSurface::kMaxSweepDataSize
                    || surface->pathData.size() > DRW_SweptSurface::kMaxSweepDataSize
                    || !std::isfinite(surface->draftAngle)
                    || !std::isfinite(surface->draftStartDistance)
                    || !std::isfinite(surface->draftEndDistance)
                    || !std::isfinite(surface->twistAngle)
                    || !std::isfinite(surface->scaleFactor)
                    || !std::isfinite(surface->alignAngle)
                    || !finiteSurfaceCoord(surface->referenceVector)
                    || surface->sweepAlignmentFlags < 0
                    || surface->sweepAlignmentFlags > 0xFFFF
                    || surface->pathFlags < 0 || surface->pathFlags > 0xFFFF
                    || !finiteSurfaceMatrix(surface->sweepEntityTransform)
                    || !finiteSurfaceMatrix(surface->pathEntityTransform))
                    return false;
                body->putBitLong(static_cast<std::int32_t>(surface->classVersion));
                body->putBitLong(static_cast<std::int32_t>(surface->sweepEntityId));
                body->putBitLong(static_cast<std::int32_t>(surface->sweepData.size()));
                if (!surface->sweepData.empty())
                    body->putBytes(surface->sweepData.data(), surface->sweepData.size());
                body->putBitLong(static_cast<std::int32_t>(surface->pathEntityId));
                body->putBitLong(static_cast<std::int32_t>(surface->pathData.size()));
                if (!surface->pathData.empty())
                    body->putBytes(surface->pathData.data(), surface->pathData.size());
                body->putBitDouble(surface->draftAngle);
                body->putBitDouble(surface->draftStartDistance);
                body->putBitDouble(surface->draftEndDistance);
                body->putBitDouble(surface->twistAngle);
                body->putBitDouble(surface->scaleFactor);
                body->putBitDouble(surface->alignAngle);
                for (double value : surface->sweepEntityTransform)
                    body->putBitDouble(value);
                for (double value : surface->pathEntityTransform)
                    body->putBitDouble(value);
                putBool(surface->solid);
                body->putBitShort(static_cast<std::uint16_t>(surface->sweepAlignmentFlags));
                body->putBitShort(static_cast<std::uint16_t>(surface->pathFlags));
                putBool(surface->alignStart);
                putBool(surface->bank);
                putBool(surface->basePointSet);
                putBool(surface->sweepEntityTransformComputed);
                putBool(surface->pathEntityTransformComputed);
                if (!finiteSurfaceCoord(surface->referenceVector))
                    return false;
                putCoord(surface->referenceVector);
                break;
            }
            case DRW::NURBSURFACE: {
                if (version < DRW::AC1027)
                    break;
                const auto *surface = static_cast<const DRW_NurbsSurface *>(this);
                if (!finiteSurfaceCoord(surface->uvec1)
                    || !finiteSurfaceCoord(surface->vvec1)
                    || !finiteSurfaceCoord(surface->uvec2)
                    || !finiteSurfaceCoord(surface->vvec2))
                    return false;
                body->putBitShort(surface->short170);
                putBool(surface->cvHullDisplay);
                body->put3BitDouble(surface->uvec1);
                body->put3BitDouble(surface->vvec1);
                body->put3BitDouble(surface->uvec2);
                body->put3BitDouble(surface->vvec2);
                break;
            }
            case DRW::PLANESURFACE:
                break;
            default:
                return false;
            }
        }

        if (!encodeDwgEntHandle(version, body, handles))
            return false;
        if (eType == DRW::LOFTEDSURFACE) {
            dwgBufferW *hb = handles != nullptr ? handles : body;
            for (std::uint32_t ref : crossSectionHandles)
                putSurfaceHandle(hb, ref);
            for (std::uint32_t ref : guideCurveHandles)
                putSurfaceHandle(hb, ref);
            putSurfaceHandle(hb,
                             static_cast<const DRW_LoftedSurface *>(this)
                                 ->pathCurveHandle);
        }
        return true;
        });
}

bool DRW_Dimension::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    switch (code) {
    case 1:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedTextBytes, text,
                reader->getUtf8String()))
            return false;
        break;
    case 2:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedNameBytes, name,
                reader->takeString()))
            return false;
        break;
    case 3:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedStyleBytes, style,
                reader->getUtf8String()))
            return false;
        break;
    case 70:
        type = reader->getInt32();
        break;
    case 71:
        align = reader->getInt32();
        break;
    case 72:
        linesty = reader->getInt32();
        break;
    case 10:
        defPoint.x = reader->getDouble();
        break;
    case 20:
        defPoint.y = reader->getDouble();
        break;
    case 30:
        defPoint.z = reader->getDouble();
        break;
    case 11:
        textPoint.x = reader->getDouble();
        break;
    case 21:
        textPoint.y = reader->getDouble();
        break;
    case 31:
        textPoint.z = reader->getDouble();
        break;
    case 12:
        clonePoint.x = reader->getDouble();
        break;
    case 22:
        clonePoint.y = reader->getDouble();
        break;
    case 32:
        clonePoint.z = reader->getDouble();
        break;
    case 13:
        def1.x = reader->getDouble();
        break;
    case 23:
        def1.y = reader->getDouble();
        break;
    case 33:
        def1.z = reader->getDouble();
        break;
    case 14:
        def2.x = reader->getDouble();
        break;
    case 24:
        def2.y = reader->getDouble();
        break;
    case 34:
        def2.z = reader->getDouble();
        break;
    case 15:
        circlePoint.x = reader->getDouble();
        break;
    case 25:
        circlePoint.y = reader->getDouble();
        break;
    case 35:
        circlePoint.z = reader->getDouble();
        break;
    case 16:
        arcPoint.x = reader->getDouble();
        break;
    case 26:
        arcPoint.y = reader->getDouble();
        break;
    case 36:
        arcPoint.z = reader->getDouble();
        break;
    case 41:
        linefactor = reader->getDouble();
        break;
    case 53:
        rot = reader->getDouble();
        break;
    case 50:
        angle = reader->getDouble();
        break;
    case 52:
        oblique = reader->getDouble();
        break;
    case 40:
        length = reader->getDouble();
        break;
    case 51:
        hdir = reader->getDouble();
        break;
    case 42:
        measureValue = reader->getDouble();
        break;
    case 74:
        flipArrow1 = reader->getInt32() != 0;
        break;
    case 75:
        flipArrow2 = reader->getInt32() != 0;
        break;
    case 76:
        genTol = reader->getInt32() != 0;
        break;
    case 77:
        limGen = reader->getInt32() != 0;
        break;
    case 43:
        tolPlus = reader->getDouble();
        break;
    case 44:
        tolMinus = reader->getDouble();
        break;
    case 45:
        tolScale = reader->getDouble();
        break;
    case 78:
        tolDecimals = reader->getInt32();
        break;
    case 79:
        tolAlign = reader->getInt32();
        break;
    case 80:
    case 81:
    case 82:
    case 83:
    case 84:
        // These direct DIMENSION group codes have no assigned numeric type.
        // The reader has already consumed them as strings; the public fields
        // are supported through the typed ACAD/DSTYLE XDATA route instead.
        // Keep them on the ordinary unknown-tag path rather than interpreting
        // the reader's stale integer cache as semantic style state.
        return DRW_Entity::parseCode(code, reader);
    // DIMENSION mixes WCS definition points with OCS text/clone/arc points.
    // Retain its frame without applying one transform to all stored points.
    case 210:
        haveExtrusion = true;
        extPoint.x = reader->getDouble();
        break;
    case 220:
        haveExtrusion = true;
        extPoint.y = reader->getDouble();
        break;
    case 230:
        haveExtrusion = true;
        extPoint.z = reader->getDouble();
        break;
    default:
        return DRW_Entity::parseCode(code, reader);
    }

    return true;
}

void DRW_Dimension::applyExtrusion() {
    if (!haveExtrusion)
        return;

    calculateAxis(extPoint);
    extrudePoint(extPoint, &textPoint);
    extrudePoint(extPoint, &clonePoint);
    extrudePoint(extPoint, &arcPoint);
    // Reuse the existing per-entity flag to avoid changing DRW_Dimension's
    // public object layout. The transformed fields are now WCS; a later DXF
    // write projects them back to the native OCS frame.
    haveExtrusion = false;
}

DRW_Coord DRW_Dimension::getDxfTextPoint() const {
    return !haveExtrusion
        ? inverseTransformOcsCoordinate(extPoint, textPoint) : textPoint;
}

DRW_Coord DRW_Dimension::getDxfClonePoint() const {
    return !haveExtrusion
        ? inverseTransformOcsCoordinate(extPoint, clonePoint) : clonePoint;
}

DRW_Coord DRW_Dimension::getDxfArcPoint() const {
    return !haveExtrusion
        ? inverseTransformOcsCoordinate(extPoint, arcPoint) : arcPoint;
}

bool DRW_Dimension::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs)
{
    DRW_UNUSED( version);
    DRW_UNUSED( buf);
    DRW_UNUSED( bs);

    DRW_DBG("DRW_Dimension::parseDwg(): base class implemntation should never be called direct!\n");

    return false;
}

void DRW_Dimension::resetDwgState() {
    DRW_Entity::reset();
    type = 0;
    name.clear();
    m_dxfRetainedNameBytes = 0u;
    defPoint = DRW_Coord{0.0, 0.0, 0.0};
    textPoint = DRW_Coord{0.0, 0.0, 0.0};
    text.clear();
    m_dxfRetainedTextBytes = 0u;
    style = "STANDARD";
    m_dxfRetainedStyleBytes = 0u;
    align = 5;
    linesty = 1;
    linefactor = 1.0;
    rot = 0.0;
    extPoint = DRW_Coord{0.0, 0.0, 1.0};
    anonymousBlockScale = DRW_Coord{1.0, 1.0, 1.0};
    anonymousBlockRotation = 0.0;
    hdir = 0.0;
    clonePoint = DRW_Coord{0.0, 0.0, 0.0};
    def1 = DRW_Coord{0.0, 0.0, 0.0};
    def2 = DRW_Coord{0.0, 0.0, 0.0};
    angle = 0.0;
    oblique = 0.0;
    circlePoint = DRW_Coord{0.0, 0.0, 0.0};
    arcPoint = DRW_Coord{0.0, 0.0, 0.0};
    length = 0.0;
    measureValue = 0.0;
    flipArrow1 = false;
    flipArrow2 = false;
    genTol = false;
    limGen = false;
    tolPlus = 0.0;
    tolMinus = 0.0;
    tolScale = 0.0;
    tolDecimals = 0;
    tolAlign = 0;
    tolZero = 0;
    altTolDecimals = 0;
    altZero = 0;
    altTolZero = 0;
    textMove = 0;
    dimStyleH = dwgHandle{};
    blockH = dwgHandle{};
}

bool DRW_Dimension::parseDwg(DRW::Version version, dwgBuffer *buf, dwgBuffer *sBuf, std::uint32_t bs /*= 0*/) {
    (void)sBuf;
    resetDwgState();
    if (buf == nullptr)
        return false;

    dwgBuffer sBuff = *buf;
    dwgBuffer *commonStringBuffer = buf;
    if (version > DRW::AC1018) {//2007+
        commonStringBuffer = &sBuff; //separate buffer for strings
    }

    if (!DRW_Entity::parseDwg(version, buf, commonStringBuffer, bs))
        return false;

    DRW_DBG("\n***************************** parsing dimension *********************************************");
    const std::uint64_t bodyEndBit = dwgDataEndBit;
    dwgBuffer bodyProbe = buf->forkIndependent();
    dwgBuffer stringProbe = sBuff;
    dwgBuffer *textBuffer = &bodyProbe;
    if (version > DRW::AC1018)
        textBuffer = &stringProbe;
    std::uint64_t stringStartBit = bodyEndBit;
    std::uint64_t stringEndBit = bodyEndBit;
    if (version > DRW::AC1018) {
        stringStartBit = currentDwgBit(textBuffer);
        if (version > DRW::AC1021) {
            std::uint64_t ignoredBodyEndBit = 0;
            if (!entityBodyDataEndBit(*textBuffer, version, objSize,
                                      ignoredBodyEndBit, &stringEndBit))
                return false;
        }
    }

    std::uint8_t parsedDimVersion = 0;
    if (version > DRW::AC1021) { //2010+
        if (!readBoundedRawChar8(bodyProbe, bodyEndBit, parsedDimVersion))
            return false;
        DRW_DBG("\ndimVersion: "); DRW_DBG(parsedDimVersion);
    }

    DRW_Coord parsedExtrusion;
    DRW_Coord parsedTextPoint;
    DRW_Coord parsedAnonymousBlockScale{1.0, 1.0, 1.0};
    double parsedTextPointZ = 0.0;
    double parsedAnonymousBlockRotation = 0.0;
    std::uint8_t parsedType = 0;
    if (!readBoundedBitCoord(bodyProbe, bodyEndBit, parsedExtrusion)
        || !readBoundedRawDouble(bodyProbe, bodyEndBit, parsedTextPoint.x)
        || !readBoundedRawDouble(bodyProbe, bodyEndBit, parsedTextPoint.y)
        || !readBoundedBitDouble(bodyProbe, bodyEndBit, parsedTextPointZ)
        || !readBoundedRawChar8(bodyProbe, bodyEndBit, parsedType)) {
        return false;
    }
    parsedTextPoint.z = parsedTextPointZ;

    // ODA §20.4.22: Extrusion is plain 3BD (NOT BE) — confirmed by libreDWG dwg_spec_shared.h
    DRW_DBG("\nextPoint: "); DRW_DBGPT(parsedExtrusion.x, parsedExtrusion.y,
                                       parsedExtrusion.z);
    DRW_DBG("\ntextPoint: "); DRW_DBGPT(parsedTextPoint.x, parsedTextPoint.y,
                                        parsedTextPoint.z);
    DRW_DBG("\ntype (70) read: "); DRW_DBG(parsedType);
    const std::uint8_t parsedDimensionType =
        static_cast<std::uint8_t>((parsedType & 1) ? parsedType & 0x7F
                                                    : parsedType | 0x80);
    int parsedTypeValue = (parsedDimensionType & 2) ? parsedDimensionType | 0x20
                                                    : parsedDimensionType & 0xDF;
    DRW_DBG(" type (70) set: "); DRW_DBG(parsedTypeValue);
    //clear last 3 bits to set integer dim type
    parsedTypeValue &= 0xF8;
    UTF8STRING parsedText;
    if (version > DRW::AC1018 && stringStartBit >= stringEndBit) {
        parsedText.clear();
    } else if (!readBoundedVariableText(*textBuffer, stringEndBit, version,
                                        parsedText)) {
        return false;
    }
    DRW_DBG("\nforced dim text: "); DRW_DBG(parsedText.c_str());
    double parsedRot = 0.0;
    double parsedHDir = 0.0;
    if (!readBoundedBitDouble(bodyProbe, bodyEndBit, parsedRot)
        || !readBoundedBitDouble(bodyProbe, bodyEndBit, parsedHDir)
        || !readBoundedBitCoord(bodyProbe, bodyEndBit,
                                parsedAnonymousBlockScale)
        || !readBoundedBitDouble(bodyProbe, bodyEndBit,
                                 parsedAnonymousBlockRotation)) {
        return false;
    }
    DRW_DBG("\nanonymous block scale: ");
    DRW_DBGPT(parsedAnonymousBlockScale.x, parsedAnonymousBlockScale.y,
              parsedAnonymousBlockScale.z);
    DRW_DBG(" anonymous block rotation: ");
    DRW_DBG(parsedAnonymousBlockRotation);

    std::uint16_t parsedAlign = 5;
    std::uint16_t parsedLineStyle = 1;
    double parsedLineFactor = 1.0;
    double parsedMeasureValue = 0.0;
    bool parsedFlipArrow1 = false;
    bool parsedFlipArrow2 = false;
    if (version > DRW::AC1014) { //2000+
        if (!readBoundedBitShort(bodyProbe, bodyEndBit, parsedAlign)
            || !readBoundedBitShort(bodyProbe, bodyEndBit, parsedLineStyle)
            || !readBoundedBitDouble(bodyProbe, bodyEndBit, parsedLineFactor)
            || !readBoundedBitDouble(bodyProbe, bodyEndBit,
                                     parsedMeasureValue))
            return false;
        DRW_DBG("\n  actMeas_code42: "); DRW_DBG(parsedMeasureValue);
        if (version > DRW::AC1018) { //2007+
            bool ignoredBit = false;
            if (!readBoundedBit(bodyProbe, bodyEndBit, ignoredBit)
                || !readBoundedBit(bodyProbe, bodyEndBit, parsedFlipArrow1)
                || !readBoundedBit(bodyProbe, bodyEndBit, parsedFlipArrow2))
                return false;
            DRW_DBG("\n2007, unk, flip1, flip2: "); DRW_DBG(ignoredBit);
            DRW_DBG(parsedFlipArrow1); DRW_DBG(parsedFlipArrow2);
        }
    }
    DRW_Coord parsedClonePoint;
    if (!readBoundedRawDouble(bodyProbe, bodyEndBit, parsedClonePoint.x)
        || !readBoundedRawDouble(bodyProbe, bodyEndBit, parsedClonePoint.y))
        return false;
    // ODA §20.4.22 stores point 12 as 2RD; its Z is the already-decoded
    // common DIMENSION elevation (the same ECS elevation used by point 11).
    parsedClonePoint.z = parsedTextPointZ;
    if (!bodyProbe.isGood() || !textBuffer->isGood()
        || currentDwgBit(&bodyProbe) > bodyEndBit
        || currentDwgBit(textBuffer) > stringEndBit
        || !std::isfinite(parsedExtrusion.x)
        || !std::isfinite(parsedExtrusion.y)
        || !std::isfinite(parsedExtrusion.z)
        || !std::isfinite(parsedTextPoint.x)
        || !std::isfinite(parsedTextPoint.y)
        || !std::isfinite(parsedTextPoint.z)
        || !std::isfinite(parsedAnonymousBlockScale.x)
        || !std::isfinite(parsedAnonymousBlockScale.y)
        || !std::isfinite(parsedAnonymousBlockScale.z)
        || !std::isfinite(parsedRot)
        || !std::isfinite(parsedHDir)
        || !std::isfinite(parsedAnonymousBlockRotation)
        || !std::isfinite(parsedLineFactor)
        || !std::isfinite(parsedMeasureValue)
        || !std::isfinite(parsedClonePoint.x)
        || !std::isfinite(parsedClonePoint.y))
        return false;

    extPoint = parsedExtrusion;
    haveExtrusion = true; // Parsed DIMENSION points remain in their native frame.
    textPoint = parsedTextPoint;
    type = parsedTypeValue;
    text = parsedText;
    rot = parsedRot;
    hdir = parsedHDir;
    anonymousBlockScale = parsedAnonymousBlockScale;
    anonymousBlockRotation = parsedAnonymousBlockRotation;
    align = parsedAlign;
    linesty = parsedLineStyle;
    linefactor = parsedLineFactor;
    measureValue = parsedMeasureValue;
    flipArrow1 = parsedFlipArrow1;
    flipArrow2 = parsedFlipArrow2;
    clonePoint = parsedClonePoint;
    *buf = bodyProbe;
    return true;
}
