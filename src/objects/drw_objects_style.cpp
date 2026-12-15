/******************************************************************************
**  libDXFrw - Library to read/write DXF files (ascii & binary)              **
**                                                                           **
**  Copyright (C) 2016-2022 A. Stebich (librecad@mail.lordofbikes.de)        **
**  Copyright (C) 2011-2015 José F. Soriano, rallazz@gmail.com               **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/

#include "drw_objects_detail.h"

using drw_detail::countFitsObjectBody;
using drw_detail::currentObjectDwgBit;
using drw_detail::dictionaryBitRangeAvailable;
using drw_detail::kMaxAssocItems;
using drw_detail::makeRefW;
using drw_detail::objectBodyDataEnd;
using drw_detail::objectBodyFitsSize;
using drw_detail::objectCurrentBit;
using drw_detail::objectHandleStreamEndBit;
using drw_detail::putCommonObjectHandlePrefix;
using drw_detail::readBitDoubleWithinBody;
using drw_detail::readBitLongWithinBody;
using drw_detail::readBitShortWithinBody;
using drw_detail::readBitWithinBody;
using drw_detail::readBoundedObjectHandle;
using drw_detail::readCmColorWithinBounds;
using drw_detail::readObjectCommonHandles;
using drw_detail::readObjectHandleRefTransactional;
using drw_detail::readRawCharWithinBody;
using drw_detail::readVariableTextWithinBounds;
using drw_detail::resolveR2007StreamBounds;
using drw_detail::seekObjectHandleStream;
using drw_detail::validUnsignedBitShort;

namespace {

std::int32_t visualStyleLong(double value) {
    if (!std::isfinite(value))
        return 0;
    const double minValue = static_cast<double>(std::numeric_limits<std::int32_t>::min());
    const double maxValue = static_cast<double>(std::numeric_limits<std::int32_t>::max());
    if (value <= minValue)
        return std::numeric_limits<std::int32_t>::min();
    if (value >= maxValue)
        return std::numeric_limits<std::int32_t>::max();
    return static_cast<std::int32_t>(value);
}

} // namespace

void DRW_DetailViewStyle::reset() {
    tType = DRW::DETAILVIEWSTYLE;
    m_modelDoc = DRW_ModelDocViewStyle();
    m_classVersion = 0;
    m_flags = 0;
    m_identifierStyleHandle = 0;
    m_identifierColor = 256;
    m_identifierHeight = 0.0;
    m_identifierExcludeCharacters.clear();
    m_identifierOffset = 0.0;
    m_identifierPlacement = 0;
    m_arrowSymbolHandle = 0;
    m_arrowSymbolColor = 256;
    m_arrowSymbolSize = 0.0;
    m_boundaryLineTypeHandle = 0;
    m_boundaryLineWeight = 0;
    m_boundaryLineColor = 256;
    m_viewLabelTextStyleHandle = 0;
    m_viewLabelTextColor = 256;
    m_viewLabelTextHeight = 0.0;
    m_viewLabelAttachment = 0;
    m_viewLabelOffset = 0.0;
    m_viewLabelAlignment = 0;
    m_viewLabelPattern.clear();
    m_connectionLineTypeHandle = 0;
    m_connectionLineWeight = 0;
    m_connectionLineColor = 256;
    m_borderLineTypeHandle = 0;
    m_borderLineWeight = 0;
    m_borderLineColor = 256;
    m_modelEdge = 0;
    m_colorCmc = {};
    m_dxfSubclass = DxfSubclass::Unknown;
    m_dxfGroup = -1;
    m_dxfHandleCount = 0;
    m_dxfColorCount = 0;
    m_dxfDoubleCount = 0;
    m_dxfLongCount = 0;
    m_dxfRetainedTextBytes.fill(0u);
    DRW_TableEntry::reset();
}

bool DRW_DetailViewStyle::parseCode(int code, const std::unique_ptr<dxfReader>& reader) {
    if (code == 100) {
        const std::string_view subclass = reader->getStringView();
        if (subclass == "AcDbModelDocViewStyle")
            m_dxfSubclass = DxfSubclass::ModelDocViewStyle;
        else if (subclass == "AcDbDetailViewStyle")
            m_dxfSubclass = DxfSubclass::DetailViewStyle;
        else
            m_dxfSubclass = DxfSubclass::Unknown;
        m_dxfGroup = -1;
        m_dxfHandleCount = m_dxfColorCount = m_dxfDoubleCount = m_dxfLongCount = 0;
        return true;
    }
    if (m_dxfSubclass == DxfSubclass::ModelDocViewStyle) {
        switch (code) {
        case 70: m_modelDoc.m_modelDocClassVersion = reader->getInt32(); return true;
        case 3:
            return replaceDxfRetainedStringField(
                reader, m_modelDoc.m_dxfRetainedTextBytes[0],
                m_modelDoc.m_description, reader->getUtf8String());
        case 290: m_modelDoc.m_modifiedForRecompute = reader->getBool(); return true;
        case 300:
            return replaceDxfRetainedStringField(
                reader, m_modelDoc.m_dxfRetainedTextBytes[1],
                m_modelDoc.m_displayName, reader->getUtf8String());
        case 90: m_modelDoc.m_viewStyleFlags = static_cast<std::uint32_t>(reader->getInt32()); return true;
        default: return DRW_TableEntry::parseCode(code, reader);
        }
    }
    if (m_dxfSubclass != DxfSubclass::DetailViewStyle)
        return DRW_TableEntry::parseCode(code, reader);

    if (code == 71) {
        m_dxfGroup = reader->getInt32();
        m_dxfHandleCount = m_dxfColorCount = m_dxfDoubleCount = m_dxfLongCount = 0;
        return true;
    }
    switch (code) {
    case 70:
        m_classVersion = reader->getInt32();
        return true;
    case 340: {
        const std::uint32_t ref = static_cast<std::uint32_t>(reader->getHandleString());
        if (m_dxfGroup == 1) {
            if (m_dxfHandleCount++ == 0) m_identifierStyleHandle = ref;
            else m_arrowSymbolHandle = ref;
        } else if (m_dxfGroup == 2) {
            m_boundaryLineTypeHandle = ref;
        } else if (m_dxfGroup == 3) {
            m_viewLabelTextStyleHandle = ref;
        } else if (m_dxfGroup == 4) {
            if (m_dxfHandleCount++ == 0) m_connectionLineTypeHandle = ref;
            else m_borderLineTypeHandle = ref;
        }
        return true;
    }
    case 62: {
        const int color = reader->getInt32();
        if (m_dxfGroup == 1) {
            const bool identifier = m_dxfColorCount++ == 0;
            if (identifier) m_identifierColor = color;
            else m_arrowSymbolColor = color;
            m_colorCmc[identifier ? 0u : 1u] = {};
        } else if (m_dxfGroup == 2) {
            m_boundaryLineColor = color;
            m_colorCmc[2] = {};
        } else if (m_dxfGroup == 3) {
            m_viewLabelTextColor = color;
            m_colorCmc[3] = {};
        } else if (m_dxfGroup == 4) {
            const bool connection = m_dxfColorCount++ == 0;
            if (connection) m_connectionLineColor = color;
            else m_borderLineColor = color;
            m_colorCmc[connection ? 4u : 5u] = {};
        }
        return true;
    }
    case 40: {
        const double value = reader->getDouble();
        if (m_dxfGroup == 1) {
            if (m_dxfDoubleCount == 0) m_identifierHeight = value;
            else if (m_dxfDoubleCount == 1) m_arrowSymbolSize = value;
            else m_identifierOffset = value;
            ++m_dxfDoubleCount;
        } else if (m_dxfGroup == 3) {
            if (m_dxfDoubleCount++ == 0) m_viewLabelTextHeight = value;
            else m_viewLabelOffset = value;
        }
        return true;
    }
    case 90: {
        const std::int32_t value = reader->getInt32();
        if (m_dxfGroup == 0 || m_dxfGroup == -1) m_flags = static_cast<std::uint32_t>(value);
        else if (m_dxfGroup == 2) m_boundaryLineWeight = value;
        else if (m_dxfGroup == 3) {
            if (m_dxfLongCount++ == 0) m_viewLabelAttachment = static_cast<std::uint32_t>(value);
            else m_viewLabelAlignment = static_cast<std::uint32_t>(value);
        } else if (m_dxfGroup == 4) {
            if (m_dxfLongCount++ == 0) m_connectionLineWeight = value;
            else m_borderLineWeight = value;
        }
        return true;
    }
    case 280:
        if (m_dxfGroup == 1 || m_dxfGroup == 4) {
            const int value = reader->getInt32();
            if (value < 0 || value > std::numeric_limits<std::uint8_t>::max())
                return false;
            if (m_dxfGroup == 1)
                m_identifierPlacement = static_cast<std::uint8_t>(value);
            else
                m_modelEdge = static_cast<std::uint8_t>(value);
        } else {
            reader->getInt32();
        }
        return true;
    case 300:
        if (m_dxfGroup == 1) {
            if (!replaceDxfRetainedStringField(
                    reader, m_dxfRetainedTextBytes[0],
                    m_identifierExcludeCharacters, reader->getUtf8String()))
                return false;
        } else if (m_dxfGroup == 3) {
            if (!replaceDxfRetainedStringField(
                    reader, m_dxfRetainedTextBytes[1], m_viewLabelPattern,
                    reader->getUtf8String()))
                return false;
        } else {
            reader->getUtf8String();
        }
        return true;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
}

bool DRW_DetailViewStyle::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs) {
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    if (buf == nullptr) {
        reset();
        return false;
    }
    try {
    reset();
    dwgBuffer sBuff = *buf;
    dwgBuffer *sBuf = version > DRW::AC1018 ? &sBuff : buf;
    bool ret = DRW_TableEntry::parseDwg(version, buf, sBuf, bs);
    DRW_DBG("\n***************************** parsing DETAILVIEWSTYLE ******************\n");
    if (!ret) return fail();

    std::uint32_t bodyEnd = objSize;
    std::uint32_t stringEnd = objSize;
    if (version > DRW::AC1018 && objSize != 0) {
        std::uint64_t stringStartBit = 0;
        std::uint64_t stringEndBit = 0;
        if (!sBuf->getR2007StringStreamBounds(
                objSize, stringStartBit, stringEndBit)
            || stringStartBit > objSize || stringEndBit > objSize
            || stringEndBit < stringStartBit
            || stringStartBit > std::numeric_limits<std::uint32_t>::max()
            || stringEndBit > std::numeric_limits<std::uint32_t>::max()
            || currentObjectDwgBit(sBuf) != stringStartBit)
            return fail();
        bodyEnd = static_cast<std::uint32_t>(stringStartBit);
        stringEnd = static_cast<std::uint32_t>(stringEndBit);
    }
    const auto bodyFits = [buf, sBuf, bodyEnd, stringEnd]() {
        return objectBodyFitsSize(currentObjectDwgBit(buf), bodyEnd)
            && objectBodyFitsSize(currentObjectDwgBit(sBuf), stringEnd);
    };
    if (!bodyFits())
        return fail();

    dwgBuffer hBuff = *buf;
    std::uint64_t handleEndBit = 0;
    if (!objectHandleStreamEndBit(*buf, version, objSize, bs, handleEndBit))
        return fail();
    seekObjectHandleStream(version, &hBuff, objSize,
                           /*includeLegacyObjectSize=*/true);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!hBuff.isGood()
        || !readObjectCommonHandles(&hBuff, version, handle, numReactors, xDictFlag,
                                    &parsedParentHandle, &parsedReactors,
                                    &parsedXDictHandle, handleEndBit))
        return fail();

    const auto readText = [version, buf, sBuf, bodyEnd, stringEnd](
                              UTF8STRING& value) {
        return readVariableTextWithinBounds(buf, sBuf, version, bodyEnd,
                                            stringEnd, value);
    };
    const auto readShort = [version, buf, bodyEnd](std::uint16_t& value) {
        std::int32_t parsedValue = 0;
        if (!readBitShortWithinBody(buf, version, bodyEnd, parsedValue))
            return false;
        value = static_cast<std::uint16_t>(parsedValue);
        return true;
    };
    const auto readLong = [version, buf, bodyEnd](std::uint32_t& value) {
        std::int32_t parsedValue = 0;
        if (!readBitLongWithinBody(buf, version, bodyEnd, parsedValue))
            return false;
        value = static_cast<std::uint32_t>(parsedValue);
        return true;
    };
    const auto readSignedLong = [version, buf, bodyEnd](std::int32_t& value) {
        return readBitLongWithinBody(buf, version, bodyEnd, value);
    };
    const auto readDouble = [version, buf, bodyEnd](double& value) {
        return readBitDoubleWithinBody(buf, version, bodyEnd, value)
            && std::isfinite(value);
    };
    const auto readFlag = [version, buf, bodyEnd](bool& value) {
        return readBitWithinBody(buf, version, bodyEnd, value);
    };
    const auto readRaw = [version, buf, bodyEnd](std::uint8_t& value) {
        return readRawCharWithinBody(buf, version, bodyEnd, value);
    };
    const auto readColor = [version, buf, sBuf, bodyEnd, stringEnd](
                               int& value,
                               DRW_DwgCmcColorMetadata& metadata) {
        std::uint32_t parsedValue = 0;
        std::int32_t rgb24 = -1;
        bool hasRgb = false;
        std::uint8_t method = 0;
        std::uint8_t flags = 0;
        std::uint16_t rawIndex = 0;
        UTF8STRING colorName;
        UTF8STRING bookName;
        if (!readCmColorWithinBounds(buf, sBuf, version, bodyEnd, stringEnd,
                                     parsedValue, &rgb24, &colorName,
                                     &bookName, &hasRgb, &method, &flags,
                                     &rawIndex))
            return false;
        value = static_cast<int>(parsedValue);
        metadata = {};
        if (version >= DRW::AC1018) {
            metadata.present = true;
            metadata.method = method;
            metadata.flags = flags;
            metadata.rawIndex = rawIndex;
            metadata.rgb24 = hasRgb ? rgb24 : -1;
            metadata.hasRgb = hasRgb;
            metadata.colorName = std::move(colorName);
            metadata.bookName = std::move(bookName);
        }
        return true;
    };
    const auto readHandle = [this, &hBuff, handleEndBit](std::uint32_t& value) {
        dwgHandle parsedHandle;
        if (!readBoundedObjectHandle(hBuff, handle, false, parsedHandle,
                                     handleEndBit))
            return false;
        value = parsedHandle.ref;
        return true;
    };

    if (!readShort(m_modelDoc.m_modelDocClassVersion)
        || !readText(m_modelDoc.m_description)
        || !readFlag(m_modelDoc.m_modifiedForRecompute))
        return fail();
    if (version >= DRW::AC1032) {
        if (!readText(m_modelDoc.m_displayName)
            || !readLong(m_modelDoc.m_viewStyleFlags))
            return fail();
    }

    if (!readShort(m_classVersion) || !readLong(m_flags)
        || !readHandle(m_identifierStyleHandle)
        || !readColor(m_identifierColor, m_colorCmc[0])
        || !readDouble(m_identifierHeight)
        || !readText(m_identifierExcludeCharacters)
        || !readDouble(m_identifierOffset)
        || !readRaw(m_identifierPlacement)
        || !readHandle(m_arrowSymbolHandle)
        || !readColor(m_arrowSymbolColor, m_colorCmc[1])
        || !readDouble(m_arrowSymbolSize)
        || !readHandle(m_boundaryLineTypeHandle)
        || !readSignedLong(m_boundaryLineWeight)
        || !readColor(m_boundaryLineColor, m_colorCmc[2])
        || !readHandle(m_viewLabelTextStyleHandle)
        || !readColor(m_viewLabelTextColor, m_colorCmc[3])
        || !readDouble(m_viewLabelTextHeight)
        || !readLong(m_viewLabelAttachment)
        || !readDouble(m_viewLabelOffset)
        || !readLong(m_viewLabelAlignment)
        || !readText(m_viewLabelPattern)
        || !readHandle(m_connectionLineTypeHandle)
        || !readSignedLong(m_connectionLineWeight)
        || !readColor(m_connectionLineColor, m_colorCmc[4])
        || !readHandle(m_borderLineTypeHandle)
        || !readSignedLong(m_borderLineWeight)
        || !readColor(m_borderLineColor, m_colorCmc[5])
        || !readRaw(m_modelEdge))
        return fail();
    if (!buf->isGood() || !sBuf->isGood() || !hBuff.isGood()
        || !bodyFits())
        return fail();
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    return true;
    } catch (...) {
        return fail();
    }
}

void DRW_SectionViewStyle::reset() {
    tType = DRW::SECTIONVIEWSTYLE;
    m_modelDoc = DRW_ModelDocViewStyle();
    m_classVersion = 0;
    m_flags = 0;
    m_identifierStyleHandle = 0;
    m_identifierColor = 256;
    m_identifierHeight = 0.0;
    m_arrowStartSymbolHandle = 0;
    m_arrowEndSymbolHandle = 0;
    m_arrowSymbolColor = 256;
    m_arrowSymbolSize = 0.0;
    m_identifierExcludeCharacters.clear();
    m_identifierPosition = 0;
    m_identifierOffset = 0.0;
    m_arrowPosition = 0;
    m_arrowSymbolExtensionLength = 0.0;
    m_planeLineTypeHandle = 0;
    m_planeLineWeight = 0;
    m_planeLineColor = 256;
    m_bendLineTypeHandle = 0;
    m_bendLineWeight = 0;
    m_bendLineColor = 256;
    m_bendLineLength = 0.0;
    m_endLineOvershoot = 0.0;
    m_endLineLength = 0.0;
    m_viewLabelTextStyleHandle = 0;
    m_viewLabelTextColor = 256;
    m_viewLabelTextHeight = 0.0;
    m_viewLabelAttachment = 0;
    m_viewLabelOffset = 0.0;
    m_viewLabelAlignment = 0;
    m_viewLabelPattern.clear();
    m_hatchColor = 256;
    m_hatchBackgroundColor = 257;
    m_hatchPattern.clear();
    m_hatchScale = 1.0;
    m_hatchTransparency = 0;
    m_unknownB1 = false;
    m_unknownB2 = false;
    m_hatchAngles.clear();
    m_colorCmc = {};
    m_dxfSubclass = DxfSubclass::Unknown;
    m_dxfGroup = -1;
    m_dxfHandleCount = m_dxfColorCount = m_dxfDoubleCount = m_dxfLongCount = 0;
    m_dxfBoolCount = 0;
    m_dxfExpectedHatchAngles = 0;
    m_dxfHasExpectedHatchAngles = false;
    m_dxfRetainedTextBytes.fill(0u);
    DRW_TableEntry::reset();
}

bool DRW_SectionViewStyle::parseCode(int code, const std::unique_ptr<dxfReader>& reader) {
    if (code == 100) {
        const std::string_view subclass = reader->getStringView();
        if (subclass == "AcDbModelDocViewStyle")
            m_dxfSubclass = DxfSubclass::ModelDocViewStyle;
        else if (subclass == "AcDbSectionViewStyle")
            m_dxfSubclass = DxfSubclass::SectionViewStyle;
        else
            m_dxfSubclass = DxfSubclass::Unknown;
        m_dxfGroup = -1;
        m_dxfHandleCount = m_dxfColorCount = m_dxfDoubleCount = m_dxfLongCount = 0;
        m_dxfBoolCount = 0;
        m_dxfExpectedHatchAngles = 0;
        m_dxfHasExpectedHatchAngles = false;
        return true;
    }
    if (m_dxfSubclass == DxfSubclass::ModelDocViewStyle) {
        switch (code) {
        case 70: m_modelDoc.m_modelDocClassVersion = reader->getInt32(); return true;
        case 3:
            return replaceDxfRetainedStringField(
                reader, m_modelDoc.m_dxfRetainedTextBytes[0],
                m_modelDoc.m_description, reader->getUtf8String());
        case 290: m_modelDoc.m_modifiedForRecompute = reader->getBool(); return true;
        case 300:
            return replaceDxfRetainedStringField(
                reader, m_modelDoc.m_dxfRetainedTextBytes[1],
                m_modelDoc.m_displayName, reader->getUtf8String());
        case 90: m_modelDoc.m_viewStyleFlags = static_cast<std::uint32_t>(reader->getInt32()); return true;
        default: return DRW_TableEntry::parseCode(code, reader);
        }
    }
    if (m_dxfSubclass != DxfSubclass::SectionViewStyle)
        return DRW_TableEntry::parseCode(code, reader);

    if (code == 71) {
        m_dxfGroup = reader->getInt32();
        m_dxfHandleCount = m_dxfColorCount = m_dxfDoubleCount = m_dxfLongCount = 0;
        m_dxfBoolCount = 0;
        return true;
    }
    switch (code) {
    case 70:
        m_classVersion = reader->getInt32();
        return true;
    case 340: {
        const std::uint32_t ref = static_cast<std::uint32_t>(reader->getHandleString());
        if (m_dxfGroup == 1) {
            if (m_dxfHandleCount == 0) m_identifierStyleHandle = ref;
            else if (m_dxfHandleCount == 1) m_arrowStartSymbolHandle = ref;
            else m_arrowEndSymbolHandle = ref;
            ++m_dxfHandleCount;
        } else if (m_dxfGroup == 2) {
            if (m_dxfHandleCount++ == 0) m_planeLineTypeHandle = ref;
            else m_bendLineTypeHandle = ref;
        } else if (m_dxfGroup == 3) {
            m_viewLabelTextStyleHandle = ref;
        }
        return true;
    }
    case 62: {
        const int color = reader->getInt32();
        if (m_dxfGroup == 1) {
            const bool identifier = m_dxfColorCount++ == 0;
            if (identifier) m_identifierColor = color;
            else m_arrowSymbolColor = color;
            m_colorCmc[identifier ? 0u : 1u] = {};
        } else if (m_dxfGroup == 2) {
            const bool plane = m_dxfColorCount++ == 0;
            if (plane) m_planeLineColor = color;
            else m_bendLineColor = color;
            m_colorCmc[plane ? 2u : 3u] = {};
        } else if (m_dxfGroup == 3) {
            m_viewLabelTextColor = color;
            m_colorCmc[4] = {};
        } else if (m_dxfGroup == 4) {
            const bool hatch = m_dxfColorCount++ == 0;
            if (hatch) m_hatchColor = color;
            else m_hatchBackgroundColor = color;
            m_colorCmc[hatch ? 5u : 6u] = {};
        }
        return true;
    }
    case 40: {
        const double value = reader->getDouble();
        if (m_dxfGroup == 1) {
            if (m_dxfDoubleCount == 0) m_identifierHeight = value;
            else if (m_dxfDoubleCount == 1) m_arrowSymbolSize = value;
            else if (m_dxfDoubleCount == 2) m_arrowSymbolExtensionLength = value;
            else m_identifierOffset = value;
            ++m_dxfDoubleCount;
        } else if (m_dxfGroup == 2) {
            if (m_dxfDoubleCount == 0) m_bendLineLength = value;
            else if (m_dxfDoubleCount == 1) m_endLineOvershoot = value;
            else m_endLineLength = value;
            ++m_dxfDoubleCount;
        } else if (m_dxfGroup == 3) {
            if (m_dxfDoubleCount++ == 0) m_viewLabelTextHeight = value;
            else m_viewLabelOffset = value;
        } else if (m_dxfGroup == 4) {
            if (m_dxfDoubleCount++ == 0) m_hatchScale = value;
            else m_hatchAngles.push_back(value);
        }
        return true;
    }
    case 90: {
        const std::int32_t value = reader->getInt32();
        if (m_dxfGroup == 0 || m_dxfGroup == -1) m_flags = static_cast<std::uint32_t>(value);
        else if (m_dxfGroup == 1) {
            if (m_dxfLongCount++ == 0) m_identifierPosition = value;
            else m_arrowPosition = value;
        } else if (m_dxfGroup == 2) {
            if (m_dxfLongCount++ == 0) m_planeLineWeight = value;
            else m_bendLineWeight = value;
        } else if (m_dxfGroup == 3) {
            if (m_dxfLongCount++ == 0) m_viewLabelAttachment = static_cast<std::uint32_t>(value);
            else m_viewLabelAlignment = static_cast<std::uint32_t>(value);
        } else if (m_dxfGroup == 4) {
            if (m_dxfLongCount++ == 0) m_hatchTransparency = value;
            else {
                if (value < 0 || value > kMaxHatchAngles)
                    return false;
                m_dxfExpectedHatchAngles = static_cast<std::uint32_t>(value);
                m_dxfHasExpectedHatchAngles = true;
            }
        }
        return true;
    }
    case 290:
        if (m_dxfGroup == 4) {
            if (m_dxfBoolCount++ == 0) m_unknownB1 = reader->getBool();
            else m_unknownB2 = reader->getBool();
        } else {
            reader->getBool();
        }
        return true;
    case 300:
        if (m_dxfGroup == 1) {
            if (!replaceDxfRetainedStringField(
                    reader, m_dxfRetainedTextBytes[0],
                    m_identifierExcludeCharacters, reader->getUtf8String()))
                return false;
        } else if (m_dxfGroup == 3) {
            if (!replaceDxfRetainedStringField(
                    reader, m_dxfRetainedTextBytes[1], m_viewLabelPattern,
                    reader->getUtf8String()))
                return false;
        } else if (m_dxfGroup == 4) {
            if (!replaceDxfRetainedStringField(
                    reader, m_dxfRetainedTextBytes[2], m_hatchPattern,
                    reader->getUtf8String()))
                return false;
        } else {
            reader->getUtf8String();
        }
        return true;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
}

bool DRW_SectionViewStyle::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs) {
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    if (buf == nullptr) {
        reset();
        return false;
    }
    try {
    reset();
    dwgBuffer sBuff = *buf;
    dwgBuffer *sBuf = version > DRW::AC1018 ? &sBuff : buf;
    bool ret = DRW_TableEntry::parseDwg(version, buf, sBuf, bs);
    DRW_DBG("\n***************************** parsing SECTIONVIEWSTYLE *****************\n");
    if (!ret) return fail();

    std::uint32_t bodyEnd = objSize;
    std::uint32_t stringEnd = objSize;
    if (version > DRW::AC1018 && objSize != 0) {
        std::uint64_t stringStartBit = 0;
        std::uint64_t stringEndBit = 0;
        if (!sBuf->getR2007StringStreamBounds(
                objSize, stringStartBit, stringEndBit)
            || stringStartBit > objSize || stringEndBit > objSize
            || stringEndBit < stringStartBit
            || stringStartBit > std::numeric_limits<std::uint32_t>::max()
            || stringEndBit > std::numeric_limits<std::uint32_t>::max()
            || currentObjectDwgBit(sBuf) != stringStartBit)
            return fail();
        bodyEnd = static_cast<std::uint32_t>(stringStartBit);
        stringEnd = static_cast<std::uint32_t>(stringEndBit);
    }
    const auto bodyFits = [buf, sBuf, bodyEnd, stringEnd]() {
        return objectBodyFitsSize(currentObjectDwgBit(buf), bodyEnd)
            && objectBodyFitsSize(currentObjectDwgBit(sBuf), stringEnd);
    };
    if (!bodyFits())
        return fail();

    dwgBuffer hBuff = *buf;
    std::uint64_t handleEndBit = 0;
    if (!objectHandleStreamEndBit(*buf, version, objSize, bs, handleEndBit))
        return fail();
    seekObjectHandleStream(version, &hBuff, objSize,
                           /*includeLegacyObjectSize=*/true);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!hBuff.isGood()
        || !readObjectCommonHandles(&hBuff, version, handle, numReactors, xDictFlag,
                                    &parsedParentHandle, &parsedReactors,
                                    &parsedXDictHandle, handleEndBit))
        return fail();

    const auto readText = [version, buf, sBuf, bodyEnd, stringEnd](
                              UTF8STRING& value) {
        return readVariableTextWithinBounds(buf, sBuf, version, bodyEnd,
                                            stringEnd, value);
    };
    const auto readShort = [version, buf, bodyEnd](std::uint16_t& value) {
        std::int32_t parsedValue = 0;
        if (!readBitShortWithinBody(buf, version, bodyEnd, parsedValue))
            return false;
        value = static_cast<std::uint16_t>(parsedValue);
        return true;
    };
    const auto readLong = [version, buf, bodyEnd](std::uint32_t& value) {
        std::int32_t parsedValue = 0;
        if (!readBitLongWithinBody(buf, version, bodyEnd, parsedValue))
            return false;
        value = static_cast<std::uint32_t>(parsedValue);
        return true;
    };
    const auto readSignedLong = [version, buf, bodyEnd](std::int32_t& value) {
        return readBitLongWithinBody(buf, version, bodyEnd, value);
    };
    const auto readDouble = [version, buf, bodyEnd](double& value) {
        return readBitDoubleWithinBody(buf, version, bodyEnd, value)
            && std::isfinite(value);
    };
    const auto readFlag = [version, buf, bodyEnd](bool& value) {
        return readBitWithinBody(buf, version, bodyEnd, value);
    };
    const auto readColor = [version, buf, sBuf, bodyEnd, stringEnd](
                               int& value,
                               DRW_DwgCmcColorMetadata& metadata) {
        std::uint32_t parsedValue = 0;
        std::int32_t rgb24 = -1;
        bool hasRgb = false;
        std::uint8_t method = 0;
        std::uint8_t flags = 0;
        std::uint16_t rawIndex = 0;
        UTF8STRING colorName;
        UTF8STRING bookName;
        if (!readCmColorWithinBounds(buf, sBuf, version, bodyEnd, stringEnd,
                                     parsedValue, &rgb24, &colorName,
                                     &bookName, &hasRgb, &method, &flags,
                                     &rawIndex))
            return false;
        value = static_cast<int>(parsedValue);
        metadata = {};
        if (version >= DRW::AC1018) {
            metadata.present = true;
            metadata.method = method;
            metadata.flags = flags;
            metadata.rawIndex = rawIndex;
            metadata.rgb24 = hasRgb ? rgb24 : -1;
            metadata.hasRgb = hasRgb;
            metadata.colorName = std::move(colorName);
            metadata.bookName = std::move(bookName);
        }
        return true;
    };
    const auto readHandle = [this, &hBuff, handleEndBit](std::uint32_t& value) {
        dwgHandle parsedHandle;
        if (!readBoundedObjectHandle(hBuff, handle, false, parsedHandle,
                                     handleEndBit))
            return false;
        value = parsedHandle.ref;
        return true;
    };

    if (!readShort(m_modelDoc.m_modelDocClassVersion)
        || !readText(m_modelDoc.m_description)
        || !readFlag(m_modelDoc.m_modifiedForRecompute))
        return fail();
    if (version >= DRW::AC1032) {
        if (!readText(m_modelDoc.m_displayName)
            || !readLong(m_modelDoc.m_viewStyleFlags))
            return fail();
    }

    if (!readShort(m_classVersion)
        || !readLong(m_flags)
        || !readHandle(m_identifierStyleHandle)
        || !readColor(m_identifierColor, m_colorCmc[0])
        || !readDouble(m_identifierHeight)
        || !readHandle(m_arrowStartSymbolHandle)
        || !readHandle(m_arrowEndSymbolHandle)
        || !readColor(m_arrowSymbolColor, m_colorCmc[1])
        || !readDouble(m_arrowSymbolSize)
        || !readText(m_identifierExcludeCharacters)
        || !readDouble(m_arrowSymbolExtensionLength)
        || !readHandle(m_planeLineTypeHandle)
        || !readSignedLong(m_planeLineWeight)
        || !readColor(m_planeLineColor, m_colorCmc[2])
        || !readHandle(m_bendLineTypeHandle)
        || !readSignedLong(m_bendLineWeight)
        || !readColor(m_bendLineColor, m_colorCmc[3])
        || !readDouble(m_bendLineLength)
        || !readDouble(m_endLineLength)
        || !readHandle(m_viewLabelTextStyleHandle)
        || !readColor(m_viewLabelTextColor, m_colorCmc[4])
        || !readDouble(m_viewLabelTextHeight)
        || !readLong(m_viewLabelAttachment)
        || !readDouble(m_viewLabelOffset)
        || !readLong(m_viewLabelAlignment)
        || !readText(m_viewLabelPattern)
        || !readColor(m_hatchColor, m_colorCmc[5])
        || !readColor(m_hatchBackgroundColor, m_colorCmc[6])
        || !readText(m_hatchPattern)
        || !readDouble(m_hatchScale)
        || !readSignedLong(m_hatchTransparency)
        || !readFlag(m_unknownB1)
        || !readFlag(m_unknownB2)
        || !readSignedLong(m_identifierPosition)
        || !readDouble(m_identifierOffset)
        || !readSignedLong(m_arrowPosition)
        || !readDouble(m_endLineOvershoot))
        return fail();

    std::int32_t hatchAngleCount = 0;
    if (!readSignedLong(hatchAngleCount))
        return fail();
    if (hatchAngleCount < 0 || hatchAngleCount > kMaxHatchAngles)
        return fail();
    if (!countFitsObjectBody(buf, version, bodyEnd, hatchAngleCount, 2))
        return fail();
    m_hatchAngles.clear();
    if (!DRW::reserve(m_hatchAngles, hatchAngleCount))
        return fail();
    for (std::int32_t i = 0; i < hatchAngleCount; ++i) {
        double hatchAngle = 0.0;
        if (!readDouble(hatchAngle))
            return fail();
        m_hatchAngles.push_back(hatchAngle);
    }

    if (!buf->isGood() || !sBuf->isGood() || !hBuff.isGood()
        || !bodyFits())
        return fail();
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    return true;
    } catch (...) {
        return fail();
    }
}

void DRW_BreakData::reset() {
    tType = DRW::BREAKDATA;
    m_pointRefHandles.clear();
    m_dimensionHandle = 0;
    m_dxfInBreakData = false;
    DRW_TableEntry::reset();
}

bool DRW_BreakData::parseCode(int code, const std::unique_ptr<dxfReader>& reader) {
    if (code == 100) {
        m_dxfInBreakData = reader->getStringView() == "AcDbBreakData";
        return true;
    }
    if (!m_dxfInBreakData)
        return DRW_TableEntry::parseCode(code, reader);
    switch (code) {
    case 90:
        reader->getInt32();
        return true;
    case 330:
        if (m_pointRefHandles.size() >= dwgSafety::MaxOwnedObjectCount)
            return false;
        m_pointRefHandles.push_back(static_cast<std::uint32_t>(reader->getHandleString()));
        return true;
    case 331:
        m_dimensionHandle = static_cast<std::uint32_t>(reader->getHandleString());
        return true;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
}

bool DRW_BreakData::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs) {
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    if (buf == nullptr) {
        reset();
        return false;
    }
    try {
    reset();
    dwgBuffer stringBuffer = *buf;
    dwgBuffer *stringBuf = version > DRW::AC1018 ? &stringBuffer : nullptr;
    bool ret = DRW_TableEntry::parseDwg(version, buf, stringBuf, bs);
    DRW_DBG("\n***************************** parsing BREAKDATA ************************\n");
    if (!ret) return fail();
    std::uint32_t bodyEnd = objSize;
    if (version > DRW::AC1018
        && !objectBodyDataEnd(version, stringBuf, objSize, bodyEnd))
        return fail();
    if (!objectBodyFitsSize(currentObjectDwgBit(buf), bodyEnd)
        || !dictionaryBitRangeAvailable(buf, version, bodyEnd, 2))
        return fail();

    dwgBuffer hBuff = *buf;
    std::uint64_t handleEndBit = 0;
    if (!objectHandleStreamEndBit(*buf, version, objSize, bs, handleEndBit))
        return fail();
    seekObjectHandleStream(version, &hBuff, objSize,
                           /*includeLegacyObjectSize=*/true);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!hBuff.isGood()
        || !readObjectCommonHandles(&hBuff, version, handle, numReactors, xDictFlag,
                                    &parsedParentHandle, &parsedReactors,
                                    &parsedXDictHandle, handleEndBit))
        return fail();

    std::int32_t pointRefCount = 0;
    if (!readBitLongWithinBody(buf, version, bodyEnd, pointRefCount)
        || pointRefCount < 0 || pointRefCount > 100000)
        return fail();
    if (!objectBodyFitsSize(currentObjectDwgBit(buf), bodyEnd))
        return fail();
    const std::uint64_t requiredHandles =
        static_cast<std::uint64_t>(pointRefCount) + 1u;
    std::uint64_t currentHandleBit = 0;
    if (!objectCurrentBit(hBuff, currentHandleBit)
        || currentHandleBit > handleEndBit
        || requiredHandles > (handleEndBit - currentHandleBit) / 8u)
        return fail();

    dwgBuffer handleProbe = hBuff;
    std::vector<std::uint32_t> pointRefs;
    if (!DRW::reserve(pointRefs, pointRefCount))
        return fail();
    for (std::int32_t i = 0; i < pointRefCount; ++i) {
        std::uint32_t pointRef = 0;
        if (!readObjectHandleRefTransactional(&handleProbe, pointRef,
                                              handleEndBit))
            return fail();
        pointRefs.push_back(pointRef);
    }
    std::uint32_t dimensionHandle = 0;
    if (!readObjectHandleRefTransactional(&handleProbe, dimensionHandle,
                                          handleEndBit))
        return fail();
    if (!buf->isGood() || !handleProbe.isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(buf), bodyEnd))
        return fail();
    m_pointRefHandles = std::move(pointRefs);
    m_dimensionHandle = dimensionHandle;
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_BreakPointRef::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs) {
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    if (buf == nullptr) {
        reset();
        return false;
    }
    try {
    reset();
    dwgBuffer stringBuffer = *buf;
    dwgBuffer *stringBuf = version > DRW::AC1018 ? &stringBuffer : nullptr;
    bool ret = DRW_TableEntry::parseDwg(version, buf, stringBuf, bs);
    DRW_DBG("\n***************************** parsing BREAKPOINTREF ********************\n");
    if (!ret) return fail();
    std::uint32_t bodyEnd = objSize;
    if (version > DRW::AC1018
        && !objectBodyDataEnd(version, stringBuf, objSize, bodyEnd))
        return fail();
    if (!objectBodyFitsSize(currentObjectDwgBit(buf), bodyEnd))
        return fail();
    dwgBuffer hBuff = *buf;
    std::uint64_t handleEndBit = 0;
    if (!objectHandleStreamEndBit(*buf, version, objSize, bs, handleEndBit))
        return fail();
    seekObjectHandleStream(version, &hBuff, objSize,
                           /*includeLegacyObjectSize=*/true);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!hBuff.isGood()
        || !readObjectCommonHandles(&hBuff, version, handle, numReactors, xDictFlag,
                                    &parsedParentHandle, &parsedReactors,
                                    &parsedXDictHandle, handleEndBit))
        return fail();
    if (!buf->isGood() || !hBuff.isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(buf), bodyEnd))
        return fail();
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_VisualStyle::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    // The modern opaque tail repeats70 as a property count, not the style
    // type. Its values must remain raw without aliasing basic metadata.
    switch (code) {
    case 100:
        m_dxfInVisualStyle = reader->getStringView() == "AcDbVisualStyle";
        return DRW_TableEntry::parseCode(code, reader);
    case 291:
        if (m_dxfInVisualStyle && !m_dxfInPropertyTail) {
            m_body.internalOnly = reader->getBool();
            m_dxfInPropertyTail = true; // Presence matters, including false.
        }
        return DRW_TableEntry::parseCode(code, reader);
    case 2:
    case 4:
        if (m_dxfInVisualStyle && !m_dxfInPropertyTail
            && !replaceDxfRetainedStringField(
                reader, m_dxfRetainedDescBytes, desc,
                reader->getUtf8String()))
            return false;
        break;
    case 45:
        if (m_dxfInVisualStyle && reader->getVersion() == DRW::AC1021) {
            m_body.legacyReserved = reader->getDouble();
            m_body.hasLegacyReserved = true;
        }
        break;
    case 70:
        if (m_dxfInVisualStyle && !m_dxfInPropertyTail)
            type = reader->getInt32();
        break;
    default:
        if (m_dxfInVisualStyle && !m_dxfInPropertyTail
            && dxfRendering::Observation::applyPrimary(*this,code,reader))
            // Preserve the prior common-parser cursor cleanup for these
            // formerly unmodeled scalar codes, including pending XDATA.
            return DRW_TableEntry::parseCode(code, reader);
        return DRW_TableEntry::parseCode(code, reader);
    }
    return true;
}

// object is parsed from a size-bounded buffer so any unread tail is
// safely discarded by the caller.
//
// Full AcDbVisualStyle body decode. Field order transcribed 1:1 from dwgTs
// parseObjects.ts parseVisualStyle / readVisualStyleLegacyBody (1587-1627) /
// readVisualStyleR2010bBody (1762-1832) / readVisualStyleR2013bExpansion
// (1651-1710), cross-checked against libreDWG dwg2.spec:2119-2289.
// Bit-primitive map: readBitLong->getBitLong, readBitDouble->getBitDouble,
// readBitShort->getBitShort, readBit->getBit, readRawChar->getRawChar8,
// readCmColor->readObjectCmColor, readObjectText->getVariableText.
bool DRW_VisualStyle::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    if (buf == nullptr)
        return fail();
    try {
    reset();
    dwgBuffer sBuff = *buf;
    dwgBuffer *sBuf = buf;
    if (version > DRW::AC1018) {  // 2007+ uses separate string stream
        sBuf = &sBuff;
    }
    bool ret = DRW_TableEntry::parseDwg(version, buf, sBuf, bs);
    DRW_DBG("\n***************************** parsing VISUALSTYLE *********************\n");
    if (!ret) return fail();

    // The body cursor and the R2007+ string cursor are advanced on private
    // forks. Every primitive must fit before it commits, so a truncated body
    // cannot consume the following handle stream or publish partial state.
    dwgBuffer bodyBuff = *buf;
    dwgBuffer stringBuff = sBuff;
    dwgBuffer *bodyBuf = &bodyBuff;
    dwgBuffer *bodySBuf = version > DRW::AC1018 ? &stringBuff : bodyBuf;
    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, sBuff, objSize, bodyEnd, stringEnd))
        return fail();
    const auto bodyBytesRemaining = [&]() {
        if (version >= DRW::AC1015 && bodyEnd != 0)
            return currentObjectDwgBit(bodyBuf) < bodyEnd;
        return bodyBuf->numRemainingBytes() > 0;
    };
    const auto readLong = [&](std::int32_t& value) {
        return readBitLongWithinBody(bodyBuf, version, bodyEnd, value);
    };
    const auto readShort = [&](std::int32_t& value) {
        return readBitShortWithinBody(bodyBuf, version, bodyEnd, value);
    };
    const auto readDouble = [&](double& value) {
        return readBitDoubleWithinBody(bodyBuf, version, bodyEnd, value)
            && std::isfinite(value);
    };
    const auto readBit = [&](bool& value) {
        return readBitWithinBody(bodyBuf, version, bodyEnd, value);
    };
    const auto readByte = [&](std::int32_t& value) {
        std::uint8_t parsed = 0;
        if (!readRawCharWithinBody(bodyBuf, version, bodyEnd, parsed))
            return false;
        value = parsed;
        return true;
    };
    const auto readColor = [&](int& value) {
        auto& encoding = m_body.m_encoding;
        if (encoding.colorCount >= encoding.colors.size())
            return false;
        DRW_VisualStyleColor source;
        source.modern = version >= DRW::AC1018;
        auto prefix = bodyBuf->forkIndependent();
        source.rawIndex = prefix.getBitShort();
        if (source.modern) {
            source.rawRgb = prefix.getBitLong();
            source.flags = prefix.getRawChar8();
        }
        std::uint32_t parsed = 0;
        if (!readCmColorWithinBounds(bodyBuf, bodySBuf, version, bodyEnd,
                                     stringEnd, parsed, nullptr, &source.name,
                                     &source.bookName, nullptr, nullptr,
                                     nullptr, &source.cmcIndex)
            || !prefix.isGood())
            return false;
        value = static_cast<int>(parsed);
        source.normalizedIndex = value;
        source.present = true;
        encoding.colors[encoding.colorCount++] = std::move(source);
        return true;
    };
    const auto readText = [&](UTF8STRING& value) {
        return readVariableTextWithinBounds(bodyBuf, bodySBuf, version,
                                            bodyEnd, stringEnd, value);
    };
    const auto readCompanion = [&]() {
        auto& encoding = m_body.m_encoding;
        std::int32_t value = 0;
        if (encoding.companionCount >= encoding.companions.size()
            || !readShort(value))
            return false;
        encoding.companions[encoding.companionCount++] =
            static_cast<std::uint16_t>(value);
        return true;
    };

    if (bodyBytesRemaining() && !readText(desc))
        return fail();
    if (bodyBytesRemaining() && !readLong(type))
        return fail();

    if (version < DRW::AC1024 && bodyBytesRemaining()) {
        if (!readLong(m_body.faceLightingModel)
            || !readLong(m_body.faceLightingQuality)
            || !readLong(m_body.faceColorMode)
            || !readDouble(m_body.faceOpacity)
            || !readDouble(m_body.faceSpecular)
            || !readColor(m_body.faceMonoColor)
            || !readLong(m_body.faceModifier)
            || !readLong(m_body.edgeModel)
            || !readLong(m_body.edgeStyle)
            || !readColor(m_body.edgeIntersectionColor)
            || !readColor(m_body.edgeObscuredColor)
            || !readLong(m_body.edgeObscuredLtype)
            || !readDouble(m_body.edgeCreaseAngle)
            || !readLong(m_body.edgeModifier)
            || !readColor(m_body.edgeColor)
            || !readDouble(m_body.edgeOpacity)
            || !readShort(m_body.edgeWidth)
            || !readShort(m_body.edgeOverhang)
            || !readLong(m_body.edgeJitter)
            || !readColor(m_body.edgeSilhouetteColor)
            || !readShort(m_body.edgeSilhouetteWidth)
            || !readByte(m_body.edgeHaloGap)
            || !readShort(m_body.edgeIsolines)
            || !readBit(m_body.edgeDoHidePrecision)
            || !readShort(m_body.edgeStyleApply)
            || !readShort(m_body.edgeIntersectionLtype)
            || !readLong(m_body.displaySettings))
            return fail();
        std::int32_t brightness = 0;
        if (!readLong(brightness))
            return fail();
        m_body.displayBrightness = static_cast<double>(brightness);

        if (bodyBytesRemaining()) {
            double ignoredReserved = 0.0;
            if (!readLong(m_body.displayShadowType))
                return fail();
            if (version >= DRW::AC1021) {
                if (!readDouble(ignoredReserved))
                    return fail();
                m_body.legacyReserved = ignoredReserved;
                m_body.hasLegacyReserved = true;
            }
            if (!readBit(m_body.internalOnly))
                return fail();
        }
    } else if (version >= DRW::AC1024 && bodyBytesRemaining()) {
        if (!readShort(m_body.extLightingModel)
            || !readBit(m_body.internalOnly)
            || !readLong(m_body.faceLightingModel) || !readCompanion()
            || !readLong(m_body.faceLightingQuality) || !readCompanion()
            || !readLong(m_body.faceColorMode) || !readCompanion()
            || !readShort(m_body.faceModifier) || !readCompanion()
            || !readDouble(m_body.faceOpacity) || !readCompanion()
            || !readDouble(m_body.faceSpecular) || !readCompanion()
            || !readColor(m_body.faceMonoColor) || !readCompanion()
            || !readLong(m_body.edgeModel) || !readCompanion()
            || !readLong(m_body.edgeStyle) || !readCompanion()
            || !readColor(m_body.edgeIntersectionColor) || !readCompanion()
            || !readColor(m_body.edgeObscuredColor) || !readCompanion()
            || !readLong(m_body.edgeObscuredLtype) || !readCompanion()
            || !readLong(m_body.edgeIntersectionLtype) || !readCompanion()
            || !readDouble(m_body.edgeCreaseAngle) || !readCompanion()
            || !readLong(m_body.edgeModifier) || !readCompanion()
            || !readColor(m_body.edgeColor) || !readCompanion()
            || !readDouble(m_body.edgeOpacity) || !readCompanion()
            || !readLong(m_body.edgeWidth) || !readCompanion()
            || !readLong(m_body.edgeOverhang) || !readCompanion()
            || !readLong(m_body.edgeJitter) || !readCompanion()
            || !readColor(m_body.edgeSilhouetteColor) || !readCompanion()
            || !readLong(m_body.edgeSilhouetteWidth) || !readCompanion()
            || !readLong(m_body.edgeHaloGap) || !readCompanion())
            return fail();
        std::int32_t isolines = 0;
        if (!readLong(isolines) || !readCompanion())
            return fail();
        m_body.m_encoding.hasSourceIsolines = true;
        m_body.m_encoding.sourceIsolines = isolines;
        m_body.edgeIsolines = isolines > DRW_VisualStyleBody::kMaxEdgeIsolines
            ? DRW_VisualStyleBody::kMaxEdgeIsolines : isolines;
        if (!readBit(m_body.edgeDoHidePrecision) || !readCompanion()
            || !readLong(m_body.displaySettings) || !readCompanion()
            || !readDouble(m_body.displayBrightness) || !readCompanion()
            || !readLong(m_body.displayShadowType) || !readCompanion())
            return fail();

        if (version >= DRW::AC1027) {
            m_body.hasR2013bExpansion = true;
            if (!readBit(m_body.bProp1c) || !readCompanion()
                || !readBit(m_body.bProp1d) || !readCompanion()
                || !readBit(m_body.bProp1e) || !readCompanion()
                || !readBit(m_body.bProp1f) || !readCompanion()
                || !readBit(m_body.bProp20) || !readCompanion()
                || !readBit(m_body.bProp21) || !readCompanion()
                || !readBit(m_body.bProp22) || !readCompanion()
                || !readBit(m_body.bProp23) || !readCompanion()
                || !readBit(m_body.bProp24) || !readCompanion()
                || !readLong(m_body.blProp25) || !readCompanion()
                || !readDouble(m_body.bdProp26) || !readCompanion()
                || !readDouble(m_body.bdProp27) || !readCompanion()
                || !readLong(m_body.blProp28) || !readCompanion()
                || !readColor(m_body.cProp29) || !readCompanion()
                || !readLong(m_body.blProp2a) || !readCompanion()
                || !readLong(m_body.blProp2b) || !readCompanion()
                || !readColor(m_body.cProp2c) || !readCompanion()
                || !readBit(m_body.bProp2d) || !readCompanion()
                || !readLong(m_body.blProp2e) || !readCompanion()
                || !readLong(m_body.blProp2f) || !readCompanion()
                || !readLong(m_body.blProp30) || !readCompanion()
                || !readBit(m_body.bProp31) || !readCompanion()
                || !readLong(m_body.blProp32) || !readCompanion()
                || !readColor(m_body.cProp33) || !readCompanion()
                || !readDouble(m_body.bdProp34) || !readCompanion()
                || !readLong(m_body.edgeWiggle) || !readCompanion()
                || !readText(m_body.strokes) || !readCompanion()
                || !readBit(m_body.bProp37) || !readCompanion()
                || !readDouble(m_body.bdProp38) || !readCompanion()
                || !readDouble(m_body.bdProp39) || !readCompanion())
                return fail();
        }
    }

    *buf = bodyBuff;
    if (version > DRW::AC1018)
        sBuff = stringBuff;

    // The common handle stream is detached from the data body in every
    // version carrying an object-size boundary. Validate it from a fork so
    // the body cursor remains available to the raw replay path.
    dwgBuffer hBuff = *buf;
    std::uint64_t handleEndBit = 0;
    if (!objectHandleStreamEndBit(*buf, version, objSize, bs, handleEndBit))
        return fail();
    seekObjectHandleStream(version, &hBuff, objSize,
                           /*includeLegacyObjectSize=*/true);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!hBuff.isGood()
        || !readObjectCommonHandles(&hBuff, version, handle, numReactors, xDictFlag,
                                    &parsedParentHandle, &parsedReactors,
                                    &parsedXDictHandle, handleEndBit))
        return fail();

    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;

    // m_bodyDecoded is true only when both the detached string/data streams
    // and the common handle stream were consumed without a structural error.
    m_bodyDecoded = buf->isGood() && sBuf->isGood() && hBuff.isGood()
        && objectBodyFitsSize(currentObjectDwgBit(buf), bodyEnd)
        && objectBodyFitsSize(currentObjectDwgBit(sBuf), stringEnd);
    return m_bodyDecoded ? true : fail();
    } catch (...) {
        return fail();
    }
}

bool DRW_VisualStyle::encodeDwg(DRW::Version version, dwgBufferW *buf,
                                dwgBufferW *strBuf,
                                dwgBufferW *handleBuf) const {
    if (buf == nullptr || version < DRW::AC1015
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || extensionDictionaryFlag() > 1)
        return false;
    const auto validColor = [](int color) {
        return validUnsignedBitShort(color);
    };
    const auto validDouble = [](double value) {
        return std::isfinite(value);
    };
    if (!validColor(m_body.faceMonoColor)
        || !validColor(m_body.edgeIntersectionColor)
        || !validColor(m_body.edgeObscuredColor)
        || !validColor(m_body.edgeColor)
        || !validColor(m_body.edgeSilhouetteColor)
        || !validDouble(m_body.faceOpacity)
        || !validDouble(m_body.faceSpecular)
        || !validDouble(m_body.edgeCreaseAngle)
        || !validDouble(m_body.edgeOpacity)
        || !validDouble(m_body.displayBrightness)
        || !validDouble(m_body.legacyReserved)
        || m_body.edgeIsolines < 0
        || m_body.edgeIsolines > DRW_VisualStyleBody::kMaxEdgeIsolines
        || (version < DRW::AC1024
            && (!validUnsignedBitShort(m_body.edgeWidth)
                || !validUnsignedBitShort(m_body.edgeOverhang)
                || !validUnsignedBitShort(m_body.edgeSilhouetteWidth)
                || !validUnsignedBitShort(m_body.edgeStyleApply)
                || !validUnsignedBitShort(m_body.edgeIntersectionLtype)
                || m_body.edgeHaloGap < 0
                || m_body.edgeHaloGap
                    > std::numeric_limits<std::uint8_t>::max()))
        || (version >= DRW::AC1024
            && !validUnsignedBitShort(m_body.extLightingModel))
        || (version >= DRW::AC1027
            && (!validDouble(m_body.bdProp26)
                || !validDouble(m_body.bdProp27)
                || !validDouble(m_body.bdProp34)
                || !validDouble(m_body.bdProp38)
                || !validDouble(m_body.bdProp39)
                || !validColor(m_body.cProp29)
                || !validColor(m_body.cProp2c)
                || !validColor(m_body.cProp33)))
        )
        return false;

    const auto& encoding = m_body.m_encoding;
    const std::size_t propertyCount = version < DRW::AC1024 ? 0u
        : version < DRW::AC1027 ? 28u : 58u;
    const std::size_t colorCount = version < DRW::AC1027 ? 5u : 8u;
    if ((encoding.companionCount != 0u && encoding.companionCount != 28u
            && encoding.companionCount != 58u)
        || encoding.companionCount > propertyCount
        || (encoding.colorCount != 0u && encoding.colorCount != 5u
            && encoding.colorCount != 8u)
        || encoding.colorCount > colorCount)
        return false;
    for (std::size_t i = encoding.companionCount;
         i < encoding.companions.size(); ++i)
        if (encoding.companions[i] != 0u)
            return false;
    for (std::size_t i = 0; i < encoding.colors.size(); ++i) {
        const auto& source = encoding.colors[i];
        if (!source.present)
            continue;
        if (i >= encoding.colorCount
            || (source.modern && version < DRW::AC1018)
            || (!source.modern && (source.flags != 0u
                || !source.name.empty() || !source.bookName.empty()))
            || ((source.flags & 1u) == 0u && !source.name.empty())
            || ((source.flags & 2u) == 0u && !source.bookName.empty()))
            return false;
    }
    if (encoding.hasSourceIsolines
        && encoding.sourceIsolines > DRW_VisualStyleBody::kMaxEdgeIsolines
        && m_body.edgeIsolines == DRW_VisualStyleBody::kMaxEdgeIsolines)
        return false; // Do not silently emit the unchanged clamped view.

    dwgBufferW *const callerBody = buf;
    dwgBufferW *const stringDest =
        strBuf != nullptr && version > DRW::AC1018 ? strBuf : callerBody;
    dwgBufferW *const handleDest =
        handleBuf != nullptr && version > DRW::AC1014
            ? handleBuf : callerBody;
    const bool separateStrings = stringDest != callerBody;
    const bool separateHandles =
        handleDest != callerBody && handleDest != stringDest;
    dwgBufferW stagedBody;
    dwgBufferW stagedStrings;
    dwgBufferW stagedHandles;
    try {
    stagedBody = *callerBody;
    if (separateStrings)
        stagedStrings = *stringDest;
    if (separateHandles)
        stagedHandles = *handleDest;
    buf = &stagedBody;
    dwgBufferW *sb = separateStrings ? &stagedStrings : buf;
    dwgBufferW *hb = handleDest == callerBody ? buf
        : handleDest == stringDest ? sb : &stagedHandles;
    std::size_t nextColor = 0;
    const auto putColor = [&](dwgBufferW *target, int color) {
        const auto& source = encoding.colors[nextColor++];
        // A changed legacy scalar is an explicit replacement. A same-value
        // replacement can clear source.present (or reset all m_encoding).
        if (!source.present || !source.modern
            || source.normalizedIndex != color) {
            target->putCmColor(version, static_cast<std::uint16_t>(color));
            return;
        }
        target->putBitShort(source.rawIndex);
        target->putBitLong(static_cast<std::int32_t>(source.rawRgb));
        target->putRawChar8(source.flags);
        if ((source.flags & 1u) != 0u)
            sb->putVariableText(version, source.name);
        if ((source.flags & 2u) != 0u)
            sb->putVariableText(version, source.bookName);
    };
    std::size_t nextCompanion = 0;
    const auto putCompanion = [&]() {
        const auto value = nextCompanion < encoding.companionCount
            ? encoding.companions[nextCompanion] : 0u;
        ++nextCompanion;
        buf->putBitShort(static_cast<std::uint16_t>(value));
    };
    const auto putShort = [](dwgBufferW *target, int value) {
        target->putBitShort(static_cast<std::uint16_t>(value));
    };
    const auto putByte = [](dwgBufferW *target, int value) {
        target->putRawChar8(static_cast<std::uint8_t>(value));
    };
    const auto putIsolines = [](dwgBufferW *target, int value) {
        target->putBitLong(value);
    };

    sb->putVariableText(version, desc);
    buf->putBitLong(type);

    if (version < DRW::AC1024) {
        buf->putBitLong(m_body.faceLightingModel);
        buf->putBitLong(m_body.faceLightingQuality);
        buf->putBitLong(m_body.faceColorMode);
        buf->putBitDouble(m_body.faceOpacity);
        buf->putBitDouble(m_body.faceSpecular);
        putColor(buf, m_body.faceMonoColor);
        buf->putBitLong(m_body.faceModifier);

        buf->putBitLong(m_body.edgeModel);
        buf->putBitLong(m_body.edgeStyle);
        putColor(buf, m_body.edgeIntersectionColor);
        putColor(buf, m_body.edgeObscuredColor);
        buf->putBitLong(m_body.edgeObscuredLtype);
        buf->putBitDouble(m_body.edgeCreaseAngle);
        buf->putBitLong(m_body.edgeModifier);
        putColor(buf, m_body.edgeColor);
        buf->putBitDouble(m_body.edgeOpacity);
        putShort(buf, m_body.edgeWidth);
        putShort(buf, m_body.edgeOverhang);
        buf->putBitLong(m_body.edgeJitter);
        putColor(buf, m_body.edgeSilhouetteColor);
        putShort(buf, m_body.edgeSilhouetteWidth);
        putByte(buf, m_body.edgeHaloGap);
        putShort(buf, m_body.edgeIsolines);
        buf->putBit(m_body.edgeDoHidePrecision ? 1 : 0);
        putShort(buf, m_body.edgeStyleApply);
        putShort(buf, m_body.edgeIntersectionLtype);

        buf->putBitLong(m_body.displaySettings);
        buf->putBitLong(visualStyleLong(m_body.displayBrightness));
        buf->putBitLong(m_body.displayShadowType);
        if (version >= DRW::AC1021)
            buf->putBitDouble(m_body.hasLegacyReserved
                ? m_body.legacyReserved : 0.0);
        buf->putBit(m_body.internalOnly ? 1 : 0);
    } else {
        putShort(buf, m_body.extLightingModel);
        buf->putBit(m_body.internalOnly ? 1 : 0);

        buf->putBitLong(m_body.faceLightingModel); putCompanion();
        buf->putBitLong(m_body.faceLightingQuality); putCompanion();
        buf->putBitLong(m_body.faceColorMode); putCompanion();
        putShort(buf, m_body.faceModifier); putCompanion();
        buf->putBitDouble(m_body.faceOpacity); putCompanion();
        buf->putBitDouble(m_body.faceSpecular); putCompanion();
        putColor(buf, m_body.faceMonoColor); putCompanion();

        buf->putBitLong(m_body.edgeModel); putCompanion();
        buf->putBitLong(m_body.edgeStyle); putCompanion();
        putColor(buf, m_body.edgeIntersectionColor); putCompanion();
        putColor(buf, m_body.edgeObscuredColor); putCompanion();
        buf->putBitLong(m_body.edgeObscuredLtype); putCompanion();
        buf->putBitLong(m_body.edgeIntersectionLtype); putCompanion();
        buf->putBitDouble(m_body.edgeCreaseAngle); putCompanion();
        buf->putBitLong(m_body.edgeModifier); putCompanion();
        putColor(buf, m_body.edgeColor); putCompanion();
        buf->putBitDouble(m_body.edgeOpacity); putCompanion();
        buf->putBitLong(m_body.edgeWidth); putCompanion();
        buf->putBitLong(m_body.edgeOverhang); putCompanion();
        buf->putBitLong(m_body.edgeJitter); putCompanion();
        putColor(buf, m_body.edgeSilhouetteColor); putCompanion();
        buf->putBitLong(m_body.edgeSilhouetteWidth); putCompanion();
        buf->putBitLong(m_body.edgeHaloGap); putCompanion();
        putIsolines(buf, m_body.edgeIsolines); putCompanion();
        buf->putBit(m_body.edgeDoHidePrecision ? 1 : 0); putCompanion();

        buf->putBitLong(m_body.displaySettings); putCompanion();
        buf->putBitDouble(m_body.displayBrightness); putCompanion();
        buf->putBitLong(m_body.displayShadowType); putCompanion();

        if (version >= DRW::AC1027) {
            buf->putBit(m_body.bProp1c ? 1 : 0); putCompanion();
            buf->putBit(m_body.bProp1d ? 1 : 0); putCompanion();
            buf->putBit(m_body.bProp1e ? 1 : 0); putCompanion();
            buf->putBit(m_body.bProp1f ? 1 : 0); putCompanion();
            buf->putBit(m_body.bProp20 ? 1 : 0); putCompanion();
            buf->putBit(m_body.bProp21 ? 1 : 0); putCompanion();
            buf->putBit(m_body.bProp22 ? 1 : 0); putCompanion();
            buf->putBit(m_body.bProp23 ? 1 : 0); putCompanion();
            buf->putBit(m_body.bProp24 ? 1 : 0); putCompanion();
            buf->putBitLong(m_body.blProp25); putCompanion();
            buf->putBitDouble(m_body.bdProp26); putCompanion();
            buf->putBitDouble(m_body.bdProp27); putCompanion();
            buf->putBitLong(m_body.blProp28); putCompanion();
            putColor(buf, m_body.cProp29); putCompanion();
            buf->putBitLong(m_body.blProp2a); putCompanion();
            buf->putBitLong(m_body.blProp2b); putCompanion();
            putColor(buf, m_body.cProp2c); putCompanion();
            buf->putBit(m_body.bProp2d ? 1 : 0); putCompanion();
            buf->putBitLong(m_body.blProp2e); putCompanion();
            buf->putBitLong(m_body.blProp2f); putCompanion();
            buf->putBitLong(m_body.blProp30); putCompanion();
            buf->putBit(m_body.bProp31 ? 1 : 0); putCompanion();
            buf->putBitLong(m_body.blProp32); putCompanion();
            putColor(buf, m_body.cProp33); putCompanion();
            buf->putBitDouble(m_body.bdProp34); putCompanion();
            buf->putBitLong(m_body.edgeWiggle); putCompanion();
            sb->putVariableText(version, m_body.strokes); putCompanion();
            buf->putBit(m_body.bProp37 ? 1 : 0); putCompanion();
            buf->putBitDouble(m_body.bdProp38); putCompanion();
            buf->putBitDouble(m_body.bdProp39); putCompanion();
        }
    }

    putCommonObjectHandlePrefix(
        hb, static_cast<std::uint32_t>(parentHandle), reactorCount(),
        extensionDictionaryFlag(), &reactorHandles, xDictHandle);
    if (!buf->isGood() || !sb->isGood() || !hb->isGood())
        return false;
    callerBody->swap(stagedBody);
    if (separateStrings)
        stringDest->swap(stagedStrings);
    if (separateHandles)
        handleDest->swap(stagedHandles);
    return true;
    } catch (...) {
        return false;
    }
}

// DBCOLOR (AcDbColor) per ODA spec §20.4 / libreDWG dwg2.spec:2404-2408.
// Layout: common preamble + FIELD_CMC + START_OBJECT_HANDLE_STREAM.
bool DRW_DbColor::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    if (buf == nullptr)
        return fail();
    try {
    reset();
    dwgBuffer sBuff = *buf;
    dwgBuffer *sBuf = buf;
    if (version > DRW::AC1018) {  // 2007+ uses separate string stream
        sBuf = &sBuff;
    }
    bool ret = DRW_TableEntry::parseDwg(version, buf, sBuf, bs);
    DRW_DBG("\n***************************** parsing DBCOLOR (AcDbColor) ***************\n");
    if (!ret)
        return fail();

    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, sBuff, objSize, bodyEnd, stringEnd))
        return fail();

    // Single FIELD_CMC per the spec. Stage the complete payload so a short
    // RGB/method/name field cannot advance the body or string cursor.
    std::int32_t rgb24 = -1;
    bool hasRgbColor = false;
    std::uint8_t parsedColorMethod = 0;
    std::uint8_t parsedColorFlags = 0u;
    std::uint16_t parsedColorDwgIndex = 0u;
    UTF8STRING cmcName, cmcBookName;
    std::uint32_t colorRet = 0;
    if (!readCmColorWithinBounds(buf, sBuf, version, bodyEnd, stringEnd,
                                 colorRet, &rgb24, &cmcName, &cmcBookName,
                                 &hasRgbColor, &parsedColorMethod,
                                 &parsedColorFlags, &parsedColorDwgIndex))
        return fail();
    if (parsedColorMethod != dwgColor::BYLAYER
        && parsedColorMethod != dwgColor::BYBLOCK
        && parsedColorMethod != dwgColor::RGB
        && parsedColorMethod != dwgColor::ACIS)
        return fail();
    if (!buf->isGood() || !sBuf->isGood())
        return fail();
    const std::uint16_t parsedColorIndex = static_cast<std::uint16_t>(colorRet);
    const std::int32_t parsedRgb = hasRgbColor ? rgb24 : -1;
    const UTF8STRING parsedName = std::move(cmcName);
    const UTF8STRING parsedBookName = std::move(cmcBookName);
    DRW_DBG("DBCOLOR method: "); DRW_DBGH(parsedColorMethod);
    DRW_DBG(" idx: "); DRW_DBG(parsedColorIndex);
    DRW_DBG(" rgb: "); DRW_DBGH(parsedRgb); DRW_DBG("\n");
    // START_OBJECT_HANDLE_STREAM follows the CMC. Fixed DBCOLOR records use
    // the object-size boundary in R2004+; raw pre-R2004 carriers keep handles
    // inline in the body. Restore the fork cursor because dwgBuffer copies
    // start at byte zero while preserving only the bit offset.
    dwgBuffer hBuff = *buf;
    std::uint64_t handleEndBit = 0;
    if (!objectHandleStreamEndBit(*buf, version, objSize, bs, handleEndBit))
        return fail();
    const std::uint64_t cursor = buf->getPosition();
    const std::uint8_t cursorBit = buf->getBitPos();
    if (!hBuff.setPosition(cursor))
        return fail();
    hBuff.setBitPos(cursorBit);
    seekObjectHandleStream(version, &hBuff, objSize,
                           /*includeLegacyObjectSize=*/true);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!hBuff.isGood()
        || !readObjectCommonHandles(&hBuff, version, handle, numReactors, xDictFlag,
                                    &parsedParentHandle, &parsedReactors,
                                    &parsedXDictHandle, handleEndBit))
        return fail();
    if (!buf->isGood() || !sBuf->isGood() || !hBuff.isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(buf), bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(sBuf), stringEnd))
        return fail();

    colorIndex = static_cast<std::uint16_t>(colorRet);
    rgb = parsedRgb;
    colorMethod = parsedColorMethod;
    colorDwgFlags = parsedColorFlags;
    colorDwgIndex = parsedColorDwgIndex;
    colorDwgMetadataPresent = version >= DRW::AC1018;
    name = parsedName;
    bookName = parsedBookName;
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_DbColor::encodeDwg(DRW::Version version, dwgBufferW *buf,
                            dwgBufferW *strBuf,
                            dwgBufferW *handleBuf) const {
    if (buf == nullptr || version < DRW::AC1018
        || !dwgSafety::validReactorCount(numReactors)
        || xDictFlag > 1 || rgb < -1 || rgb > 0x00FFFFFF
        || (!colorDwgMetadataPresent
            && (colorDwgFlags != 0u || colorDwgIndex != 0u)))
        return false;

    const bool hasRgb = rgb >= 0;
    const std::uint8_t method = colorMethod != 0u ? colorMethod
        : hasRgb ? static_cast<std::uint8_t>(dwgColor::RGB)
        : colorIndex == 0u ? static_cast<std::uint8_t>(dwgColor::BYBLOCK)
        : colorIndex == 256u ? static_cast<std::uint8_t>(dwgColor::BYLAYER)
                             : static_cast<std::uint8_t>(dwgColor::ACIS);
    std::uint16_t index = colorIndex;
    std::int32_t rgb24 = -1;
    switch (method) {
    case dwgColor::BYLAYER:
        index = 256;
        break;
    case dwgColor::BYBLOCK:
        index = 0;
        break;
    case dwgColor::RGB:
        if (!hasRgb)
            return false;
        index = 256u;
        rgb24 = rgb;
        break;
    case dwgColor::ACIS:
        if (index > 255)
            return false;
        break;
    default:
        return false;
    }

    std::uint8_t flags = 0u;
    if (colorDwgMetadataPresent) {
        if (colorDwgIndex != 0u || (colorDwgFlags & ~0x03u) != 0u
            || ((colorDwgFlags & 0x01u) == 0u && !name.empty())
            || ((colorDwgFlags & 0x02u) == 0u && !bookName.empty()))
            return false;
        flags = colorDwgFlags;
    } else {
        flags = static_cast<std::uint8_t>((name.empty() ? 0u : 1u)
                                          | (bookName.empty() ? 0u : 2u));
    }

    if (flags != 0u && version > DRW::AC1018
        && (strBuf == nullptr || strBuf == buf))
        return false;

    dwgBufferW *const stringDest =
        (strBuf != nullptr && version > DRW::AC1018) ? strBuf : buf;
    dwgBufferW *const handleDest =
        (handleBuf != nullptr && version > DRW::AC1014) ? handleBuf : buf;
    const bool separateStrings = stringDest != buf;
    const bool separateHandles = handleDest != buf && handleDest != stringDest;
    dwgBufferW stagedBody;
    dwgBufferW stagedStrings;
    dwgBufferW stagedHandles;
    try {
        stagedBody = *buf;
        if (separateStrings)
            stagedStrings = *stringDest;
        if (separateHandles)
            stagedHandles = *handleDest;

        dwgBufferW *const bodyOut = &stagedBody;
        dwgBufferW *const stringOut = separateStrings
            ? &stagedStrings : bodyOut;
        dwgBufferW *const handleOut = handleDest == buf ? bodyOut
            : handleDest == stringDest ? stringOut : &stagedHandles;
        bodyOut->putCmColorWithFlags(version, method, index, rgb24, name,
                                     bookName, flags, stringOut);
        putCommonObjectHandlePrefix(
            handleOut, static_cast<std::uint32_t>(parentHandle), numReactors,
            xDictFlag, &reactorHandles, xDictHandle);
        if (!bodyOut->isGood() || !stringOut->isGood()
            || !handleOut->isGood())
            return false;

        buf->swap(stagedBody);
        if (separateStrings)
            stringDest->swap(stagedStrings);
        if (separateHandles)
            handleDest->swap(stagedHandles);
        return true;
    } catch (...) {
        return false;
    }
}

bool DRW_DimensionAssociation::encodeDwg(
    DRW::Version version, dwgBufferW *buf, dwgBufferW *strBuf,
    dwgBufferW *handleBuf) const {
    // DIMASSOC is introduced with the R2007 custom-class set. This encoder
    // writes the modeled AcDbOsnapPointRef profile, including ordered main
    // handles, XREF paths, and the single modeled intersection edge.
    if (buf == nullptr || version < DRW::AC1021
        || (m_associativityFlags & ~0x0Fu) != 0
        || m_osnapRefs.size() > 4
        || m_hasUnrepresentableDetail
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || extensionDictionaryFlag() > 1)
        return false;

    std::size_t activeSlots = 0;
    for (std::uint32_t flag = 1; flag <= 8; flag <<= 1) {
        if ((m_associativityFlags & flag) != 0)
            ++activeSlots;
    }
    if (activeSlots != m_osnapRefs.size())
        return false;

    for (const DRW_DimensionAssociationOsnapRef& ref : m_osnapRefs) {
        const bool intersectionType = ref.m_objectOsnapType == 6u
            || ref.m_objectOsnapType == 11u;
        const bool hasMainPath = ref.m_hasXrefObjectHandleString
            || !ref.m_xrefObjectHandleString.empty();
        const bool hasIntersectionPath =
            ref.m_hasIntersectionXrefObjectHandleString
            || !ref.m_intersectionXrefObjectHandleString.empty();
        const bool hasMainHandles = !ref.m_objectHandles.empty()
            || ref.m_objectHandle != 0;
        const bool mainHandlesValid =
            ref.m_objectHandles.size() <= dwgSafety::MaxOwnedObjectCount
            && ref.m_objectHandles.size()
                <= static_cast<std::size_t>(kMaxAssocItems)
            && (ref.m_objectHandles.empty()
                ? ref.m_objectHandle != DRW::NoHandle
                : ref.m_objectHandles.front() == ref.m_objectHandle
                    && std::all_of(
                        ref.m_objectHandles.begin(), ref.m_objectHandles.end(),
                        [](std::uint32_t handle) {
                            return handle != 0 && handle != DRW::NoHandle;
                        }));
        const bool intersectionFieldsAbsent =
            !ref.m_hasIntersectionObjectHandle
            && ref.m_intersectionObjectHandle == 0
            && !ref.m_hasIntersectionSubentType
            && ref.m_intersectionSubentType == 0
            && !ref.m_hasIntersectionGsMarker
            && ref.m_intersectionGsMarker == 0
            && !ref.m_hasIntersectionXrefObjectHandleString
            && ref.m_intersectionXrefObjectHandleString.empty();
        const bool intersectionValid = intersectionType
            ? ref.m_hasIntersectionObjectHandle
                && ref.m_intersectionObjectHandle != 0
                && ref.m_intersectionObjectHandle != DRW::NoHandle
                && hasMainHandles
            : intersectionFieldsAbsent;
        const bool pointMaskValid = ref.m_dxfPointComponentMask == 0
            || ref.m_dxfPointComponentMask == 0x07u;
        if (ref.m_className != "AcDbOsnapPointRef"
            || ref.m_objectOsnapType > 13u
            || !mainHandlesValid || !intersectionValid
            || (ref.m_objectOsnapType == 0u
                && (ref.m_hasSubentType || ref.m_hasGsMarker || hasMainPath))
            || (hasMainPath && ref.m_objectOsnapType == 0u)
            || (hasIntersectionPath && !intersectionType)
            || !pointMaskValid
            || (ref.m_dxfPointComponentMask == 0x07u
                && !ref.m_hasOsnapPoint)
            || !std::isfinite(ref.m_nearParameter)
            || !std::isfinite(ref.m_osnapPoint.x)
            || !std::isfinite(ref.m_osnapPoint.y)
            || !std::isfinite(ref.m_osnapPoint.z)
            || (ref.m_hasLastPointRef
                && ref.m_lastPointRef != 0 && ref.m_lastPointRef != 1))
            return false;
    }

    // Encode into private copies and publish all distinct destinations only
    // after the body, detached strings, and handle ledger are complete. Keep
    // intentional buffer aliases routed to one staged stream.
    dwgBufferW stagedBody;
    dwgBufferW stagedStrings;
    dwgBufferW stagedHandles;
    try {
        stagedBody = *buf;
        const bool separateStrings = strBuf != nullptr && strBuf != buf;
        const bool separateHandles = handleBuf != nullptr
            && handleBuf != buf && handleBuf != strBuf;
        if (separateStrings)
            stagedStrings = *strBuf;
        if (separateHandles)
            stagedHandles = *handleBuf;

        dwgBufferW *stringBuf = separateStrings ? &stagedStrings
                                                : &stagedBody;
        dwgBufferW *handles = handleBuf == nullptr || handleBuf == buf
            ? &stagedBody
            : (strBuf != nullptr && handleBuf == strBuf
                ? stringBuf : &stagedHandles);
        stagedBody.putBitLong(
            static_cast<std::int32_t>(m_associativityFlags));
        stagedBody.putBit(m_isTransSpace ? 1 : 0);
        stagedBody.putRawChar8(m_rotatedDimensionType);

        std::size_t refIndex = 0;
        for (std::uint32_t flag = 1; flag <= 8; flag <<= 1) {
            if ((m_associativityFlags & flag) == 0)
                continue;
            const DRW_DimensionAssociationOsnapRef& ref =
                m_osnapRefs[refIndex++];
            const bool intersectionType = ref.m_objectOsnapType == 6u
                || ref.m_objectOsnapType == 11u;
            const bool hasMainPath = ref.m_hasXrefObjectHandleString
                || !ref.m_xrefObjectHandleString.empty();
            const bool hasIntersectionPath =
                ref.m_hasIntersectionXrefObjectHandleString
                || !ref.m_intersectionXrefObjectHandleString.empty();
            const std::size_t xrefCount = ref.m_objectHandles.empty()
                ? (ref.m_objectHandle != 0 ? 1u : 0u)
                : ref.m_objectHandles.size();

            stringBuf->putVariableText(version, ref.m_className);
            stagedBody.putRawChar8(ref.m_objectOsnapType);
            stagedBody.putBitLong(static_cast<std::int32_t>(xrefCount));
            if (ref.m_objectOsnapType != 0u) {
                stagedBody.putBitLong(ref.m_subentType);
                stagedBody.putBitLong(ref.m_gsMarker);
                stagedBody.putBitLong(hasMainPath ? 1 : 0);
                if (hasMainPath)
                    stringBuf->putVariableText(
                        version, ref.m_xrefObjectHandleString);
            }
            stagedBody.putBitDouble(ref.m_hasNearParameter
                ? ref.m_nearParameter : 0.0);
            stagedBody.put3BitDouble(ref.m_hasOsnapPoint
                ? ref.m_osnapPoint : DRW_Coord{});
            if (intersectionType) {
                stagedBody.putBitLong(1); // one modeled intersection handle
                stagedBody.putBitLong(ref.m_intersectionSubentType);
                stagedBody.putBitLong(ref.m_intersectionGsMarker);
                stagedBody.putBitLong(hasIntersectionPath ? 1 : 0);
                if (hasIntersectionPath)
                    stringBuf->putVariableText(
                        version, ref.m_intersectionXrefObjectHandleString);
            }
            stagedBody.putBit(
                ref.m_hasLastPointRef && ref.m_lastPointRef != 0 ? 1 : 0);
        }

        putCommonObjectHandlePrefix(
            handles, static_cast<std::uint32_t>(parentHandle),
            static_cast<std::int32_t>(reactorHandles.size()),
            extensionDictionaryFlag(), &reactorHandles, xDictHandle);
        handles->putHandle(makeRefW(m_dimensionHandle, DRW::DwgSoftPointer));
        refIndex = 0;
        for (std::uint32_t flag = 1; flag <= 8; flag <<= 1) {
            if ((m_associativityFlags & flag) == 0)
                continue;
            const DRW_DimensionAssociationOsnapRef& ref =
                m_osnapRefs[refIndex++];
            if (ref.m_objectHandles.empty()) {
                if (ref.m_objectHandle != 0)
                    handles->putHandle(makeRefW(
                        ref.m_objectHandle, DRW::DwgSoftPointer));
            } else {
                for (std::uint32_t objectHandle : ref.m_objectHandles)
                    handles->putHandle(makeRefW(
                        objectHandle, DRW::DwgSoftPointer));
            }
            if (ref.m_objectOsnapType == 6u || ref.m_objectOsnapType == 11u)
                handles->putHandle(makeRefW(
                    ref.m_intersectionObjectHandle, DRW::DwgSoftPointer));
        }
        if (!stagedBody.isGood() || !stringBuf->isGood() || !handles->isGood())
            return false;

        buf->swap(stagedBody);
        if (strBuf != nullptr && strBuf != buf)
            strBuf->swap(stagedStrings);
        if (handleBuf != nullptr && handleBuf != buf
            && handleBuf != strBuf)
            handleBuf->swap(stagedHandles);
        return true;
    } catch (...) {
        return false;
    }
}

bool DRW_EvaluationGraph::encodeDwg(
    DRW::Version version, dwgBufferW *buf, dwgBufferW * /*strBuf*/,
    dwgBufferW *handleBuf) const {
    if (buf == nullptr || version < DRW::AC1021
        || m_nodes.size() > kMaxEntries || m_edges.size() > kMaxEntries
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || extensionDictionaryFlag() > 1)
        return false;

    dwgBufferW stagedBody;
    dwgBufferW stagedHandles;
    try {
        stagedBody = *buf;
        const bool separateHandles = handleBuf != nullptr && handleBuf != buf;
        if (separateHandles)
            stagedHandles = *handleBuf;
        dwgBufferW *handles = separateHandles ? &stagedHandles : &stagedBody;

        stagedBody.putBitLong(m_value96);
        stagedBody.putBitLong(m_value97);
        stagedBody.putBitLong(static_cast<std::int32_t>(m_nodes.size()));
        for (const DRW_EvaluationGraphNode& node : m_nodes) {
            stagedBody.putBitLong(node.m_index);
            stagedBody.putBitLong(node.m_flags);
            stagedBody.putBitLong(node.m_nextNodeIndex);
            stagedBody.putBitLong(node.m_data1);
            stagedBody.putBitLong(node.m_data2);
            stagedBody.putBitLong(node.m_data3);
            stagedBody.putBitLong(node.m_data4);
        }
        stagedBody.putBitLong(static_cast<std::int32_t>(m_edges.size()));
        for (const DRW_EvaluationGraphEdge& edge : m_edges) {
            stagedBody.putBitLong(edge.m_value92);
            stagedBody.putBitLong(edge.m_value93);
            stagedBody.putBitLong(edge.m_value94);
            stagedBody.putBitLong(edge.m_value91a);
            stagedBody.putBitLong(edge.m_value91b);
            stagedBody.putBitLong(edge.m_value92a);
            stagedBody.putBitLong(edge.m_value92b);
            stagedBody.putBitLong(edge.m_value92c);
            stagedBody.putBitLong(edge.m_value92d);
            stagedBody.putBitLong(edge.m_value92e);
        }

        putCommonObjectHandlePrefix(
            handles, static_cast<std::uint32_t>(parentHandle),
            static_cast<std::int32_t>(reactorHandles.size()),
            extensionDictionaryFlag(), &reactorHandles, xDictHandle);
        for (const DRW_EvaluationGraphNode& node : m_nodes)
            handles->putHandle(makeRefW(
                node.m_expressionHandle, DRW::DwgSoftPointer));
        if (!stagedBody.isGood() || !handles->isGood())
            return false;

        buf->swap(stagedBody);
        if (separateHandles)
            handleBuf->swap(stagedHandles);
        return true;
    } catch (...) {
        return false;
    }
}

bool DRW_TableStyle::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    bool nestedHandled = false;
    if (!parseDxfR24NestedStyle(code, reader, nestedHandled))
        return false;
    if (nestedHandled)
        return true;
    constexpr std::uint16_t kDescription = 1u << 0;
    constexpr std::uint16_t kFlowDirection = 1u << 1;
    constexpr std::uint16_t kFlags = 1u << 2;
    constexpr std::uint16_t kHorizontalMargin = 1u << 3;
    constexpr std::uint16_t kVerticalMargin = 1u << 4;
    constexpr std::uint16_t kTitleSuppressed = 1u << 5;
    constexpr std::uint16_t kHeaderSuppressed = 1u << 6;
    constexpr std::uint16_t kClassVersion = 1u << 7;
    constexpr std::uint16_t kTextStyleName = 1u << 0;
    constexpr std::uint16_t kTextHeight = 1u << 1;
    constexpr std::uint16_t kTextAlignment = 1u << 2;
    constexpr std::uint16_t kTextColor = 1u << 3;
    constexpr std::uint16_t kFillColor = 1u << 4;
    constexpr std::uint16_t kBackgroundEnabled = 1u << 5;
    static constexpr std::uint16_t kValueDataType = 1u << 6;
    static constexpr std::uint16_t kValueUnitType = 1u << 7;
    static constexpr std::uint16_t kRequiredRowFields = kTextStyleName | kTextHeight
        | kTextAlignment | kTextColor | kFillColor | kBackgroundEnabled;
    const auto rowComplete = [](
            const DRW_TableStyleRowStyle& row) {
        const bool hasDataType = (row.m_dxfFieldsPresent & kValueDataType) != 0;
        const bool hasUnitType = (row.m_dxfFieldsPresent & kValueUnitType) != 0;
        return (row.m_dxfFieldsPresent & kRequiredRowFields)
                == kRequiredRowFields
            && hasDataType == hasUnitType;
    };
    const auto markCoreField = [this](std::uint16_t field) {
        if ((m_dxfCoreFieldsPresent & field) != 0u) {
            m_dxfNestedRowsValid = false;
            return false;
        }
        m_dxfCoreFieldsPresent |= field;
        return true;
    };
    const DRW::Version dxfVersion =
        static_cast<DRW::Version>(reader->getVersion());
    const auto activeRow = [this]() -> DRW_TableStyleRowStyle* {
        if (m_dxfCurrentRowStyle < 0
            || static_cast<std::size_t>(m_dxfCurrentRowStyle)
                   >= m_rowStyles.size())
            return nullptr;
        return &m_rowStyles[static_cast<std::size_t>(m_dxfCurrentRowStyle)];
    };
    if (code != 420 && code != 430 && code != 431)
        m_dxfColorTarget = DxfColorTarget::None;

    switch (code) {
    case 3: {
        std::string rawDescription = reader->getRawValue();
        std::string description = reader->getUtf8String();
        if (!markCoreField(kDescription))
            break;
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedTableStyleNameBytes, m_name,
                std::move(description)))
            return false;
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedTableStyleOriginalNameBytes,
                m_dxfOriginalName, m_name)
            || !replaceDxfRetainedStringField(
                reader, m_dxfRetainedTableStyleRawNameBytes,
                m_dxfOriginalNameRaw, std::move(rawDescription)))
            return false;
        m_dxfHasDescriptionBaseline = true;
        m_dxfSawTableStyleBody = true;
        break;
    }
    case 7: {
        if (!m_dxfSawTableStyleBody || !m_dxfSawTableStyleHeader)
            return DRW_TableEntry::parseCode(code, reader);
        if (const DRW_TableStyleRowStyle* previous = activeRow();
            previous != nullptr && !rowComplete(*previous))
            m_dxfNestedRowsValid = false;
        if (m_rowStyles.size() >= 3u) {
            m_dxfNestedRowsValid = false;
            m_dxfCurrentRowStyle = -1;
            break;
        }
        DRW_TableStyleRowStyle row;
        row.m_borders.resize(6u);
        for (std::size_t index = 0; index < row.m_borders.size(); ++index)
            row.m_borders[index].m_edgeFlags = 1 << index;
        m_rowStyles.push_back(std::move(row));
        m_dxfCurrentRowStyle = static_cast<int>(m_rowStyles.size() - 1u);
        DRW_TableStyleRowStyle& current = m_rowStyles.back();
        if (!replaceDxfRetainedStringField(
                reader, current.m_dxfRetainedTextStyleNameBytes,
                current.m_textStyleName, reader->getUtf8String()))
            return false;
        current.m_dxfFieldsPresent |= kTextStyleName;
        m_dxfColorTarget = DxfColorTarget::None;
        break;
    }
    case 70: {
        const int value = reader->getInt32();
        m_dxfSawTableStyleBody = true;
        if (!markCoreField(kFlowDirection) || (value != 0 && value != 1)) {
            m_dxfNestedRowsValid = false;
            break;
        }
        m_flowDirection = value;
        break;
    }
    case 71: {
        const int value = reader->getInt32();
        m_dxfSawTableStyleBody = true;
        if (!markCoreField(kFlags))
            break;
        m_flags = value;
        break;
    }
    case 40:
    case 41: {
        const double value = reader->getDouble();
        m_dxfSawTableStyleBody = true;
        if (!markCoreField(code == 40 ? kHorizontalMargin : kVerticalMargin)
            || !std::isfinite(value)) {
            m_dxfNestedRowsValid = false;
            break;
        }
        (code == 40 ? m_horizontalCellMargin : m_verticalCellMargin) = value;
        break;
    }
    case 280: {
        const int value = reader->getInt32();
        // The first group 280 is the class version. The later group 280 is
        // the title-suppression flag, after the scalar table-style fields.
        if (m_dxfSawTableStyleBody) {
            if (!markCoreField(kTitleSuppressed)
                || (value != 0 && value != 1)) {
                m_dxfNestedRowsValid = false;
                break;
            }
            m_titleSuppressed = value != 0;
        } else if (!markCoreField(kClassVersion) || value != 0) {
            // Autodesk documents 0 as the TABLESTYLE class version. Keep an
            // unknown/future value in raw DXF, but don't project it as known.
            m_dxfNestedRowsValid = false;
        }
        break;
    }
    case 281: {
        const int value = reader->getInt32();
        if (!markCoreField(kHeaderSuppressed) || (value != 0 && value != 1)) {
            m_dxfNestedRowsValid = false;
            break;
        }
        m_headerSuppressed = value != 0;
        m_dxfSawTableStyleBody = true;
        m_dxfSawTableStyleHeader = true;
        break;
    }
    case 140: {
        DRW_TableStyleRowStyle* row = activeRow();
        if (row == nullptr)
            return DRW_TableEntry::parseCode(code, reader);
        const double value = reader->getDouble();
        if (!std::isfinite(value)
            || (row->m_dxfFieldsPresent & kTextHeight) != 0u) {
            m_dxfNestedRowsValid = false;
            break;
        }
        row->m_textHeight = value;
        row->m_dxfFieldsPresent |= kTextHeight;
        break;
    }
    case 170: {
        DRW_TableStyleRowStyle* row = activeRow();
        if (row == nullptr)
            return DRW_TableEntry::parseCode(code, reader);
        if ((row->m_dxfFieldsPresent & kTextAlignment) != 0u) {
            m_dxfNestedRowsValid = false;
            break;
        }
        row->m_textAlignment = reader->getInt32();
        row->m_dxfFieldsPresent |= kTextAlignment;
        break;
    }
    case 62:
    case 63: {
        DRW_TableStyleRowStyle* row = activeRow();
        if (row == nullptr)
            return DRW_TableEntry::parseCode(code, reader);
        const std::uint16_t field = code == 62 ? kTextColor : kFillColor;
        if ((row->m_dxfFieldsPresent & field) != 0u) {
            m_dxfNestedRowsValid = false;
            break;
        }
        if (code == 62) {
            row->m_textColor = reader->getInt32();
            m_dxfColorTarget = DxfColorTarget::Text;
        } else {
            row->m_fillColor = reader->getInt32();
            m_dxfColorTarget = DxfColorTarget::Fill;
        }
        row->m_dxfFieldsPresent |= field;
        break;
    }
    case 283: {
        DRW_TableStyleRowStyle* row = activeRow();
        if (row == nullptr)
            return DRW_TableEntry::parseCode(code, reader);
        const int value = reader->getInt32();
        if ((row->m_dxfFieldsPresent & kBackgroundEnabled) != 0u
            || (value != 0 && value != 1)) {
            m_dxfNestedRowsValid = false;
            break;
        }
        row->m_hasBackgroundColor = value != 0;
        row->m_dxfFieldsPresent |= kBackgroundEnabled;
        break;
    }
    case 90:
    case 91: {
        DRW_TableStyleRowStyle* row = activeRow();
        if (row == nullptr)
            return DRW_TableEntry::parseCode(code, reader);
        const std::uint16_t field = code == 90 ? kValueDataType : kValueUnitType;
        if ((row->m_dxfFieldsPresent & field) != 0u) {
            m_dxfNestedRowsValid = false;
            break;
        }
        const int value = reader->getInt32();
        if (code == 90) {
            if (!drw_detail::validTableStyleValueDataType(dxfVersion, value)) {
                m_dxfNestedRowsValid = false;
                break;
            }
            row->m_valueDataType = value;
        } else {
            if (!drw_detail::validTableStyleValueUnitType(dxfVersion, value)) {
                m_dxfNestedRowsValid = false;
                break;
            }
            row->m_valueUnitType = value;
        }
        row->m_dxfFieldsPresent |= field;
        break;
    }
    case 420:
    case 430:
    case 431: {
        DRW_TableStyleRowStyle* row = activeRow();
        if (row == nullptr || m_dxfColorTarget == DxfColorTarget::None) {
            m_dxfNestedRowsValid = false;
            break;
        }
        DRW_TableStyleCmcColor* color = nullptr;
        if (m_dxfColorTarget == DxfColorTarget::Text)
            color = &row->m_textColorCmc;
        else if (m_dxfColorTarget == DxfColorTarget::Fill)
            color = &row->m_fillColorCmc;
        else if (m_dxfColorTarget == DxfColorTarget::Border
                 && m_dxfCurrentBorder >= 0
                 && static_cast<std::size_t>(m_dxfCurrentBorder)
                        < row->m_borders.size())
            color = &row->m_borders[
                static_cast<std::size_t>(m_dxfCurrentBorder)].m_colorCmc;
        if (color == nullptr) {
            m_dxfNestedRowsValid = false;
            break;
        }
        if (code == 420) {
            const int value = reader->getInt32();
            if (value < 0 || value > 0xFFFFFF || color->m_rgb >= 0) {
                m_dxfNestedRowsValid = false;
                break;
            }
            color->m_rgb = value;
            break;
        }
        std::size_t& ownerBytes = code == 430
            ? color->m_dxfRetainedNameBytes
            : color->m_dxfRetainedBookNameBytes;
        std::string& destination = code == 430
            ? color->m_name : color->m_bookName;
        bool& fieldPresent = code == 430
            ? color->m_dxfNamePresent : color->m_dxfBookNamePresent;
        if (fieldPresent) {
            m_dxfNestedRowsValid = false;
            break;
        }
        if (!replaceDxfRetainedStringField(
                reader, ownerBytes, destination, reader->getUtf8String()))
            return false;
        fieldPresent = true;
        break;
    }
    default: {
        DRW_TableStyleRowStyle* row = activeRow();
        if (row != nullptr && code >= 274 && code <= 279) {
            const std::size_t index = static_cast<std::size_t>(code - 274);
            const std::uint8_t mask = static_cast<std::uint8_t>(1u << index);
            if ((row->m_dxfLineWeightMask & mask) != 0u) {
                m_dxfNestedRowsValid = false;
                break;
            }
            row->m_borders[index].m_lineWeight = reader->getInt32();
            row->m_dxfLineWeightMask |= mask;
            break;
        }
        if (row != nullptr && code >= 284 && code <= 289) {
            const std::size_t index = static_cast<std::size_t>(code - 284);
            const std::uint8_t mask = static_cast<std::uint8_t>(1u << index);
            const int value = reader->getInt32();
            if ((row->m_dxfVisibilityMask & mask) != 0u
                || (value != 0 && value != 1)) {
                m_dxfNestedRowsValid = false;
                break;
            }
            row->m_borders[index].m_visible = value;
            row->m_dxfVisibilityMask |= mask;
            break;
        }
        if (row != nullptr && code >= 64 && code <= 69) {
            const std::size_t index = static_cast<std::size_t>(code - 64);
            const std::uint8_t mask = static_cast<std::uint8_t>(1u << index);
            if ((row->m_dxfBorderColorMask & mask) != 0u) {
                m_dxfNestedRowsValid = false;
                break;
            }
            row->m_borders[index].m_color = reader->getInt32();
            row->m_dxfBorderColorMask |= mask;
            m_dxfCurrentBorder = static_cast<int>(index);
            m_dxfColorTarget = DxfColorTarget::Border;
            break;
        }
        if (code != 420 && code != 430 && code != 431)
            m_dxfCurrentBorder = -1;
        return DRW_TableEntry::parseCode(code, reader);
    }
    }
    return true;
}
