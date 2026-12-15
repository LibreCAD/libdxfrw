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
#include "drw_objects_constraint_detail.h"

namespace drw_detail {

bool readDxfIntInRange(const std::unique_ptr<dxfReader>& reader,
                       int minimum, int maximum, int& value) {
    value = reader->getInt32();
    return value >= minimum && value <= maximum;
}

UTF8STRING colorBookEntryName(const UTF8STRING& bookName,
                              const UTF8STRING& colorName,
                              bool hasBookName) {
    return hasBookName ? bookName + "$" + colorName : colorName;
}

bool splitColorBookEntryName(const UTF8STRING& value,
                             UTF8STRING& bookName,
                             UTF8STRING& colorName) {
    bookName.clear();
    colorName = value;
    const std::string::size_type separator = value.find('$');
    if (separator == std::string::npos)
        return false;
    bookName = value.substr(0, separator);
    colorName = value.substr(separator + 1);
    return true;
}

bool validR2007DwgCmcNamesAndFlags(
        const DRW_DwgCmcColorMetadata& metadata) noexcept {
    return (metadata.flags & ~0x03u) == 0u
        && ((metadata.flags & 0x01u) != 0u || metadata.colorName.empty())
        && ((metadata.flags & 0x02u) != 0u || metadata.bookName.empty());
}

bool validR2007DwgCmcMetadata(
        const DRW_DwgCmcColorMetadata& metadata) noexcept {
    return !metadata.present
        || (metadata.rawIndex == 0u
            && validR2007DwgCmcNamesAndFlags(metadata));
}

bool canonicalDwgCmcColor(std::uint32_t color, std::int32_t rgb24,
                          std::uint8_t& method,
                          std::uint16_t& colorIndex) noexcept {
    if (rgb24 >= 0) {
        if (color != 256u || rgb24 > 0x00FFFFFF)
            return false;
        method = dwgColor::RGB;
        colorIndex = 256u;
        return true;
    }
    if (color == 256u) {
        method = dwgColor::BYLAYER;
        colorIndex = 256u;
        return true;
    }
    if (color == 0u) {
        method = dwgColor::BYBLOCK;
        colorIndex = 0u;
        return true;
    }
    if (color <= 255u) {
        method = dwgColor::ACIS;
        colorIndex = static_cast<std::uint16_t>(color);
        return true;
    }
    return false;
}

bool prepareDwgCmcColor(
        const DRW_DwgCmcColorMetadata& metadata, std::uint32_t color,
        std::int32_t rgb24, const UTF8STRING& publicName,
        std::uint8_t& method, std::uint16_t& colorIndex,
        UTF8STRING& colorName, UTF8STRING& bookName,
        std::uint8_t& flags) {
    std::uint8_t canonicalMethod = 0u;
    if (!canonicalDwgCmcColor(color, rgb24, canonicalMethod, colorIndex)
        || !validR2007DwgCmcMetadata(metadata)
        || (metadata.present && metadata.method != canonicalMethod))
        return false;

    method = metadata.present ? metadata.method : canonicalMethod;
    if (metadata.present
        && publicName
            == colorBookEntryName(metadata.bookName, metadata.colorName,
                                  (metadata.flags & 0x02u) != 0u)) {
        colorName = metadata.colorName;
        bookName = metadata.bookName;
        flags = metadata.flags;
        return true;
    }

    const bool hasBookName =
        splitColorBookEntryName(publicName, bookName, colorName);
    flags = static_cast<std::uint8_t>(
        (colorName.empty() ? 0u : 1u) | (hasBookName ? 2u : 0u));
    return true;
}

bool validAmbientColorDxfProjection(
        const DRW_DwgCmcColorMetadata& metadata, std::uint32_t color,
        std::int32_t rgb24) noexcept {
    if (!metadata.present)
        return true;
    // ODA specifies a zero reserved BS index for R2004+ CMC. The tracked
    // LibreCAD AC1027 ordinary-encoding sample carries the ACI value in both
    // that field and the authoritative packed method/color word. Accept only
    // this redundant ACI form for DXF projection; DWG re-encoding remains
    // strict through validR2007DwgCmcMetadata().
    const bool compatibleIndex = metadata.rawIndex == 0u
        || (metadata.method == dwgColor::ACI
            && metadata.rawIndex == color);
    if (!validR2007DwgCmcNamesAndFlags(metadata) || !compatibleIndex)
        return false;
    switch (metadata.method) {
    case dwgColor::BYLAYER:
        return color == 256u && rgb24 == -1;
    case dwgColor::BYBLOCK:
        return color == 0u && rgb24 == -1;
    case dwgColor::RGB:
        return color == 256u && rgb24 >= 0 && rgb24 <= 0x00FFFFFF;
    case dwgColor::ACIS:
        return color >= 1u && color <= 255u && rgb24 == -1;
    case dwgColor::FOREGROUND:
        return color == 7u && rgb24 == -1;
    default:
        return false;
    }
}

bool isDefaultAmbientColorProjection(
        const DRW_DwgCmcColorMetadata& metadata, std::uint32_t color,
        std::int32_t rgb24, const UTF8STRING& publicName) noexcept {
    if (color != 250u || rgb24 != -1 || !publicName.empty())
        return false;
    if (!metadata.present)
        return true;
    return validAmbientColorDxfProjection(metadata, color, rgb24)
        && metadata.method == dwgColor::ACI && metadata.flags == 0u
        && metadata.colorName.empty() && metadata.bookName.empty();
}

bool hasLegacyPlotViewName(DRW::Version version) {
    return version >= DRW::AC1012 && version <= DRW::AC1015;
}

// ODA §20.4.78 selects the DWG CIVIL tail by target file release. R21 is
// AC1021; AC1024 is the explicit AutoCAD 2010 exception. AC1027/R27 is beyond
// the cutoff and does not carry this tail.
bool hasGeoDataCivilTail(DRW::Version version) noexcept {
    return version == DRW::AC1021 || version == DRW::AC1024;
}

bool validUnsignedBitShort(int value) {
    return value >= 0
        && value <= std::numeric_limits<std::uint16_t>::max();
}

bool validDictionaryHardOwner(int value) {
    return value == 0 || value == 1;
}

bool dwgHandleRoleMatches(const dwgHandle& handle, std::uint8_t role,
                          bool offsetResolvedField) noexcept {
    // H references to object zero are null values and have no payload bytes.
    // Reject encoded zero values with a non-empty counter before accepting
    // either a typed role or one of the canonical offset-resolved soft forms.
    if (handle.ref == 0u && (handle.size != 0u || handle.ref64 != 0u))
        return false;
    const std::uint8_t code = handle.rawCode;
    return code == role
        || (offsetResolvedField && role == DRW::DwgSoftPointer
            && (code == 0x06u || code == 0x08u || code == 0x0Au
                || code == 0x0Cu));
}

bool dwgHandleHasRole(const dwgHandle& handle, std::uint8_t role,
                      bool offsetResolvedField) noexcept {
    return dwgHandleRoleMatches(handle, role, offsetResolvedField)
        || (handle.ref == 0u && handle.size == 0u && handle.ref64 == 0u
            && handle.rawCode == 0u);
}

bool isLegacyInlineObjectDataVersion(DRW::Version version) noexcept {
    return version == DRW::AC1012 || version == DRW::AC1014;
}

DictionaryWireLayout dictionaryWireLayout(DRW::Version version,
                                          bool withDefaultHandle) noexcept {
    return {version > DRW::AC1014 || withDefaultHandle,
            version >= DRW::AC1014 || withDefaultHandle,
            isLegacyInlineObjectDataVersion(version)};
}

// R13+ stores the end of the data stream as an absolute bit offset in the
// object preamble. A zero value is retained for older/synthetic carriers that
// do not provide a usable boundary.
bool objectBodyFitsSize(std::uint64_t bodyBitOffset,
                        std::uint32_t objectSize) {
    return objectSize == 0 || bodyBitOffset <= objectSize;
}

// Resolve the body/string split of an R2007+ object body.
//
// From R2007 a DWG object stores its strings in a separate stream whose bounds
// are declared at the end of the object.  Every typed parser needs the same
// three things from that: where the body data ends, where the string data
// ends, and a check that the declared bounds are consistent with the object
// size and with the buffer's current position.  Before R2007, and for a
// zero-sized object, both ends are simply the object size.
//
// Returns false when the declared bounds are inconsistent; callers turn that
// into their own fail() so the parser's error reporting is unchanged.
bool resolveR2007StreamBounds(DRW::Version version, dwgBuffer& stringBuffer,
                              std::uint32_t objSize, std::uint32_t& bodyEnd,
                              std::uint32_t& stringEnd) {
    bodyEnd = objSize;
    stringEnd = objSize;
    if (version <= DRW::AC1018 || objSize == 0)
        return true;

    std::uint64_t stringStartBit = 0;
    std::uint64_t stringEndBit = 0;
    if (!stringBuffer.getR2007StringStreamBounds(objSize, stringStartBit,
                                                 stringEndBit)
        || stringStartBit > objSize
        || stringEndBit > objSize
        || stringEndBit < stringStartBit
        || stringStartBit > std::numeric_limits<std::uint32_t>::max()
        || stringEndBit > std::numeric_limits<std::uint32_t>::max()
        || currentObjectDwgBit(&stringBuffer) != stringStartBit)
        return false;

    bodyEnd = static_cast<std::uint32_t>(stringStartBit);
    stringEnd = static_cast<std::uint32_t>(stringEndBit);
    return true;
}

bool objectBodyIsEmpty(const dwgBuffer *buf, DRW::Version version,
                       std::uint32_t bodyEnd) {
    return buf != nullptr && buf->isGood() && version >= DRW::AC1012
        && version < DRW::AC1015 && bodyEnd != 0
        && currentObjectDwgBit(buf) == bodyEnd;
}

// ODA handle reference codes (dwg_spec.txt §2.13). Emits a null handle
// (code 0) when ref==0, which is the canonical NULL encoding.
dwgHandle makeRefW(std::uint32_t ref, std::uint8_t code) {
    dwgHandle h;
    h.code = ref ? code : 0;
    h.ref = ref;
    h.ref64 = ref;
    h.size = 0;
    for (std::uint32_t t = ref; t; t >>= 8) ++h.size;
    return h;
}

// Common object handle prefix per common_object_handle_data.spec.
void putCommonObjectHandlePrefix(dwgBufferW* hb, std::uint32_t ownerRef,
                                 std::int32_t numReactors, std::uint8_t xDictFlag,
                                 const std::vector<std::uint32_t>* reactors,
                                 std::uint32_t xDictRef,
                                 std::uint8_t ownerRole,
                                 bool typedNullOwner,
                                 bool typedNullXdict) {
    dwgHandle owner = makeRefW(ownerRef, ownerRole);
    if (typedNullOwner && ownerRef == 0)
        owner.code = ownerRole;
    hb->putHandle(owner);
    for (std::int32_t i = 0; i < numReactors; ++i) {
        const std::uint32_t ref = reactors != nullptr
            && static_cast<std::size_t>(i) < reactors->size()
            ? (*reactors)[static_cast<std::size_t>(i)] : 0;
        hb->putHandle(makeRefW(ref, DRW::DwgSoftPointer));
    }
    if (xDictFlag != 1) {
        dwgHandle xdict = makeRefW(xDictRef, DRW::DwgHardOwnership);
        if (typedNullXdict && xDictRef == 0)
            xdict.code = DRW::DwgHardOwnership;
        hb->putHandle(xdict);
    }
}

dwgHandle writeHandleWithCode(const dwgHandle& handle, std::uint8_t code) {
    return makeRefW(handle.ref, code);
}

void seekObjectHandleStream(DRW::Version version, dwgBuffer *buf,
                            std::uint32_t objSize,
                            bool includeLegacyObjectSize) {
    // R13+ stores the handle stream after the data stream and exposes that
    // boundary in the object-size field. Keep the explicit opt-in for older
    // synthetic layouts that provide the field without a versioned boundary.
    // A zero size is retained for raw carriers that predate back-patching;
    // their handles remain inline at the current cursor.
    if ((version >= DRW::AC1012 || includeLegacyObjectSize) && objSize != 0) {
        if (!buf->setPosition(objSize >> 3)) {
            buf->invalidate();
            return;
        }
        buf->setBitPos(objSize & 7);
    }
}

static std::uint64_t objectHandleEndBit(const dwgBuffer& buffer) {
    if (buffer.size() > std::numeric_limits<std::uint64_t>::max() / 8u)
        return std::numeric_limits<std::uint64_t>::max();
    return static_cast<std::uint64_t>(buffer.size()) * 8u;
}

bool objectHandleStreamEndBit(const dwgBuffer& buffer, DRW::Version version,
                              std::uint32_t objectSize,
                              std::uint32_t handleBits,
                              std::uint64_t& endBit) {
    if (version > DRW::AC1021 && objectSize != 0) {
        std::uint64_t totalBits = 0;
        return dwgSafety::add(objectSize, handleBits, endBit)
            && dwgSafety::multiply(buffer.size(), 8, totalBits)
            && endBit <= totalBits;
    }
    endBit = objectHandleEndBit(buffer);
    return true;
}

bool objectCurrentBit(const dwgBuffer& buffer, std::uint64_t& value) {
    std::uint64_t byteBits = 0;
    return dwgSafety::multiply(buffer.getPosition(), 8, byteBits)
        && dwgSafety::add(byteBits, buffer.getBitPos(), value);
}

bool readBoundedObjectHandle(dwgBuffer& buffer, std::uint32_t baseHandle,
                             bool offset, dwgHandle& value,
                             std::uint64_t endBit) {
    if (endBit == std::numeric_limits<std::uint64_t>::max())
        endBit = objectHandleEndBit(buffer);
    std::uint64_t currentBit = 0;
    if (!buffer.isGood() || buffer.getPosition() > buffer.size()
        || !objectCurrentBit(buffer, currentBit) || currentBit > endBit)
        return false;

    dwgBuffer probe = buffer.forkIndependent();
    dwgHandle parsed;
    if (!readDwgHandleChecked(probe, baseHandle, offset, parsed))
        return false;
    if (!objectCurrentBit(probe, currentBit)
        || !probe.isGood() || currentBit > endBit)
        return false;
    buffer = probe;
    value = parsed;
    return true;
}

bool readBoundedObjectId(dwgBuffer& buffer, std::uint64_t endBit,
                         std::uint32_t baseHandle, dwgHandle& raw,
                         dwgHandle& resolved) {
    return dwgSafety::readBoundedHandlePair(
        buffer, baseHandle, raw, resolved, [endBit](const dwgBuffer& probe) {
            std::uint64_t currentBit = 0;
            return objectCurrentBit(probe, currentBit) && currentBit <= endBit;
        });
}

bool readBoundedObjectHandleList(
    dwgBuffer& buffer, std::uint32_t baseHandle, std::int32_t count,
    bool offset, std::vector<std::uint32_t>* values,
    std::uint64_t endBit) {
    if (!buffer.isGood() || !dwgSafety::validReactorCount(count)) {
        buffer.invalidate();
        return false;
    }
    if (values != nullptr) {
        values->clear();
        if (!DRW::reserve(*values, count))
            return false;
    }
    for (std::int32_t i = 0; i < count; ++i) {
        dwgHandle parsed;
        if (!readBoundedObjectHandle(buffer, baseHandle, offset, parsed,
                                     endBit))
            return false;
        if (values != nullptr)
            values->push_back(parsed.ref);
    }
    return true;
}

// Common object handle data differs from table-entry handles: only the owner
// is offset-resolved; reactor and xdictionary handles are absolute stream
// references (dwgTs readObjectHandleDataFromCurrent).
bool readObjectCommonHandles(dwgBuffer *buf, DRW::Version version,
                             std::uint32_t baseHandle,
                             std::int32_t numReactors, std::uint8_t xDictFlag,
                             std::uint32_t *parentHandle,
                             std::vector<std::uint32_t> *reactorHandles,
                             std::uint32_t *xDictHandle,
                             std::uint64_t handleEndBit,
                             bool validateLegacyDictionaryGroupRoles,
                             bool imageDefParentHardOwner,
                             bool allowDimstyleNullSoftPointerXdict,
                             bool requireRepresentableHandles) {
    if (buf == nullptr || !buf->isGood()
        || !dwgSafety::validReactorCount(numReactors)) {
        if (buf != nullptr)
            buf->invalidate();
        return false;
    }

    // Keep the whole common tail transactional. Individual handle reads are
    // already bounded, but a truncated reactor list must not publish a
    // prefix to a caller that reuses its output fields.
    dwgBuffer probe = buf->forkIndependent();
    std::vector<std::uint32_t> parsedReactors;
    if (!DRW::reserve(parsedReactors, numReactors))
        return false;

    dwgHandle parentH;
#if defined(DRW_DWG_MLINESTYLE_SPAN_TRACE) || defined(DRW_DWG_MLINESTYLE_AC1027_SPAN_TRACE)
    const std::uint64_t parentStartBit = currentObjectDwgBit(&probe);
#endif
    if (!readBoundedObjectHandle(probe, baseHandle, true, parentH,
                                 handleEndBit))
        return false;
    if (requireRepresentableHandles
        && parentH.ref64 > std::numeric_limits<std::uint32_t>::max())
        return false;
#if defined(DRW_DWG_MLINESTYLE_SPAN_TRACE) || defined(DRW_DWG_MLINESTYLE_AC1027_SPAN_TRACE)
    DRW_MLINESTYLE_TRACE_SPAN(baseHandle, version, "handle", "ownerhandle",
                              parentStartBit, currentObjectDwgBit(&probe),
                              parentH.rawCode, parentH.ref);
#endif
    // ODA v5.4.1 §20.1 uses a soft-pointer parent, soft-pointer reactors,
    // and a hard-owner xdictionary. §2.13 permits relative encodings for
    // soft-pointer fields when the field is offset-resolved.
    const bool validateRoles = version >= DRW::AC1018
        || validateLegacyDictionaryGroupRoles;
    // ODA §20.1 gives the shared object parent a soft-pointer role, but its
    // IMAGEDEF override in §20.4.81 specifies a hard owner. Some AutoCAD
    // SAVEAS sources use an offset soft-pointer code for this field; the raster
    // wire observer retains that conflicting profile and strict DXF output
    // remains gated. Accept the normative hard-owner encoding so local writer
    // output can be read back without widening that external source profile.
    const bool imageDefHardOwner = imageDefParentHardOwner
        && parentH.rawCode == DRW::DwgHardOwnership;
    if (validateRoles && !imageDefHardOwner
        && !dwgHandleHasRole(parentH, DRW::DwgSoftPointer, true)) {
        DRW_DBG("Common object parent role mismatch: raw code ");
        DRW_DBG(static_cast<unsigned int>(parentH.rawCode));
        DRW_DBG(" ref "); DRW_DBG(parentH.ref); DRW_DBG("\n");
        return false;
    }
    for (std::int32_t i = 0; i < numReactors; ++i) {
        dwgHandle reactor;
#if defined(DRW_DWG_MLINESTYLE_SPAN_TRACE) || defined(DRW_DWG_MLINESTYLE_AC1027_SPAN_TRACE)
        const std::uint64_t reactorStartBit = currentObjectDwgBit(&probe);
#endif
        if (!readBoundedObjectHandle(probe, baseHandle, false, reactor,
                                     handleEndBit))
            return false;
        if (requireRepresentableHandles
            && reactor.ref64 > std::numeric_limits<std::uint32_t>::max())
            return false;
#if defined(DRW_DWG_MLINESTYLE_SPAN_TRACE) || defined(DRW_DWG_MLINESTYLE_AC1027_SPAN_TRACE)
        const std::string reactorField =
            "reactors[" + std::to_string(i) + "]";
        DRW_MLINESTYLE_TRACE_SPAN(baseHandle, version, "handle",
                                  reactorField.c_str(), reactorStartBit,
                                  currentObjectDwgBit(&probe), reactor.rawCode,
                                  reactor.ref);
#endif
        if (validateRoles
            && !dwgHandleHasRole(reactor, DRW::DwgSoftPointer, false)) {
            DRW_DBG("Common object reactor role mismatch: raw code ");
            DRW_DBG(static_cast<unsigned int>(reactor.rawCode));
            DRW_DBG(" ref "); DRW_DBG(reactor.ref); DRW_DBG("\n");
            return false;
        }
        parsedReactors.push_back(reactor.ref);
    }
    std::uint32_t parsedXDictHandle = 0;
    if (xDictFlag != 1) {
        dwgHandle xDict;
#if defined(DRW_DWG_MLINESTYLE_SPAN_TRACE) || defined(DRW_DWG_MLINESTYLE_AC1027_SPAN_TRACE)
        const std::uint64_t xdictStartBit = currentObjectDwgBit(&probe);
#endif
        if (!readBoundedObjectHandle(probe, baseHandle, false, xDict,
                                     handleEndBit))
            return false;
        if (requireRepresentableHandles
            && xDict.ref64 > std::numeric_limits<std::uint32_t>::max())
            return false;
#if defined(DRW_DWG_MLINESTYLE_SPAN_TRACE) || defined(DRW_DWG_MLINESTYLE_AC1027_SPAN_TRACE)
        DRW_MLINESTYLE_TRACE_SPAN(baseHandle, version, "handle",
                                  "xdictionary", xdictStartBit,
                                  currentObjectDwgBit(&probe), xDict.rawCode,
                                  xDict.ref);
#endif
        // LibreCAD's bundled DWG writer emits a zero-length soft-pointer
        // null for DIMSTYLE here. ODA §20.4.68 assigns this field the hard-
        // owner role; accept only that witnessed null spelling, never a
        // non-null soft pointer or this spelling on another object type.
        const bool dimstyleNullSoftPointer = allowDimstyleNullSoftPointerXdict
            && xDict.rawCode == DRW::DwgSoftPointer && xDict.size == 0u
            && xDict.ref == 0u && xDict.ref64 == 0u;
        if (validateRoles && !dimstyleNullSoftPointer
            && !dwgHandleHasRole(xDict, DRW::DwgHardOwnership, false)) {
            DRW_DBG("Common object xdictionary role mismatch: raw code ");
            DRW_DBG(static_cast<unsigned int>(xDict.rawCode));
            DRW_DBG(" ref "); DRW_DBG(xDict.ref); DRW_DBG("\n");
            return false;
        }
        parsedXDictHandle = xDict.ref;
    }

    *buf = probe;
    if (parentHandle != nullptr)
        *parentHandle = parentH.ref;
    if (reactorHandles != nullptr)
        *reactorHandles = std::move(parsedReactors);
    if (xDictHandle != nullptr)
        *xDictHandle = parsedXDictHandle;
    return true;
}

bool readEmptyTableEntryHandleTail(
    DRW::Version version, dwgBuffer *source, std::uint32_t objectSize,
    std::uint32_t handleStreamBitSize, std::uint32_t baseHandle,
    std::int32_t numReactors, std::uint8_t xDictFlag,
    std::uint32_t& parentHandle, std::vector<std::uint32_t>& reactorHandles,
    std::uint32_t& xDictHandle, dwgHandle *xrefBlockHandle) {
    if (source == nullptr || !source->isGood())
        return false;

    dwgBuffer handleBuffer = *source;
    std::uint64_t handleEndBit = 0;
    if (!objectHandleStreamEndBit(handleBuffer, version, objectSize,
                                  handleStreamBitSize, handleEndBit))
        return false;
    seekObjectHandleStream(version, &handleBuffer, objectSize);
    if (!handleBuffer.isGood()
        || !readObjectCommonHandles(&handleBuffer, version, baseHandle, numReactors,
                                    xDictFlag, &parentHandle, &reactorHandles,
                                    &xDictHandle, handleEndBit))
        return false;

    dwgHandle ignoredXref;
    if (!readBoundedObjectHandle(handleBuffer, baseHandle, false,
                                 ignoredXref, handleEndBit)
        || !handleBuffer.isGood())
        return false;
    if (xrefBlockHandle != nullptr)
        *xrefBlockHandle = ignoredXref;
    return true;
}

std::uint64_t currentObjectDwgBit(const dwgBuffer *buf) {
    return buf->getPosition() * 8 + buf->getBitPos();
}

// R2004 object records keep their common owner/reactor/xdictionary handles
// after the object body. The object-size field delimits the body, so a typed
// parser can qualify that tail only when it consumed the complete frame,
// leaving fewer than eight bits of byte-alignment padding.
bool hasOnlyByteAlignmentRemaining(const dwgBuffer *buf) {
    if (buf == nullptr || !buf->isGood()
        || buf->size() > std::numeric_limits<std::uint64_t>::max() / 8u)
        return false;
    const std::uint64_t totalBits =
        static_cast<std::uint64_t>(buf->size()) * 8u;
    const std::uint64_t currentBit = currentObjectDwgBit(buf);
    return currentBit <= totalBits && totalBits - currentBit < 8u;
}

// The object-size field includes the R2007+ string stream when present. Exact
// body readers must stop before that detached stream; objects without a string
// stream end at objSize because seekR2007StringStream() returns the object end
// for a clear presence bit.
bool objectBodyDataEnd(DRW::Version version, const dwgBuffer *stringBuf,
                       std::uint32_t objSize, std::uint32_t& bodyEnd) {
    if (version <= DRW::AC1018 || objSize == 0) {
        bodyEnd = objSize;
        return true;
    }
    if (stringBuf == nullptr)
        return false;
    const std::uint64_t stringStart = currentObjectDwgBit(stringBuf);
    if (stringStart < objSize) {
        if (stringStart > std::numeric_limits<std::uint32_t>::max())
            return false;
        bodyEnd = static_cast<std::uint32_t>(stringStart);
        return true;
    }
    if (stringStart != objSize)
        return false;
    bodyEnd = objSize;
    return true;
}

// AC1024+ writers emit the seven alignment bits, a zero string-size word,
// and a zero presence bit even when no detached strings exist. AC1021 omits
// that absent-string footer, so its object body legitimately ends at objSize.
bool vxObjectBodyDataEnd(DRW::Version version, const dwgBuffer *stringBuf,
                         std::uint32_t objSize, std::uint32_t& bodyEnd) {
    if (!objectBodyDataEnd(version, stringBuf, objSize, bodyEnd))
        return false;
    if (version < DRW::AC1024 || bodyEnd != objSize)
        return true;
    if (stringBuf == nullptr || objSize < kR2007AbsentStringFooterBits)
        return false;

    dwgBuffer footer = stringBuf->forkIndependent();
    const std::uint64_t footerStart =
        static_cast<std::uint64_t>(objSize) - kR2007AbsentStringFooterBits;
    if (!footer.setPosition(footerStart >> 3))
        return false;
    footer.setBitPos(static_cast<std::uint8_t>(footerStart & 7u));
    if (!footer.isGood())
        return false;
    for (int i = 0; i < 7; ++i) {
        if (footer.getBit() != 0)
            return false;
    }
    if (footer.getRawShort16() != 0 || footer.getBit() != 0
        || !footer.isGood())
        return false;
    bodyEnd = static_cast<std::uint32_t>(footerStart);
    return true;
}

bool hasOpaqueVxBodyTail(std::uint64_t startBit, std::uint32_t endBit) {
    if (startBit >= endBit)
        return false;
    const std::uint64_t alignmentBits = (8u - (startBit & 7u)) & 7u;
    return static_cast<std::uint64_t>(endBit) - startBit > alignmentBits;
}

bool dictionaryBitRangeAvailable(const dwgBuffer *buf, DRW::Version version,
                                 std::uint32_t objSize,
                                 std::uint64_t bitCount) {
    if (buf == nullptr || !buf->isGood())
        return false;

    constexpr std::uint64_t maxValue = std::numeric_limits<std::uint64_t>::max();
    const std::uint64_t bytePosition = buf->getPosition();
    const std::uint64_t byteCount = buf->size();
    if (bytePosition > maxValue / 8 || byteCount > maxValue / 8)
        return false;

    const std::uint64_t currentBit = bytePosition * 8 + buf->getBitPos();
    const std::uint64_t totalBits = byteCount * 8;
    if (!dwgSafety::range(currentBit, bitCount, totalBits))
        return false;

    if (version >= DRW::AC1012 && objSize != 0
        && !dwgSafety::range(currentBit, bitCount, objSize))
        return false;
    return true;
}

// Read one compressed DWG BL without allowing its width-selected payload to
// cross an object-data boundary. A zero BL needs only its two-bit selector;
// the other legal forms need an additional RC or RL payload.
bool readBitLongWithinBody(dwgBuffer *buf, DRW::Version version,
                           std::uint32_t objSize, std::int32_t& value) {
    if (!dictionaryBitRangeAvailable(buf, version, objSize, 2))
        return false;

    dwgBuffer probe = buf->forkIndependent();
    std::uint8_t code = 0;
    std::uint64_t payloadBits = 0;
    // ODA v5.4.1 section 2.3 reserves selector 11 for BITLONG. Unlike
    // BITSHORT, it does not encode 256 and must not be accepted as zero.
    if (!dwgSafety::probeBitLongSelector(probe, code, payloadBits)
        || code == 3u)
        return false;

    if (!dictionaryBitRangeAvailable(&probe, version, objSize, payloadBits))
        return false;

    if (code == 0)
        value = static_cast<std::int32_t>(probe.getRawLong32());
    else if (code == 1)
        value = static_cast<std::int32_t>(probe.getRawChar8());
    else
        value = 0;

    if (!probe.isGood())
        return false;
    *buf = probe;
    return true;
}

static bool readBitShortWithinBodyImpl(dwgBuffer *buf, DRW::Version version,
                                std::uint32_t objSize, std::int32_t& value,
                                bool signedValue) {
    if (!dictionaryBitRangeAvailable(buf, version, objSize, 2))
        return false;

    dwgBuffer probe = buf->forkIndependent();
    const std::uint8_t code = probe.get2Bits();
    if (!probe.isGood())
        return false;

    const std::uint64_t payloadBits = code == 0 ? 16u : code == 1 ? 8u : 0u;
    if (!dictionaryBitRangeAvailable(&probe, version, objSize, payloadBits))
        return false;

    if (code == 0) {
        const auto raw = probe.getRawShort16();
        value = signedValue ? static_cast<std::int16_t>(raw)
                            : static_cast<std::int32_t>(raw);
    } else if (code == 1) {
        // BITSHORT's byte form is unsigned even for signed destinations.
        value = static_cast<std::int32_t>(probe.getRawChar8());
    }
    else if (code == 2)
        value = 0;
    else
        value = 256;

    if (!probe.isGood())
        return false;
    *buf = probe;
    return true;
}

bool readBitShortWithinBody(dwgBuffer *buf, DRW::Version version,
                            std::uint32_t objSize, std::int32_t& value) {
    return readBitShortWithinBodyImpl(buf, version, objSize, value, false);
}

bool readSBitShortWithinBody(dwgBuffer *buf, DRW::Version version,
                             std::uint32_t objSize, std::int32_t& value) {
    return readBitShortWithinBodyImpl(buf, version, objSize, value, true);
}

bool readBitWithinBody(dwgBuffer *buf, DRW::Version version,
                       std::uint32_t objSize, bool& value) {
    if (!dictionaryBitRangeAvailable(buf, version, objSize, 1))
        return false;
    dwgBuffer probe = buf->forkIndependent();
    const bool parsedValue = probe.getBit() != 0;
    if (!probe.isGood())
        return false;
    value = parsedValue;
    *buf = probe;
    return true;
}

bool readRawCharWithinBody(dwgBuffer *buf, DRW::Version version,
                           std::uint32_t objSize, std::uint8_t& value) {
    if (!dictionaryBitRangeAvailable(buf, version, objSize, 8))
        return false;
    dwgBuffer probe = buf->forkIndependent();
    const std::uint8_t parsedValue = probe.getRawChar8();
    if (!probe.isGood())
        return false;
    value = parsedValue;
    *buf = probe;
    return true;
}

bool readRawLong32WithinBody(dwgBuffer *buf, DRW::Version version,
                             std::uint32_t objSize, std::uint32_t& value) {
    if (!dictionaryBitRangeAvailable(buf, version, objSize, 32))
        return false;
    dwgBuffer probe = buf->forkIndependent();
    const std::uint32_t parsedValue = probe.getRawLong32();
    if (!probe.isGood())
        return false;
    value = parsedValue;
    *buf = probe;
    return true;
}

bool readBitDoubleWithinBody(dwgBuffer *buf, DRW::Version version,
                             std::uint32_t objSize, double& value) {
    if (!dictionaryBitRangeAvailable(buf, version, objSize, 2))
        return false;

    dwgBuffer rangeProbe = buf->forkIndependent();
    const std::uint8_t code = rangeProbe.get2Bits();
    const std::uint64_t payloadBits = code == 0 ? 64u : 0u;
    if (!rangeProbe.isGood()
        || !dictionaryBitRangeAvailable(&rangeProbe, version, objSize,
                                        payloadBits))
        return false;

    dwgBuffer probe = buf->forkIndependent();
    const double parsedValue = probe.getBitDouble();
    if (!probe.isGood() || !std::isfinite(parsedValue))
        return false;
    value = parsedValue;
    *buf = probe;
    return true;
}

bool read3BitDoubleWithinBody(dwgBuffer *buf, DRW::Version version,
                              std::uint32_t objSize, DRW_Coord& value) {
    if (!dictionaryBitRangeAvailable(buf, version, objSize, 2))
        return false;

    dwgBuffer probe = buf->forkIndependent();
    const DRW_Coord parsedValue = probe.get3BitDouble();
    if (!probe.isGood()
        || !std::isfinite(parsedValue.x)
        || !std::isfinite(parsedValue.y)
        || !std::isfinite(parsedValue.z)
        || !objectBodyFitsSize(currentObjectDwgBit(&probe), objSize))
        return false;
    value = parsedValue;
    *buf = probe;
    return true;
}

bool readRawDoubleWithinBody(dwgBuffer *buf, DRW::Version version,
                             std::uint32_t objSize, double& value) {
    if (!dictionaryBitRangeAvailable(buf, version, objSize, 64))
        return false;

    dwgBuffer probe = buf->forkIndependent();
    const double parsedValue = probe.getRawDouble();
    if (!probe.isGood()
        || !std::isfinite(parsedValue)
        || !objectBodyFitsSize(currentObjectDwgBit(&probe), objSize))
        return false;
    value = parsedValue;
    *buf = probe;
    return true;
}

bool readRawLong64WithinBody(dwgBuffer *buf, DRW::Version version,
                             std::uint32_t objSize, std::uint64_t& value) {
    if (!dictionaryBitRangeAvailable(buf, version, objSize, 64))
        return false;

    dwgBuffer probe = buf->forkIndependent();
    const std::uint64_t parsedValue = probe.getRawLong64();
    if (!probe.isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(&probe), objSize))
        return false;
    value = parsedValue;
    *buf = probe;
    return true;
}

bool read2RawDoubleWithinBody(dwgBuffer *buf, DRW::Version version,
                              std::uint32_t objSize, DRW_Coord& value) {
    if (!dictionaryBitRangeAvailable(buf, version, objSize, 128))
        return false;

    dwgBuffer probe = buf->forkIndependent();
    const DRW_Coord parsedValue = probe.get2RawDouble();
    if (!probe.isGood()
        || !std::isfinite(parsedValue.x)
        || !std::isfinite(parsedValue.y)
        || !std::isfinite(parsedValue.z)
        || !objectBodyFitsSize(currentObjectDwgBit(&probe), objSize))
        return false;
    value = parsedValue;
    *buf = probe;
    return true;
}

bool readRawBytesWithinBody(dwgBuffer *buf, DRW::Version version,
                            std::uint32_t objSize, std::uint8_t *value,
                            std::uint64_t byteCount) {
    if (buf == nullptr || (value == nullptr && byteCount != 0)
        || byteCount > std::numeric_limits<std::uint64_t>::max() / 8u
        || byteCount > std::numeric_limits<std::size_t>::max()
        || byteCount > static_cast<std::uint64_t>(std::numeric_limits<int>::max())
        || !dictionaryBitRangeAvailable(buf, version, objSize,
                                        byteCount * 8u))
        return false;

    std::vector<std::uint8_t> parsedBytes;
    if (!DRW::resize(parsedBytes, static_cast<int>(byteCount)))
        return false;
    dwgBuffer probe = buf->forkIndependent();
    if ((byteCount != 0
         && !probe.getBytes(parsedBytes.data(), byteCount))
        || !probe.isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(&probe), objSize))
        return false;
    std::copy(parsedBytes.begin(), parsedBytes.end(), value);
    *buf = probe;
    return true;
}

bool readCmColorWithinBounds(dwgBuffer *buf, dwgBuffer *stringBuf,
                             DRW::Version version,
                             std::uint32_t bodySize,
                             std::uint32_t stringSize,
                             std::uint32_t& value,
                             std::int32_t *rgb24,
                             UTF8STRING *outName,
                             UTF8STRING *outBookName,
                             bool *hasRgbColor,
                             std::uint8_t *outMethod,
                             std::uint8_t *outFlags,
                             std::uint16_t *outIndex,
                             std::uint32_t *outPackedDwgColor) {
    if (buf == nullptr || stringBuf == nullptr
        || !dictionaryBitRangeAvailable(buf, version, bodySize, 2)
        || !buf->isGood() || !stringBuf->isGood())
        return false;

    const bool sharedBuffer = stringBuf == buf;
    dwgBuffer bodyProbe = buf->forkIndependent();
    dwgBuffer stringProbe = stringBuf->forkIndependent();
    std::uint32_t packedDwgColor = 0u;
    if (outPackedDwgColor != nullptr && version >= DRW::AC1018) {
        dwgBuffer packedProbe = buf->forkIndependent();
        (void)packedProbe.getBitShort(); // ODA §2.11: reserved index, zero.
        packedDwgColor = static_cast<std::uint32_t>(
            packedProbe.getBitLong());
        if (!packedProbe.isGood())
            return false;
    }
    dwgBuffer *colorStringProbe = sharedBuffer ? &bodyProbe : &stringProbe;
    std::int32_t parsedRgb = -1;
    bool parsedHasRgbColor = false;
    std::uint8_t parsedMethod = 0;
    std::uint8_t parsedFlags = 0;
    std::uint16_t parsedIndex = 0;
    UTF8STRING parsedName;
    UTF8STRING parsedBookName;
    const std::uint32_t parsedValue = bodyProbe.getCmColor(
        version, &parsedRgb, colorStringProbe, &parsedName, &parsedBookName,
        &parsedHasRgbColor, &parsedMethod, &parsedFlags, &parsedIndex);
    const bool stringsWithinBounds = sharedBuffer
        ? objectBodyFitsSize(currentObjectDwgBit(&bodyProbe), stringSize)
        : objectBodyFitsSize(currentObjectDwgBit(&stringProbe), stringSize);
    if (!bodyProbe.isGood() || !colorStringProbe->isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(&bodyProbe), bodySize)
        || !stringsWithinBounds)
        return false;
    value = parsedValue;
    if (rgb24 != nullptr && parsedHasRgbColor)
        *rgb24 = parsedRgb;
    if (outName != nullptr)
        *outName = std::move(parsedName);
    if (outBookName != nullptr)
        *outBookName = std::move(parsedBookName);
    if (hasRgbColor != nullptr)
        *hasRgbColor = parsedHasRgbColor;
    if (outMethod != nullptr)
        *outMethod = parsedMethod;
    if (outFlags != nullptr)
        *outFlags = parsedFlags;
    if (outIndex != nullptr)
        *outIndex = parsedIndex;
    if (outPackedDwgColor != nullptr && version >= DRW::AC1018)
        *outPackedDwgColor = packedDwgColor;
    *buf = bodyProbe;
    if (!sharedBuffer)
        *stringBuf = stringProbe;
    return true;
}

bool readHandleWithinBody(dwgBuffer *buf, DRW::Version version,
                          std::uint32_t objSize, std::uint32_t baseHandle,
                          bool offset, dwgHandle& value) {
    if (!dictionaryBitRangeAvailable(buf, version, objSize, 8))
        return false;

    dwgBuffer probe = buf->forkIndependent();
    dwgHandle parsedValue;
    if (!readBoundedObjectHandle(probe, baseHandle, offset, parsedValue)
        || !objectBodyFitsSize(currentObjectDwgBit(&probe), objSize))
        return false;
    value = parsedValue;
    *buf = probe;
    return true;
}

bool readTableEntryXrefFlagsWithinBody(dwgBuffer *buf, DRW::Version version,
                                       std::uint32_t objSize, int& flags) {
    flags = 0;
    if (version > DRW::AC1018) {
        std::int32_t resolved = 0;
        if (!readBitShortWithinBody(buf, version, objSize, resolved))
            return false;
        flags = 0x40 | ((resolved & 0x100) != 0 ? 0x10 : 0);
        return true;
    }

    bool referenced = false;
    bool dependent = false;
    std::int32_t xrefIndex = 0;
    if (!readBitWithinBody(buf, version, objSize, referenced)
        || !readBitShortWithinBody(buf, version, objSize, xrefIndex)
        || !readBitWithinBody(buf, version, objSize, dependent))
        return false;
    flags = (referenced ? 0x40 : 0) | (dependent ? 0x10 : 0);
    return true;
}

bool countFitsObjectBody(const dwgBuffer *buf, DRW::Version version,
                         std::uint32_t objSize, std::int32_t count,
                         std::uint32_t minimumBitsPerItem) {
    if (buf == nullptr || count < 0 || count > kMaxAssocItems
        || minimumBitsPerItem == 0)
        return false;
    std::uint64_t requiredBits = 0;
    if (!dwgSafety::multiply(static_cast<std::uint64_t>(count),
                             static_cast<std::uint64_t>(minimumBitsPerItem),
                             requiredBits)
        || requiredBits > remainingDwgBits(buf))
        return false;
    if (version < DRW::AC1012 || objSize == 0)
        return true;
    if (!dictionaryBitRangeAvailable(buf, version, objSize, 0))
        return false;
    const std::uint64_t current = currentObjectDwgBit(buf);
    return static_cast<std::uint64_t>(count)
        <= (objSize - current) / minimumBitsPerItem;
}

static bool canReadDictionaryText(DRW::Version version, dwgBuffer *buf,
                           std::uint32_t objSize) {
    if (buf == nullptr || !buf->isGood())
        return false;
    if (version > DRW::AC1018) {
        if (objSize < kR2007StringFooterBits
            || objSize > buf->size() * 8u)
            return false;

        // R2007+ puts the string-stream footer after the UTF-16 payload and
        // its seven alignment bits. The extended form adds one high RS word.
        dwgBuffer footer = buf->forkIndependent();
        const auto seekBits = [&footer](std::uint64_t bitOffset) {
            return footer.setPosition(bitOffset >> 3)
                && (footer.setBitPos(static_cast<std::uint8_t>(bitOffset & 7)),
                    footer.isGood());
        };
        const bool flagSeek = seekBits(objSize - 1u);
        const int hasStrings = flagSeek ? footer.getBit() : -1;
        if (!flagSeek || hasStrings == 0)
            return false;
        if (!seekBits(objSize - 17u))
            return false;
        const std::uint16_t lowSize = footer.getRawShort16();
        if (!footer.isGood())
            return false;
        const bool extended = (lowSize & 0x8000u) != 0;
        if (extended) {
            if (objSize < kR2007ExtendedStringFooterBits
                || !seekBits(objSize - 33u))
                return false;
            (void)footer.getRawShort16();
            if (!footer.isGood())
                return false;
        }

        const std::uint64_t stringEnd = objSize
            - (extended ? kR2007ExtendedStringFooterBits
                        : kR2007StringFooterBits);
        const std::uint64_t current = currentObjectDwgBit(buf);
        if (current > stringEnd)
            return false;

        dwgBuffer probe = buf->forkIndependent();
        const std::uint16_t units = probe.getBitShort();
        if (!probe.isGood())
            return false;
        const std::uint64_t payloadBits =
            static_cast<std::uint64_t>(units) * 16u;
        const std::uint64_t payloadStart = currentObjectDwgBit(&probe);
        return payloadStart <= stringEnd
            && payloadBits <= stringEnd - payloadStart;
    }

    if (!dictionaryBitRangeAvailable(buf, version, objSize, 2))
        return false;

    const std::uint64_t savedPosition = buf->getPosition();
    const std::uint8_t savedBitPos = buf->getBitPos();
    bool valid = true;
    const std::uint8_t code = buf->get2Bits();
    const std::uint64_t lengthBits = code == 0 ? 16 : code == 1 ? 8 : 0;
    if (!dictionaryBitRangeAvailable(buf, version, objSize, lengthBits)) {
        valid = false;
    } else {
        std::uint32_t length = 0;
        if (code == 0)
            length = buf->getRawShort16();
        else if (code == 1)
            length = buf->getRawChar8();
        else if (code == 3)
            length = 256;
        valid = dictionaryBitRangeAvailable(
            buf, version, objSize, static_cast<std::uint64_t>(length) * 8);
    }

    const bool restored = buf->setPosition(savedPosition);
    buf->setBitPos(savedBitPos);
    return valid && restored && buf->isGood();
}

bool readVariableTextWithinBounds(dwgBuffer *buf, dwgBuffer *stringBuf,
                                  DRW::Version version,
                                  std::uint32_t bodySize,
                                  std::uint32_t stringSize,
                                  UTF8STRING& value) {
    if (buf == nullptr || stringBuf == nullptr || !buf->isGood()
        || !stringBuf->isGood())
        return false;
    if (!objectBodyFitsSize(currentObjectDwgBit(buf), bodySize))
        return false;
    if (version > DRW::AC1018 && currentObjectDwgBit(stringBuf) == stringSize) {
        value.clear();
        return true;
    }
    if (version > DRW::AC1018) {
        // `stringSize` is sometimes the exact end of the detached string
        // payload, rather than the enclosing object end. Validate the TU
        // length against that endpoint without interpreting it as a footer.
        std::int32_t units = 0;
        dwgBuffer lengthProbe = stringBuf->forkIndependent();
        if (!readBitShortWithinBody(&lengthProbe, version, stringSize, units)
            || units < 0
            || static_cast<std::uint64_t>(units)
                   > (std::numeric_limits<std::uint64_t>::max() / 16u)
            || !dictionaryBitRangeAvailable(
                   &lengthProbe, version, stringSize,
                   static_cast<std::uint64_t>(units) * 16u))
        {
            return false;
        }
    } else if (!canReadDictionaryText(version, stringBuf, stringSize)) {
        return false;
    }

    dwgBuffer probe = stringBuf->forkIndependent();
    const UTF8STRING parsedValue = probe.getVariableText(version, false);
    if (!probe.isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(&probe), stringSize)) {
        return false;
    }
    value = parsedValue;
    *stringBuf = probe;
    return true;
}

bool readAssocConstraintClassNameWithinBounds(
        dwgBuffer *buf, dwgBuffer *stringBuf, DRW::Version version,
        std::uint32_t bodyEnd, std::uint32_t stringEnd,
        UTF8STRING& value) {
    if (buf == nullptr || stringBuf == nullptr || version <= DRW::AC1018)
        return false;

    dwgBuffer lengthProbe = stringBuf->forkIndependent();
    std::int32_t codeUnits = 0;
    if (!readBitShortWithinBody(&lengthProbe, version, stringEnd, codeUnits)
        || codeUnits <= 0
        || codeUnits > kMaxAssocConstraintClassNameUnits)
        return false;
    std::uint64_t payloadBits = 0;
    if (!dwgSafety::multiply(static_cast<std::uint64_t>(codeUnits), 16u,
                             payloadBits)
        || !dictionaryBitRangeAvailable(&lengthProbe, version, stringEnd,
                                       payloadBits))
        return false;

    UTF8STRING parsed;
    if (!readVariableTextWithinBounds(buf, stringBuf, version, bodyEnd,
                                      stringEnd, parsed)
        || parsed.empty() || parsed.size()
            > static_cast<std::size_t>(kMaxAssocConstraintClassNameUnits) * 4u)
        return false;
    value = std::move(parsed);
    return true;
}

bool consumeZeroPaddingWithinBounds(dwgBuffer *buf, std::uint32_t endBit,
                                    std::uint8_t maxPaddingBits) {
    if (buf == nullptr || !buf->isGood())
        return false;
    const std::uint64_t currentBit = currentObjectDwgBit(buf);
    if (currentBit > endBit || endBit - currentBit > maxPaddingBits)
        return false;
    dwgBuffer probe = buf->forkIndependent();
    while (currentObjectDwgBit(&probe) < endBit) {
        if (probe.getBit() != 0 || !probe.isGood())
            return false;
    }
    *buf = probe;
    return true;
}

bool consumeObjectHandleAlignmentPaddingWithinBounds(
        dwgBuffer *buf, std::uint64_t endBit) {
    if (buf == nullptr || !buf->isGood())
        return false;
    const std::uint64_t currentBit = currentObjectDwgBit(buf);
    if (currentBit > endBit || (endBit & 7u) != 0u)
        return false;
    const std::uint64_t paddingBits = (8u - (currentBit & 7u)) & 7u;
    if (endBit - currentBit != paddingBits)
        return false;
    dwgBuffer probe = buf->forkIndependent();
    for (std::uint64_t index = 0; index < paddingBits; ++index) {
        probe.getBit();
        if (!probe.isGood())
            return false;
    }
    if (currentObjectDwgBit(&probe) != endBit)
        return false;
    *buf = probe;
    return true;
}

std::uint64_t remainingDwgBits(const dwgBuffer *buf) {
    if (buf == nullptr || !buf->isGood())
        return 0;
    const std::uint64_t totalBits = buf->size() >
            std::numeric_limits<std::uint64_t>::max() / 8u
        ? std::numeric_limits<std::uint64_t>::max()
        : buf->size() * 8u;
    const std::uint64_t bytePosition = buf->getPosition();
    if (bytePosition > std::numeric_limits<std::uint64_t>::max() / 8u)
        return 0;
    const std::uint64_t baseBits = bytePosition * 8u;
    if (baseBits > std::numeric_limits<std::uint64_t>::max()
        - buf->getBitPos())
        return 0;
    const std::uint64_t currentBits = baseBits + buf->getBitPos();
    return currentBits <= totalBits ? totalBits - currentBits : 0;
}

std::uint64_t minimumObjectRecordBudget(const dwgBuffer *buf,
                                        std::uint32_t objSize) {
    const std::uint64_t physicalRemaining = remainingDwgBits(buf);
    if (buf == nullptr || !buf->isGood())
        return 0;
    if (objSize == 0)
        return physicalRemaining / 2u;
    const std::uint64_t current = currentObjectDwgBit(buf);
    if (current > objSize)
        return 0;
    return std::min(physicalRemaining, objSize - current) / 2u;
}

std::uint64_t minimumHandleCountBudgetWithin(const dwgBuffer *buf,
                                             std::uint64_t endBit) {
    if (buf == nullptr || !buf->isGood())
        return 0;
    const std::uint64_t current = currentObjectDwgBit(buf);
    if (current > endBit)
        return 0;
    return std::min(remainingDwgBits(buf), endBit - current) / 8u;
}

bool captureRawBits(dwgBuffer *buf, std::uint64_t beginBit,
                    std::uint64_t endBit, std::vector<std::uint8_t>& bytes) {
    if (buf == nullptr || !buf->isGood() || beginBit > endBit
        || endBit - beginBit > std::numeric_limits<std::uint32_t>::max()
        || endBit > static_cast<std::uint64_t>(buf->size()) * 8u)
        return false;

    dwgBuffer probe = buf->forkIndependent();
    if (!probe.setPosition(beginBit >> 3))
        return false;
    probe.setBitPos(static_cast<std::uint8_t>(beginBit & 7u));
    if (!probe.isGood() || currentObjectDwgBit(&probe) != beginBit)
        return false;

    const std::uint64_t bitCount = endBit - beginBit;
    const std::uint64_t byteCount = (bitCount >> 3) + ((bitCount & 7u) != 0);
    if (byteCount > std::numeric_limits<std::size_t>::max()
        || byteCount > static_cast<std::uint64_t>(std::numeric_limits<int>::max())
        || !DRW::resize(bytes, static_cast<int>(byteCount)))
        return false;
    std::fill(bytes.begin(), bytes.end(), 0);
    for (std::uint64_t i = 0; i < bitCount; ++i) {
        const std::uint8_t bit = probe.getBit();
        if (!probe.isGood())
            return false;
        if (bit != 0)
            bytes[static_cast<std::size_t>(i >> 3)] =
                static_cast<std::uint8_t>(
                    bytes[static_cast<std::size_t>(i >> 3)]
                    | static_cast<std::uint8_t>(1u << (7u - (i & 7u))));
    }
    if (currentObjectDwgBit(&probe) != endBit)
        return false;
    *buf = probe;
    return true;
}

bool appendRawBits(const std::vector<std::uint8_t>& bytes,
                   std::uint32_t bitCount, dwgBufferW *buf) {
    if (buf == nullptr
        || static_cast<std::uint64_t>(bitCount)
               > static_cast<std::uint64_t>(bytes.size()) * 8u)
        return false;

    if (bitCount == 0)
        return true;
    dwgBuffer reader(const_cast<std::uint8_t*>(bytes.data()), bytes.size());
    for (std::uint32_t i = 0; i < bitCount; ++i) {
        buf->putBit(reader.getBit());
        if (!reader.isGood() || !buf->isGood())
            return false;
    }
    return true;
}

DRW_DwgSubrecordRange makeObjectSubrecordRange(const char *name, std::uint64_t startBit,
                                               std::uint64_t endBit, DRW::Version version,
                                               std::uint32_t count, bool parseComplete) {
    DRW_DwgSubrecordRange range;
    range.m_name = name;
    range.m_startBit = startBit;
    range.m_bitSize = endBit >= startBit ? endBit - startBit : 0;
    range.m_version = version;
    range.m_count = count;
    range.m_parseComplete = parseComplete;
    return range;
}

std::uint32_t readObjectHandleRef(
    dwgBuffer *hdlBuf,
    std::uint64_t endBit) {
    if (hdlBuf == nullptr || !hdlBuf->isGood())
        return 0;
    dwgBuffer probe = hdlBuf->forkIndependent();
    dwgHandle h;
    if (!readBoundedObjectHandle(probe, 0, false, h, endBit)) {
        hdlBuf->invalidate();
        return 0;
    }
    *hdlBuf = probe;
    return h.ref;
}

bool readObjectHandleRefTransactional(dwgBuffer *hdlBuf,
                                      std::uint32_t& value,
                                      std::uint64_t endBit,
                                      bool requireRepresentable) {
    if (hdlBuf == nullptr || !hdlBuf->isGood())
        return false;
    dwgBuffer probe = hdlBuf->forkIndependent();
    dwgHandle parsed;
    if (!readBoundedObjectHandle(probe, 0, false, parsed, endBit)
        || (requireRepresentable
            && parsed.ref64 > std::numeric_limits<std::uint32_t>::max()))
        return false;
    value = parsed.ref;
    *hdlBuf = probe;
    return true;
}

bool readRepresentableObjectHandleRefTransactional(
        dwgBuffer *buf, std::uint32_t& value, std::uint64_t endBit) {
    return readObjectHandleRefTransactional(buf, value, endBit, true);
}

bool hasDwgHandleReferenceRole(const dwgHandle& handle,
                              std::uint8_t expectedRole) noexcept {
    return handle.ref64 <= std::numeric_limits<std::uint32_t>::max()
        && (handle.rawCode == expectedRole
            || (handle.ref64 == 0u
                && handle.rawCode == DRW::DwgNullReference));
}

bool isValidAssocCount(std::int32_t count, std::int32_t maxCount) {
    return count >= 0 && count <= maxCount;
}

DRW_AssociativePrefixStatus makeAssocPrefixStatus(
    DRW_AssociativePrefixStatus::Kind kind, std::uint64_t startBit,
    std::uint64_t endBit, DRW_AssociativePrefixStatus::ParseStatus status,
    std::uint16_t classVersion, size_t decodedHandleCount,
    size_t decodedValueCount, std::int32_t decodedCountValue) {
    DRW_AssociativePrefixStatus prefix;
    prefix.m_kind = kind;
    prefix.m_startBit = startBit;
    prefix.m_bitSize = endBit >= startBit ? endBit - startBit : 0;
    prefix.m_status = status;
    prefix.m_classVersion = classVersion;
    prefix.m_decodedHandleCount = decodedHandleCount;
    prefix.m_decodedValueCount = decodedValueCount;
    prefix.m_decodedCountValue = decodedCountValue;
    prefix.m_sourceAssumption = "ACadSharp/libreDWG";
    return prefix;
}

DRW_AssociativePrefixStatus::ParseStatus prefixStatusFromGood(bool complete) {
    return complete ? DRW_AssociativePrefixStatus::ParseStatus::Complete :
                      DRW_AssociativePrefixStatus::ParseStatus::Partial;
}

bool skipAssocActionParamPrefix(DRW::Version version, dwgBuffer *buf,
                                dwgBuffer *sBuf, std::uint32_t bodySize,
                                std::uint32_t stringSize) {
    if (buf == nullptr || !buf->isGood() || (sBuf != nullptr && !sBuf->isGood()))
        return false;

    std::int32_t ignoredShort = 0;
    std::int32_t ignoredLong = 0;
    bool good = readBitShortWithinBody(buf, version, bodySize, ignoredShort);
    if (good && version >= DRW::AC1027) {
        good = readBitLongWithinBody(buf, version, bodySize, ignoredLong);
    }

    UTF8STRING ignoredName;
    dwgBuffer *textBuf = sBuf ? sBuf : buf;
    if (good) {
        good = readVariableTextWithinBounds(buf, textBuf, version, bodySize,
                                            stringSize, ignoredName);
    }
    return good && buf->isGood() && textBuf->isGood();
}

bool validTableStyleValueDataType(DRW::Version version,
                                  std::int32_t value) noexcept {
    if (version < DRW::AC1021)
        return false;
    switch (value) {
    case 0: case 1: case 2: case 4: case 8: case 16:
    case 32: case 64: case 128: case 256: case 512:
        return true;
    default:
        return false;
    }
}

bool validTableStyleValueUnitType(DRW::Version version,
                                  std::int32_t value) noexcept {
    if (version < DRW::AC1021)
        return false;
    // ODA's shared-value chapter lists the five common unit types. Autodesk's
    // AcValue::UnitType API additionally defines Currency, Percentage, and
    // AngleNotTransformed, and TABLESTYLE.SetDataType uses that same enum.
    // Retain the documented codes without interpreting or converting values.
    return value == 0 || value == 1 || value == 2 || value == 4 || value == 8
        || value == 0x10 || value == 0x20 || value == 0x10000;
}

bool hasSupportedCadValueFormatFlags(
    DRW::Version version, const DRW_CadValue& value,
    bool allowObservedRootProfile) {
    if (version <= DRW::AC1018)
        return value.m_formatFlags == 0;
    if ((value.m_formatFlags & ~0x03) == 0)
        return true;
    return allowObservedRootProfile && value.m_formatFlags == 0x04
        && (value.m_dataType == 8
            || (version == DRW::AC1021 && value.m_dataType == 2));
}

bool readAssocObjectFrame(AssocObjectFrame& frame, DRW::Version version,
                          dwgBuffer* body, dwgBuffer* strings, dwgBuffer& handles,
                          std::uint32_t objectSize, std::uint32_t handleBits,
                          std::uint32_t self, std::int32_t reactors,
                          std::uint8_t xdictFlag) {
    frame.bodyEndKnown = objectBodyDataEnd(version, strings, objectSize, frame.objectDataEnd);
    frame.bodyEnd = frame.bodyEndKnown ? frame.objectDataEnd : objectSize;
    frame.stringEnd = objectSize;
    if (version > DRW::AC1018 && objectSize != 0) {
        std::uint64_t start = 0, end = 0;
        if (!strings->getR2007StringStreamBounds(objectSize, start, end)
            || start > objectSize || end > objectSize || end < start
            || start > std::numeric_limits<std::uint32_t>::max()
            || end > std::numeric_limits<std::uint32_t>::max()
            || currentObjectDwgBit(strings) != start)
            return false;
        frame.stringEnd = static_cast<std::uint32_t>(end);
    }
    if (version > DRW::AC1018
        && (!objectBodyFitsSize(currentObjectDwgBit(body), frame.bodyEnd)
            || !objectBodyFitsSize(currentObjectDwgBit(strings), frame.stringEnd)))
        return false;
    if (!objectHandleStreamEndBit(*body, version, objectSize, handleBits, frame.handleEnd))
        return false;
    seekObjectHandleStream(version, &handles, objectSize);
    frame.commonHandlesOk = handles.isGood()
        && readObjectCommonHandles(&handles, version, self, reactors, xdictFlag,
                                   &frame.parent, &frame.reactors, &frame.xdict, frame.handleEnd);
    // Legacy records can carry opaque data before their inline handles.
    return version <= DRW::AC1018 || frame.commonHandlesOk;
}

} // namespace drw_detail
