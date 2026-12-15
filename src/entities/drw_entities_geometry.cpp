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



namespace {
bool readProxyEntityOptionalBitLong(dwgBuffer& buffer, std::uint64_t endBit,
                                    bool& present, std::int32_t& value);
}
namespace {
bool readBoundedRawLong32(dwgBuffer& buffer, std::uint64_t endBit,
                          std::uint32_t& value);
}
namespace {
bool readBoundedBitLongLong(dwgBuffer& buffer, std::uint64_t endBit,
                            std::uint64_t& value);
}
namespace {
bool readBoundedDwgObjectId(dwgBuffer& buffer, std::uint64_t endBit,
                            std::uint32_t baseHandle, dwgHandle& raw,
                            dwgHandle& resolved);
}
namespace {
int proxyEntityDxfCode(std::uint8_t handleCode);
}

namespace {
bool readProxyEntityOptionalBitLong(dwgBuffer& buffer, std::uint64_t endBit,
                                    bool& present, std::int32_t& value){
    present = false;
    if (!proxyEntityHasBits(buffer, endBit, 2))
        return true;

    const std::uint8_t prefix = buffer.get2Bits();
    if (!buffer.isGood())
        return false;
    if (prefix == 0) {
        if (!proxyEntityHasBits(buffer, endBit, 32))
            return false;
        value = static_cast<std::int32_t>(buffer.getRawLong32());
    } else if (prefix == 1) {
        if (!proxyEntityHasBits(buffer, endBit, 8))
            return false;
        value = static_cast<std::int32_t>(buffer.getRawChar8());
    } else if (prefix == 2) {
        value = 0;
    } else {
        return false; // ODA §2.3 reserves BITLONG selector 11.
    }
    present = buffer.isGood();
    return present;
}
}

namespace {
bool readBoundedRawLong32(dwgBuffer& buffer, std::uint64_t endBit,
                          std::uint32_t& value){
    if (!proxyEntityHasBits(buffer, endBit, 32))
        return false;
    value = buffer.getRawLong32();
    return buffer.isGood();
}
}

namespace {
bool readBoundedBitLongLong(dwgBuffer& buffer, std::uint64_t endBit,
                            std::uint64_t& value){
    if (!proxyEntityHasBits(buffer, endBit, 3))
        return false;
    dwgBuffer probe = buffer.forkIndependent();
    const std::uint8_t byteCount = probe.get3Bits();
    const std::uint64_t bits = 3u + static_cast<std::uint64_t>(byteCount) * 8u;
    if (!probe.isGood() || !proxyEntityHasBits(buffer, endBit, bits))
        return false;
    value = buffer.getBitLongLong();
    return buffer.isGood();
}
}

namespace {
bool readBoundedDwgObjectId(dwgBuffer& buffer, std::uint64_t endBit,
                            std::uint32_t baseHandle, dwgHandle& raw,
                            dwgHandle& resolved){
    return dwgSafety::readBoundedHandlePair(
        buffer, baseHandle, raw, resolved,
        [endBit](const dwgBuffer& probe) { return currentDwgBit(&probe) <= endBit; });
}
}

namespace {
int proxyEntityDxfCode(std::uint8_t handleCode){
    // Same typed-handle mapping as ACAD_PROXY_OBJECT (ODA §2.13/§20.4.90).
    const int code = DRW_ProxyObjectIdRef::dxfGroupCodeForDwgHandleCode(
        handleCode);
    return code < 0 ? 330 : code;
}
}

DRW_Entity::DRW_Entity(const DRW_Entity& rhs) {
    init(rhs);
}

DRW_Entity& DRW_Entity::operator=(const DRW_Entity& rhs) {
    if (this != &rhs)
        init(rhs);
    return *this;
}

void DRW_Entity::init(DRW_Entity const& rhs) {
    eType = rhs.eType;
    handle = rhs.handle;
    appData = rhs.appData;
    m_dxfRetainedStringLease = rhs.m_dxfRetainedStringLease;
    m_dxfRetainedCommonStringBytes = rhs.m_dxfRetainedCommonStringBytes;
    parentHandle = rhs.parentHandle;
    space = rhs.space;
    layer = rhs.layer;
    lineType = rhs.lineType;
    material = rhs.material;
    color = rhs.color;
    lWeight = rhs.lWeight;
    ltypeScale = rhs.ltypeScale;
    visible = rhs.visible;
    numProxyGraph = rhs.numProxyGraph;
    proxyGraphics = rhs.proxyGraphics;
    m_proxyGraphicsProvenance = rhs.m_proxyGraphicsProvenance;
    color24 = rhs.color24;
    colorName = rhs.colorName;
    transparency = rhs.transparency;
    plotStyle = rhs.plotStyle;
    shadow = rhs.shadow;
    shadowHandle = rhs.shadowHandle;
    fullVisualStyleHandle = rhs.fullVisualStyleHandle;
    faceVisualStyleHandle = rhs.faceVisualStyleHandle;
    edgeVisualStyleHandle = rhs.edgeVisualStyleHandle;
    reactorHandles = rhs.reactorHandles;
    xDictHandle = rhs.xDictHandle;
    hasDataStorageRecord = rhs.hasDataStorageRecord;
    dataStorageHandle = rhs.dataStorageHandle;
    dataStorageHandleKey = rhs.dataStorageHandleKey;
    dataStorageData = rhs.dataStorageData;
    dataStorageSegmentIndex = rhs.dataStorageSegmentIndex;
    dataStorageSchemaIndex = rhs.dataStorageSchemaIndex;
    hasDataStoragePayloadMarker = rhs.hasDataStoragePayloadMarker;
    dataStoragePayloadMarkerOffset = rhs.dataStoragePayloadMarkerOffset;
    dataStoragePayloadMarkerLength = rhs.dataStoragePayloadMarkerLength;
    dataStoragePayloadMarkerSection = rhs.dataStoragePayloadMarkerSection;
    haveExtrusion = rhs.haveExtrusion;
    pendingAppIdResolutions = rhs.pendingAppIdResolutions;
    pendingLayerRefResolutions = rhs.pendingLayerRefResolutions;
    haveNextLinks = rhs.haveNextLinks;
    hasDsData = rhs.hasDsData;
    plotFlags = rhs.plotFlags;
    ltFlags = rhs.ltFlags;
    materialFlag = rhs.materialFlag;
    shadowFlag = rhs.shadowFlag;
    hasFullVisualStyle = rhs.hasFullVisualStyle;
    hasFaceVisualStyle = rhs.hasFaceVisualStyle;
    hasEdgeVisualStyle = rhs.hasEdgeVisualStyle;
    hasAcDbColorH = rhs.hasAcDbColorH;
    acDbColorHandle = rhs.acDbColorHandle;
    lTypeH = rhs.lTypeH;
    layerH = rhs.layerH;
    nextEntLink = rhs.nextEntLink;
    prevEntLink = rhs.prevEntLink;
    ownerHandle = rhs.ownerHandle;
    xDictFlag = rhs.xDictFlag;
    numReactors = rhs.numReactors;
    commonLinkTailValidated = rhs.commonLinkTailValidated;
    objSize = rhs.objSize;
    dwgDataEndBit = rhs.dwgDataEndBit;
    oType = rhs.oType;
    dwgEedAppIdWriteRefs = rhs.dwgEedAppIdWriteRefs;
    dwgEedLayerWriteRefs = rhs.dwgEedLayerWriteRefs;
    dwgEedCodePage = rhs.dwgEedCodePage;
    extAxisX = rhs.extAxisX;
    extAxisY = rhs.extAxisY;
    curr.reset();
    currCoordMask = 0;
    copyExtDataFrom(rhs);
}

void DRW_Entity::copyExtDataFrom(const DRW_Entity& source) {
    std::vector<std::shared_ptr<DRW_Variant>> copies;
    copies.reserve(source.extData.size());
    for (const std::shared_ptr<DRW_Variant>& value : source.extData) {
        copies.push_back(value ? std::make_shared<DRW_Variant>(*value)
                               : nullptr);
    }
    extData.swap(copies);
}

bool DRW_Entity::replaceDxfRetainedStringField(
    const std::unique_ptr<dxfReader>& reader, std::size_t& ownerBytes,
    std::string& destination, std::string value) {
    return replaceDxfReadRetainedString(
        reader, m_dxfRetainedStringLease, ownerBytes, destination,
        std::move(value));
}

bool DRW_Entity::replaceDxfRetainedStringField(
    const std::unique_ptr<dxfReader>& reader, std::size_t& ownerBytes,
    std::string& destination, std::string value,
    DxfReadRetainedReservation& reservation) {
    return replaceDxfReadRetainedString(
        reader, m_dxfRetainedStringLease, ownerBytes, destination,
        std::move(value), reservation);
}

bool DRW_Entity::appendDxfRetainedStringField(
    const std::unique_ptr<dxfReader>& reader, std::size_t& ownerBytes,
    std::vector<std::string>& destination, std::string value) {
    if (reader == nullptr
        || destination.size()
            >= static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        return false;
    }
    if (destination.size() == destination.capacity()
        && !DRW::reserve(destination,
                         static_cast<int>(destination.size() + 1u))) {
        return false;
    }

    const auto budget = reader->retainedByteBudget();
    const std::size_t valueBytes = value.size();
    if (budget != nullptr
        && valueBytes > (std::numeric_limits<std::size_t>::max)()
            - ownerBytes) {
        budget->reject();
        return false;
    }

    DxfReadRetainedLeaseCheckpoint checkpoint(m_dxfRetainedStringLease);
    if (!retainDxfReadBytes(m_dxfRetainedStringLease, budget, valueBytes))
        return false;
    destination.push_back(std::move(value));
    if (budget != nullptr)
        ownerBytes += valueBytes;
    checkpoint.commit();
    return true;
}

bool DRW_Entity::replaceDxfRetainedStringBytes(
    const std::unique_ptr<dxfReader>& reader, std::size_t& ownerBytes,
    std::size_t newOwnerBytes) {
    if (reader == nullptr)
        return false;

    DxfReadRetainedLeaseCheckpoint checkpoint(m_dxfRetainedStringLease);
    const auto budget = reader->retainedByteBudget();
    if (ownerBytes != 0u
        && (m_dxfRetainedStringLease == nullptr
            || ownerBytes > m_dxfRetainedStringLease->bytes())) {
        if (budget != nullptr)
            budget->reject();
        return false;
    }
    if (!retainDxfReadBytes(m_dxfRetainedStringLease, budget, newOwnerBytes))
        return false;
    if (ownerBytes != 0u && m_dxfRetainedStringLease != nullptr
        && !m_dxfRetainedStringLease->resizeTo(
            m_dxfRetainedStringLease->bytes() - ownerBytes)) {
        return false;
    }

    ownerBytes = budget != nullptr ? newOwnerBytes : 0u;
    checkpoint.commit();
    return true;
}

bool DRW_Entity::releaseDxfRetainedStringBytes(std::size_t& ownerBytes) {
    if (ownerBytes == 0u)
        return true;
    if (m_dxfRetainedStringLease == nullptr
        || ownerBytes > m_dxfRetainedStringLease->bytes()) {
        if (m_dxfRetainedStringLease != nullptr
            && m_dxfRetainedStringLease->budget() != nullptr) {
            m_dxfRetainedStringLease->budget()->reject();
        }
        return false;
    }
    if (!m_dxfRetainedStringLease->resizeTo(
            m_dxfRetainedStringLease->bytes() - ownerBytes)) {
        return false;
    }
    ownerBytes = 0u;
    return true;
}

void DRW_Entity::calculateAxis(DRW_Coord extPoint){
    calculateOcsAxes(extPoint, extAxisX, extAxisY);
}

void DRW_Entity::extrudePoint(DRW_Coord, DRW_Coord *point){
    // Ax and Ay are unit axes computed once for the entity. Their cross
    // product supplies the unit Az without renormalizing every polyline
    // vertex or changing the source extrusion vector.
    const DRW_Coord extPoint(
        extAxisX.y * extAxisY.z - extAxisX.z * extAxisY.y,
        extAxisX.z * extAxisY.x - extAxisX.x * extAxisY.z,
        extAxisX.x * extAxisY.y - extAxisX.y * extAxisY.x);
    double px, py, pz;
    px = (extAxisX.x*point->x)+(extAxisY.x*point->y)+(extPoint.x*point->z);
    py = (extAxisX.y*point->x)+(extAxisY.y*point->y)+(extPoint.y*point->z);
    pz = (extAxisX.z*point->x)+(extAxisY.z*point->y)+(extPoint.z*point->z);

    point->x = px;
    point->y = py;
    point->z = pz;
}

bool DRW_Entity::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    try {
    const bool coordinate = (code >= 1010 && code <= 1013)
        || (code >= 1020 && code <= 1023) || (code >= 1030 && code <= 1033);
    if (!coordinate || !reader->followsXdataPointComponent()) {
        if (curr)
            DRW_DBG("WARNING: incomplete entity XDATA point retained with zero defaults\n");
        curr.reset();
        currCoordMask = 0;
    }
    switch (code) {
    case DRW::dxfCode::HANDLE:
        // A damaged file's empty or repeated handle on a typed entity is
        // dropped; the entity loads and gets a new handle when saved.
        if (reader->getStringView().empty())
            break;
        if (!reader->isValidHandleString())
            return false;
        if (reader->registerSelfHandle())
            handle = reader->getHandleString();
        break;
    case DRW::dxfCode::OWNER_HANDLE:
        parentHandle = reader->getHandleString();
        break;
    case DRW::dxfCode::LAYER:
        if (!replaceDxfReadRetainedString(
                reader, m_dxfRetainedStringLease,
                m_dxfRetainedCommonStringBytes[static_cast<std::size_t>(
                    DxfRetainedCommonString::Layer)],
                layer, reader->getUtf8String()))
            return false;
        break;
    case 6:
        if (!replaceDxfReadRetainedString(
                reader, m_dxfRetainedStringLease,
                m_dxfRetainedCommonStringBytes[static_cast<std::size_t>(
                    DxfRetainedCommonString::LineType)],
                lineType, reader->getUtf8String()))
            return false;
        break;
    case DRW::dxfCode::COLOR:
        color = reader->getInt32();
        break;
    case DRW::dxfCode::LINEWEIGHT:
        lWeight = DRW_LW_Conv::dxfInt2lineWidth(reader->getInt32());
        break;
    case 48:
        ltypeScale = reader->getDouble();
        break;
    case DRW::dxfCode::INVISIBLE:
        visible = (reader->getInt32() & 1) == 0;
        break;
    case 420:
        color24 = reader->getInt32();
        break;
    case 430:
        if (!replaceDxfReadRetainedString(
                reader, m_dxfRetainedStringLease,
                m_dxfRetainedCommonStringBytes[static_cast<std::size_t>(
                    DxfRetainedCommonString::ColorName)],
                colorName, reader->takeString()))
            return false;
        break;
    case 67:
        {
            const int value = reader->getInt32();
            if (value < DRW::ModelSpace || value > DRW::PaperSpace)
                return false;
            space = static_cast<DRW::Space>(value);
        }
        break;
    case 102:
        return parseDxfGroups(code, reader);
    case 284:
        {
            int value = 0;
            if (!readDxfIntInRange(reader, DRW::CastAndReceieveShadows,
                                   DRW::IgnoreShadows, value))
                return false;
            shadow = static_cast<DRW::ShadowMode>(value);
        }
        break;
    case 347:
        material = static_cast<std::uint32_t>(reader->getHandleString());
        break;
    case 348:
        fullVisualStyleHandle = reader->getHandleString();
        break;
    case 360:
        xDictHandle = reader->getHandleString();
        break;
    case DRW::dxfCode::PLOTSTYLE:
        plotStyle = reader->getHandleString();
        break;
    case 440:
    {
        const std::uint32_t dxfValue =
            static_cast<std::uint32_t>(reader->getInt32());
        int entityValue = 0;
        transparency = DRW_Transparency::fromDxfGroup440(dxfValue,
                                                          entityValue)
            ? entityValue : static_cast<int>(dxfValue);
        break;
    }
    case 92: {
        // DXF common-entity proxy-graphics byte count (group 92): present for
        // proxy graphics in R13–R2007. DWG proxy-entity layout is ODA §20.4.90.
        // Entities that repurpose 92 (for example MESH) handle it before this
        // base parser is reached.
        const std::int32_t value = reader->getInt32();
        if (value < 0
            || static_cast<std::uint32_t>(value)
                   > DRW::kMaxDxfBinaryPayloadBytes)
            return false;
        numProxyGraph = value;
        proxyGraphics.clear();
        m_proxyGraphicsProvenance = {
            DRW_ProxyGraphicsOrigin::ParsedDxf,
            reader->isBinary() ? DRW_ProxyGraphicsEncoding::DxfBinary
                               : DRW_ProxyGraphicsEncoding::DxfAscii,
            reader->getSourceVersion(), reader->getCodePage(), code,
            static_cast<std::uint64_t>(value), false};
        break;
    }
    case 160: {
        // R2010+ uses a 64-bit DXF count (group 160), not group 92's 32-bit
        // storage. Keep the public legacy field bounded and representable.
        const std::int64_t value = reader->getInt64();
        if (value < 0
            || static_cast<std::uint64_t>(value)
                   > DRW::kMaxDxfBinaryPayloadBytes)
            return false;
        numProxyGraph = static_cast<int>(value);
        proxyGraphics.clear();
        m_proxyGraphicsProvenance = {
            DRW_ProxyGraphicsOrigin::ParsedDxf,
            reader->isBinary() ? DRW_ProxyGraphicsEncoding::DxfBinary
                               : DRW_ProxyGraphicsEncoding::DxfAscii,
            reader->getSourceVersion(), reader->getCodePage(), code,
            static_cast<std::uint64_t>(value), false};
        break;
    }
    case 310:
        if (numProxyGraph != 0) {
            // Proxy graphics binary, hex-encoded across many ≤254-char chunks.
            const std::string_view hex = reader->getStringView();
            if (!appendHexBytesChecked(
                    proxyGraphics, hex,
                    std::min<std::size_t>(
                        DRW::kMaxDxfBinaryPayloadBytes,
                        static_cast<std::size_t>(numProxyGraph))))
                return false;
        }
        break;
    case 1000:
    case 1001:
    case 1002:
    case 1003:
    case 1004:
    case 1005:
        if (extData.size() >= DRW_TableEntry::kMaxExtendedDataItems)
            return false;
        if (!reader->chargeTypedVariantNode())
            return false;
        {
            DxfReadRetainedLeaseCheckpoint retainedCheckpoint(
                m_dxfRetainedStringLease);
            std::string value = reader->takeString();
            if (!retainDxfReadBytes(m_dxfRetainedStringLease,
                                    reader->retainedByteBudget(), value.size()))
                return false;
            extData.push_back(std::make_shared<DRW_Variant>(code,
                                                            std::move(value)));
            retainedCheckpoint.commit();
        }
        break;
    case 1010:
    case 1011:
    case 1012:
    case 1013:
    case 1020:
    case 1021:
    case 1022:
    case 1023:
    case 1030:
    case 1031:
    case 1032:
    case 1033: {
        const int component = (code - 1010) / 10;
        const int pointCode = code - component * 10;
        const auto present = static_cast<std::uint8_t>(1u << component);
        // Match the table parser's tolerant, bounded tuple policy: no earlier
        // coordinate is overwritten and different roles/APPIDs never merge.
        if (!curr || curr->code() != pointCode
            || (currCoordMask & present) != 0) {
            if (curr || component != 0)
                DRW_DBG("WARNING: unordered/incomplete entity XDATA point retained\n");
            if (extData.size() >= DRW_TableEntry::kMaxExtendedDataItems)
                return false;
            if (!reader->chargeTypedVariantNode())
                return false;
            curr = std::make_shared<DRW_Variant>(
                pointCode, DRW_Coord(0.0, 0.0, 0.0));
            currCoordMask = 0;
            extData.push_back(curr);
        }
        if (component == 0)
            curr->setCoordX(reader->getDouble());
        else if (component == 1)
            curr->setCoordY(reader->getDouble());
        else
            curr->setCoordZ(reader->getDouble());
        currCoordMask |= present;
        if (currCoordMask == 7) {
            curr.reset();
            currCoordMask = 0;
        }
        break;
    }
    case 1040:
    case 1041:
    case 1042:
        if (extData.size() >= DRW_TableEntry::kMaxExtendedDataItems)
            return false;
        if (!reader->chargeTypedVariantNode())
            return false;
        extData.push_back(std::make_shared<DRW_Variant>(code,
                                                         reader->getDouble()));
        break;
    case 1070:
    case 1071:
        if (extData.size() >= DRW_TableEntry::kMaxExtendedDataItems)
            return false;
        if (!reader->chargeTypedVariantNode())
            return false;
        extData.push_back(std::make_shared<DRW_Variant>(code,
                                                         reader->getInt32()));
        break;
    default:
        break;
    }
    return true;
    } catch (...) {
        reset();
        return false;
    }
}

bool DRW_Entity::parseDxfGroups(int code, const std::unique_ptr<dxfReader>& reader){
    if (appData.size() >= DRW::kMaxDxfApplicationGroups)
        return false;
    DxfReadRetainedLeaseCheckpoint retainedCheckpoint(
        m_dxfRetainedStringLease);
    const auto retainText = [this, &reader](std::size_t bytes) {
        return retainDxfReadBytes(m_dxfRetainedStringLease,
                                  reader->retainedByteBudget(), bytes);
    };
    std::list<DRW_Variant> ls;
    DRW_Variant curr;
    const std::string_view appName = reader->getStringView();
    if (appName.size() <= 1 || appName.front() != '{')
        return false;
    DxfRawHandleLexemeScope rawHandles(*reader);

    const bool isReactors = appName == "{ACAD_REACTORS";
    const bool isXDictionary = appName == "{ACAD_XDICTIONARY";
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictionary = 0;

    const std::size_t openerSize = appName.size() - 1u;
    if (!retainText(openerSize))
        return false;
    if (!reader->chargeTypedVariantNode())
        return false;
    std::string opener(appName.substr(1));
    curr.addString(code, std::move(opener));
    ls.push_back(std::move(curr));
    int depth = 1;
    int nextCode = 0;
    while (depth > 0 && reader->readRec(&nextCode)) {
        if (ls.size() >= DRW::kMaxDxfApplicationGroupPairs)
            return false;

        // A section/entity boundary before the matching 102 close would be
        // consumed irreversibly and leave the caller out of sync.
        if (nextCode == 0)
            return false;

        if (!reader->chargeTypedVariantNode())
            return false;
        DRW_Variant value;
        if (nextCode == 102) {
            std::string marker = reader->takeString();
            if (marker.empty() || (marker.front() == '{' && marker.size() == 1))
                return false;
            if (marker.front() == '{') {
                if (++depth > DRW::kMaxDxfApplicationGroupNesting)
                    return false;
            } else if (marker == "}") {
                --depth;
            } else {
                return false;
            }
            if (!retainText(marker.size()))
                return false;
            value.addString(nextCode, std::move(marker));
        } else if ((nextCode >= 320 && nextCode <= 369)
                   || (nextCode >= 390 && nextCode <= 399)
                   || nextCode == 480 || nextCode == 481
                   || nextCode == 1005) {
            const bool isReactorHandle = depth == 1 && isReactors
                && nextCode == 330;
            const bool isXDictionaryHandle = depth == 1 && isXDictionary
                && nextCode == 360 && parsedXDictionary == 0;
            if(depth==1&&((isReactors&&nextCode==330)||(isXDictionary&&nextCode==360))
                &&!reader->requireTypedHandleString())return false;
            const std::uint32_t parsedHandle =
                isReactorHandle || isXDictionaryHandle
                    ? reader->getHandleString() : 0u;
            std::string rawHandle = reader->takeString();
            if (!retainText(rawHandle.size()))
                return false;
            value.addString(nextCode, std::move(rawHandle));
            if (isReactorHandle) {
                if (parsedHandle != 0) {
                    if (parsedReactors.size() >= dwgSafety::MaxReactorCount)
                        return false;
                    parsedReactors.push_back(parsedHandle);
                }
            } else if (isXDictionaryHandle) {
                parsedXDictionary = parsedHandle;
            }
        } else {
            switch (reader->type) {
            case dxfReader::STRING:
            case dxfReader::BINARY: {
                std::string text = reader->takeString();
                if (!retainText(text.size()))
                    return false;
                value.addString(nextCode, std::move(text));
                break;
            }
            case dxfReader::INT32:
            case dxfReader::BOOL:
                value.addInt(nextCode, reader->getInt32());
                break;
            case dxfReader::INT64:
                value.addInt64(nextCode, static_cast<std::int64_t>(reader->getInt64()));
                break;
            case dxfReader::DOUBLE:
                value.addDouble(nextCode, reader->getDouble());
                break;
            default:
                return false;
            }
        }
        ls.push_back(std::move(value));
    }

    if (depth != 0)
        return false;
    if (isReactors)
        reactorHandles = std::move(parsedReactors);
    if (isXDictionary && parsedXDictionary != 0)
        xDictHandle = parsedXDictionary;
    appData.push_back(std::move(ls));
    retainedCheckpoint.commit();
    return true;
}

bool DRW_Entity::parseDwg(DRW::Version version, dwgBuffer *buf, dwgBuffer* strBuf, std::uint32_t bs){
    // This overload is also used by the two-stage common/handle tests and
    // callers; concrete record parsers own carrier reset so handle parsing can
    // remain transactional.
    if (buf == nullptr)
        return false;

    DRW_DBG("\n***************************** parsing entity *********************************************\n");
    oType = buf->getObjType(version);
    if (!buf->isGood())
        return false;
    DRW_DBG("Object type: "); DRW_DBG(oType); DRW_DBG(", "); DRW_DBGH(oType);

    if (version > DRW::AC1014 && version < DRW::AC1024) {//2000 & 2004
        const std::uint64_t totalBits = static_cast<std::uint64_t>(buf->size()) * 8u;
        std::uint32_t parsedObjectSize = 0;
        if (!readBoundedRawLong32(*buf, totalBits, parsedObjectSize))
            return false;
        objSize = parsedObjectSize;  //RL 32bits object size in bits
        DRW_DBG(" Object size: "); DRW_DBG(objSize); DRW_DBG("\n");
    }
    if (version > DRW::AC1021) {//2010+
        const std::uint64_t totalBits = static_cast<std::uint64_t>(buf->size()) * 8u;
        // Clamp: a corrupt bs > ms*8 would underflow objSize (unsigned) to a
        // huge value and drive strBuf->moveBitPos(objSize-1) past the buffer.
        if (totalBits > std::numeric_limits<std::uint32_t>::max()
            || bs > totalBits)
            return false;
        objSize = static_cast<std::uint32_t>(totalBits - bs);
        DRW_DBG(" Object size: "); DRW_DBG(objSize); DRW_DBG("\n");
    }

    if (strBuf != NULL && version > DRW::AC1018) {//2007+
        if (!strBuf->seekR2007StringStream(objSize))
            return false;
        DRW_DBG(" strBuf strbit pos 2007: "); DRW_DBG(strBuf->getPosition()); DRW_DBG(" strBuf bpos 2007: "); DRW_DBG(strBuf->getBitPos()); DRW_DBG("\n");
        DRW_DBG("strBuf start pos 2007: "); DRW_DBG(strBuf->getPosition()); DRW_DBG(" strBuf bpos 2007: "); DRW_DBG(strBuf->getBitPos()); DRW_DBG("\n");
    }

    // R2007+ objSize includes the detached string stream and its footer.  A
    // common entity prefix must stay in the data portion just like the
    // entity-specific readers below.  Only a caller that supplies the real
    // modern string cursor can require the footer here; the null-cursor form
    // is retained for isolated common-prefix tests without object framing.
    std::uint64_t bodyEndBit = proxyEntityEndBit(*buf, objSize);
    if (version > DRW::AC1021 && strBuf != nullptr) {
        dwgBuffer stringBoundary = strBuf->forkIndependent();
        if (!stringBoundary.seekR2007StringStream(objSize))
            return false;
        bodyEndBit = currentDwgBit(&stringBoundary);
    }
    dwgDataEndBit = bodyEndBit;
    const auto bodyWithinBounds = [buf, &bodyEndBit]() {
        return currentDwgBit(buf) <= bodyEndBit;
    };

    dwgHandle ho;
    if (!readBoundedDwgHandle(*buf, bodyEndBit, 0, false, ho))
        return false;
    handle = ho.ref;
    DRW_DBG("Entity Handle: "); DRW_DBGHL(ho.code, ho.size, ho.ref);
    // EED is a bounded, repeated chunk stream. Parse all chunks before
    // changing the entity so a malformed item cannot leak partial metadata.
    std::vector<DwgEedChunk> eedChunks;
    if (!readDwgEed(version, *buf, eedChunks, bodyEndBit))
        return false;
    if (!coalesceDwgEedChunksByApp(eedChunks))
        return false;
    if (!bodyWithinBounds())
        return false;
    std::vector<std::shared_ptr<DRW_Variant>> parsedExtData;
    std::vector<PendingHandleRef> parsedAppIdResolutions;
    std::vector<PendingHandleRef> parsedLayerRefResolutions;
    try {
        for (DwgEedChunk& chunk : eedChunks) {
            const std::size_t appIndex =
                extData.size() + parsedExtData.size();
            parsedExtData.push_back(
                std::make_shared<DRW_Variant>(1001, std::string{}));
            parsedAppIdResolutions.push_back({appIndex, chunk.appHandle});
            for (DRW_Variant& item : chunk.items)
                parsedExtData.push_back(
                    std::make_shared<DRW_Variant>(std::move(item)));
            for (const DwgEedHandleRef& ref : chunk.layerRefs) {
                parsedLayerRefResolutions.push_back(
                    {appIndex + 1 + ref.itemIndex, ref.handleRef});
            }
        }
    } catch (...) {
        return false;
    }
    DRW_DBG(" [bidi-debug pre-graphFlag bufpos="); DRW_DBG(buf->getPosition()); DRW_DBG(" bitpos="); DRW_DBG(buf->getBitPos()); DRW_DBG("]\n");
    bool graphFlag = false;
    if (!readBoundedBit(*buf, bodyEndBit, graphFlag))
        return false;
    DRW_DBG(" graphFlag: "); DRW_DBG(graphFlag); DRW_DBG("\n");
    if (!bodyWithinBounds())
        return false;
    if (graphFlag) {
        DRW_DBG(" [bidi-debug pre-graphSize bufpos="); DRW_DBG(buf->getPosition()); DRW_DBG(" bitpos="); DRW_DBG(buf->getBitPos()); DRW_DBG("]\n");
        std::uint64_t graphDataSize = 0;
        if (version >= DRW::AC1024) {
            if (!readBoundedBitLongLong(*buf, bodyEndBit, graphDataSize))
                return false;
        } else {
            std::uint32_t parsedGraphDataSize = 0;
            if (!readBoundedRawLong32(*buf, bodyEndBit,
                                      parsedGraphDataSize))
                return false;
            graphDataSize = parsedGraphDataSize;
        }
        DRW_DBG("graphData in bytes: "); DRW_DBG(static_cast<std::uint32_t>(graphDataSize)); DRW_DBG("\n");
        if (!bodyWithinBounds())
            return false;
        proxyGraphics.clear();
        numProxyGraph = 0;
        const std::uint64_t maxMoveBytes = static_cast<std::uint64_t>(std::numeric_limits<std::int32_t>::max() / 8);
        const std::uint64_t currentBit = currentDwgBit(buf);
        std::uint64_t graphBits = 0;
        if (!dwgSafety::multiply(graphDataSize, 8, graphBits)
            || currentBit > bodyEndBit
            || graphBits > bodyEndBit - currentBit
            || graphDataSize > static_cast<std::uint64_t>(buf->numRemainingBytes())
            || graphDataSize > maxMoveBytes) {
            DRW_DBG("graphData size outside object body\n");
            return false;
        }
        // Capture the proxy-graphics byte stream instead of skipping it. These
        // are cached drawable primitives (lines/arcs/polylines/text) that any
        // reader can render for proxy/custom entities (STDPART2D, AEC_*, tables)
        // — previously discarded via moveBitPos, leaving proxyGraphics empty.
        // dwgBuffer::getBytes is bit-aware (reconstructs each byte at a non-zero
        // bitPos), so it lands at the exact same position moveBitPos(8N) did.
        // (write-review #32 / read-coverage gap #1)
        if (graphDataSize > 0) {
            if (!DRW::resize(proxyGraphics, static_cast<int>(graphDataSize)))
                return false;
            if (!readBoundedBytes(
                    *buf, bodyEndBit,
                    reinterpret_cast<std::uint8_t*>(&proxyGraphics[0]),
                    static_cast<std::size_t>(graphDataSize)))
                return false;
            numProxyGraph = static_cast<int>(graphDataSize);
        }
        m_proxyGraphicsProvenance = {
            DRW_ProxyGraphicsOrigin::ParsedDwg,
            DRW_ProxyGraphicsEncoding::DwgBitStream,
            version, {}, 0, graphDataSize, false};
    }
    if (version < DRW::AC1015) {//14-
        std::uint32_t parsedObjectSize = 0;
        if (!readBoundedRawLong32(*buf, proxyEntityEndBit(*buf, 0),
                                  parsedObjectSize))
            return false;
        objSize = parsedObjectSize;  //RL 32bits object size in bits
        DRW_DBG(" Object size in bits: "); DRW_DBG(objSize); DRW_DBG("\n");
        bodyEndBit = proxyEntityEndBit(*buf, objSize);
    }

    std::uint8_t entmode = 0;
    if (!readBounded2Bits(*buf, bodyEndBit, entmode))
        return false;
    // ODA §20.4.1 defines 11 as unused in the R13-R14 entity-mode field.
    // This reader has no mapping for it in later versions either; reject the
    // raw value before converting it to the public two-value DRW::Space enum.
    if (entmode > 2u)
        return false;
    if (entmode == 0)
        ownerHandle= true;
    //        entmode = 2;
    else if(entmode ==2)
        entmode = 0;
    space = (DRW::Space)entmode; //RLZ verify cast values
    DRW_DBG("entmode: "); DRW_DBG(entmode);
    if (!readBoundedBitLong(*buf, bodyEndBit, numReactors))
        return false; //BL per spec §20.4.1
    DRW_DBG(", numReactors: "); DRW_DBG(numReactors);
    if (!buf->isGood() || !dwgSafety::validReactorCount(numReactors))
        return false;

    if (version < DRW::AC1015) {//14-
        bool isByLayer = false;
        if (!readBoundedBit(*buf, bodyEndBit, isByLayer))
            return false;
        if (isByLayer) {//is bylayer line type
            lineType = "BYLAYER";
            ltFlags = 0;
        } else {
            lineType = "";
            ltFlags = 3;
        }
        DRW_DBG(" lineType: "); DRW_DBG(lineType.c_str());
        DRW_DBG(" ltFlags: "); DRW_DBG(ltFlags);
    }
    if (version > DRW::AC1015) {//2004+
        bool xDict = false;
        if (!readBoundedBit(*buf, bodyEndBit, xDict))
            return false;
        xDictFlag = xDict;
        DRW_DBG(" xDictFlag: "); DRW_DBG(xDictFlag); DRW_DBG("\n");
    }

    // libreDWG common_entity_data.spec — the bit at this stream position has two
    // disjoint meanings by version:
    //   * R13..R2002 (version < AC1018): `nolinks` (B). 1 = no prev/next handles
    //     in the handle section; 0 = read prev+next at parseDwgEntHandle.
    //   * R2004..R2010 (AC1018..AC1024): NO bit in the stream — reader forces
    //     haveNextLinks=1 to skip the prev/next handle reads.
    //   * R2013+ (version > AC1024): `has_ds_data` (B). 1 = inline ACIS SAB
    //     datastore present. Stored separately because it gates SAB handling,
    //     not prev/next links (which are already version<AC1018 gated).
    // Total bit consumption is unchanged for every version.
    if (version < DRW::AC1018) {
        bool parsedHaveNextLinks = false;
        if (!readBoundedBit(*buf, bodyEndBit, parsedHaveNextLinks))
            return false; //nolinks //B
        haveNextLinks = parsedHaveNextLinks ? 1 : 0;
        DRW_DBG(", haveNextLinks (0 yes, 1 prev next): "); DRW_DBG(haveNextLinks); DRW_DBG("\n");
    } else {
        haveNextLinks = 1; //AC1018+: not in stream, force 1 (no prev/next)
        DRW_DBG(", haveNextLinks (forced): "); DRW_DBG(haveNextLinks); DRW_DBG("\n");
    }
    if (version > DRW::AC1024) {
        bool parsedHasDsData = false;
        if (!readBoundedBit(*buf, bodyEndBit, parsedHasDsData))
            return false; //has_ds_data //B (R2013+)
        hasDsData = parsedHasDsData ? 1 : 0;
        DRW_DBG(", hasDsData (R2013+): "); DRW_DBG(hasDsData); DRW_DBG("\n");
    }
//ENC color
    std::uint32_t parsedColor = 0;
    if (!readBoundedEnColor(*buf, bodyEndBit, version, parsedColor))
        return false; //BS or CMC //ok for R14 or negate
    color = static_cast<int>(parsedColor);
    // Capture the AcDbColor side-channel before the common handle stream.
    // The handle follows owner/reactors/xdictionary and precedes layer in the
    // R2004+ common entity handle data.
    hasAcDbColorH = buf->lastEnColorHadDbColorRef;
    // libreDWG common_entity_data.spec:432-453 — DWG ENC alpha_raw is
    // (alpha_type<<24) | alpha. Retain this DWG representation in the public
    // field; DXF group 440 uses type 2 for explicit alpha and is converted at
    // the DXF parser/writer boundary.
    if (buf->lastEnColorAlphaRaw != 0) {
        transparency = static_cast<int>(buf->lastEnColorAlphaRaw);
    }
    // libreDWG common_entity_data.spec:468-475 — inline TV name/book name
    // (flags 0x41/0x42) override any dbColorMap-resolved name. Captured
    // immediately; entryParse will skip the override only if colorName is
    // already populated here.
    if (!buf->lastEnColorName.empty()) {
        colorName = buf->lastEnColorBookName.empty()
            ? buf->lastEnColorName
            : (buf->lastEnColorBookName + "$" + buf->lastEnColorName);
    }
    color24 = buf->lastEnColorRgb;
    if (!readBoundedBitDouble(*buf, bodyEndBit, ltypeScale))
        return false; //BD
    DRW_DBG(" entity color: "); DRW_DBG(color);
    DRW_DBG(" ltScale: "); DRW_DBG(ltypeScale); DRW_DBG("\n");
    if (version > DRW::AC1014) {//2000+ — §20.4.1: linetype-flags BB then plot-flags BB
        std::uint8_t parsedLtFlags = 0;
        if (!readBounded2Bits(*buf, bodyEndBit, parsedLtFlags))
            return false; //BB
        ltFlags = parsedLtFlags;
        if (ltFlags == 0)      lineType = "BYLAYER";
        else if (ltFlags == 1) lineType = "BYBLOCK";
        else if (ltFlags == 2) lineType = "CONTINUOUS";
        else                   lineType = ""; //3 → handle at end
        DRW_DBG("ltFlags: "); DRW_DBG(ltFlags);
        DRW_DBG(" lineType: "); DRW_DBG(lineType.c_str());

        std::uint8_t parsedPlotFlags = 0;
        if (!readBounded2Bits(*buf, bodyEndBit, parsedPlotFlags))
            return false; //BB
        plotFlags = parsedPlotFlags;
        DRW_DBG(", plotFlags: "); DRW_DBG(plotFlags);
    }
    if (version > DRW::AC1018) {//2007+
        std::uint8_t parsedMaterialFlag = 0;
        if (!readBounded2Bits(*buf, bodyEndBit, parsedMaterialFlag))
            return false; //BB
        materialFlag = parsedMaterialFlag;
        DRW_DBG("materialFlag: "); DRW_DBG(materialFlag);
        std::uint8_t parsedShadowFlag = 0;
        if (!readBoundedRawChar8(*buf, bodyEndBit, parsedShadowFlag))
            return false; //RC, low 2 bits is shadow mode 0..3
        shadowFlag = parsedShadowFlag;
        DRW_DBG("shadowFlag: "); DRW_DBG(shadowFlag); DRW_DBG("\n");
        shadow = static_cast<DRW::ShadowMode>(shadowFlag & 0x3);
    }
    if (version > DRW::AC1021) {//2010+ — §20.4.1: three single-bit flags
        // Ground-truth: libreDWG common_entity_data.spec lines 523-528
        // and ODA spec v5.4.1 §20.4.1 both define three FIELD_B (single bit)
        // flags here, one each for full/face/edge visual style. Total bit
        // consumption (3 bits) is identical to the historical BB+B shape;
        // only the semantics differ. The corresponding handles are read
        // conditionally in parseDwgEntHandle after the plotstyle handle.
        bool parsedHasFullVisualStyle = false;
        bool parsedHasFaceVisualStyle = false;
        bool parsedHasEdgeVisualStyle = false;
        if (!readBoundedBit(*buf, bodyEndBit, parsedHasFullVisualStyle)
            || !readBoundedBit(*buf, bodyEndBit, parsedHasFaceVisualStyle)
            || !readBoundedBit(*buf, bodyEndBit, parsedHasEdgeVisualStyle))
            return false; //B
        hasFullVisualStyle = parsedHasFullVisualStyle ? 1 : 0;
        hasFaceVisualStyle = parsedHasFaceVisualStyle ? 1 : 0;
        hasEdgeVisualStyle = parsedHasEdgeVisualStyle ? 1 : 0;
        DRW_DBG("hasFull/Face/Edge VisualStyle: ");
        DRW_DBG(hasFullVisualStyle); DRW_DBG(" ");
        DRW_DBG(hasFaceVisualStyle); DRW_DBG(" ");
        DRW_DBG(hasEdgeVisualStyle); DRW_DBG("\n");
    }
    std::uint16_t parsedInvisibleFlag = 0;
    if (!readBoundedBitShort(*buf, bodyEndBit, parsedInvisibleFlag))
        return false; //BS
    const std::int16_t invisibleFlag =
        static_cast<std::int16_t>(parsedInvisibleFlag);
    DRW_DBG(" invisibleFlag: "); DRW_DBG(invisibleFlag);
    // DXF group 60: bit 0 = invisible (1) / visible (0). libreDWG
    // common_entity_data.spec masks bit 0 only (`invisible & 1`) and ignores
    // the higher bits, so use the same mask rather than `== 0`. Paired with
    // the encode emit below.
    visible = ((invisibleFlag & 1) == 0);
    if (version > DRW::AC1014) {//2000+
        std::uint8_t parsedLineWeight = 0;
        if (!readBoundedRawChar8(*buf, bodyEndBit, parsedLineWeight))
            return false; //RC
        lWeight = DRW_LW_Conv::dwgInt2lineWidth(parsedLineWeight);
        DRW_DBG(" lwFlag (lWeight): "); DRW_DBG(lWeight); DRW_DBG("\n");
    }
    //Only in blocks ????????
//    if (version > DRW::AC1018) {//2007+
//        std::uint8_t unk = buf->getBit();
//        DRW_DBG("unknown bit: "); DRW_DBG(unk); DRW_DBG("\n");
//    }
    if (!buf->isGood() || !bodyWithinBounds())
        return false;

    const std::size_t oldExtDataSize = extData.size();
    const std::size_t oldAppResolutionSize =
        pendingAppIdResolutions.size();
    const std::size_t oldLayerResolutionSize =
        pendingLayerRefResolutions.size();
    const auto rollbackEed = [this, oldExtDataSize,
                              oldAppResolutionSize, oldLayerResolutionSize]() {
        extData.resize(oldExtDataSize);
        pendingAppIdResolutions.resize(oldAppResolutionSize);
        pendingLayerRefResolutions.resize(oldLayerResolutionSize);
    };
    if (parsedExtData.size() > DRW_TableEntry::kMaxExtendedDataItems
        || extData.size() > DRW_TableEntry::kMaxExtendedDataItems
        || parsedExtData.size()
               > DRW_TableEntry::kMaxExtendedDataItems - extData.size())
        return false;
    try {
        extData.insert(extData.end(), parsedExtData.begin(),
                       parsedExtData.end());
        pendingAppIdResolutions.insert(
            pendingAppIdResolutions.end(), parsedAppIdResolutions.begin(),
            parsedAppIdResolutions.end());
        pendingLayerRefResolutions.insert(
            pendingLayerRefResolutions.end(),
            parsedLayerRefResolutions.begin(), parsedLayerRefResolutions.end());
    } catch (...) {
        rollbackEed();
        return false;
    }
    return true;
}

bool DRW_Entity::parseDwgEntHandle(
    DRW::Version version, dwgBuffer *buf, bool resetHandleStream,
    std::uint64_t handleEndBit){
    if (buf == nullptr || !buf->isGood()
        || !dwgSafety::validReactorCount(numReactors))
        return false;
    if (resetHandleStream && version > DRW::AC1018) {//2007+ skip string area
        if (!buf->setPosition(objSize >> 3))
            return false;
        buf->setBitPos(objSize & 7);
        if (!buf->isGood())
            return false;
    }
    if (handleEndBit != std::numeric_limits<std::uint64_t>::max()
        && currentDwgBit(buf) > handleEndBit)
        return false;

    std::uint32_t newAcDbColorHandle = acDbColorHandle;
    std::uint32_t newParentHandle = ownerHandle ? parentHandle : DRW::NoHandle;
    std::vector<std::uint32_t> newReactorHandles;
    const bool hasXDictionary = version <= DRW::AC1015 || xDictFlag != 1;
    std::uint32_t newXDictHandle = hasXDictionary ? xDictHandle : 0;
    dwgHandle newLayerH = layerH;
    dwgHandle newLTypeH = lTypeH;
    std::uint32_t newNextEntLink = nextEntLink;
    std::uint32_t newPrevEntLink = prevEntLink;
    const DRW::ShadowMode newShadow = version > DRW::AC1018
        ? shadow : DRW::CastAndReceieveShadows;
    std::uint32_t newMaterial = materialFlag == 3 ? material
                                                  : DRW::MaterialByLayer;
    int newPlotStyle = plotFlags == 3 ? plotStyle
                                      : DRW::DefaultPlotStyle;
    std::uint32_t newShadowHandle = shadowFlag == 3 ? shadowHandle : 0;
    std::uint32_t newFullVisualStyleHandle = hasFullVisualStyle
        ? fullVisualStyleHandle : 0;
    std::uint32_t newFaceVisualStyleHandle = hasFaceVisualStyle
        ? faceVisualStyleHandle : 0;
    std::uint32_t newEdgeVisualStyleHandle = hasEdgeVisualStyle
        ? edgeVisualStyleHandle : 0;
    if (version <= DRW::AC1018) {
        newMaterial = DRW::MaterialByLayer;
        newShadowHandle = 0;
    }
    if (version <= DRW::AC1021) {
        newFullVisualStyleHandle = 0;
        newFaceVisualStyleHandle = 0;
        newEdgeVisualStyleHandle = 0;
    }
    auto readOffsetHandle = [&](dwgHandle& out) {
        return handleEndBit == std::numeric_limits<std::uint64_t>::max()
            ? readDwgHandleChecked(*buf, handle, true, out)
            : readBoundedDwgHandle(*buf, handleEndBit, handle, true, out);
    };
    auto readRawHandle = [&](dwgHandle& out) {
        return handleEndBit == std::numeric_limits<std::uint64_t>::max()
            ? readDwgHandleChecked(*buf, handle, false, out)
            : readBoundedDwgHandle(*buf, handleEndBit, handle, false, out);
    };
    auto readHandleList = [&]() {
        if (!dwgSafety::validReactorCount(numReactors))
            return false;
        if (handleEndBit == std::numeric_limits<std::uint64_t>::max()) {
            const int remaining = buf->numRemainingBytes();
            if (remaining < 0
                || static_cast<std::uint32_t>(numReactors)
                       > static_cast<std::uint32_t>(remaining))
                return false;
        }
        std::vector<std::uint32_t> parsed;
        if (!DRW::reserve(parsed, numReactors))
            return false;
        for (std::int32_t i = 0; i < numReactors; ++i) {
            dwgHandle reactor;
            const bool read =
                handleEndBit == std::numeric_limits<std::uint64_t>::max()
                    ? readDwgHandleChecked(*buf, handle, false, reactor)
                    : readBoundedDwgHandle(*buf, handleEndBit, handle, false,
                                           reactor);
            if (!read)
                return false;
            // ODA v5.4.1 §20.4.2 defines common entity reactors as soft
            // pointers. They are read as absolute references here, so require
            // the absolute soft-pointer code (or a canonical null).
            if (version >= DRW::AC1018
                && reactor.rawCode != DRW::DwgSoftPointer
                && !(reactor.ref == 0u && reactor.rawCode == 0u))
                return false;
            parsed.push_back(reactor.ref);
        }
        newReactorHandles = std::move(parsed);
        return true;
    };

    if(ownerHandle){//entity are in block or in a polyline
        dwgHandle ownerH;
        if (!readOffsetHandle(ownerH))
            return false;
        DRW_DBG("owner (parent) Handle: "); DRW_DBGHL(ownerH.code, ownerH.size, ownerH.ref); DRW_DBG("\n");
        DRW_DBG("   Remaining bytes: "); DRW_DBG(buf->numRemainingBytes()); DRW_DBG("\n");
        // The owner is a soft pointer (ODA §20.4.2). Unlike reactors, this
        // field is offset-decoded, so inspect rawCode to retain the soft
        // pointer relation when getOffsetHandle normalizes the decoded code.
        if (version >= DRW::AC1018
            && !((ownerH.ref == 0u && ownerH.rawCode == 0u)
                 || isDwgSoftPointerHandleCode(ownerH.rawCode)))
            return false;
        newParentHandle = ownerH.ref;
        DRW_DBG("Block (parent) Handle: "); DRW_DBGHL(ownerH.code, ownerH.size, newParentHandle); DRW_DBG("\n");
    } else
        DRW_DBG("NO Block (parent) Handle\n");

    DRW_DBG("\n Remaining bytes: "); DRW_DBG(buf->numRemainingBytes()); DRW_DBG("\n");
    if (!readHandleList())
        return false;
    if (xDictFlag !=1){//linetype in 2004 seems not have XDicObjH or NULL handle
        dwgHandle XDicObjH;
        if (!readRawHandle(XDicObjH))
            return false;
        // ODA §20.4.2 declares the common entity extension dictionary a hard
        // owner. Preserve the null encoding used by files with no dictionary.
        if (version >= DRW::AC1018
            && XDicObjH.rawCode != DRW::DwgHardOwnership
            && !(XDicObjH.ref == 0u && XDicObjH.rawCode == 0u))
            return false;
        newXDictHandle = XDicObjH.ref;  // 2a.2: persist xdict
        DRW_DBG(" XDicObj control Handle: "); DRW_DBGHL(XDicObjH.code, XDicObjH.size, XDicObjH.ref); DRW_DBG("\n");
    }
    DRW_DBG("Remaining bytes: "); DRW_DBG(buf->numRemainingBytes()); DRW_DBG("\n");

    // ENC's optional AcDbColor reference follows the common owner, reactor,
    // and xdictionary handles in R2004+ files. The dwgReader resolves this
    // handle against dbColorMap after parsing the complete entity.
    if (hasAcDbColorH && version > DRW::AC1015) {
        dwgHandle dbcH;
        if (!readOffsetHandle(dbcH))
            return false;
        newAcDbColorHandle = dbcH.ref;
        DRW_DBG(" AcDbColor Handle: ");
        DRW_DBGHL(dbcH.code, dbcH.size, dbcH.ref); DRW_DBG("\n");
    }

    if (version < DRW::AC1015) {//R14-
        //layer handle
        if (!readOffsetHandle(newLayerH))
            return false;
        DRW_DBG(" layer Handle: "); DRW_DBGHL(newLayerH.code, newLayerH.size, newLayerH.ref); DRW_DBG("\n");
        DRW_DBG("   Remaining bytes: "); DRW_DBG(buf->numRemainingBytes()); DRW_DBG("\n");
        //lineType handle
        if(ltFlags == 3){
            if (!readOffsetHandle(newLTypeH))
                return false;
            DRW_DBG("linetype Handle: "); DRW_DBGHL(newLTypeH.code, newLTypeH.size, newLTypeH.ref); DRW_DBG("\n");
            DRW_DBG("   Remaining bytes: "); DRW_DBG(buf->numRemainingBytes()); DRW_DBG("\n");
        }
    }
    if (version < DRW::AC1018) {//2000+
        if (haveNextLinks == 0) {
            dwgHandle nextLinkH;
            if (!readOffsetHandle(nextLinkH))
                return false;
            DRW_DBG(" prev nextLinkers Handle: "); DRW_DBGHL(nextLinkH.code, nextLinkH.size, nextLinkH.ref); DRW_DBG("\n");
            DRW_DBG("\n Remaining bytes: "); DRW_DBG(buf->numRemainingBytes()); DRW_DBG("\n");
            const std::uint32_t prevLink = nextLinkH.ref;
            if (!readOffsetHandle(nextLinkH))
                return false;
            DRW_DBG(" next nextLinkers Handle: "); DRW_DBGHL(nextLinkH.code, nextLinkH.size, nextLinkH.ref); DRW_DBG("\n");
            DRW_DBG("\n Remaining bytes: "); DRW_DBG(buf->numRemainingBytes()); DRW_DBG("\n");
            newPrevEntLink = prevLink;
            newNextEntLink = nextLinkH.ref;
        } else {
            if (handle == 0 || handle == std::numeric_limits<std::uint32_t>::max())
                return false;
            newNextEntLink = handle + 1;
            newPrevEntLink = handle - 1;
        }
    }
    if (version > DRW::AC1015) {//2004+
        //Parses Bookcolor handle
    }
    if (version > DRW::AC1014) {//2000+
        //layer handle
        if (!readOffsetHandle(newLayerH))
            return false;
        DRW_DBG(" layer Handle: "); DRW_DBGHL(newLayerH.code, newLayerH.size, newLayerH.ref); DRW_DBG("\n");
        DRW_DBG("   Remaining bytes: "); DRW_DBG(buf->numRemainingBytes()); DRW_DBG("\n");
        //lineType handle
        if(ltFlags == 3){
            if (!readOffsetHandle(newLTypeH))
                return false;
            DRW_DBG("linetype Handle: "); DRW_DBGHL(newLTypeH.code, newLTypeH.size, newLTypeH.ref); DRW_DBG("\n");
            DRW_DBG("   Remaining bytes: "); DRW_DBG(buf->numRemainingBytes()); DRW_DBG("\n");
        }
    }
    if (version > DRW::AC1014) {//2000+
        if (version > DRW::AC1018) {//2007+
            if (materialFlag == 3) {
                dwgHandle materialH;
                if (!readOffsetHandle(materialH))
                    return false;
                newMaterial = materialH.ref;
                DRW_DBG(" material Handle: "); DRW_DBGHL(materialH.code, materialH.size, materialH.ref); DRW_DBG("\n");
                DRW_DBG("\n Remaining bytes: "); DRW_DBG(buf->numRemainingBytes()); DRW_DBG("\n");
            }
            if (shadowFlag == 3) {
                // AcDbShadow object handle is separate from the mode encoded
                // in shadowFlag. Keep it even though LibreCAD has no render
                // consumer for the shadow object itself.
                dwgHandle shadowH;
                if (!readOffsetHandle(shadowH))
                    return false;
                newShadowHandle = shadowH.ref;
                DRW_DBG(" shadow Handle: "); DRW_DBGHL(shadowH.code, shadowH.size, shadowH.ref); DRW_DBG("\n");
                DRW_DBG("\n Remaining bytes: "); DRW_DBG(buf->numRemainingBytes()); DRW_DBG("\n");
            }
        }
        if (plotFlags == 3) {
            dwgHandle plotStyleH;
            if (!readOffsetHandle(plotStyleH))
                return false;
            newPlotStyle = static_cast<int>(plotStyleH.ref);
            DRW_DBG(" plot style Handle: "); DRW_DBGHL(plotStyleH.code, plotStyleH.size, plotStyleH.ref); DRW_DBG("\n");
            DRW_DBG("\n Remaining bytes: "); DRW_DBG(buf->numRemainingBytes()); DRW_DBG("\n");
        }
        if (version > DRW::AC1021) {//2010+ — §20.4.2: visual-style handles
            // Ground-truth: libreDWG common_entity_handle_data.spec lines
            // 141-150 and ODA spec v5.4.1 §20.4.2. Order matches: full,
            // face, edge — each conditional on its single-bit flag from
            // §20.4.1 (set in parseDwg above). All three are hard pointers
            // (libreDWG FIELD_HANDLE code 5), matching the existing
            // material/shadow/plotstyle handles in this block.
            if (hasFullVisualStyle) {
                dwgHandle h;
                if (!readOffsetHandle(h))
                    return false;
                newFullVisualStyleHandle = h.ref;
                DRW_DBG(" full visual-style H: ");
                DRW_DBGHL(h.code, h.size, h.ref); DRW_DBG("\n");
            }
            if (hasFaceVisualStyle) {
                dwgHandle h;
                if (!readOffsetHandle(h))
                    return false;
                newFaceVisualStyleHandle = h.ref;
                DRW_DBG(" face visual-style H: ");
                DRW_DBGHL(h.code, h.size, h.ref); DRW_DBG("\n");
            }
            if (hasEdgeVisualStyle) {
                dwgHandle h;
                if (!readOffsetHandle(h))
                    return false;
                newEdgeVisualStyleHandle = h.ref;
                DRW_DBG(" edge visual-style H: ");
                DRW_DBGHL(h.code, h.size, h.ref); DRW_DBG("\n");
            }
        }
    }
    const int rb = buf->numRemainingBytes();
    DRW_DBG("\n DRW_Entity::parseDwgEntHandle Remaining bytes: "); DRW_DBG(rb); DRW_DBG("\n");
    if (rb > 4) {  // 2-byte CRC + slack
        DRW_DBG("\n*** parseDwgEntHandle leftover ");
        DRW_DBG(rb);
        DRW_DBG(" bytes; entity handle ");
        DRW_DBGH(handle);
        DRW_DBG(" oType ");
        DRW_DBG(oType);
        DRW_DBG(" — possible bit-stream misalignment ***\n");
    }
    if (!buf->isGood()
        || (handleEndBit != std::numeric_limits<std::uint64_t>::max()
            && currentDwgBit(buf) > handleEndBit))
        return false;

    acDbColorHandle = newAcDbColorHandle;
    parentHandle = newParentHandle;
    reactorHandles = std::move(newReactorHandles);
    xDictHandle = newXDictHandle;
    layerH = newLayerH;
    lTypeH = newLTypeH;
    nextEntLink = newNextEntLink;
    prevEntLink = newPrevEntLink;
    material = newMaterial;
    plotStyle = newPlotStyle;
    shadow = newShadow;
    if (version <= DRW::AC1018) {
        materialFlag = 0;
        shadowFlag = 0;
    }
    shadowHandle = newShadowHandle;
    if (version <= DRW::AC1021) {
        hasFullVisualStyle = false;
        hasFaceVisualStyle = false;
        hasEdgeVisualStyle = false;
    }
    fullVisualStyleHandle = newFullVisualStyleHandle;
    faceVisualStyleHandle = newFaceVisualStyleHandle;
    edgeVisualStyleHandle = newEdgeVisualStyleHandle;
    // R2007+ separates this tail from the object data stream. Earlier typed
    // parsers may consume inline handles but cannot give raw metadata an
    // independently bounded common-link proof.
    commonLinkTailValidated = version > DRW::AC1018;
    return true;
}

bool DRW_Entity::parseDwgCommon(DRW::Version version, dwgBuffer *buf,
                                std::uint32_t bs) {
    if (buf == nullptr)
        return false;
    // R2007 (AC1021) omits the footer when an object has no string stream;
    // the concrete readers using this helper have no detached text fields.
    if (version <= DRW::AC1021)
        return parseDwg(version, buf, nullptr, bs);

    // Keep the publishing cursor transactional: a missing string footer is
    // legal for body-only R2007-era inputs and for the low-level entity test
    // API, but must not leave the cursor half-consumed before that fallback.
    dwgBuffer bodyProbe = buf->forkIndependent();
    dwgBuffer stringProbe = bodyProbe.forkIndependent();
    if (parseDwg(version, &bodyProbe, &stringProbe, bs)) {
        *buf = bodyProbe;
        return true;
    }
    return parseDwg(version, buf, nullptr, bs);
}

bool DRW_ProxyEntity::parseDwg(DRW::Version version, dwgBuffer *buf,
                               std::uint32_t bs) {
    if (buf == nullptr || version < DRW::AC1012)
        return false;

    DRW_Entity::reset();
    eType = DRW::PROXYENTITY;
    m_hasProxyClassId = false;
    m_proxyClassId = 0;
    m_hasProxyCarrierId = false;
    m_proxyCarrierId = 0;
    m_proxySubclass.clear();
    m_hasProxyDrawingFormat = false;
    m_proxyDrawingFormat = 0;
    m_proxyDwgVersion = 0;
    m_proxyMaintenanceVersion = 0;
    m_hasFromDxf = false;
    m_fromDxf = false;
    m_hasProxyGraphicsByteSize = false;
    m_proxyGraphicsByteSize = 0;
    m_hasEntityDataBitSize = false;
    m_entityData.clear();
    m_entityDataBitSize = 0;
    m_hasUnknownDataByteSize = false;
    m_unknownDataByteSize = 0;
    m_unknownData.clear();
    m_objectIdRefs.clear();

    dwgBuffer stringBuffer = *buf;
    dwgBuffer *stringBuf = version > DRW::AC1018 ? &stringBuffer : buf;
    if (!DRW_Entity::parseDwg(version, buf, stringBuf, bs))
        return false;

    // The DWG type code itself identifies this carrier (ODA §20.4.90).
    // Its first proxy-specific BL is the DXF class ID (group 91), not a
    // separate carrier ID. Common parsing records a provenance marker only
    // when the chapter-29 proxy-graphics presence flag is set.
    m_hasProxyCarrierId = true;
    m_proxyCarrierId = kDwgType;
    const DRW_ProxyGraphicsProvenance& graphicsProvenance =
        proxyGraphicsProvenance();
    if (graphicsProvenance.origin == DRW_ProxyGraphicsOrigin::ParsedDwg) {
        m_hasProxyGraphicsByteSize = true;
        m_proxyGraphicsByteSize = graphicsProvenance.declaredByteCount;
    }

    std::uint64_t dataEndBit = 0;
    std::uint64_t stringEndBit = 0;
    if (!entityBodyDataEndBit(*stringBuf, version, objSize, dataEndBit,
                              &stringEndBit)
        || dataEndBit > proxyEntityEndBit(*buf, 0))
        return false;

    bool present = false;
    std::int32_t value = 0;
    if (!readProxyEntityOptionalBitLong(*buf, dataEndBit, present, value))
        return false;
    if (present) {
        m_hasProxyClassId = true;
        m_proxyClassId = value;
    }

    if (version >= DRW::AC1018
        && proxyEntityHasBits(*stringBuf, stringEndBit, 2)) {
        if (!readBoundedVariableText(*stringBuf, stringEndBit, version,
                                     m_proxySubclass))
            return false;
    }

    if (version >= DRW::AC1032) {
        bool hasDwgVersion = false;
        bool hasMaintenanceVersion = false;
        std::int32_t dwgVersion = 0;
        std::int32_t maintenanceVersion = 0;
        if (!readProxyEntityOptionalBitLong(*buf, dataEndBit,
                                            hasDwgVersion, dwgVersion)
            || !readProxyEntityOptionalBitLong(*buf, dataEndBit,
                                               hasMaintenanceVersion,
                                               maintenanceVersion)) {
            return false;
        }
        if (hasDwgVersion || hasMaintenanceVersion) {
            m_hasProxyDrawingFormat = true;
            m_proxyDwgVersion = static_cast<std::uint16_t>(dwgVersion);
            m_proxyMaintenanceVersion =
                static_cast<std::uint16_t>(maintenanceVersion);
            m_proxyDrawingFormat =
                (static_cast<std::uint32_t>(m_proxyMaintenanceVersion) << 16u)
                | m_proxyDwgVersion;
        }
    } else if (!readProxyEntityOptionalBitLong(*buf, dataEndBit,
                                               present, value)) {
        return false;
    } else if (present) {
        m_hasProxyDrawingFormat = true;
        m_proxyDrawingFormat = static_cast<std::uint32_t>(value);
        m_proxyDwgVersion = static_cast<std::uint16_t>(value);
        m_proxyMaintenanceVersion = static_cast<std::uint16_t>(
            static_cast<std::uint32_t>(value) >> 16u);
    }

    if (version >= DRW::AC1015 && proxyEntityHasBits(*buf, dataEndBit, 1)) {
        if (!readBoundedBit(*buf, dataEndBit, m_fromDxf))
            return false;
        m_hasFromDxf = true;
    }

    const std::uint64_t payloadStartBit = currentDwgBit(buf);
    if (payloadStartBit > dataEndBit
        || !copyDwgBitRange(*buf, payloadStartBit, dataEndBit, m_entityData)) {
        return false;
    }
    m_entityDataBitSize = static_cast<std::uint32_t>(
        dataEndBit - payloadStartBit);
    m_hasEntityDataBitSize = true;

    dwgBuffer handleBuffer = *buf;
    if (!handleBuffer.setPosition(dataEndBit >> 3))
        return false;
    handleBuffer.setBitPos(static_cast<std::uint8_t>(dataEndBit & 7u));
    if (!handleBuffer.isGood())
        return false;
    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*buf, version, objSize, bs, handleEndBit)
        || !DRW_Entity::parseDwgEntHandle(version, &handleBuffer, true,
                                           handleEndBit))
        return false;
    while (proxyEntityHasBits(handleBuffer, handleEndBit, 8)) {
        dwgHandle rawHandle;
        dwgHandle resolvedHandle;
        if (!readBoundedDwgObjectId(handleBuffer, handleEndBit, handle,
                                    rawHandle, resolvedHandle))
            return false;
        if (rawHandle.code == 0 && rawHandle.ref64 == 0)
            break;

        DRW_ProxyObjectIdRef ref;
        ref.m_dxfCode = proxyEntityDxfCode(rawHandle.code);
        ref.m_handleCode = rawHandle.code;
        ref.m_handle = resolvedHandle.ref64;
        ref.m_rawHandle = rawHandle.ref64;
        m_objectIdRefs.push_back(ref);
    }

    return buf->isGood() && stringBuf->isGood() && handleBuffer.isGood();
}

bool DRW_Vertex::encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs,
                             dwgBufferW *strBuf, dwgBufferW *handleBuf) {
    (void)bs; (void)strBuf;
    if (!validatePayloadFields())
        return false;
    std::uint8_t dwgType = 0;
    switch (m_dwgSubtype) {
    case DwgSubtype::Vertex2D:     dwgType = 0x0A; break;
    case DwgSubtype::Vertex3D:     dwgType = 0x0B; break;
    case DwgSubtype::Mesh:         dwgType = 0x0C; break;
    case DwgSubtype::Polyface:     dwgType = 0x0D; break;
    case DwgSubtype::PolyfaceFace: dwgType = 0x0E; break;
    case DwgSubtype::Auto:
        if ((flags & 64) != 0)
            dwgType = 0x0D;
        else if ((flags & 128) != 0)
            dwgType = 0x0E;
        else if ((flags & 16) != 0)
            dwgType = 0x0C;
        else if ((flags & 32) != 0 || (flags & 8) != 0)
            dwgType = 0x0B;
        else
            dwgType = 0x0A;
        break;
    default:
        return false;
    }
    if ((dwgType == 0x0A && version <= DRW::AC1021 && identifier != 0)
        || ((dwgType == 0x0B || dwgType == 0x0C || dwgType == 0x0D)
            && (stawidth != 0.0 || endwidth != 0.0 || bulge != 0.0
                || tgdir != 0.0 || identifier != 0))
        || (dwgType == 0x0E
            && ((flags != 0 && flags != 128)
                || basePoint.x != 0.0 || basePoint.y != 0.0
                || basePoint.z != 0.0 || stawidth != 0.0
                || endwidth != 0.0 || bulge != 0.0 || tgdir != 0.0
                || identifier != 0)))
        return false;
    const double tangentRadians = tgdir / ARAD;
    const bool is2D = m_dwgSubtype == DwgSubtype::Vertex2D
        || (m_dwgSubtype == DwgSubtype::Auto && (flags & (64 | 128 | 16 | 32 | 8)) == 0);
    if (is2D && tgdir != 0.0
        && (tangentRadians == 0.0 || std::fpclassify(tangentRadians) == FP_SUBNORMAL))
        return false;
    return encodeEntityDwgTransaction(
        oType, buf, nullptr, handleBuf,
        [this, version, tangentRadians, dwgType](dwgBufferW *body, dwgBufferW *strings,
                                       dwgBufferW *handles) {
            (void)strings;
            oType = dwgType;

            if (!encodeDwgCommon(version, body))
                return false;
            if (oType == 0x0A) {
                body->putRawChar8(static_cast<std::uint8_t>(flags));
                body->put3BitDouble(basePoint);
                body->putBitDouble(stawidth);
                body->putBitDouble(endwidth);
                body->putBitDouble(bulge);
                if (version > DRW::AC1021)
                    body->putBitLong(static_cast<std::int32_t>(identifier));
                body->putBitDouble(tangentRadians);
            } else if (oType == 0x0B || oType == 0x0C || oType == 0x0D) {
                body->putRawChar8(static_cast<std::uint8_t>(flags));
                body->put3BitDouble(basePoint);
            } else { // 0x0E pface face
                body->putBitShort(static_cast<std::uint16_t>(vindex1));
                body->putBitShort(static_cast<std::uint16_t>(vindex2));
                body->putBitShort(static_cast<std::uint16_t>(vindex3));
                body->putBitShort(static_cast<std::uint16_t>(vindex4));
            }
            return encodeDwgEntHandle(version, body, handles);
        });
}

bool DRW_SeqEnd::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs) {
    DRW_Entity::reset();
    if (buf == nullptr)
        return false;

    auto fail = [this, buf]() {
        buf->invalidate();
        DRW_Entity::reset();
        return false;
    };
    dwgBuffer probe = buf->forkIndependent();
    if (!DRW_Entity::parseDwgCommon(version, &probe, bs)
        || !probe.isGood())
        return fail();
    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*buf, version, objSize, bs, handleEndBit)
        || !DRW_Entity::parseDwgEntHandle(version, &probe, true,
                                           handleEndBit)
        || !probe.isGood())
        return fail();

    *buf = probe;
    return true;
}

bool DRW_SeqEnd::encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs,
                           dwgBufferW *strBuf, dwgBufferW *handleBuf) {
    (void)bs; (void)strBuf;
    return encodeEntityDwgTransaction(
        oType, buf, nullptr, handleBuf,
        [this, version](dwgBufferW *body, dwgBufferW *strings,
                        dwgBufferW *handles) {
            (void)strings;
            oType = 0x06;
            return encodeDwgCommon(version, body) &&
                   encodeDwgEntHandle(version, body, handles);
        });
}

bool DRW_Polyline::encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs,
                               dwgBufferW *strBuf, dwgBufferW *handleBuf) {
    (void)bs; (void)strBuf;
    return encodeDwgWithVertexRoles(version, buf, handleBuf, false);
}

bool DRW_Polyline::encodeDwgWithVertexRoles(DRW::Version version,
        dwgBufferW* buf, dwgBufferW* handleBuf, bool useSoftVertexPointers) {
    if (!validatePayloadFields())
        return false;
    const unsigned topologyFlags = static_cast<unsigned>(flags & (8 | 16 | 64));
    if ((topologyFlags & (topologyFlags - 1u)) != 0u
        || ((flags & 32) != 0 && (flags & 16) == 0))
        return false;
    if ((flags & 64) != 0) {
        std::size_t coordinateCount = 0u;
        std::size_t faceRecordCount = 0u;
        for (const auto& vertex : vertlist) {
            const PolyfaceVertexRole role = polyfaceVertexRole(*vertex);
            if (role == PolyfaceVertexRole::Invalid)
                return false;
            if (role == PolyfaceVertexRole::Coordinate)
                ++coordinateCount;
            else
                ++faceRecordCount;
        }
        if (static_cast<std::size_t>(vertexcount) != coordinateCount
            || static_cast<std::size_t>(facecount) != faceRecordCount)
            return false;
    } else if ((flags & 16) != 0) {
        const std::uint64_t gridVertexCount =
            static_cast<std::uint64_t>(vertexcount)
            * static_cast<std::uint64_t>(facecount);
        if (gridVertexCount != static_cast<std::uint64_t>(vertlist.size()))
            return false;
    }
    const bool unusedPointFieldsAreDefault = basePoint.x == 0.0
        && basePoint.y == 0.0 && basePoint.z == 0.0
        && extPoint.x == 0.0 && extPoint.y == 0.0 && extPoint.z == 1.0
        && defstawidth == 0.0 && defendwidth == 0.0 && thickness == 0.0;
    if ((flags & 64) != 0
        && (flags != 64 || curvetype != 0 || smoothM != 0 || smoothN != 0
            || !unusedPointFieldsAreDefault))
        return false;
    if ((flags & 16) != 0 && !unusedPointFieldsAreDefault)
        return false;
    const bool encodedAs3dPolyline = (flags & 8) != 0
        && (flags & (16 | 64)) == 0;
    if (encodedAs3dPolyline) {
        // ODA §20.4.17 stores only the closed bit from DXF group 70 in the
        // second RC. The first RC represents curve type 5/6 and implies the
        // DXF spline-fit bit (4). Reject other group-70 bits and inconsistent
        // curve metadata rather than silently dropping or changing them.
        const bool splineCurveType = curvetype == 5 || curvetype == 6;
        if ((flags & ~(1 | 4 | 8)) != 0
            || (curvetype != 0 && !splineCurveType)
            || (((flags & 4) != 0) != splineCurveType))
            return false;
    }
    const dwgBufferW *const legacyLookupBuffer =
        handleBuf != nullptr ? handleBuf : buf;
    std::uint32_t legacyPrevious = 0u;
    std::uint32_t legacyNext = 0u;
    const bool plannedLegacy = version == DRW::AC1015 &&
        ScopedDwgLegacyEntityLinks::lookup(legacyLookupBuffer, legacyPrevious,
                                           legacyNext);
    return encodeEntityDwgTransaction(
        oType, buf, nullptr, handleBuf,
        [this, version, useSoftVertexPointers, plannedLegacy, legacyPrevious,
         legacyNext](dwgBufferW *body, dwgBufferW *strings,
                     dwgBufferW *handles) {
            (void)strings;
            std::optional<ScopedDwgLegacyEntityLinks> legacyScope;
            if (plannedLegacy)
                legacyScope.emplace(body, handles != nullptr ? handles : body,
                                    legacyPrevious, legacyNext);

            // Determine object type from stored flags (mirror of parseDwg dispatch).
            if (flags & 64)       oType = 0x1D;  // POLYLINE_PFACE
            else if (flags & 16)  oType = 0x1E;  // POLYLINE_MESH
            else if (flags & 8)   oType = 0x10;  // POLYLINE_3D
            else                  oType = 0x0F;  // POLYLINE_2D

            if (!encodeDwgCommon(version, body))
                return false;

            if (oType == 0x0F) {
                body->putBitShort(static_cast<std::uint16_t>(flags));
                body->putBitShort(static_cast<std::uint16_t>(curvetype));
                body->putBitDouble(defstawidth);
                body->putBitDouble(defendwidth);
                body->putThickness(thickness, version > DRW::AC1014);
                body->putBitDouble(basePoint.z);
                body->putExtrusion(extPoint, version > DRW::AC1014);
            } else if (oType == 0x10) {
                std::uint8_t rc1 = 0;
                if      (curvetype == 5) rc1 = 1;
                else if (curvetype == 6) rc1 = 2;
                else if (curvetype == 8) rc1 = 3;
                body->putRawChar8(rc1);
                body->putRawChar8(static_cast<std::uint8_t>(flags & 1));
            } else if (oType == 0x1D) {
                body->putBitShort(static_cast<std::uint16_t>(vertexcount));
                body->putBitShort(static_cast<std::uint16_t>(facecount));
            } else {
                body->putBitShort(static_cast<std::uint16_t>(flags & ~16));
                body->putBitShort(static_cast<std::uint16_t>(curvetype));
                body->putBitShort(static_cast<std::uint16_t>(vertexcount));
                body->putBitShort(static_cast<std::uint16_t>(facecount));
                body->putBitShort(static_cast<std::uint16_t>(smoothM));
                body->putBitShort(static_cast<std::uint16_t>(smoothN));
            }

            const std::int32_t ooCount =
                static_cast<std::int32_t>(vertlist.size());
            if (version > DRW::AC1015)
                body->putBitLong(ooCount);
            if (!encodeDwgEntHandle(version, body, handles))
                return false;

            dwgBufferW *const handleOutput =
                handles != nullptr ? handles : body;
            const bool surface = oType == 0x1D || oType == 0x1E;
            const bool legacy = version < DRW::AC1018;
            if (legacy) {
                // ODA §§20.4.33–34 specify soft-pointer vertex endpoints.
                const auto role = plannedLegacy || surface
                    ? DRW::DwgSoftPointer : DRW::DwgHardPointer;
                putDwgReference(handleOutput, role,
                                vertlist.empty() ? 0u : vertlist.front()->handle);
                putDwgReference(handleOutput, role,
                                vertlist.empty() ? 0u : vertlist.back()->handle);
            } else {
                // ODA §§20.4.33–34 specify soft-pointer mesh/polyface members.
                // The writer selects this role for qualified AC1024 compounds.
                const auto role = !surface ? DRW::DwgHardOwnership
                    : useSoftVertexPointers ? DRW::DwgSoftPointer : DRW::DwgHardPointer;
                for (const auto &vertex : vertlist)
                    putDwgReference(handleOutput, role, vertex->handle);
            }
            const auto sequenceRole = !legacy || plannedLegacy || surface
                ? DRW::DwgHardOwnership : DRW::DwgHardPointer;
            putDwgReference(handleOutput, sequenceRole, seqEndH.ref);
            return true;
        });
}
