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
bool differsFromUnitWeight(double weight);
}
namespace {
const DRW_Entity::PendingHandleRef* findEedWriteRef(
    const std::vector<DRW_Entity::PendingHandleRef>& refs,
    std::size_t index);
}
namespace {
bool parseEedHexHandle(const std::string& text, std::uint64_t& handle);
}
namespace {
void putEedRawHandleBE(dwgBufferW& buffer, std::uint64_t handle);
}
namespace {
void putEedRawHandleLE(dwgBufferW& buffer, std::uint64_t handle);
}
namespace {
bool encodeEedItem(DRW::Version version, const DRW_Variant& value,
                   dwgBufferW& textEncoder, dwgBufferW& output,
                   std::uint64_t resolvedLayerHandle,
                   std::uint16_t codePage, bool rawLayerBytes);
}

namespace {
bool differsFromUnitWeight(double weight){
    return weight != 1.0;
}
}

bool DRW_Point::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    switch (code) {
    case 10:
        basePoint.x = reader->getDouble();
        break;
    case 20:
        basePoint.y = reader->getDouble();
        break;
    case 30:
        basePoint.z = reader->getDouble();
        break;
    case 39:
        thickness = reader->getDouble();
        break;
    case 50:
        // DXF code 50 is in degrees; the field is radians (matching the DWG
        // path, drw_entities.cpp:1787). degrees -> radians is /ARAD (x pi/180);
        // the prior *ARAD only canceled with the writer's /ARAD on DXF->DXF and
        // corrupted the value for DXF->DWG. ARAD = 180/pi.
        xAxisAngle = reader->getDouble() / ARAD;  // DXF degrees -> radians
        break;
    case 210:
        haveExtrusion = true;
        extPoint.x = reader->getDouble();
        break;
    case 220:
        extPoint.y = reader->getDouble();
        break;
    case 230:
        extPoint.z = reader->getDouble();
        break;
    default:
        return DRW_Entity::parseCode(code, reader);
    }

    return true;
}

namespace {
const DRW_Entity::PendingHandleRef* findEedWriteRef(
    const std::vector<DRW_Entity::PendingHandleRef>& refs,
    std::size_t index){
    const auto it = std::find_if(refs.cbegin(), refs.cend(),
                                 [index](const auto& ref) {
                                     return ref.indexInExtData == index;
                                 });
    if (it == refs.cend())
        return nullptr;
    return &*it;
}
}

namespace {
bool parseEedHexHandle(const std::string& text, std::uint64_t& handle){
    if (text.empty())
        return false;
    std::size_t index = 0;
    if (text.size() > 2 && text[0] == '0'
        && (text[1] == 'x' || text[1] == 'X')) {
        index = 2;
    }
    if (index == text.size())
        return false;

    std::uint64_t parsed = 0;
    for (; index < text.size(); ++index) {
        const unsigned char character =
            static_cast<unsigned char>(text[index]);
        std::uint8_t digit = 0;
        if (character >= '0' && character <= '9')
            digit = static_cast<std::uint8_t>(character - '0');
        else if (character >= 'a' && character <= 'f')
            digit = static_cast<std::uint8_t>(character - 'a' + 10);
        else if (character >= 'A' && character <= 'F')
            digit = static_cast<std::uint8_t>(character - 'A' + 10);
        else
            return false;
        if (parsed > (std::numeric_limits<std::uint64_t>::max() - digit) / 16U)
            return false;
        parsed = parsed * 16U + digit;
    }
    handle = parsed;
    return true;
}
}

namespace {
void putEedRawHandleBE(dwgBufferW& buffer, std::uint64_t handle){
    for (int index = 7; index >= 0; --index) {
        buffer.putRawChar8(static_cast<std::uint8_t>(
            (handle >> (index * 8)) & 0xFFU));
    }
}
}

namespace {
void putEedRawHandleLE(dwgBufferW& buffer, std::uint64_t handle){
    for (unsigned index = 0; index < 8; ++index) {
        buffer.putRawChar8(static_cast<std::uint8_t>(
            (handle >> (index * 8U)) & 0xFFU));
    }
}
}

namespace {
bool encodeEedItem(DRW::Version version, const DRW_Variant& value,
                   dwgBufferW& textEncoder, dwgBufferW& output,
                   std::uint64_t resolvedLayerHandle,
                   std::uint16_t codePage, bool rawLayerBytes){
    const int groupCode = value.code();
    switch (groupCode) {
    case 1000: {
        if (value.type() != DRW_Variant::STRING || value.content.s == nullptr)
            return false;
        const std::string encoded = textEncoder.encodeTextAreaString(
            *value.content.s, version > DRW::AC1018);
        if (version > DRW::AC1018) {
            if ((encoded.size() & 1U) != 0
                || encoded.size() / 2U > std::numeric_limits<std::uint16_t>::max()) {
                return false;
            }
            output.putRawChar8(0);
            output.putRawShort16(static_cast<std::uint16_t>(encoded.size() / 2U));
        } else {
            if (encoded.size() > std::numeric_limits<std::uint8_t>::max())
                return false;
            output.putRawChar8(0);
            output.putRawChar8(static_cast<std::uint8_t>(encoded.size()));
            output.putBERawShort16(codePage);
        }
        output.putBytes(reinterpret_cast<const std::uint8_t*>(encoded.data()),
                        encoded.size());
        return output.isGood();
    }
    case 1002: {
        if (value.type() != DRW_Variant::STRING || value.content.s == nullptr
            || (*value.content.s != "{" && *value.content.s != "}")) {
            return false;
        }
        output.putRawChar8(2);
        output.putRawChar8(*value.content.s == "{" ? 0 : 1);
        return output.isGood();
    }
    case 1003:
        if (value.type() != DRW_Variant::STRING || resolvedLayerHandle == 0)
            return false;
        output.putRawChar8(3);
        if (!rawLayerBytes && textEncoder.eedLayerByteOrder() == DRW::DwgEedLayerByteOrder::BigEndian)
            putEedRawHandleBE(output, resolvedLayerHandle);
        else
            putEedRawHandleLE(output, resolvedLayerHandle);
        return output.isGood();
    case 1004: {
        if (value.type() != DRW_Variant::BINARY || value.binary() == nullptr
            || value.binary()->size() > std::numeric_limits<std::uint8_t>::max()) {
            return false;
        }
        output.putRawChar8(4);
        output.putRawChar8(static_cast<std::uint8_t>(value.binary()->size()));
        output.putBytes(value.binary()->data(), value.binary()->size());
        return output.isGood();
    }
    case 1005: {
        if (value.type() != DRW_Variant::STRING || value.content.s == nullptr)
            return false;
        std::uint64_t handle = 0;
        if (!parseEedHexHandle(*value.content.s, handle))
            return false;
        output.putRawChar8(5);
        putEedRawHandleBE(output, handle);
        return output.isGood();
    }
    case 1010:
    case 1011:
    case 1012:
    case 1013: {
        if (value.type() != DRW_Variant::COORD || value.coord() == nullptr)
            return false;
        const DRW_Coord& coordinate = *value.coord();
        if (!std::isfinite(coordinate.x) || !std::isfinite(coordinate.y)
            || !std::isfinite(coordinate.z)) {
            return false;
        }
        output.putRawChar8(static_cast<std::uint8_t>(groupCode - 1000));
        output.putRawDouble(coordinate.x);
        output.putRawDouble(coordinate.y);
        output.putRawDouble(coordinate.z);
        return output.isGood();
    }
    case 1040:
    case 1041:
    case 1042:
        if (value.type() != DRW_Variant::DOUBLE || !std::isfinite(value.d_val()))
            return false;
        output.putRawChar8(static_cast<std::uint8_t>(groupCode - 1000));
        output.putRawDouble(value.d_val());
        return output.isGood();
    case 1070:
        if (value.type() != DRW_Variant::INTEGER
            || value.i_val() < std::numeric_limits<std::int16_t>::min()
            || value.i_val() > std::numeric_limits<std::int16_t>::max()) {
            return false;
        }
        output.putRawChar8(70);
        output.putRawShort16(static_cast<std::uint16_t>(
            static_cast<std::int16_t>(value.i_val())));
        return output.isGood();
    case 1071: {
        std::int64_t integer = 0;
        if (value.type() == DRW_Variant::INTEGER)
            integer = value.i_val();
        else if (value.type() == DRW_Variant::INTEGER64)
            integer = value.i64_val();
        else
            return false;
        if (integer < std::numeric_limits<std::int32_t>::min()
            || integer > std::numeric_limits<std::int32_t>::max()) {
            return false;
        }
        output.putRawChar8(71);
        output.putRawLong32(static_cast<std::uint32_t>(
            static_cast<std::int32_t>(integer)));
        return output.isGood();
    }
    default:
        return false;
    }
}
}

bool DRW_Entity::encodeDwgEed(
    DRW::Version version, const std::vector<DRW_Variant*>& extData,
    const std::vector<PendingHandleRef>& appIdRefs,
    const std::vector<PendingHandleRef>& layerRefs,
    std::uint16_t codePage, dwgBufferW& output) {
    if (extData.empty()) {
        if (!appIdRefs.empty() || !layerRefs.empty())
            return false;
        output.putBitShort(0);
        return output.isGood();
    }
    if (extData.size() > dwgSafety::MaxEedTotalItems)
        return false;

    std::size_t currentAppStart = 0;
    std::uint32_t appHandle = 0;
    std::uint32_t groupDepth = 0;
    std::uint32_t chunkCount = 0;
    dwgBufferW payload;
    const auto flush = [&]() {
        if (payload.data().empty() || payload.data().size()
                > std::numeric_limits<std::uint16_t>::max()
            || appHandle == 0 || ++chunkCount > dwgSafety::MaxEedChunks) {
            return false;
        }
        output.putBitShort(static_cast<std::uint16_t>(payload.data().size()));
        dwgHandle appId;
        appId.code = 5;
        appId.ref = appHandle;
        output.putHandle(appId);
        output.putBytes(payload.data().data(), payload.data().size());
        payload.reset();
        return output.isGood();
    };

    for (std::size_t index = 0; index < extData.size(); ++index) {
        const DRW_Variant* value = extData[index];
        if (value == nullptr)
            return false;
        if (value->code() == 1001) {
            if (index != currentAppStart) {
                if (groupDepth != 0 || !flush())
                    return false;
            }
            const PendingHandleRef* appIdRef = findEedWriteRef(appIdRefs, index);
            if (appIdRef == nullptr || appIdRef->handleRef == 0) {
                return false;
            }
            appHandle = appIdRef->handleRef;
            currentAppStart = index + 1;
            groupDepth = 0;
            continue;
        }
        if (index < currentAppStart)
            return false;
        if (value->code() == 1002) {
            if (value->type() != DRW_Variant::STRING || value->content.s == nullptr)
                return false;
            if (*value->content.s == "{") {
                ++groupDepth;
            } else if (*value->content.s == "}") {
                if (groupDepth == 0)
                    return false;
                --groupDepth;
            } else {
                return false;
            }
        }

        std::uint64_t layerHandle = 0;
        bool rawLayerBytes = false;
        if (value->code() == 1003) {
            const PendingHandleRef* layerRef = findEedWriteRef(layerRefs, index);
            if (layerRef == nullptr)
                return false;
            rawLayerBytes = layerRef->useRawHandleRef;
            layerHandle = rawLayerBytes ? layerRef->rawHandleRef : layerRef->handleRef;
            if (layerHandle == 0)
                return false;
        }
        dwgBufferW item;
        if (!encodeEedItem(version, *value, output, item, layerHandle,
                           codePage, rawLayerBytes))
            return false;
        if (item.data().size() > std::numeric_limits<std::uint16_t>::max())
            return false;
        if (!payload.data().empty()
            && payload.data().size() + item.data().size()
                > std::numeric_limits<std::uint16_t>::max()) {
            if (groupDepth != 0 || !flush())
                return false;
        }
        payload.putBytes(item.data().data(), item.data().size());
    }
    if (currentAppStart == 0 || groupDepth != 0 || !flush())
        return false;
    output.putBitShort(0);
    return output.isGood();
}

bool DRW_Entity::encodeDwgCommon(DRW::Version version, dwgBufferW *buf,
                                  dwgBufferW *strBuf) {
    (void)strBuf;  // ENC names are byte-oriented TV fields in the data stream
    if (buf == nullptr || reactorHandles.size() > dwgSafety::MaxReactorCount
        || !pendingAppIdResolutions.empty()
        || !pendingLayerRefResolutions.empty()
        || (extData.empty()
            && (!dwgEedAppIdWriteRefs.empty()
                || !dwgEedLayerWriteRefs.empty()))
        || !dwgAppData::isRepresented(appData, reactorHandles, xDictHandle)
        || (version != DRW::AC1015 && version != DRW::AC1018
            && version != DRW::AC1021 && version != DRW::AC1024
            && version != DRW::AC1027 && version != DRW::AC1032))
        return false;

    // Object type: BS for AC1015/AC1018, OT for AC1024+.
    buf->putObjType(version, static_cast<std::uint16_t>(oType));

    // objSize stub — back-patched for AC1015/AC1018 only.  AC1024 derives
    // objSize from the body buffer size, so no RL is emitted.
    if (version < DRW::AC1024) {
        buf->putRawLong32(0);
    }

    // Own handle: code 0 per spec §20.4.1.
    dwgHandle ownH;
    ownH.code = 0;
    ownH.ref  = handle;
    ownH.size = 0;
    if (handle != 0) {
        std::uint32_t t = handle;
        while (t != 0) { t >>= 8; ++ownH.size; }
    }
    buf->putHandle(ownH);

    std::vector<DRW_Variant*> eedValues;
    try {
        eedValues.reserve(extData.size());
        for (const auto& value : extData)
            eedValues.push_back(value.get());
    } catch (...) {
        return false;
    }
    if (!encodeDwgEed(version, eedValues, dwgEedAppIdWriteRefs,
                      dwgEedLayerWriteRefs, dwgEedCodePage, *buf))
        return false;

    // Proxy graphics lives in the common data stream. Preserve it when the
    // entity has a bounded byte stream; it is the cached fallback geometry
    // used for unrecognised custom/proxy entities.
    if (proxyGraphics.size()
        > static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max()
                                   / 8)) {
        return false;
    }
    const bool hasProxyGraphics = !proxyGraphics.empty();
    buf->putBit(hasProxyGraphics);
    if (hasProxyGraphics) {
        const auto graphDataSize = static_cast<std::uint64_t>(
            proxyGraphics.size());
        if (version >= DRW::AC1024)
            buf->putBitLongLong(graphDataSize);
        else
            buf->putRawLong32(static_cast<std::uint32_t>(graphDataSize));
        buf->putBytes(reinterpret_cast<const std::uint8_t*>(
                          proxyGraphics.data()),
                      proxyGraphics.size());
        if (!buf->isGood())
            return false;
    }

    const bool hasOwner = parentHandle != DRW::NoHandle;
    // entmode BB (ODA §20.4.1 / Open Design FE):
    //   0 = owner handle follows in the handle stream
    //   1 = paperspace entity without owner-relative handle
    //   2 = modelspace entity without owner-relative handle
    // Prefer owner when present; otherwise honor DRW_Entity::space.
    std::uint8_t entmode = 2;
    if (hasOwner)
        entmode = 0;
    else if (space == DRW::PaperSpace)
        entmode = 1;
    buf->put2Bits(entmode);

    // numReactors (BL per spec §20.4.1). 2a.2: emit the real count; empty
    // reactorHandles → 0 → byte-identical to legacy.
#if LIBDXFRW_FULL_COMMON_HEADER
    buf->putBitLong(static_cast<std::int32_t>(reactorHandles.size()));
#else
    buf->putBitLong(0);
#endif

    // R2004/R2010 (AC1018, AC1024): reader reads xDictFlag bit (version > AC1015)
    // then forces haveNextLinks=1 (no bit in stream).  We always emit
    // xDictFlag=0 (xdic-present) so the reader reads exactly one xdic handle
    // in the handle section — we emit the real handle when xDictHandle!=0 and
    // a null handle otherwise. This keeps the empty case byte-identical to the
    // legacy path (bit 0 + null handle) while round-tripping a real xdict.
    // R2000 (AC1015): no xDictFlag bit; reader's xDictFlag stays 0 so it ALWAYS
    // reads an xdic handle — same emit rule applies.
    // R2013+ (AC1027+): reader reads xDictFlag then reads haveNextLinks (bit restored).
    if (version == DRW::AC1015) {
        // R2000 nolinks=1 implies handle -1/+1. An explicit opt-in supplies
        // known neighbors before frame emission, preserving receipt accuracy.
        std::uint32_t previous = 0, next = 0;
        buf->putBit(ScopedDwgLegacyEntityLinks::lookup(buf, previous, next) ? 0 : 1);
    } else {
        buf->putBit(0);  // xDictFlag=0 (xdic present; real-or-null handle follows)
        if (version > DRW::AC1024) {
            // libreDWG common_entity_data.spec — R2013+ has_ds_data (B). libdxfrw
            // never inlines an ACIS SAB datastore, so emit hasDsData (default 0).
            // The old code emitted literal 1 (mislabeled haveNextLinks), falsely
            // advertising an SAB blob and risking misparse in strict readers.
            buf->putBit(hasDsData);
        }
    }

    // ENC color.  R2004+ retains the true-color, transparency, DBCOLOR, and
    // byte-oriented color/book-name side channels; AC1015 falls back to BS.
    UTF8STRING encColorName = colorName;
    UTF8STRING encBookName;
    const std::string::size_type separator = encColorName.find('$');
    if (separator != std::string::npos) {
        encBookName = encColorName.substr(0, separator);
        encColorName.erase(0, separator + 1);
    }
    std::uint32_t alphaRaw = 0;
    if (!DRW_Transparency::toDwgAlphaRaw(transparency, alphaRaw))
        return false;
    buf->putEnColor(version, static_cast<std::uint16_t>(color), color24,
                    encColorName, encBookName,
                    alphaRaw,
                    version >= DRW::AC1018 && hasAcDbColorH);

    // ltypeScale BD.
    buf->putBitDouble(ltypeScale);

    // ltFlags BB: 0=BYLAYER, 1=BYBLOCK, 2=CONTINUOUS, 3=lTypeH present.
    // Prefer an already-set ltFlags; otherwise derive from lineType / lTypeH.
    {
        auto upper = [](std::string s) {
            for (char& c : s)
                c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            return s;
        };
        std::uint8_t flags = ltFlags;
        if (flags > 3)
            flags = 0;
        if (flags == 0 && lTypeH.ref != 0)
            flags = 3;
        if (flags == 0) {
            const std::string lt = upper(lineType);
            if (lt.empty() || lt == "BYLAYER")
                flags = 0;
            else if (lt == "BYBLOCK")
                flags = 1;
            else if (lt == "CONTINUOUS")
                flags = 2;
            else
                flags = 3;  // named linetype — handle required
        }
        ltFlags = flags;
    }
    buf->put2Bits(ltFlags);
    // plotFlags BB: a nonzero plot-style handle requires the hard-pointer
    // handle in the common handle stream. Keep the default zero path
    // unchanged for entities without an override.
    plotFlags = plotStyle > 0 ? 3 : 0;
    buf->put2Bits(plotFlags);

    // R2010 (AC1024): materialFlag BB + shadowFlag RC (version > AC1018).
    if (version > DRW::AC1018) {
        materialFlag = material == DRW::MaterialByLayer ? 0 : 3;
        shadowFlag = static_cast<std::uint8_t>(shadow) & 0x3;
        buf->put2Bits(materialFlag);
        buf->putRawChar8(shadowFlag);
    }

    // R2010 (AC1024): three visual-style flag bits (version > AC1021).
    if (version > DRW::AC1021) {
        hasFullVisualStyle = fullVisualStyleHandle != 0;
        hasFaceVisualStyle = faceVisualStyleHandle != 0;
        hasEdgeVisualStyle = edgeVisualStyleHandle != 0;
        buf->putBit(hasFullVisualStyle);
        buf->putBit(hasFaceVisualStyle);
        buf->putBit(hasEdgeVisualStyle);
    }

    // invisibleFlag BS (DXF 60). 2a.1: emit from `visible` (bit 0 = invisible)
    // instead of a hardcoded 0. visible==true → 0 → byte-identical to legacy.
#if LIBDXFRW_FULL_COMMON_HEADER
    buf->putBitShort(visible ? 0 : 1);
#else
    buf->putBitShort(0);
#endif

    // lWeight RC (0 = byLayer per DRW_LW_Conv).
    buf->putRawChar8(static_cast<std::uint8_t>(lWeight));

    return buf->isGood();
}

bool DRW_Entity::encodeDwgEntHandle(DRW::Version version, dwgBufferW *buf,
                                     dwgBufferW *handleBuf) {
    if (buf == nullptr || reactorHandles.size() > dwgSafety::MaxReactorCount ||
        (version != DRW::AC1015 && version != DRW::AC1018 &&
        version != DRW::AC1021 &&
        version != DRW::AC1024 && version != DRW::AC1027 &&
        version != DRW::AC1032)) return false;

    // For AC1024, handles are directed to handleBuf (the separate handle section);
    // for AC1015/AC1018, handles go into buf alongside the data.
    dwgBufferW *hb = (handleBuf != nullptr) ? handleBuf : buf;

    // Owner handle is present only when encodeDwgCommon emitted entmode=0.
    if (parentHandle != DRW::NoHandle) {
        dwgHandle owner;
        owner.code = 4;  // soft pointer owner, read via getOffsetHandle()
        owner.ref = parentHandle;
        owner.size = 0;
        std::uint32_t t = parentHandle;
        while (t != 0) { t >>= 8; ++owner.size; }
        hb->putHandle(owner);
    }

    // Reactor handles (2a.2): emitted before xdic, one per numReactors written
    // in the DATA section, as ABSOLUTE handles (reader uses getHandle()). Empty
    // reactorHandles → nothing emitted → byte-identical to legacy.
#if LIBDXFRW_FULL_COMMON_HEADER
    for (std::uint32_t ref : reactorHandles) {
        dwgHandle rh;
        rh.code = 4;  // soft pointer
        rh.ref  = ref;
        rh.size = 0;
        if (ref != 0) { std::uint32_t t = ref; while (t != 0) { t >>= 8; ++rh.size; } }
        hb->putHandle(rh);
    }
#endif

    // XDic handle — xDictFlag=0 in the DATA section means the reader reads one
    // XDicObj handle here: emit the real handle when xDictHandle!=0, else the
    // null handle (matching the legacy byte-for-byte for the empty case).
    dwgHandle xDic;
    xDic.code = 3;
#if LIBDXFRW_FULL_COMMON_HEADER
    xDic.ref  = xDictHandle;
    xDic.size = 0;
    if (xDictHandle != 0) {
        std::uint32_t t = xDictHandle; while (t != 0) { t >>= 8; ++xDic.size; }
    }
#else
    xDic.ref  = 0;
    xDic.size = 0;
#endif
    hb->putHandle(xDic);
    std::uint32_t legacyPrevious = 0, legacyNext = 0;
    if (version == DRW::AC1015
        && ScopedDwgLegacyEntityLinks::lookup(hb, legacyPrevious, legacyNext)) {
        for (std::uint32_t ref : {legacyPrevious, legacyNext}) {
            dwgHandle link;
            link.code = DRW::DwgSoftPointer;
            link.ref = ref;
            hb->putHandle(link);
        }
    }

    // R2004+ stores the optional AcDbColor reference after the common owner,
    // reactor, and xdictionary handles. Keep this order aligned with the
    // reader and the cross-project handle-stream contract.
    if (version > DRW::AC1015 && hasAcDbColorH)
        putHardPointerHandle(hb, acDbColorHandle);

    // Layer handle (R2000+ unconditional).  Hard pointer.
    dwgHandle lH;
    lH.code = layerH.ref == 0 ? 0 : 5;  // 5 = hard pointer for layer ref
    lH.ref  = layerH.ref;
    lH.size = 0;
    if (lH.ref != 0) {
        std::uint32_t t = lH.ref;
        while (t != 0) { t >>= 8; ++lH.size; }
    }
    hb->putHandle(lH);

    // ltFlags=3 → lTypeH (hard pointer, code 5) present; else omit.
    if (ltFlags == 3) {
        dwgHandle ltH;
        ltH.code = lTypeH.ref == 0 ? 0 : 5;
        ltH.ref = lTypeH.ref;
        ltH.size = 0;
        if (ltH.ref != 0) {
            std::uint32_t t = ltH.ref;
            while (t != 0) { t >>= 8; ++ltH.size; }
        }
        hb->putHandle(ltH);
    }
    auto putHardPointer = [hb](std::uint32_t ref) {
        dwgHandle h;
        h.code = ref == 0 ? 0 : 5;
        h.ref = ref;
        h.size = 0;
        if (ref != 0) {
            std::uint32_t t = ref;
            while (t != 0) {
                t >>= 8;
                ++h.size;
            }
        }
        hb->putHandle(h);
    };

    if (version > DRW::AC1018) {
        if (materialFlag == 3)
            putHardPointer(material);
        if (shadowFlag == 3)
            putHardPointer(shadowHandle);
    }
    if (plotFlags == 3)
        putHardPointer(static_cast<std::uint32_t>(plotStyle));
    if (version > DRW::AC1021) {
        if (hasFullVisualStyle)
            putHardPointer(fullVisualStyleHandle);
        if (hasFaceVisualStyle)
            putHardPointer(faceVisualStyleHandle);
        if (hasEdgeVisualStyle)
            putHardPointer(edgeVisualStyleHandle);
    }

    return buf->isGood() && hb->isGood();
}

bool DRW_Point::encodeDwg(DRW::Version version, dwgBufferW *buf,
                          std::uint32_t bs, dwgBufferW *strBuf,
                          dwgBufferW *handleBuf) {
  (void)bs;
  (void)strBuf;
  if (buf == nullptr || !isFiniteDwgCoord(basePoint)
      || !std::isfinite(thickness) || !isFiniteDwgCoord(extPoint)
      || !std::isfinite(xAxisAngle))
    return false;

  dwgBufferW *const bodyTarget = buf;
  dwgBufferW *const stringTarget = strBuf != nullptr ? strBuf : bodyTarget;
  dwgBufferW *const handleTarget =
      handleBuf != nullptr ? handleBuf : bodyTarget;
  try {
    dwgBufferW bodyStage = *bodyTarget;
    std::optional<dwgBufferW> stringStageStorage;
    dwgBufferW *stringStage = &bodyStage;
    if (stringTarget != bodyTarget) {
      stringStageStorage.emplace(*stringTarget);
      stringStage = &*stringStageStorage;
    }
    std::optional<dwgBufferW> handleStageStorage;
    dwgBufferW *handleStage = &bodyStage;
    if (handleTarget == bodyTarget) {
      handleStage = &bodyStage;
    } else if (handleTarget == stringTarget) {
      handleStage = stringStage;
    } else {
      handleStageStorage.emplace(*handleTarget);
      handleStage = &*handleStageStorage;
    }

    ScopedDwgStagedLegacyEntityLinks legacyLinks(bodyTarget, handleTarget, &bodyStage, handleStage);
    if (!legacyLinks.valid()) return false;
    buf = &bodyStage;
    handleBuf = handleBuf != nullptr ? handleStage : nullptr;
    struct ObjectTypeRollback {
      decltype(oType) &value;
      decltype(oType) original;
      bool committed{false};
      ~ObjectTypeRollback() {
        if (!committed)
          value = original;
      }
    } typeRollback{oType, oType};
    oType = 27; // POINT class id — see dwgreader.cpp:1111 dispatch
    if (!encodeDwgCommon(version, buf))
      return false;

    // Point body — mirror of DRW_Point::parseDwg below.
    buf->putBitDouble(basePoint.x);
    buf->putBitDouble(basePoint.y);
    buf->putBitDouble(basePoint.z);
    buf->putThickness(thickness, /*b_R2000_style=*/true);
    buf->putExtrusion(extPoint, /*b_R2000_style=*/true);
    buf->putBitDouble(xAxisAngle); // ODA §20.4.31 code 50

    if (!encodeDwgEntHandle(version, buf, handleBuf) || !buf->isGood() ||
        !stringStage->isGood() || !handleStage->isGood())
      return false;
    bodyTarget->swap(bodyStage);
    if (stringTarget != bodyTarget)
      stringTarget->swap(*stringStageStorage);
    if (handleTarget != bodyTarget && handleTarget != stringTarget)
      handleTarget->swap(*handleStageStorage);
    typeRollback.committed = true;
    return true;
  } catch (const std::bad_alloc &) {
    return false;
  }
}

void DRW_Point::resetDwgState() {
    DRW_Entity::reset();
    basePoint = DRW_Coord{0.0, 0.0, 0.0};
    thickness = 0.0;
    extPoint = DRW_Coord{0.0, 0.0, 1.0};
    xAxisAngle = 0.0;
}

bool DRW_Point::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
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
    if (!DRW_Entity::parseDwgCommon(version, &bodyProbe, bs)
        || !bodyProbe.isGood())
        return fail();
    const std::uint64_t bodyEndBit = dwgDataEndBit;
    DRW_Coord parsedBasePoint;
    DRW_Coord parsedExtrusion;
    double parsedThickness = 0.0;
    double parsedXAxisAngle = 0.0;
    if (!readBoundedBitCoord(bodyProbe, bodyEndBit, parsedBasePoint)
        || !readBoundedThickness(bodyProbe, bodyEndBit,
                                  version > DRW::AC1014, parsedThickness)
        || !readBoundedExtrusion(bodyProbe, bodyEndBit,
                                 version > DRW::AC1014, parsedExtrusion)
        || !readBoundedBitDouble(bodyProbe, bodyEndBit, parsedXAxisAngle)
        || !std::isfinite(parsedBasePoint.x)
        || !std::isfinite(parsedBasePoint.y)
        || !std::isfinite(parsedBasePoint.z)
        || !std::isfinite(parsedThickness)
        || !std::isfinite(parsedExtrusion.x)
        || !std::isfinite(parsedExtrusion.y)
        || !std::isfinite(parsedExtrusion.z)
        || !std::isfinite(parsedXAxisAngle))
        return fail();

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs,
                               handleEndBit))
        return fail();
    dwgBuffer handleProbe = bodyProbe.forkIndependent();
    if (!DRW_Entity::parseDwgEntHandle(version, &handleProbe, true,
                                       handleEndBit)
        || !handleProbe.isGood())
        return fail();

    basePoint = parsedBasePoint;
    thickness = parsedThickness;
    extPoint = parsedExtrusion;
    xAxisAngle = parsedXAxisAngle;
    *sourceBuf = handleProbe;
    return true;
}

void DRW_Line::resetDwgState() {
    DRW_Point::resetDwgState();
    secPoint = DRW_Coord{0.0, 0.0, 0.0};
}

bool DRW_Line::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    switch (code) {
    case 11:
        secPoint.x = reader->getDouble();
        break;
    case 21:
        secPoint.y = reader->getDouble();
        break;
    case 31:
        secPoint.z = reader->getDouble();
        break;
    default:
        return DRW_Point::parseCode(code, reader);
    }

    return true;
}

bool DRW_Line::encodeDwg(DRW::Version version, dwgBufferW *buf,
                         std::uint32_t bs, dwgBufferW *strBuf,
                         dwgBufferW *handleBuf) {
  (void)bs;
  (void)strBuf;
  if (buf == nullptr || !isFiniteDwgCoord(basePoint)
      || !isFiniteDwgCoord(secPoint) || !std::isfinite(thickness)
      || !isFiniteDwgCoord(extPoint))
    return false;

  dwgBufferW *const bodyTarget = buf;
  dwgBufferW *const stringTarget = strBuf != nullptr ? strBuf : bodyTarget;
  dwgBufferW *const handleTarget =
      handleBuf != nullptr ? handleBuf : bodyTarget;
  try {
    dwgBufferW bodyStage = *bodyTarget;
    std::optional<dwgBufferW> stringStageStorage;
    dwgBufferW *stringStage = &bodyStage;
    if (stringTarget != bodyTarget) {
      stringStageStorage.emplace(*stringTarget);
      stringStage = &*stringStageStorage;
    }
    std::optional<dwgBufferW> handleStageStorage;
    dwgBufferW *handleStage = &bodyStage;
    if (handleTarget == bodyTarget) {
      handleStage = &bodyStage;
    } else if (handleTarget == stringTarget) {
      handleStage = stringStage;
    } else {
      handleStageStorage.emplace(*handleTarget);
      handleStage = &*handleStageStorage;
    }

    ScopedDwgStagedLegacyEntityLinks legacyLinks(bodyTarget, handleTarget, &bodyStage, handleStage);
    if (!legacyLinks.valid()) return false;
    buf = &bodyStage;
    handleBuf = handleBuf != nullptr ? handleStage : nullptr;
    struct ObjectTypeRollback {
      decltype(oType) &value;
      decltype(oType) original;
      bool committed{false};
      ~ObjectTypeRollback() {
        if (!committed)
          value = original;
      }
    } typeRollback{oType, oType};
    oType = 19; // LINE class id — see dwgreader.cpp:1105
    if (!encodeDwgCommon(version, buf))
      return false;

    // R2000+ Line body — zIsZero shortcut: if both z's are 0, omit the
    // z fields entirely.  Reader reads `zIsZero` first, then RD x +
    // DD secX (default = x), RD y + DD secY (default = y), and
    // conditionally RD z + DD secZ.  Our putDefaultDouble always emits
    // the full RD via code 0b11; reader's getDefaultDouble with code
    // 0b11 returns the raw double.
    bool zIsZero = (basePoint.z == 0.0 && secPoint.z == 0.0);
    buf->putBit(zIsZero ? 1 : 0);
    buf->putRawDouble(basePoint.x);
    buf->putDefaultDouble(basePoint.x, secPoint.x);
    buf->putRawDouble(basePoint.y);
    buf->putDefaultDouble(basePoint.y, secPoint.y);
    if (!zIsZero) {
      buf->putRawDouble(basePoint.z);
      buf->putDefaultDouble(basePoint.z, secPoint.z);
    }
    buf->putThickness(thickness, /*b_R2000_style=*/true);
    buf->putExtrusion(extPoint, /*b_R2000_style=*/true);

    if (!encodeDwgEntHandle(version, buf, handleBuf) || !buf->isGood() ||
        !stringStage->isGood() || !handleStage->isGood())
      return false;

    bodyTarget->swap(bodyStage);
    if (stringTarget != bodyTarget)
      stringTarget->swap(*stringStageStorage);
    if (handleTarget != bodyTarget && handleTarget != stringTarget)
      handleTarget->swap(*handleStageStorage);
    typeRollback.committed = true;
    return true;
  } catch (const std::bad_alloc &) {
    return false;
  }
}

bool DRW_3DLine::parseDwg(DRW::Version version, dwgBuffer *buf,
                          std::uint32_t bs) {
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
    if (!DRW_Entity::parseDwgCommon(version, &bodyProbe, bs)
        || !bodyProbe.isGood())
        return fail();

    const std::uint64_t bodyEndBit = dwgDataEndBit;
    double values[10]{};
    for (double& value : values) {
        if (!readBoundedRawDouble(bodyProbe, bodyEndBit, value)
            || !std::isfinite(value))
            return fail();
    }

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs,
                               handleEndBit))
        return fail();
    dwgBuffer handleProbe = bodyProbe.forkIndependent();
    if (!DRW_Entity::parseDwgEntHandle(version, &handleProbe, true,
                                       handleEndBit)
        || !handleProbe.isGood())
        return fail();

    basePoint = DRW_Coord{values[0], values[1], values[2]};
    secPoint = DRW_Coord{values[3], values[4], values[5]};
    extPoint = DRW_Coord{values[6], values[7], values[8]};
    thickness = values[9];
    *sourceBuf = handleProbe;
    return true;
}

bool DRW_3DLine::encodeDwg(DRW::Version version, dwgBufferW *buf,
                           std::uint32_t bs, dwgBufferW *strBuf,
                           dwgBufferW *handleBuf) {
  (void)bs;
  if (version < DRW::AC1015 || buf == nullptr
      || !isFiniteDwgCoord(basePoint) || !isFiniteDwgCoord(secPoint)
      || !isFiniteDwgCoord(extPoint) || !std::isfinite(thickness))
    return false;

  dwgBufferW *const bodyTarget = buf;
  dwgBufferW *const stringTarget = strBuf != nullptr ? strBuf : bodyTarget;
  dwgBufferW *const handleTarget =
      handleBuf != nullptr ? handleBuf : bodyTarget;
  try {
    dwgBufferW bodyStage = *bodyTarget;
    std::optional<dwgBufferW> stringStageStorage;
    dwgBufferW *stringStage = &bodyStage;
    if (stringTarget != bodyTarget) {
      stringStageStorage.emplace(*stringTarget);
      stringStage = &*stringStageStorage;
    }
    std::optional<dwgBufferW> handleStageStorage;
    dwgBufferW *handleStage = &bodyStage;
    if (handleTarget == bodyTarget) {
      handleStage = &bodyStage;
    } else if (handleTarget == stringTarget) {
      handleStage = stringStage;
    } else {
      handleStageStorage.emplace(*handleTarget);
      handleStage = &*handleStageStorage;
    }

    ScopedDwgStagedLegacyEntityLinks legacyLinks(bodyTarget, handleTarget, &bodyStage, handleStage);
    if (!legacyLinks.valid()) return false;
    buf = &bodyStage;
    strBuf = strBuf != nullptr ? stringStage : nullptr;
    handleBuf = handleBuf != nullptr ? handleStage : nullptr;
    struct ObjectTypeRollback {
      decltype(oType) &value;
      decltype(oType) original;
      bool committed{false};
      ~ObjectTypeRollback() {
        if (!committed)
          value = original;
      }
    } typeRollback{oType, oType};

    // 3DLINE is a modern custom class. Its class ordinal is writer-local,
    // while the body remains the fixed raw-double layout used by the reader.
    oType = kDwgClassNum;
    if (!encodeDwgCommon(version, buf, strBuf))
      return false;

    for (const double coordinate :
         {basePoint.x, basePoint.y, basePoint.z, secPoint.x, secPoint.y,
          secPoint.z, extPoint.x, extPoint.y, extPoint.z, thickness}) {
      buf->putRawDouble(coordinate);
    }

    if (!encodeDwgEntHandle(version, buf, handleBuf) || !buf->isGood() ||
        !stringStage->isGood() || !handleStage->isGood())
      return false;
    bodyTarget->swap(bodyStage);
    if (stringTarget != bodyTarget)
      stringTarget->swap(*stringStageStorage);
    if (handleTarget != bodyTarget && handleTarget != stringTarget)
      handleTarget->swap(*handleStageStorage);
    typeRollback.committed = true;
    return true;
  } catch (const std::bad_alloc &) {
    return false;
  }
}

bool DRW_Circle::encodeDwg(DRW::Version version, dwgBufferW *buf,
                           std::uint32_t bs, dwgBufferW *strBuf,
                           dwgBufferW *handleBuf) {
  (void)bs;
  (void)strBuf;
  // Match the DXF writer's native geometry admission before staging output.
  if (buf == nullptr || !hasRepresentableDwgCircleGeometry(*this))
    return false;

  dwgBufferW *const bodyTarget = buf;
  dwgBufferW *const stringTarget = strBuf != nullptr ? strBuf : bodyTarget;
  dwgBufferW *const handleTarget =
      handleBuf != nullptr ? handleBuf : bodyTarget;
  try {
    dwgBufferW bodyStage = *bodyTarget;
    std::optional<dwgBufferW> stringStageStorage;
    dwgBufferW *stringStage = &bodyStage;
    if (stringTarget != bodyTarget) {
      stringStageStorage.emplace(*stringTarget);
      stringStage = &*stringStageStorage;
    }
    std::optional<dwgBufferW> handleStageStorage;
    dwgBufferW *handleStage = &bodyStage;
    if (handleTarget == bodyTarget) {
      handleStage = &bodyStage;
    } else if (handleTarget == stringTarget) {
      handleStage = stringStage;
    } else {
      handleStageStorage.emplace(*handleTarget);
      handleStage = &*handleStageStorage;
    }

    ScopedDwgStagedLegacyEntityLinks legacyLinks(bodyTarget, handleTarget, &bodyStage, handleStage);
    if (!legacyLinks.valid()) return false;
    buf = &bodyStage;
    handleBuf = handleBuf != nullptr ? handleStage : nullptr;
    struct ObjectTypeRollback {
      decltype(oType) &value;
      decltype(oType) original;
      bool committed{false};
      ~ObjectTypeRollback() {
        if (!committed)
          value = original;
      }
    } typeRollback{oType, oType};
    oType = 18; // CIRCLE class id — see dwgreader.cpp:1099
    if (!encodeDwgCommon(version, buf))
      return false;

    // Circle body — mirror of DRW_Circle::parseDwg.
    buf->putBitDouble(basePoint.x);
    buf->putBitDouble(basePoint.y);
    buf->putBitDouble(basePoint.z);
    buf->putBitDouble(radious);
    buf->putThickness(thickness, /*b_R2000_style=*/true);
    buf->putExtrusion(extPoint, /*b_R2000_style=*/true);

    if (!encodeDwgEntHandle(version, buf, handleBuf) || !buf->isGood() ||
        !stringStage->isGood() || !handleStage->isGood())
      return false;

    bodyTarget->swap(bodyStage);
    if (stringTarget != bodyTarget)
      stringTarget->swap(*stringStageStorage);
    if (handleTarget != bodyTarget && handleTarget != stringTarget)
      handleTarget->swap(*handleStageStorage);
    typeRollback.committed = true;
    return true;
  } catch (const std::bad_alloc &) {
    return false;
  }
}

bool DRW_Ray::encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs,
                        dwgBufferW *strBuf, dwgBufferW *handleBuf) {
  (void)bs;
  (void)strBuf;
  if (buf == nullptr || !isFiniteDwgCoord(basePoint)
      || !isFiniteDwgCoord(secPoint))
    return false;

  dwgBufferW *const bodyTarget = buf;
  dwgBufferW *const stringTarget = strBuf != nullptr ? strBuf : bodyTarget;
  dwgBufferW *const handleTarget =
      handleBuf != nullptr ? handleBuf : bodyTarget;
  try {
    dwgBufferW bodyStage = *bodyTarget;
    std::optional<dwgBufferW> stringStageStorage;
    dwgBufferW *stringStage = &bodyStage;
    if (stringTarget != bodyTarget) {
      stringStageStorage.emplace(*stringTarget);
      stringStage = &*stringStageStorage;
    }
    std::optional<dwgBufferW> handleStageStorage;
    dwgBufferW *handleStage = &bodyStage;
    if (handleTarget == bodyTarget) {
      handleStage = &bodyStage;
    } else if (handleTarget == stringTarget) {
      handleStage = stringStage;
    } else {
      handleStageStorage.emplace(*handleTarget);
      handleStage = &*handleStageStorage;
    }

    ScopedDwgStagedLegacyEntityLinks legacyLinks(bodyTarget, handleTarget, &bodyStage, handleStage);
    if (!legacyLinks.valid()) return false;
    buf = &bodyStage;
    handleBuf = handleBuf != nullptr ? handleStage : nullptr;
    struct ObjectTypeRollback {
      decltype(oType) &value;
      decltype(oType) original;
      bool committed{false};
      ~ObjectTypeRollback() {
        if (!committed)
          value = original;
      }
    } typeRollback{oType, oType};
    // Ray = 40, Xline = 41 — derive from runtime type so DRW_Xline can
    // share this encoder (it inherits from DRW_Ray).
    oType = (eType == DRW::XLINE) ? 41 : 40;
    if (!encodeDwgCommon(version, buf))
      return false;

    // 3 BD basePoint + 3 BD vector — same layout as parseDwg.
    buf->putBitDouble(basePoint.x);
    buf->putBitDouble(basePoint.y);
    buf->putBitDouble(basePoint.z);
    buf->putBitDouble(secPoint.x);
    buf->putBitDouble(secPoint.y);
    buf->putBitDouble(secPoint.z);

    if (!encodeDwgEntHandle(version, buf, handleBuf) || !buf->isGood() ||
        !stringStage->isGood() || !handleStage->isGood())
      return false;
    bodyTarget->swap(bodyStage);
    if (stringTarget != bodyTarget)
      stringTarget->swap(*stringStageStorage);
    if (handleTarget != bodyTarget && handleTarget != stringTarget)
      handleTarget->swap(*handleStageStorage);
    typeRollback.committed = true;
    return true;
  } catch (const std::bad_alloc &) {
    return false;
  }
}

bool drwHasDwgSingleElevation(const DRW_Trace& entity) noexcept {
    const double elevation = entity.basePoint.z;
    if (!isFiniteDwgCoord(entity.basePoint)
        || !std::isfinite(entity.thickness)
        || !isFiniteDwgCoord(entity.extPoint))
        return false;
    for (const DRW_Coord* point : {&entity.secPoint, &entity.thirdPoint,
                                   &entity.fourPoint}) {
        if (!isFiniteDwgCoord(*point))
            return false;
    }
    for (const double z : {entity.secPoint.z, entity.thirdPoint.z,
                           entity.fourPoint.z}) {
        if (z != 0.0 && z != elevation)
            return false;
    }
    return true;
}

bool DRW_Trace::encodeDwg(DRW::Version version, dwgBufferW *buf,
                          std::uint32_t bs, dwgBufferW *strBuf,
                          dwgBufferW *handleBuf) {
  if (!drwHasDwgSingleElevation(*this) || buf == nullptr)
    return false;
  (void)bs;
  (void)strBuf;

  dwgBufferW *const bodyTarget = buf;
  dwgBufferW *const stringTarget = strBuf != nullptr ? strBuf : bodyTarget;
  dwgBufferW *const handleTarget =
      handleBuf != nullptr ? handleBuf : bodyTarget;
  try {
    dwgBufferW bodyStage = *bodyTarget;
    std::optional<dwgBufferW> stringStageStorage;
    dwgBufferW *stringStage = &bodyStage;
    if (stringTarget != bodyTarget) {
      stringStageStorage.emplace(*stringTarget);
      stringStage = &*stringStageStorage;
    }
    std::optional<dwgBufferW> handleStageStorage;
    dwgBufferW *handleStage = &bodyStage;
    if (handleTarget == bodyTarget) {
      handleStage = &bodyStage;
    } else if (handleTarget == stringTarget) {
      handleStage = stringStage;
    } else {
      handleStageStorage.emplace(*handleTarget);
      handleStage = &*handleStageStorage;
    }

    ScopedDwgStagedLegacyEntityLinks legacyLinks(bodyTarget, handleTarget, &bodyStage, handleStage);
    if (!legacyLinks.valid()) return false;
    buf = &bodyStage;
    handleBuf = handleBuf != nullptr ? handleStage : nullptr;
    struct ObjectTypeRollback {
      decltype(oType) &value;
      decltype(oType) original;
      bool committed{false};
      ~ObjectTypeRollback() {
        if (!committed)
          value = original;
      }
    } typeRollback{oType, oType};
    oType = 32; // TRACE = 32 — see dwgreader.cpp:1317
    if (!encodeDwgCommon(version, buf))
      return false;

    // Trace body — mirror of parseDwg. Note the unusual layout:
    // thickness FIRST, then elevation (basePoint.z) as BD, then 4
    // corners as 2RD (z values share basePoint.z).
    buf->putThickness(thickness, /*b_R2000_style=*/true);
    buf->putBitDouble(basePoint.z);
    buf->putRawDouble(basePoint.x);
    buf->putRawDouble(basePoint.y);
    buf->putRawDouble(secPoint.x);
    buf->putRawDouble(secPoint.y);
    buf->putRawDouble(thirdPoint.x);
    buf->putRawDouble(thirdPoint.y);
    buf->putRawDouble(fourPoint.x);
    buf->putRawDouble(fourPoint.y);
    buf->putExtrusion(extPoint, /*b_R2000_style=*/true);

    if (!encodeDwgEntHandle(version, buf, handleBuf) || !buf->isGood() ||
        !stringStage->isGood() || !handleStage->isGood())
      return false;
    bodyTarget->swap(bodyStage);
    if (stringTarget != bodyTarget)
      stringTarget->swap(*stringStageStorage);
    if (handleTarget != bodyTarget && handleTarget != stringTarget)
      handleTarget->swap(*handleStageStorage);
    typeRollback.committed = true;
    return true;
  } catch (const std::bad_alloc &) {
    return false;
  }
}

bool DRW_Spline::encodeDwg(DRW::Version version, dwgBufferW *buf,
                           std::uint32_t bs, dwgBufferW *strBuf,
                           dwgBufferW *handleBuf) {
  (void)bs;
  (void)strBuf;
  if (buf == nullptr || !validatePayloadFields())
    return false;

  dwgBufferW *const bodyTarget = buf;
  dwgBufferW *const stringTarget = strBuf != nullptr ? strBuf : bodyTarget;
  dwgBufferW *const handleTarget =
      handleBuf != nullptr ? handleBuf : bodyTarget;
  try {
    dwgBufferW bodyStage = *bodyTarget;
    std::optional<dwgBufferW> stringStageStorage;
    dwgBufferW *stringStage = &bodyStage;
    if (stringTarget != bodyTarget) {
      stringStageStorage.emplace(*stringTarget);
      stringStage = &*stringStageStorage;
    }
    std::optional<dwgBufferW> handleStageStorage;
    dwgBufferW *handleStage = &bodyStage;
    if (handleTarget == bodyTarget) {
      handleStage = &bodyStage;
    } else if (handleTarget == stringTarget) {
      handleStage = stringStage;
    } else {
      handleStageStorage.emplace(*handleTarget);
      handleStage = &*handleStageStorage;
    }

    ScopedDwgStagedLegacyEntityLinks legacyLinks(bodyTarget, handleTarget, &bodyStage, handleStage);
    if (!legacyLinks.valid()) return false;
    buf = &bodyStage;
    handleBuf = handleBuf != nullptr ? handleStage : nullptr;
    struct ObjectTypeRollback {
      decltype(oType) &value;
      decltype(oType) original;
      bool committed{false};
      ~ObjectTypeRollback() {
        if (!committed)
          value = original;
      }
    } typeRollback{oType, oType};
    oType = 36; // SPLINE class id — see dwgreader.cpp:1329
    if (!encodeDwgCommon(version, buf))
      return false;
    encodeDwgSplineBody(version, buf);

    if (!buf->isGood() || !encodeDwgEntHandle(version, buf, handleBuf) ||
        !buf->isGood() || !stringStage->isGood() || !handleStage->isGood())
      return false;
    bodyTarget->swap(bodyStage);
    if (stringTarget != bodyTarget)
      stringTarget->swap(*stringStageStorage);
    if (handleTarget != bodyTarget && handleTarget != stringTarget)
      handleTarget->swap(*handleStageStorage);
    typeRollback.committed = true;
    return true;
  } catch (const std::bad_alloc &) {
    return false;
  }
}

void DRW_Spline::encodeDwgSplineBody(DRW::Version version, dwgBufferW *buf) const {
    // Scenario:
    //   1 = control-point spline (uses knots + control points + weights)
    //   2 = fit-point (uses fit points + tangents + tolerance)
// DWG does not store DXF's planar bit or optional normal here; derive those
// only from the complete control/fit geometry when decoding.
    // When both lists are populated (e.g. DXF-sourced splines), prefer scenario 1
    // (ctrl + knots) and drop the fit list from the DWG stream — scenario 1 has no
    // fit-point section, so writing both would corrupt all subsequent entities.
    const bool hasFit  = !fitlist.empty();
    const bool hasCtrl = !controllist.empty();
    std::int32_t scenario = (hasFit && !hasCtrl) ? 2 : 1;
    if (m_scenario == 1 && hasCtrl) {
        scenario = 1;
    } else if (m_scenario == 2 && hasFit) {
        scenario = 2;
    }
    buf->putBitLong(scenario);
    if (version > DRW::AC1024) {
        // splFlag1 bit 0: method = fit points; bit 2: closed;
        // bit 3: knotParam participates in R2013+ scenario selection.
        std::int32_t splFlag1 = m_splineFlags1;
        splFlag1 &= ~(kSplineFlagMethodFitPoints | kSplineFlagUseKnotParameter | kSplineFlagClosed);
        if (scenario == 2) {
            splFlag1 |= kSplineFlagMethodFitPoints | kSplineFlagUseKnotParameter;
            if (flags & 0x01) splFlag1 |= kSplineFlagClosed;
        } else {
            if (flags & 0x01) splFlag1 |= kSplineFlagClosed;
        }
        buf->putBitLong(splFlag1);
        std::int32_t knotParam = m_knotParam;
        if (scenario == 1) {
            knotParam = kSplineKnotParamCustom;
        } else if (knotParam == kSplineKnotParamCustom) {
            knotParam = 0;
        }
        buf->putBitLong(knotParam);
    }
    buf->putBitLong(static_cast<std::int32_t>(degree));

    if (scenario == 2) {
        buf->putBitDouble(tolfit);
        buf->put3BitDouble(tgStart);
        buf->put3BitDouble(tgEnd);
        const std::int32_t nFit = static_cast<std::int32_t>(fitlist.size());
        buf->putBitLong(nFit);
    } else {
        // scenario == 1
        // Reader at parseDwg reads three flag bits in this order:
        //   rational bit  (flags bit 2 → 0x04)
        //   closed bit    (flags bit 0 → 0x01)
        //   periodic bit  (flags bit 1 → 0x02)
        const bool hasNonDefaultWeights = std::any_of(weightlist.begin(), weightlist.end(), differsFromUnitWeight);
        buf->putBit(((flags & 0x4) || hasNonDefaultWeights) ? 1 : 0);  // rational
        buf->putBit((flags & 0x1) ? 1 : 0);  // closed
        buf->putBit((flags & 0x2) ? 1 : 0);  // periodic
        buf->putBitDouble(tolknot);
        buf->putBitDouble(tolcontrol);
        const std::int32_t nKnots = static_cast<std::int32_t>(knotslist.size());
        const std::int32_t nCtrl  = static_cast<std::int32_t>(controllist.size());
        buf->putBitLong(nKnots);
        buf->putBitLong(nCtrl);
        // weight bit: caller populates weightlist when each control point
        // has a non-default weight (NURBS conics).
        bool hasWeights = !weightlist.empty();
        buf->putBit(hasWeights ? 1 : 0);
    }

    // Data sections are scenario-gated to avoid stream corruption:
    // parseDwg reads knots+ctrl only for scenario 1, fit only for scenario 2.
    if (scenario == 1) {
        for (double k : knotslist) buf->putBitDouble(k);
        for (size_t i = 0; i < controllist.size(); ++i) {
            buf->put3BitDouble(*controllist[i]);
            if (!weightlist.empty()) {
                double w = (i < weightlist.size()) ? weightlist[i] : 1.0;
                buf->putBitDouble(w);
            }
        }
    } else {
        for (const auto& fp : fitlist) buf->put3BitDouble(*fp);
    }
}

bool DRW_Helix::encodeDwg(DRW::Version version, dwgBufferW *buf,
                          std::uint32_t bs, dwgBufferW *strBuf,
                          dwgBufferW *handleBuf) {
  (void)bs;
  (void)strBuf;
  const auto finite = [](const DRW_Coord &point) {
    return std::isfinite(point.x) && std::isfinite(point.y) &&
           std::isfinite(point.z);
  };
  if (buf == nullptr || !validatePayloadFields() || !finite(axisBasePt) ||
      !finite(startPt) || !finite(axisVector) || !std::isfinite(radius) ||
      !std::isfinite(turns) || !std::isfinite(turnHeight))
    return false;

  dwgBufferW *const bodyTarget = buf;
  dwgBufferW *const stringTarget = strBuf != nullptr ? strBuf : bodyTarget;
  dwgBufferW *const handleTarget =
      handleBuf != nullptr ? handleBuf : bodyTarget;
  try {
    dwgBufferW bodyStage = *bodyTarget;
    std::optional<dwgBufferW> stringStageStorage;
    dwgBufferW *stringStage = &bodyStage;
    if (stringTarget != bodyTarget) {
      stringStageStorage.emplace(*stringTarget);
      stringStage = &*stringStageStorage;
    }
    std::optional<dwgBufferW> handleStageStorage;
    dwgBufferW *handleStage = &bodyStage;
    if (handleTarget == bodyTarget) {
      handleStage = &bodyStage;
    } else if (handleTarget == stringTarget) {
      handleStage = stringStage;
    } else {
      handleStageStorage.emplace(*handleTarget);
      handleStage = &*handleStageStorage;
    }

    ScopedDwgStagedLegacyEntityLinks legacyLinks(bodyTarget, handleTarget, &bodyStage, handleStage);
    if (!legacyLinks.valid()) return false;
    buf = &bodyStage;
    handleBuf = handleBuf != nullptr ? handleStage : nullptr;
    struct ObjectTypeRollback {
      decltype(oType) &value;
      decltype(oType) original;
      bool committed{false};
      ~ObjectTypeRollback() {
        if (!committed)
          value = original;
      }
    } typeRollback{oType, oType};
    oType = kDwgClassNum; // HELIX custom class 503
    if (!encodeDwgCommon(version, buf))
      return false;
    encodeDwgSplineBody(version, buf);

    // AcDbHelix trailer (same order as parseDwg):
    buf->putBitLong(m_majorVersion);
    buf->putBitLong(m_maintVersion);
    buf->put3BitDouble(axisBasePt);
    buf->put3BitDouble(startPt);
    buf->put3BitDouble(axisVector);
    buf->putBitDouble(radius);
    buf->putBitDouble(turns);
    buf->putBitDouble(turnHeight);
    buf->putBit(handedness ? 1 : 0);
    buf->putRawChar8(static_cast<std::uint8_t>(constraintType));

    if (!buf->isGood() || !encodeDwgEntHandle(version, buf, handleBuf) ||
        !buf->isGood() || !stringStage->isGood() || !handleStage->isGood())
      return false;
    bodyTarget->swap(bodyStage);
    if (stringTarget != bodyTarget)
      stringTarget->swap(*stringStageStorage);
    if (handleTarget != bodyTarget && handleTarget != stringTarget)
      handleTarget->swap(*handleStageStorage);
    typeRollback.committed = true;
    return true;
  } catch (const std::bad_alloc &) {
    return false;
  }
}

bool DRW_MText::encodeDwg(DRW::Version version, dwgBufferW *buf,
                          std::uint32_t bs, dwgBufferW *strBuf,
                          dwgBufferW *handleBuf) {
  (void)bs;
  if (buf == nullptr)
    return false;

  dwgBufferW *const bodyTarget = buf;
  const bool hasStringBuffer = strBuf != nullptr;
  const bool hasHandleBuffer = handleBuf != nullptr;
  dwgBufferW *const stringTarget = strBuf != nullptr ? strBuf : bodyTarget;
  dwgBufferW *const handleTarget =
      handleBuf != nullptr ? handleBuf : bodyTarget;
  try {
    // Stage all output categories together. MTEXT can allocate in text/CMC
    // encoding and in the R2018 context tail, so a late failure must not leave
    // a partial entity or handle ledger in caller-owned buffers.
    dwgBufferW bodyStage = *bodyTarget;
    std::optional<dwgBufferW> stringStageStorage;
    dwgBufferW *stringStage = &bodyStage;
    if (stringTarget != bodyTarget) {
      stringStageStorage.emplace(*stringTarget);
      stringStage = &*stringStageStorage;
    }
    std::optional<dwgBufferW> handleStageStorage;
    dwgBufferW *handleStage = &bodyStage;
    if (handleTarget == bodyTarget) {
      handleStage = &bodyStage;
    } else if (handleTarget == stringTarget) {
      handleStage = stringStage;
    } else {
      handleStageStorage.emplace(*handleTarget);
      handleStage = &*handleStageStorage;
    }

    ScopedDwgStagedLegacyEntityLinks legacyLinks(bodyTarget, handleTarget, &bodyStage, handleStage);
    if (!legacyLinks.valid()) return false;
    buf = &bodyStage;
    strBuf = hasStringBuffer ? stringStage : nullptr;
    handleBuf = hasHandleBuffer ? handleStage : nullptr;
    struct ObjectTypeRollback {
      decltype(oType) &value;
      decltype(oType) original;
      bool committed{false};
      ~ObjectTypeRollback() {
        if (!committed)
          value = original;
      }
    } typeRollback{oType, oType};
    oType = 44; // MTEXT class id — see dwgreader.cpp:1215
    if (version > DRW::AC1018 && !std::isfinite(m_definedHeight))
      return false;
    DRW_Coord outputXAxis = secPoint;
    const auto orientation = dxfOrientationForOutput();
    const bool hasDirection =
        secPoint.x != 0.0 || secPoint.y != 0.0 || secPoint.z != 0.0;
    if (orientation == DxfOrientationMode::Rotation ||
        (orientation == DxfOrientationMode::LegacyApi && !hasDirection)) {
      if (!std::isfinite(angle) || !std::isfinite(extPoint.x) ||
          !std::isfinite(extPoint.y) || !std::isfinite(extPoint.z) ||
          (extPoint.x == 0.0 && extPoint.y == 0.0 && extPoint.z == 0.0))
        return false;
      DRW_Coord axisX, axisY;
      calculateOcsAxes(extPoint, axisX, axisY);
      const double radians = angle / ARAD;
      const double c = std::cos(radians), s = std::sin(radians);
      outputXAxis =
          DRW_Coord(axisX.x * c + axisY.x * s, axisX.y * c + axisY.y * s,
                    axisX.z * c + axisY.z * s);
    }
    const bool hasBackground =
        version > DRW::AC1015 &&
        ((m_backgroundFlags & 0x01) ||
         (version >= DRW::AC1032 && (m_backgroundFlags & 0x10)));
    MTextBackgroundCmc backgroundCmc;
    if (hasBackground &&
        !prepareMTextBackgroundCmc(
            version, buf, strBuf, m_backgroundColor, m_backgroundColorTrue,
            m_backgroundScale, m_backgroundColorName,
            m_backgroundColorDwgMethod, m_backgroundColorDwgFlags,
            m_backgroundColorDwgIndex, m_backgroundColorDwgMetadataPresent,
            backgroundCmc))
      return false;
    if (!encodeDwgCommon(version, buf))
      return false;

    // R2000/R2004/R2010 MTEXT body — mirror of DRW_MText::parseDwg.
    buf->put3BitDouble(basePoint);   // insertion
    buf->put3BitDouble(extPoint);    // extrusion
    buf->put3BitDouble(outputXAxis); // X-axis direction in WCS
    buf->putBitDouble(widthscale);   // rect width
    if (version > DRW::AC1018) {
      buf->putBitDouble(m_definedHeight); // main reference rectangle height
    }
    buf->putBitDouble(height);                             // text height
    buf->putBitShort(static_cast<std::uint16_t>(textgen)); // attachment
    buf->putBitShort(static_cast<std::uint16_t>(alignH));  // drawing dir
    buf->putBitDouble(0.0); // ext_ht (extents height; undocumented)
    buf->putBitDouble(0.0); // ext_wid (extents width; undocumented)
    // For AC1024: text goes to string buffer; for AC1015/AC1018: inline.
    (strBuf ? strBuf : buf)->putVariableText(version, text);
    // R2000+ extras:
    buf->putBitShort(linespacingStyle); // linespacing style BS 73
    buf->putBitDouble(interlin);        // linespacing factor BD
    buf->putBit(0);                     // unknown bit
    if (version > DRW::AC1015) {        // R2004+: background flags BL
      buf->putBitLong(m_backgroundFlags);
      if ((m_backgroundFlags & 0x01) ||
          (version >= DRW::AC1032 && (m_backgroundFlags & 0x10))) {
        buf->putBitDouble(
            m_backgroundScale); // BitDouble (matches the read fix)
        writeMTextBackgroundCmc(version, buf, strBuf, m_backgroundColor,
                                m_backgroundColorTrue, backgroundCmc);
        buf->putBitLong(m_backgroundTransparency);
      }
    }
    if (version >= DRW::AC1032) {
      if (!writeR2018MTextContext(*buf, *this))
        return false;
    }

    if (!encodeDwgEntHandle(version, buf, handleBuf))
      return false;

    // styleH — hard pointer to STYLE table record (default STANDARD).
    dwgBufferW *hb = handleBuf ? handleBuf : buf;
    putHardPointerHandle(hb, (styleH.ref == 0) ? 0x13 : styleH.ref);
    if (version >= DRW::AC1032 && m_r2018IsNotAnnotative) {
      putHardPointerHandle(hb, (m_r2018AppIdHandle == 0) ? 0x14
                                                         : m_r2018AppIdHandle);
    }
    if (!buf->isGood() || !stringStage->isGood() || !hb->isGood() ||
        !handleStage->isGood())
      return false;

    bodyTarget->swap(bodyStage);
    if (stringTarget != bodyTarget)
      stringTarget->swap(*stringStageStorage);
    if (handleTarget != bodyTarget && handleTarget != stringTarget)
      handleTarget->swap(*handleStageStorage);
    typeRollback.committed = true;
    return true;
  } catch (const std::bad_alloc &) {
    return false;
  }
}

bool DRW_Insert::encodeDwg(DRW::Version version, dwgBufferW *buf,
                           std::uint32_t bs, dwgBufferW *strBuf,
                           dwgBufferW *handleBuf) {
  (void)bs;
  (void)strBuf;
  if (buf == nullptr)
    return false;
  // MINSERT row and column counts are BS (signed 16-bit) fields. Validate
  // before selecting INSERT versus MINSERT so invalid values cannot either
  // wrap on output or disappear when isMInsert() selects a plain INSERT.
  if (!dwgSafety::validInsertGridCounts(colcount, rowcount))
    return false;
  const bool hasAttrib = !attribHandles.empty();
  if (!hasAttrib) {
    if (seqendH.ref != DRW::NoHandle)
      return false;
  } else {
    if (seqendH.ref == DRW::NoHandle)
      return false;
    if (version < DRW::AC1018) {
      if (attribHandles.size() != 2 ||
          (attribHandles.front().ref == DRW::NoHandle) !=
              (attribHandles.back().ref == DRW::NoHandle)) {
        return false;
      }
    } else if (std::any_of(attribHandles.cbegin(), attribHandles.cend(),
                           [](const dwgHandle &handle) {
                             return handle.ref == DRW::NoHandle;
                           })) {
      return false;
    }
  }
  if (attribHandles.size() >
      static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max()))
    return false;

  dwgBufferW *const bodyTarget = buf;
  dwgBufferW *const stringTarget = strBuf != nullptr ? strBuf : bodyTarget;
  dwgBufferW *const handleTarget =
      handleBuf != nullptr ? handleBuf : bodyTarget;
  try {
    dwgBufferW bodyStage = *bodyTarget;
    std::optional<dwgBufferW> stringStageStorage;
    dwgBufferW *stringStage = &bodyStage;
    if (stringTarget != bodyTarget) {
      stringStageStorage.emplace(*stringTarget);
      stringStage = &*stringStageStorage;
    }
    std::optional<dwgBufferW> handleStageStorage;
    dwgBufferW *handleStage = &bodyStage;
    if (handleTarget == bodyTarget) {
      handleStage = &bodyStage;
    } else if (handleTarget == stringTarget) {
      handleStage = stringStage;
    } else {
      handleStageStorage.emplace(*handleTarget);
      handleStage = &*handleStageStorage;
    }

    ScopedDwgStagedLegacyEntityLinks legacyLinks(bodyTarget, handleTarget, &bodyStage, handleStage);
    if (!legacyLinks.valid()) return false;
    buf = &bodyStage;
    handleBuf = handleBuf != nullptr ? handleStage : nullptr;
    struct ObjectTypeRollback {
      decltype(oType) &value;
      decltype(oType) original;
      bool committed{false};
      ~ObjectTypeRollback() {
        if (!committed)
          value = original;
      }
    } typeRollback{oType, oType};

    // 2b.6: emit MINSERT (oType 8) when a column/row grid is present;
    // otherwise a plain INSERT (oType 7). The reader keys the grid block off
    // oType==8 (parseDwg :3189).
    oType = isMInsert() ? 8 : 7;
    if (!encodeDwgCommon(version, buf))
      return false;

    // INSERT body — mirror of DRW_Insert::parseDwg for R2000.
    buf->putBitDouble(basePoint.x);
    buf->putBitDouble(basePoint.y);
    buf->putBitDouble(basePoint.z);

    // dataFlags: pick the most compact form based on actual scales.
    //   3 → all scales default to 1.0 (no emit)
    //   2 → uniform scale (xscale RD only; yscale=zscale=xscale)
    //   1 → xscale defaults to 1, yscale/zscale as DD against xscale
    //   0 → xscale RD; yscale/zscale as DD against xscale
    if (sameStoredDouble(xscale, 1.0) && sameStoredDouble(yscale, 1.0) &&
        sameStoredDouble(zscale, 1.0)) {
      buf->put2Bits(3);
    } else if (sameStoredDouble(xscale, yscale) &&
               sameStoredDouble(yscale, zscale)) {
      buf->put2Bits(2);
      buf->putRawDouble(xscale);
    } else if (sameStoredDouble(xscale, 1.0)) {
      // xscale is exactly 1.0 (parseDwg leaves it at its 1.0 default and
      // never reads it in this branch), so it can be omitted; y and z are
      // independent and go through the same DD-against-1.0 path parseDwg
      // reads them with.
      buf->put2Bits(1);
      buf->putDefaultDouble(1.0, yscale);
      buf->putDefaultDouble(1.0, zscale);
    } else {
      // Use dataFlags=0 (general case): RD x + DD y + DD z.
      buf->put2Bits(0);
      buf->putRawDouble(xscale);
      buf->putDefaultDouble(xscale, yscale);
      buf->putDefaultDouble(xscale, zscale);
    }

    buf->putBitDouble(angle); // radians
    buf->putExtrusion(extPoint, /*b_R2000_style=*/false);
    buf->putBit(hasAttrib ? 1 : 0);
    if (hasAttrib && version > DRW::AC1015)
      buf->putBitLong(static_cast<std::int32_t>(attribHandles.size()));
    // hasAttrib==0 ⇒ the SINCE-R2004 num_owned BL is absent (parse :3184), so
    // the MINSERT grid (oType==8) follows the hasAttrib bit directly. Field
    // order mirrors parseDwg :3190-3193 (colcount BS, rowcount BS, colspace BD,
    // rowspace BD) and libreDWG dwg.spec
    // num_cols/num_rows/col_spacing/row_spacing.
    if (oType == 8) { // MINSERT grid
      buf->putBitShort(static_cast<std::uint16_t>(colcount));
      buf->putBitShort(static_cast<std::uint16_t>(rowcount));
      buf->putBitDouble(colspace);
      buf->putBitDouble(rowspace);
    }

    if (!encodeDwgEntHandle(version, buf, handleBuf))
      return false;

    // BLOCK_RECORD hard pointer.
    dwgHandle bhH;
    bhH.code = (blockRecH.ref == 0) ? 0 : 5;
    bhH.ref = blockRecH.ref;
    bhH.size = 0;
    if (bhH.ref != 0) {
      std::uint32_t t = bhH.ref;
      while (t != 0) {
        t >>= 8;
        ++bhH.size;
      }
    }
    (handleBuf ? handleBuf : buf)->putHandle(bhH);

    if (hasAttrib) {
      dwgBufferW *hb = handleBuf ? handleBuf : buf;
      if (version < DRW::AC1018) {
        for (const dwgHandle &attribHandle : attribHandles)
          putDwgReference(hb, DRW::DwgSoftPointer, attribHandle.ref);
      } else {
        const std::uint8_t attributeCode =
            oType == 8 ? DRW::DwgSoftPointer : DRW::DwgHardOwnership;
        for (const dwgHandle &attribHandle : attribHandles)
          putDwgReference(hb, attributeCode, attribHandle.ref);
      }
      putDwgReference(hb, DRW::DwgHardOwnership, seqendH.ref);
    }
    if (!buf->isGood() || !stringStage->isGood() || !handleStage->isGood())
      return false;
    bodyTarget->swap(bodyStage);
    if (stringTarget != bodyTarget)
      stringTarget->swap(*stringStageStorage);
    if (handleTarget != bodyTarget && handleTarget != stringTarget)
      handleTarget->swap(*handleStageStorage);
    typeRollback.committed = true;
    return true;
  } catch (const std::bad_alloc &) {
    return false;
  }
}
