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

using drw_detail::consumeObjectHandleAlignmentPaddingWithinBounds;
using drw_detail::consumeZeroPaddingWithinBounds;
using drw_detail::currentObjectDwgBit;
using drw_detail::dictionaryBitRangeAvailable;
using drw_detail::dictionaryWireLayout;
using drw_detail::dwgHandleRoleMatches;
using drw_detail::hasOnlyByteAlignmentRemaining;
using drw_detail::hasSupportedCadValueFormatFlags;
using drw_detail::isLegacyInlineObjectDataVersion;
using drw_detail::isValidAssocCount;
using drw_detail::kMaxCadValueBytes;
using drw_detail::makeRefW;
using drw_detail::minimumHandleCountBudgetWithin;
using drw_detail::minimumObjectRecordBudget;
using drw_detail::objectBodyDataEnd;
using drw_detail::objectBodyFitsSize;
using drw_detail::putCommonObjectHandlePrefix;
using drw_detail::readBitDoubleWithinBody;
using drw_detail::readBitLongWithinBody;
using drw_detail::readBitShortWithinBody;
using drw_detail::readBitWithinBody;
using drw_detail::readBoundedObjectHandle;
using drw_detail::readObjectCommonHandles;
using drw_detail::readRawBytesWithinBody;
using drw_detail::readRawCharWithinBody;
using drw_detail::readRawDoubleWithinBody;
using drw_detail::readRawLong32WithinBody;
using drw_detail::readRawLong64WithinBody;
using drw_detail::readVariableTextWithinBounds;
using drw_detail::remainingDwgBits;
using drw_detail::resolveR2007StreamBounds;
using drw_detail::seekObjectHandleStream;
using drw_detail::validDictionaryHardOwner;
using drw_detail::validUnsignedBitShort;

namespace {

bool dictionaryHandleReferenceHasRole(const dwgHandle& handle,
                                      std::uint8_t role,
                                      bool allowNull) noexcept {
    if (handle.ref64 > std::numeric_limits<std::uint32_t>::max()
        || handle.ref64 != handle.ref)
        return false;
    if (handle.ref == 0u) {
        return allowNull && handle.size == 0u
            && handle.ref64 == 0u
            && (handle.rawCode == 0u || handle.rawCode == role);
    }
    return dwgHandleRoleMatches(handle, role, false);
}

bool objectDataBodyConsumed(DRW::Version version, const dwgBuffer *buf,
                            std::uint32_t bodyEnd) {
    if (buf == nullptr || !buf->isGood())
        return false;
    const std::uint64_t currentBit = currentObjectDwgBit(buf);
    if (!objectBodyFitsSize(currentBit, bodyEnd))
        return false;
    // R13/R14 carry the object-data boundary in the inline object header;
    // zero cannot bound the decoded fields away from the handle tail.
    return !isLegacyInlineObjectDataVersion(version)
        || (bodyEnd != 0u && currentBit == bodyEnd);
}

bool readDictionaryModeFields(DRW::Version version, bool withDefaultHandle,
                              dwgBuffer *buf, std::uint32_t bodyEnd,
                              std::int32_t& cloning,
                              std::uint8_t& hardOwner) {
    const auto layout = dictionaryWireLayout(version, withDefaultHandle);
    std::int32_t parsedCloning = 0;
    std::uint8_t parsedHardOwner = 0;
    if ((layout.hasCloning
         && !readBitShortWithinBody(buf, version, bodyEnd, parsedCloning))
        || (layout.hasHardOwner
            && !readRawCharWithinBody(buf, version, bodyEnd, parsedHardOwner))
        || !validDictionaryHardOwner(parsedHardOwner))
        return false;
    cloning = parsedCloning;
    hardOwner = parsedHardOwner;
    return true;
}

bool readRawShortWithinBody(dwgBuffer *buf, DRW::Version version,
                            std::uint32_t objSize, std::uint16_t& value) {
    if (!dictionaryBitRangeAvailable(buf, version, objSize, 16))
        return false;
    dwgBuffer probe = buf->forkIndependent();
    const std::uint16_t parsedValue = probe.getRawShort16();
    if (!probe.isGood())
        return false;
    value = parsedValue;
    *buf = probe;
    return true;
}

bool readXRecordTextWithinBody(DRW::Version version, dwgBuffer *buf,
                               std::uint32_t bodyEnd, UTF8STRING& value) {
    std::uint16_t length = 0;
    if (!readRawShortWithinBody(buf, version, bodyEnd, length))
        return false;

    std::uint64_t byteCount = 0;
    std::uint8_t codePage = 0;
    if (version > DRW::AC1018) {
        if (!dwgSafety::multiply(length, 2, byteCount))
            return false;
    } else {
        byteCount = length;
        if (!readRawCharWithinBody(buf, version, bodyEnd, codePage))
            return false;
    }
    if (byteCount > static_cast<std::uint64_t>(std::numeric_limits<int>::max()))
        return false;

    std::vector<std::uint8_t> raw;
    if (!DRW::resize(raw, static_cast<int>(byteCount))
        || !readRawBytesWithinBody(buf, version, bodyEnd,
                                   raw.data(), byteCount))
        return false;
    std::string text;
    if (!raw.empty())
        text.assign(reinterpret_cast<const char*>(raw.data()), raw.size());
    // ODA section20.4.104 gives legacy application strings their own RC
    // codepage. Reuse the named DWG-page conversion/issue transfer, not the
    // common EED framing. Zero retains the established file-default path;
    // Unicode strings have no per-value codepage byte. The legacy RS length
    // convention is independently observed for R13/R14 strings at lengths
    // 1, 254, 255, 256 and 300 with application codepage 45; see the
    // legacy XRECORD length-boundary research receipt.
    if (version <= DRW::AC1018 && codePage != 0u)
        text = decodeEedString(codePage, text, buf->decoder);
    else if (buf->decoder)
        text = buf->decoder->toUtf8(text);
    const auto decodedSize = text.size();
    while (!text.empty() && text.back() == '\0')
        text.pop_back();
    // These are counted application values, not ordinary TV/TU fields with
    // an independently framed terminator. Retain tolerant normalization but
    // never certify the bytes it discards as a clean source observation.
    if (text.size() != decodedSize && buf->decoder)
        buf->decoder->mergeDecodeIssues(
            DRW::dxfTextIssueMask(DRW::DxfTextIssue::DiscardedSource));
    value = std::move(text);
    return true;
}

bool readBinaryBytesWithinBody(dwgBuffer *buf, DRW::Version version,
                               std::uint32_t bodySize,
                               std::vector<std::uint8_t>& target,
                               std::uint32_t byteCount,
                               std::uint32_t maxBytes) {
    if (buf == nullptr || byteCount > maxBytes
        || byteCount > static_cast<std::uint32_t>(std::numeric_limits<int>::max())
        || !dictionaryBitRangeAvailable(
               buf, version, bodySize,
               static_cast<std::uint64_t>(byteCount) * 8u))
        return false;

    std::vector<std::uint8_t> parsed;
    if (!DRW::resize(parsed, static_cast<int>(byteCount)))
        return false;
    dwgBuffer probe = buf->forkIndependent();
    if ((byteCount != 0 && !probe.getBytes(parsed.data(), byteCount))
        || !probe.isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(&probe), bodySize))
        return false;
    target = std::move(parsed);
    *buf = probe;
    return true;
}

enum class CadValueReadResult {
    Ok,
    Unsupported,
    Error,
};

CadValueReadResult readCadValue(
    DRW::Version version, dwgBuffer *buf, dwgBuffer *strBuf,
    std::uint32_t bodySize, std::uint32_t stringSize, DRW_CadValue& value,
    bool& hasHandle, bool allowObservedRootProfile = false) {
    if (buf == nullptr || strBuf == nullptr || !buf->isGood()
        || !strBuf->isGood())
        return CadValueReadResult::Error;

    value = DRW_CadValue();
    hasHandle = false;
    const bool detachedStrings = version > DRW::AC1018;
    const auto readLong = [&](std::int32_t& parsed) {
        return readBitLongWithinBody(buf, version, bodySize, parsed);
    };
    const auto readDouble = [&](double& parsed) {
        return readBitDoubleWithinBody(buf, version, bodySize, parsed);
    };
    const auto readRawDouble = [&](double& parsed) {
        return readRawDoubleWithinBody(buf, version, bodySize, parsed);
    };
    const auto readText = [&](UTF8STRING& parsed) {
        return readVariableTextWithinBounds(buf, strBuf, version, bodySize,
                                            stringSize, parsed);
    };
    const auto readBytes = [&](std::vector<std::uint8_t>& parsed,
                               std::uint32_t byteCount) {
        return readBinaryBytesWithinBody(buf, version, bodySize, parsed,
                                         byteCount, kMaxCadValueBytes);
    };

    std::int32_t parsed = 0;
    if (detachedStrings && !readLong(value.m_formatFlags))
        return CadValueReadResult::Error;
    if (detachedStrings && (value.m_formatFlags & ~0x03) != 0) {
        const bool candidateRootProfile = allowObservedRootProfile
            && value.m_formatFlags == 0x04;
        if (!candidateRootProfile) {
            // Retain unqualified flags through the bounded raw FIELD fallback.
            DRW_DBG("unsupported FIELD CadValue format flags: ");
            DRW_DBG(value.m_formatFlags); DRW_DBG("\n");
            return CadValueReadResult::Unsupported;
        }

        // Probe without advancing the source cursor. Preserve only the
        // observed root profiles: the AC1021 kDouble profile and the existing
        // AC1021+ kDate profile. Flag 0x04 remains opaque metadata.
        dwgBuffer typeProbe = buf->forkIndependent();
        std::int32_t candidateType = 0;
        if (!readBitLongWithinBody(&typeProbe, version, bodySize,
                                   candidateType))
            return CadValueReadResult::Error;
        const bool supportedObservedType = candidateType == 8
            || (version == DRW::AC1021 && candidateType == 2);
        if (!supportedObservedType) {
            DRW_DBG("unsupported FIELD CadValue format flags: ");
            DRW_DBG(value.m_formatFlags); DRW_DBG("\n");
            return CadValueReadResult::Unsupported;
        }
    }
    if (!readLong(value.m_dataType)) {
        return CadValueReadResult::Error;
    }
    if (!hasSupportedCadValueFormatFlags(version, value,
                                         allowObservedRootProfile)) {
        DRW_DBG("unsupported FIELD CadValue format flags: ");
        DRW_DBG(value.m_formatFlags); DRW_DBG("\n");
        return CadValueReadResult::Unsupported;
    }
    if (!value.hasDwgFieldPayload(version)
        && value.m_dataType != 0 && value.m_dataType != 1
        && value.m_dataType != 2
        && value.m_dataType != 4 && value.m_dataType != 8
        && value.m_dataType != 16 && value.m_dataType != 32
        && value.m_dataType != 64 && value.m_dataType != 512)
        return CadValueReadResult::Unsupported;
    if (value.hasDwgFieldPayload(version)) {
        switch (value.m_dataType) {
        case 0:
        case 1:
            if (!readLong(parsed))
                return CadValueReadResult::Error;
            // ODA §20.4.99 defines kUnknown's wire payload as BL. Keep the
            // integer as transport data; this does not assign application
            // meaning to the unknown value.
            value.m_value.addInt(91, parsed);
            break;
        case 2: {
            double number = 0.0;
            if (!readDouble(number))
                return CadValueReadResult::Error;
            if (!std::isfinite(number))
                return CadValueReadResult::Error;
            value.m_value.addDouble(140, number);
            break;
        }
        case 4: {
            UTF8STRING text;
            if (!readText(text))
                return CadValueReadResult::Error;
            value.m_value.addString(1, text);
            break;
        }
        case 8:
        case 512: {
            if (value.m_dataType == 512 && !detachedStrings)
                return CadValueReadResult::Unsupported;
            if (!readLong(parsed) || parsed < 0
                || static_cast<std::uint64_t>(parsed)
                       > std::numeric_limits<std::uint32_t>::max())
                return CadValueReadResult::Error;
            value.m_dataSize = static_cast<std::uint32_t>(parsed);
            if (!readBytes(value.m_rawData, value.m_dataSize))
                return CadValueReadResult::Error;
            value.m_value.addBinary(310, value.m_rawData);
            break;
        }
        case 16:
        case 32: {
            if (!readLong(parsed) || parsed < 0
                || static_cast<std::uint64_t>(parsed)
                       > std::numeric_limits<std::uint32_t>::max())
                return CadValueReadResult::Error;
            value.m_dataSize = static_cast<std::uint32_t>(parsed);
            const std::uint32_t expectedSize =
                value.m_dataType == 16 ? 16u : 24u;
            if (value.m_dataSize < expectedSize) {
                if (!readBytes(value.m_rawData, value.m_dataSize))
                    return CadValueReadResult::Error;
                value.m_value.addBinary(310, value.m_rawData);
                break;
            }

            DRW_Coord point;
            if (!readRawDouble(point.x) || !readRawDouble(point.y)
                || (value.m_dataType == 32 && !readRawDouble(point.z)))
                return CadValueReadResult::Error;
            if (!std::isfinite(point.x) || !std::isfinite(point.y)
                || (value.m_dataType == 32 && !std::isfinite(point.z)))
                return CadValueReadResult::Error;
            value.m_value.addCoord(11, point);
            const std::uint32_t extraBytes = value.m_dataSize - expectedSize;
            if (!readBytes(value.m_rawData, extraBytes))
                return CadValueReadResult::Error;
            break;
        }
        case 64:
            // FIELD object IDs are in the handle stream, after the common
            // object handles. The caller consumes them once the body is done.
            hasHandle = true;
            break;
        case 128:
        case 256:
            DRW_DBG("unsupported FIELD value buffer type: ");
            DRW_DBG(value.m_dataType); DRW_DBG("\n");
            return CadValueReadResult::Unsupported;
        default:
            // The object frame is bounded, but a producer-specific/future
            // value kind has no layout here. Preserve the FIELD as an
            // incomplete raw shell rather than guessing its payload width.
            DRW_DBG("unsupported FIELD value type: ");
            DRW_DBG(value.m_dataType); DRW_DBG("\n");
            return CadValueReadResult::Unsupported;
        }
    }

    if (detachedStrings) {
        // ODA §20.4.99 places both TVs after every R2007+ unit value.
        // The current DXF writer's unit-12 suppression is not a DWG rule.
        if (!readLong(value.m_unitType)
            || !readText(value.m_formatString)
            || !readText(value.m_valueString))
            return CadValueReadResult::Error;
    }

    return CadValueReadResult::Ok;
}

bool readCadValueHandle(DRW::Version version, dwgBuffer *buf,
                        std::uint64_t endBit, DRW_CadValue& value) {
    const DRW_Field::DwgReferencePolicy policy =
        DRW_Field::dwgReferencePolicy(
            version, DRW_Field::DwgReferenceKind::CadValueObjectId, &value);
    if (!policy.hasHandleStreamSlot)
        return value.m_dataType != 64 ||
               !DRW_Field::cadValueHasDwgObjectHandle(version, value);
    dwgHandle handle;
    if (!readBoundedObjectHandle(*buf, 0, false, handle, endBit))
        return false;
    if (handle.ref == DRW::NoHandle || handle.code != policy.wireHandleCode)
        return false;
    value.m_handle = handle.ref;
    value.m_value.addInt(330, handle.ref);
    return true;
}

bool xRecordCodeIsString(int code) {
    return (code >= 0 && code <= 9) || (code >= 100 && code <= 102) ||
           (code >= 300 && code <= 309) || (code >= 410 && code <= 419) ||
           (code >= 430 && code <= 439) || (code >= 470 && code <= 479) ||
           code == 999 ||
           (code >= 1000 && code <= 1003);
}

bool xRecordCodeIsPoint3D(int code) {
    return (code >= 10 && code <= 37) || (code >= 110 && code <= 139) ||
           (code >= 210 && code <= 239) || (code >= 1010 && code <= 1039);
}

bool xRecordCodeIsDouble(int code) {
    return (code >= 38 && code <= 59) || (code >= 140 && code <= 149) ||
           (code >= 460 && code <= 469) || (code >= 1040 && code <= 1042);
}

bool xRecordCodeIsInt16(int code) {
    return (code >= 60 && code <= 79) || (code >= 170 && code <= 179) ||
           (code >= 270 && code <= 279) || (code >= 370 && code <= 389) ||
           (code >= 400 && code <= 409) || (code >= 1060 && code <= 1070);
}

bool xRecordCodeIsInt32(int code) {
    return (code >= 90 && code <= 99) || (code >= 420 && code <= 429) ||
           (code >= 440 && code <= 459) || code == 1071;
}

bool xRecordCodeIsBool(int code) {
    return code >= 290 && code <= 299;
}

bool xRecordCodeIsByte(int code) {
    return code >= 280 && code <= 289;
}

bool xRecordCodeIsBinary(int code) {
    return (code >= 310 && code <= 319) || code == 1004;
}

bool xRecordCodeIsHandle(int code) {
    return (code >= 320 && code <= 369) || (code >= 390 && code <= 399) ||
           (code >= 480 && code <= 481) || code == 5 || code == 105 ||
           code == 1005;
}

} // namespace

bool DRW_Dictionary::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    switch (code) {
    case 280: {
        const int parsedHardOwner = reader->getInt32();
        if (!m_entries.empty() || !m_pendingEntryName.empty()
            || !validDictionaryHardOwner(parsedHardOwner))
            return false;
        hardOwner = parsedHardOwner;
        break;
    }
    case 281: {
        const int parsedCloning = reader->getInt32();
        if (parsedCloning < 0 || parsedCloning > 5)
            return false;
        cloning = parsedCloning;
        m_legacyDwgCloningAbsent = false;
        break;
    }
    case 3: {
        if (!m_pendingEntryName.empty()
            || m_entries.size() >= DRW_Dictionary::kMaxEntries)
            return false;
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedPendingEntryNameBytes,
                m_pendingEntryName, reader->getUtf8String()))
            return false;
        if (m_pendingEntryName.empty())
            return false;
        break;
    }
    case 350:   //soft-owned entry handle
    case 360: { //hard-owned entry handle
        // Files mix 350 and 360 regardless of the hard-owner flag.
        if (m_pendingEntryName.empty())
            return false;
        const std::uint32_t entryHandle =
            static_cast<std::uint32_t>(reader->getHandleString());
        if (entryHandle == 0)
            return false;
        if (m_dxfRetainedPendingEntryNameBytes
            > (std::numeric_limits<std::size_t>::max)()
                - m_dxfRetainedEntryNameBytes) {
            const auto budget = reader->retainedByteBudget();
            if (budget != nullptr)
                budget->reject();
            return false;
        }
        if (m_entries.size() == m_entries.capacity()
            && !DRW::reserve(m_entries,
                             static_cast<int>(m_entries.size() + 1u)))
            return false;
        Entry entry;
        entry.m_name = std::move(m_pendingEntryName);
        entry.m_handle = entryHandle;
        entry.m_dxfHandleCode = code == 350
            ? Entry::DxfHandleCode::SoftOwner
            : Entry::DxfHandleCode::HardOwner;
        m_entries.push_back(std::move(entry));
        m_dxfRetainedEntryNameBytes += m_dxfRetainedPendingEntryNameBytes;
        m_dxfRetainedPendingEntryNameBytes = 0u;
        m_pendingEntryName.clear();
        break;
    }
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
    return true;
}

bool DRW_Dictionary::hasCompleteDxfEntries() const noexcept {
    if (!m_pendingEntryName.empty() || !validDictionaryHardOwner(hardOwner)
        || m_entries.size() > DRW_Dictionary::kMaxEntries)
        return false;
    for (const Entry& entry : m_entries) {
        if (entry.m_name.empty() || entry.m_handle == 0
            || (entry.m_dxfHandleCode != Entry::DxfHandleCode::Unspecified
                && entry.m_dxfHandleCode != Entry::DxfHandleCode::SoftOwner
                && entry.m_dxfHandleCode != Entry::DxfHandleCode::HardOwner))
            return false;
    }
    return true;
}





bool DRW_Dictionary::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    reset();
    const bool ret = parseDwgImpl(version, buf, bs, false);
    if (!ret) {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        markDwgEntriesIncomplete();
    }
    return ret;
}

bool DRW_Dictionary::parseDwgImpl(DRW::Version version, dwgBuffer *buf,
                                  std::uint32_t bs, bool withDefaultHandle) {
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        markDwgEntriesIncomplete();
        return false;
    };
    if (buf == nullptr)
        return fail();

    try {

    const auto layout = dictionaryWireLayout(version, withDefaultHandle);

    m_dwgEntriesComplete = false;

    // Keep decoded names and handles local until the whole counted stream has
    // passed structural validation. A declared name or item handle outside the
    // object frame is a hard parse failure; no partial dictionary is published.
    m_entries.clear();
    std::vector<Entry> entries;
    dwgBuffer sBuff = *buf;
    dwgBuffer *sBuf = buf;
    if (version > DRW::AC1018) {//2007+
        sBuf = &sBuff;
    }
    bool ret = DRW_TableEntry::parseDwg(version, buf, sBuf, bs);
    DRW_DBG("\n***************************** parsing Dictionary (base) ***************************************\n");
    if (!ret)
        return ret;
    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, sBuff, objSize, bodyEnd,
                                  stringEnd))
        return false;
    const auto bodyFits = [version, buf, sBuf, bodyEnd, stringEnd]() {
        return version < DRW::AC1012
            || (objectBodyFitsSize(currentObjectDwgBit(buf), bodyEnd)
                && objectBodyFitsSize(currentObjectDwgBit(sBuf), stringEnd));
    };
    std::int32_t rawNumItems = 0;
    if (!readBitLongWithinBody(buf, version, bodyEnd, rawNumItems)
        || rawNumItems < 0
        || rawNumItems > static_cast<std::int32_t>(DRW_Dictionary::kMaxEntries))
        return false;
    if (!bodyFits())
        return false;
    const std::uint32_t numItems = static_cast<std::uint32_t>(rawNumItems);

    std::int32_t parsedCloning = cloning;
    std::uint8_t parsedHardOwner = hardOwner;
    if (!readDictionaryModeFields(version, withDefaultHandle, buf, bodyEnd,
                                  parsedCloning, parsedHardOwner))
        return false;
    cloning = parsedCloning;
    hardOwner = parsedHardOwner;
    if (!buf->isGood() || !bodyFits())
        return false;

    std::vector<UTF8STRING> names;
    if (!DRW::reserve(names, static_cast<int>(numItems)))
        return false;
    for (std::uint32_t i = 0; i < numItems; ++i) {
        UTF8STRING name;
        if (!readVariableTextWithinBounds(buf, sBuf, version, bodyEnd,
                                          stringEnd, name))
            return false;
        names.push_back(std::move(name));
    }
    if (!bodyFits()
        || !objectDataBodyConsumed(version, buf, bodyEnd))
        return false;
    // DICTIONARY stores the R2000/R2004 handle stream after the object data;
    // objSize is the absolute bit offset of that stream, not merely a size
    // hint. The R2007+ path is already enabled by the shared helper.
    seekObjectHandleStream(version, buf, objSize, version >= DRW::AC1015);
    if (!buf->isGood()
        || !this->readDwgObjectCommonHandles(version, buf, &parentHandle,
                                             &reactorHandles, &xDictHandle,
                                             false, withDefaultHandle))
        return false;

    if (!DRW::reserve(entries, static_cast<int>(numItems)))
        return false;
    for (std::uint32_t i = 0; i < numItems; ++i) {
        dwgHandle itemH;
        if (!readDwgObjectHandleWithinFrame(version, *buf, true, itemH))
            return false;
        const bool nullItemHandleIsValid = itemH.ref == 0u
            && itemH.size == 0u
            && (itemH.rawCode == 0u
                || itemH.rawCode == dwgItemHandleCode());
        if (!dictionaryHandleReferenceHasRole(itemH, dwgItemHandleCode(), true))
            return false;
        // Preserve the observed DWG empty-name/null-handle slot as an exact
        // counted pair. DXF completeness and writer admission still reject an
        // empty dictionary key, so parsing it does not qualify lossy output.
        if (names[i].empty() && !nullItemHandleIsValid)
            return false;
        entries.push_back({names[i], itemH.ref});
    }
    if (!buf->isGood() || !sBuf->isGood())
        return false;

    m_entries = std::move(entries);
    m_dwgEntriesComplete = true;
    m_legacyDwgCloningAbsent = !layout.hasCloning
        && (version == DRW::AC1012 || version == DRW::AC1014);
    // R13/R14 DICTIONARY has an inline object-size boundary followed by the
    // common links and a counted item-handle list. R2007+ has a separately
    // bounded handle stream. In both layouts the common links and every item
    // handle have been decoded within this object frame, and their roles have
    // been checked by readDwgObjectCommonHandles / the item-handle checks.
    // Keep the intervening R2000/R2004 layouts unqualified until their tail
    // boundary has equivalent evidence.
    const bool boundedLegacyTail = layout.inlineLegacyBody
        && hasOnlyByteAlignmentRemaining(buf);
    commonLinkTailValidated = version > DRW::AC1018 || boundedLegacyTail;
    DRW_DBG("dictionary entries: "); DRW_DBG(static_cast<int>(m_entries.size())); DRW_DBG("\n");
    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_DictionaryWithDefault::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    if (code == 340) {   //hard pointer to the default object
        if (m_dxfDefaultEntrySeen)
            return false;
        const std::uint32_t defaultHandle = reader->getHandleString();
        if (defaultHandle == 0)
            return false;
        m_defaultEntryHandle = defaultHandle;
        m_dxfDefaultEntrySeen = true;
        m_hasDxfDefaultEntry = true;
        return true;
    }
    return DRW_Dictionary::parseCode(code, reader);
}

bool DRW_DictionaryWithDefault::hasCompleteDxfPayload() const noexcept {
    return hasCompleteDxfEntries() && m_hasDxfDefaultEntry
        && m_defaultEntryHandle != 0;
}

bool DRW_DictionaryWithDefault::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        markDwgEntriesIncomplete();
        return false;
    };
    reset();
    if (buf == nullptr)
        return fail();
    try {
    bool ret = parseDwgImpl(version, buf, bs, true);
    DRW_DBG("\n***************************** parsing DictionaryWithDefault ******************************\n");
    if (!ret) {
        return fail();
    }
    dwgHandle defaultH;
    if (!readDwgObjectHandleWithinFrame(version, *buf, true, defaultH)) {
        return fail();
    }
    if (!dictionaryHandleReferenceHasRole(defaultH, DRW::DwgHardPointer,
                                           false)) {
        DRW_DBG("DICTIONARYWDFLT default entry is not a hard pointer\n");
        return fail();
    }
    if (dictionaryWireLayout(version, true).inlineLegacyBody
        && !hasOnlyByteAlignmentRemaining(buf))
        return fail();
    m_defaultEntryHandle = defaultH.ref;
    DRW_DBG("default entry Handle: "); DRW_DBGHL(defaultH.code, defaultH.size, defaultH.ref); DRW_DBG("\n");
    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_DictionaryVar::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    switch (code) {
    case 280:
        m_schema = reader->getInt32();
        break;
    case 1:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedValueBytes, m_value,
                reader->getUtf8String()))
            return false;
        break;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
    return true;
}

bool DRW_DictionaryVar::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    reset();
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    if (buf == nullptr)
        return fail();
    try {
    dwgBuffer sBuff = *buf;
    dwgBuffer *sBuf = buf;
    if (version > DRW::AC1018) {
        sBuf = &sBuff;
    }
    bool ret = DRW_TableEntry::parseDwg(version, buf, sBuf, bs);
    DRW_DBG("\n***************************** parsing DictionaryVar ***************************************\n");
    if (!ret) {
        return fail();
    }

    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, sBuff, objSize, bodyEnd, stringEnd))
        return fail();

    std::uint8_t parsedSchema = 0;
    if (!readRawCharWithinBody(buf, version, bodyEnd, parsedSchema))
        return fail();
    UTF8STRING parsedValue;
    if (!readVariableTextWithinBounds(buf, sBuf, version, bodyEnd, stringEnd,
                                      parsedValue)
        || !buf->isGood() || !sBuf->isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(buf), bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(sBuf), stringEnd)) {
        return fail();
    }

    // R13/R14 expose the inline object-data end before the common handle tail.
    // Reject any unmodeled suffix instead of treating it as handle-stream data.
    if (!objectDataBodyConsumed(version, buf, bodyEnd))
        return fail();
    // DICTIONARYVAR follows the same object-data boundary as DICTIONARY
    // before its common handle stream.
    seekObjectHandleStream(version, buf, objSize, version >= DRW::AC1015);
    const bool handlesGood = buf->isGood()
        && this->readDwgObjectCommonHandles(
            version, buf, &parentHandle, &reactorHandles, &xDictHandle,
            false, isLegacyInlineObjectDataVersion(version));
    if (!handlesGood) {
        return fail();
    }
    m_schema = parsedSchema;
    m_value = std::move(parsedValue);
    // R2007+ keeps the common owner/reactor/extension-dictionary tail
    // independently bounded. For R13/R14 and R2004, qualify the legacy inline
    // tail only when the object data and handle sequence consume the frame,
    // leaving fewer than eight alignment bits. ODA v5.4.1 §20.4.74 defines
    // the DICTIONARYVAR fields and §20.1 defines the common object frame.
    const bool boundedLegacyTail = (isLegacyInlineObjectDataVersion(version)
        || version == DRW::AC1018)
        && hasOnlyByteAlignmentRemaining(buf);
    setDwgCommonLinkTailValidated(version > DRW::AC1018
        || boundedLegacyTail);
    DRW_DBG("dictionary var schema: "); DRW_DBG(m_schema);
    DRW_DBG(" value: "); DRW_DBG(m_value); DRW_DBG("\n");
    return true;
    } catch (...) {
        return fail();
    }
}

namespace {

bool xRecordCoordinateCode(int code, int& xCode, int& component) {
    if (!xRecordCodeIsPoint3D(code))
        return false;
    const int axis = (code % 100) / 10;
    if (axis < 1 || axis > 3)
        return false;
    xCode = (code / 100) * 100 + (code % 100) - (axis - 1) * 10;
    component = axis - 1;
    return true;
}

bool decodeXRecordBinary(std::string_view text,
                         std::vector<std::uint8_t>& bytes) {
    if ((text.size() & 1u) != 0u)
        return false;
    bytes.clear();
    const std::size_t byteCount = text.size() / 2u;
    if (byteCount > static_cast<std::size_t>(std::numeric_limits<int>::max())
        || !DRW::reserve(bytes, static_cast<int>(byteCount)))
        return false;
    auto nibble = [](char c) -> int {
        if (c >= '0' && c <= '9')
            return c - '0';
        if (c >= 'A' && c <= 'F')
            return c - 'A' + 10;
        if (c >= 'a' && c <= 'f')
            return c - 'a' + 10;
        return -1;
    };
    for (std::size_t i = 0; i < text.size(); i += 2) {
        const int high = nibble(text[i]);
        const int low = nibble(text[i + 1]);
        if (high < 0 || low < 0)
            return false;
        bytes.push_back(static_cast<std::uint8_t>((high << 4) | low));
    }
    return true;
}

bool sameXRecordValue(const DRW_Variant& left,
                      const DRW_Variant& right) noexcept {
    if (left.code() != right.code() || left.type() != right.type())
        return false;
    switch (left.type()) {
    case DRW_Variant::STRING:
        return left.content.s != nullptr && right.content.s != nullptr
            && *left.content.s == *right.content.s;
    case DRW_Variant::INTEGER:
        return left.i_val() == right.i_val();
    case DRW_Variant::INTEGER64:
        return left.i64_val() == right.i64_val();
    case DRW_Variant::DOUBLE:
        return left.d_val() == right.d_val();
    case DRW_Variant::COORD:
        return left.coord() != nullptr && right.coord() != nullptr
            && left.coord()->x == right.coord()->x
            && left.coord()->y == right.coord()->y
            && left.coord()->z == right.coord()->z;
    case DRW_Variant::BINARY:
        return left.binary() != nullptr && right.binary() != nullptr
            && *left.binary() == *right.binary();
    default:
        return false;
    }
}

bool sameXRecordValues(const std::vector<DRW_Variant>& left,
                       const std::vector<DRW_Variant>& right) noexcept {
    return left.size() == right.size()
        && std::equal(left.cbegin(), left.cend(), right.cbegin(),
                      sameXRecordValue);
}

}

bool DRW_XRecord::canReplayDwgRawData(DRW::Version version) const noexcept {
    if (!hasExactDxfCoordinateTuples())
        return false;
    if (!m_rawDataValid)
        return m_rawDataSourceRecord == nullptr;
    if (version == DRW::UNKNOWNV || m_rawDataVersion != version
        || m_rawDataSourceRecord == nullptr)
        return false;
    const DRW_XRecord& source = *m_rawDataSourceRecord;
    return handle == source.handle && parentHandle == source.parentHandle
        && xDictHandle == source.xDictHandle
        && reactorHandles == source.reactorHandles
        && numReactors == source.numReactors && xDictFlag == source.xDictFlag
        && hasDsData == source.hasDsData && m_cloning == source.m_cloning
        && m_rawData == source.m_rawData
        && m_handleValues == source.m_handleValues
        && sameXRecordValues(m_values, source.m_values)
        && sameXRecordValues(m_dataEntries, source.m_dataEntries);
}

bool DRW_XRecord::parseCode(int code,
                            const std::unique_ptr<dxfReader>& reader) {
    int xCode = 0;
    int component = 0;
    bool coordinate = xRecordCoordinateCode(code, xCode, component);
    // In DXF,38 completes point18 only after its exact18/28 prefix. Keep
    // ordinary standalone38/39 scalar values and native DWG predicates intact.
    if (code == 38 && m_dxfBodySeen && !m_dxfXdataSeen && m_dxfCoordinateMask == 3u
        && !m_values.empty() && !m_dataEntries.empty()
        && m_values.back().type() == DRW_Variant::COORD && m_values.back().code() == 18
        && m_dataEntries.back().type() == DRW_Variant::COORD && m_dataEntries.back().code() == 18) {
        coordinate = true; xCode = 18; component = 2;
    }
    if (!coordinate) {
        if (m_dxfCoordinateMask != 0)
            m_dxfCoordinatesExact = false;
        m_dxfCoordinateMask = 0;
    }
    if (!m_dxfBodySeen) {
        if (code == 100 && reader->getStringView() == "AcDbXrecord") {
            m_dxfBodySeen = true;
            m_dxfHeaderPending = true;
            return true;
        }
        return DRW_TableEntry::parseCode(code, reader);
    }

    // Only the first tag after AcDbXrecord can be cloning metadata, and
    // R13/R14 have no such header. Later 280 tags belong to the application
    // data stream just like the other supported byte-valued codes.
    if (m_dxfHeaderPending) {
        m_dxfHeaderPending = false;
        if (code == 280 && reader->getSourceVersion() >= DRW::AC1015) {
            const int cloning = reader->getInt32();
            if (cloning < 0 || cloning > 5)
                return false;
            m_cloning = cloning;
            return true;
        }
    }
    // XRECORD application data uses non-XDATA codes. A group-1001 APPID
    // starts common trailing XDATA, not another arbitrary payload string.
    // Keep its ownership, point grammar and retained-byte lease in the base
    // parser rather than duplicating it into the two application views.
    if (code == 1001)
        m_dxfXdataSeen = true;
    if (m_dxfXdataSeen)
        return code >= 1000 && DRW_TableEntry::parseCode(code, reader);
    const auto appendStringValue = [this, &reader](int valueCode) {
        if (m_values.size() >= dwgSafety::MaxOwnedObjectCount
            || m_dataEntries.size() >= dwgSafety::MaxOwnedObjectCount)
            return false;
        if (!reader->chargeTypedVariantNode()
            || !reader->chargeTypedVariantNode())
            return false;

        UTF8STRING text = reader->getUtf8String();
        const std::size_t valueBytes = text.size();
        const std::size_t maxBytes =
            (std::numeric_limits<std::size_t>::max)();
        if (valueBytes > maxBytes - valueBytes) {
            const auto budget = reader->retainedByteBudget();
            if (budget != nullptr)
                budget->reject();
            return false;
        }
        if (m_values.size() >= static_cast<std::size_t>(
                                   (std::numeric_limits<int>::max)())
            || m_dataEntries.size() >= static_cast<std::size_t>(
                                           (std::numeric_limits<int>::max)()))
            return false;
        const int nextValueCount = static_cast<int>(m_values.size() + 1u);
        const int nextEntryCount = static_cast<int>(m_dataEntries.size() + 1u);
        if (!DRW::reserve(m_values, nextValueCount)
            || !DRW::reserve(m_dataEntries, nextEntryCount))
            return false;

        const std::size_t ownerBytes = valueBytes + valueBytes;
        if (!retainDxfRetainedStringBytes(
                reader, m_dxfRetainedVariantStringBytes, ownerBytes))
            return false;
        const std::size_t chargedBytes =
            reader->retainedByteBudget() != nullptr ? ownerBytes : 0u;
        try {
            DRW_Variant compatibilityValue(valueCode, std::move(text));
            DRW_Variant orderedValue(compatibilityValue);
            m_values.push_back(std::move(compatibilityValue));
            m_dataEntries.push_back(std::move(orderedValue));
        } catch (...) {
            if (chargedBytes != 0u) {
                if (!releaseDxfRetainedStringBytes(chargedBytes))
                    return false;
                m_dxfRetainedVariantStringBytes -= chargedBytes;
            }
            return false;
        }
        return true;
    };
    if (code == 100) {
        return appendStringValue(code);
    }
    if (xRecordCodeIsHandle(code)) {
        if (m_handleValues.size() >= dwgSafety::MaxOwnedObjectCount)
            return false;
        if (!reader->chargeTypedVariantNode())
            return false;
        const std::uint64_t handle = reader->getHandleString();
        m_handleValues.emplace_back(
            code, static_cast<std::uint32_t>(handle));
        m_dataEntries.emplace_back(code, handle);
        return true;
    }
    if (xRecordCodeIsBinary(code)) {
        std::vector<std::uint8_t> bytes;
        if (!decodeXRecordBinary(reader->getStringView(), bytes))
            return false;
        if (m_values.size() >= dwgSafety::MaxOwnedObjectCount)
            return false;
        if (!reader->chargeTypedVariantNode()
            || !reader->chargeTypedVariantNode())
            return false;
        DRW_Variant value(code, std::move(bytes));
        m_values.push_back(value);
        m_dataEntries.push_back(std::move(value));
        return true;
    }
    if (coordinate) {
        const double value = reader->getDouble();
        const auto present = static_cast<std::uint8_t>(1u << component);
        const bool matching = m_dxfCoordinateMask != 0 && !m_values.empty()
            && m_values.back().type() == DRW_Variant::COORD
            && m_values.back().code() == xCode && !m_dataEntries.empty()
            && m_dataEntries.back().type() == DRW_Variant::COORD
            && m_dataEntries.back().code() == xCode;
        // Every new X starts a distinct application tuple, including after a
        // completed same-code point. Never mutate a completed/interrupted
        // point or join a different family merely because it is the last one.
        const bool startsPoint = component == 0 || !matching
            || (m_dxfCoordinateMask & present) != 0;
        if (startsPoint) {
            if (m_dxfCoordinateMask != 0 || component != 0)
                m_dxfCoordinatesExact = false;
            if (m_values.size() >= dwgSafety::MaxOwnedObjectCount
                || m_dataEntries.size() >= dwgSafety::MaxOwnedObjectCount)
                return false;
            if (!reader->chargeTypedVariantNode()
                || !reader->chargeTypedVariantNode())
                return false;
            m_values.emplace_back(xCode, DRW_Coord(0, 0, 0));
            m_dataEntries.emplace_back(xCode, DRW_Coord(0, 0, 0));
            m_dxfCoordinateMask = 0;
        }
        if (m_dxfCoordinateMask != static_cast<std::uint8_t>((1u << component) - 1u))
            m_dxfCoordinatesExact = false;
        for (DRW_Variant* point : {&m_values.back(), &m_dataEntries.back()}) {
            if (component == 0)
                point->setCoordX(value);
            else if (component == 1)
                point->setCoordY(value);
            else
                point->setCoordZ(value);
        }
        m_dxfCoordinateMask |= present;
        if (m_dxfCoordinateMask == 7)
            m_dxfCoordinateMask = 0;
        return true;
    }
    // DXF's admitted normal application kinds follow the active classifier,
    // including explicit legacy string/double/Boolean ranges. Keep the
    // native DWG predicate unchanged: DXF width/type parity is not native
    // source-profile qualification. Reuse the same bounded two-owner path.
    const DxfValueKind applicationKind = isDxfXRecordApplicationCode(code)
        ? dxfValueKindForCode(code, reader->classifierProfile())
        : DxfValueKind::Unknown;
    if (xRecordCodeIsString(code) || applicationKind == DxfValueKind::Str) {
        return appendStringValue(code);
    }
    if (xRecordCodeIsDouble(code) || applicationKind == DxfValueKind::Dbl) {
        if (m_values.size() >= dwgSafety::MaxOwnedObjectCount)
            return false;
        if (!reader->chargeTypedVariantNode()
            || !reader->chargeTypedVariantNode())
            return false;
        DRW_Variant value(code, reader->getDouble());
        m_values.push_back(value);
        m_dataEntries.push_back(std::move(value));
        return true;
    }
    if (xRecordCodeIsBool(code) || xRecordCodeIsByte(code)
        || xRecordCodeIsInt16(code) || xRecordCodeIsInt32(code)
        || applicationKind == DxfValueKind::Bln) {
        const int value = reader->getInt32();
        if (xRecordCodeIsByte(code) && (value < 0 || value > 255))
            return false;
        // Newly admitted legacy Boolean fields must retain a canonical wire
        // value, not become a lossy truthiness rewrite on their next export.
        if (applicationKind == DxfValueKind::Bln && !xRecordCodeIsBool(code)
            && value != 0 && value != 1)
            return false;
        if (m_values.size() >= dwgSafety::MaxOwnedObjectCount)
            return false;
        if (!reader->chargeTypedVariantNode()
            || !reader->chargeTypedVariantNode())
            return false;
        DRW_Variant entry(code, static_cast<std::int32_t>(value));
        m_values.push_back(entry);
        m_dataEntries.push_back(std::move(entry));
        return true;
    }
    if (code >= 160 && code <= 169) {
        if (m_values.size() >= dwgSafety::MaxOwnedObjectCount)
            return false;
        if (!reader->chargeTypedVariantNode()
            || !reader->chargeTypedVariantNode())
            return false;
        DRW_Variant value(code, static_cast<std::int64_t>(
            reader->getInt64()));
        m_values.push_back(value);
        m_dataEntries.push_back(std::move(value));
        return true;
    }
    return false;
}



bool DRW_XRecord::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    reset();
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    if (buf == nullptr)
        return fail();
    try {
    dwgBuffer stringBuffer = *buf;
    dwgBuffer *stringBuf = version > DRW::AC1018 ? &stringBuffer : nullptr;
    bool ret = DRW_TableEntry::parseDwg(version, buf, stringBuf, bs);
    DRW_DBG("\n***************************** parsing XRecord ***************************************\n");
    if (!ret)
        return fail();

    dwgBuffer bodyBuffer = *buf;
    dwgBuffer *bodyBuf = version > DRW::AC1018 ? &bodyBuffer : buf;
    std::uint32_t bodyEnd = objSize;
    if (version > DRW::AC1018
        && !objectBodyDataEnd(version, stringBuf, objSize, bodyEnd))
        return fail();

    std::int32_t rawDataBytes = 0;
    if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, rawDataBytes)
        || rawDataBytes < 0)
        return fail();
    const std::uint32_t numDataBytes = static_cast<std::uint32_t>(rawDataBytes);

    // XRECORD's BL count describes raw bytes starting at the current packed
    // bit cursor. A byte-position comparison can let a typed value consume
    // the following cloning or handle stream without crossing the declared
    // data region, so keep the range in bits throughout this parser.
    const std::uint64_t dataStartBit = currentObjectDwgBit(bodyBuf);
    std::uint64_t dataBitCount = 0;
    std::uint64_t dataEndBit = 0;
    if (!dwgSafety::multiply(numDataBytes, 8, dataBitCount)
        || dataBitCount > remainingDwgBits(bodyBuf)
        || !dwgSafety::add(dataStartBit, dataBitCount, dataEndBit)
        || (bodyEnd != 0 && dataEndBit > bodyEnd)
        || dataEndBit > std::numeric_limits<std::uint32_t>::max())
        return fail();
    // Keep an independent cursor at the exact bit-relative data start. It is
    // used only if typed decoding reaches a bounded but unsupported pair.
    dwgBuffer dataStart = bodyBuf->forkIndependent();

    const auto seekToBit = [bodyBuf](std::uint64_t bitOffset) {
        std::uint64_t totalBits = 0;
        if (!dwgSafety::multiply(bodyBuf->size(), 8, totalBits)
            || bitOffset > totalBits
            || !bodyBuf->setPosition(bitOffset >> 3))
            return false;
        bodyBuf->setBitPos(static_cast<std::uint8_t>(bitOffset & 7u));
        return bodyBuf->isGood() && currentObjectDwgBit(bodyBuf) == bitOffset;
    };

    auto appendDataValue = [this](DRW_Variant value) {
        m_values.push_back(value);
        m_dataEntries.push_back(std::move(value));
    };

    // Preserve the complete block when a pair has no lossless typed
    // representation. Both unknown codes and noncanonical Boolean bytes use
    // the same provenance-bound, same-version replay path.
    const auto preserveRawData = [&]() {
        std::vector<std::uint8_t> rawData;
        const std::size_t dataSize = static_cast<std::size_t>(numDataBytes);
        if (dataSize > static_cast<std::size_t>(std::numeric_limits<int>::max())
            || !DRW::resize(rawData, static_cast<int>(dataSize))
            || (!rawData.empty() && !dataStart.getBytes(rawData.data(), rawData.size())))
            return false;
        m_rawData = std::move(rawData);
        m_rawDataValid = true;
        m_rawDataVersion = version;
        return seekToBit(dataEndBit);
    };

    while (bodyBuf->isGood() && currentObjectDwgBit(bodyBuf) < dataEndBit) {
        const std::uint64_t itemStartBit = currentObjectDwgBit(bodyBuf);
        if (dataEndBit - itemStartBit < 16)
            return fail();
        dwgBuffer item = bodyBuf->forkIndependent();
        std::uint16_t rawCode = 0;
        if (!readRawShortWithinBody(
                &item, version, static_cast<std::uint32_t>(dataEndBit),
                rawCode))
            return fail();
        const int code = static_cast<int>(rawCode);
        DRW_Variant value;
        bool hasValue = false;
        if (xRecordCodeIsString(code)) {
            UTF8STRING text;
            hasValue = readXRecordTextWithinBody(
                version, &item, static_cast<std::uint32_t>(dataEndBit), text);
            if (hasValue)
                value = DRW_Variant(code, std::move(text));
        } else if (xRecordCodeIsPoint3D(code)) {
            DRW_Coord c;
            hasValue = readRawDoubleWithinBody(
                           &item, version, static_cast<std::uint32_t>(dataEndBit),
                           c.x)
                && readRawDoubleWithinBody(
                    &item, version, static_cast<std::uint32_t>(dataEndBit), c.y)
                && readRawDoubleWithinBody(
                    &item, version, static_cast<std::uint32_t>(dataEndBit), c.z);
            hasValue = hasValue && std::isfinite(c.x)
                && std::isfinite(c.y) && std::isfinite(c.z);
            if (hasValue)
                value = DRW_Variant(code, c);
        } else if (xRecordCodeIsDouble(code)) {
            double parsedValue = 0.0;
            hasValue = readRawDoubleWithinBody(
                &item, version, static_cast<std::uint32_t>(dataEndBit),
                parsedValue);
            hasValue = hasValue && std::isfinite(parsedValue);
            if (hasValue)
                value = DRW_Variant(code, parsedValue);
        } else if (xRecordCodeIsByte(code)) {
            std::uint8_t parsedValue = 0;
            hasValue = readRawCharWithinBody(
                &item, version, static_cast<std::uint32_t>(dataEndBit),
                parsedValue);
            if (hasValue)
                value = DRW_Variant(code,
                    static_cast<std::int32_t>(parsedValue));
        } else if (xRecordCodeIsBool(code)) {
            std::uint8_t parsedValue = 0;
            hasValue = readRawCharWithinBody(
                &item, version, static_cast<std::uint32_t>(dataEndBit),
                parsedValue);
            if (hasValue && parsedValue > 1u) {
                if (!preserveRawData()) return fail();
                break;
            }
            if (hasValue)
                value = DRW_Variant(code, static_cast<std::int32_t>(parsedValue));
        } else if (xRecordCodeIsInt16(code)) {
            std::uint16_t parsedValue = 0;
            hasValue = readRawShortWithinBody(
                &item, version, static_cast<std::uint32_t>(dataEndBit),
                parsedValue);
            if (hasValue) {
                // XRECORD uses the ordinary DXF group-code data types. Decode
                // all Int16 groups as signed, not just the lineweight groups;
                // otherwise e.g. group 70 wire value 0xff85 becomes 65413
                // instead of -123 when projected back to DXF.
                const std::int32_t signedValue =
                    parsedValue > static_cast<std::uint16_t>(
                        std::numeric_limits<std::int16_t>::max())
                    ? static_cast<std::int32_t>(parsedValue) - 0x10000
                    : static_cast<std::int32_t>(parsedValue);
                value = DRW_Variant(code,
                    signedValue);
            }
        } else if (xRecordCodeIsInt32(code)) {
            std::uint32_t parsedValue = 0;
            hasValue = readRawLong32WithinBody(
                &item, version, static_cast<std::uint32_t>(dataEndBit),
                parsedValue);
            if (hasValue)
                value = DRW_Variant(code,
                    static_cast<std::int32_t>(parsedValue));
        } else if (code >= 160 && code <= 169) {
            std::uint64_t parsedValue = 0;
            hasValue = readRawLong64WithinBody(
                &item, version, static_cast<std::uint32_t>(dataEndBit),
                parsedValue);
            if (hasValue)
                value = DRW_Variant(code,
                    static_cast<std::int64_t>(parsedValue));
        } else if (xRecordCodeIsBinary(code)) {
            std::uint8_t len = 0;
            std::vector<std::uint8_t> raw;
            hasValue = readRawCharWithinBody(
                           &item, version, static_cast<std::uint32_t>(dataEndBit),
                           len)
                && DRW::resize(raw, static_cast<int>(len))
                && readRawBytesWithinBody(
                    &item, version, static_cast<std::uint32_t>(dataEndBit),
                    raw.data(), raw.size());
            if (hasValue)
                value = DRW_Variant(code, std::move(raw));
        } else if (xRecordCodeIsHandle(code)) {
            std::uint64_t raw = 0;
            hasValue = readRawLong64WithinBody(
                &item, version, static_cast<std::uint32_t>(dataEndBit), raw);
            if (hasValue)
                value = DRW_Variant(code, static_cast<std::int64_t>(raw));
        } else {
            DRW_DBG("unhandled XRECORD group code: "); DRW_DBG(code); DRW_DBG("\n");
            if (!preserveRawData())
                return fail();
            break;
        }
        if (!hasValue || !item.isGood() || currentObjectDwgBit(&item) > dataEndBit
            || currentObjectDwgBit(&item) == itemStartBit)
            return fail();
        *bodyBuf = item;
        if (xRecordCodeIsHandle(code)) {
            const std::uint64_t raw = static_cast<std::uint64_t>(value.i64_val());
            m_handleValues.emplace_back(code,
                                        static_cast<std::uint32_t>(raw & 0xffffffffu));
            m_dataEntries.push_back(std::move(value));
        } else {
            appendDataValue(std::move(value));
        }
    }

    if (!bodyBuf->isGood() || currentObjectDwgBit(bodyBuf) != dataEndBit)
        return fail();

    if (version > DRW::AC1014) {
        std::int32_t parsedCloning = 0;
        if (!readBitShortWithinBody(bodyBuf, version, bodyEnd, parsedCloning))
            return fail();
        m_cloning = parsedCloning;
    }

    dwgBuffer handleStorage = buf->forkIndependent();
    dwgBuffer *handleBuf = version > DRW::AC1018 ? &handleStorage : buf;
    seekObjectHandleStream(version, handleBuf, objSize);
    if (!handleBuf->isGood()
        || !this->readDwgObjectCommonHandles(version, handleBuf, &parentHandle, &reactorHandles, &xDictHandle))
        return fail();
    dwgBuffer tailBuffer = handleBuf->forkIndependent();
    std::vector<std::uint32_t> parsedTailHandles;
    while (tailBuffer.isGood() && tailBuffer.numRemainingBytes() > 0) {
        dwgHandle h;
        if (!readDwgObjectHandleWithinFrame(version, tailBuffer, true, h))
            return fail();
        if (h.ref != 0)
            parsedTailHandles.push_back(h.ref);
    }
    if (!tailBuffer.isGood())
        return fail();
    *handleBuf = tailBuffer;
    for (const std::uint32_t ref : parsedTailHandles)
        m_handleValues.emplace_back(0, ref);

    DRW_DBG("xrecord values: "); DRW_DBG(static_cast<int>(m_values.size()));
    DRW_DBG(" handles: "); DRW_DBG(static_cast<int>(m_handleValues.size())); DRW_DBG("\n");
    if (!buf->isGood() || !bodyBuf->isGood() || !handleBuf->isGood())
        return fail();
    // The common owner/reactor/extension-dictionary stream and the remaining
    // object-handle tail were consumed above. R2007+ keeps this stream
    // independently bounded; legacy inline tails remain unqualified.
    setDwgCommonLinkTailValidated(version > DRW::AC1018);
    if (m_rawDataValid)
        m_rawDataSourceRecord = std::make_shared<DRW_XRecord>(*this);
    return true;
    } catch (...) {
        return fail();
    }
}

// Mirror of readXRecordText.  Emits the on-disk form of a single string
// XRECORD value (excluding the leading RS group code, which the caller
// writes).  For R2007+ uses a UTF-16LE char-count + chars * 2 bytes; for
// earlier versions uses a byte-length + code-page byte + bytes.  No
// trailing null is appended — matches the parser's null-trim behavior.
static bool writeXRecordText(DRW::Version version, dwgBufferW *buf,
                             const UTF8STRING& s, const dwgBufferW& textProfile) {
    // The legacy reader strips trailing NULs; the R2007+ UTF-16 decoder
    // currently discards all NUL code units. Do not write text that would
    // come back with different content.
    if (buf == nullptr || !DRW_TextCodec::isUtf8ScalarText(s)
        || (!s.empty() && s.back() == '\0')
        || (version > DRW::AC1018 && s.find('\0') != std::string::npos))
        return false;
    // Legacy readers interpret CIF/MIF prefixes as escapes. Independent
    // readers disagree on quoting literal prefixes, so refuse them until an
    // interoperable spelling is established.
    if (version <= DRW::AC1018
        && (s.find("\\U+") != std::string::npos || s.find("\\M+") != std::string::npos))
        return false;
    if (version > DRW::AC1018) {
        // UTF-16LE encoding for R2007+ — mirror dwgBufferW::putUCSText
        // logic, but with the char count emitted via RS (raw short) and
        // without a trailing 0-terminator.
        std::vector<std::uint16_t> units;
        for (size_t i = 0; i < s.size(); ) {
            unsigned char c = static_cast<unsigned char>(s[i]);
            std::uint32_t cp = 0;
            if (c < 0x80) {
                cp = c; ++i;
            } else if ((c & 0xE0) == 0xC0 && i + 1 < s.size()) {
                cp = (c & 0x1F);
                cp = (cp << 6) | (static_cast<unsigned char>(s[i+1]) & 0x3F);
                i += 2;
            } else if ((c & 0xF0) == 0xE0 && i + 2 < s.size()) {
                cp = (c & 0x0F);
                cp = (cp << 6) | (static_cast<unsigned char>(s[i+1]) & 0x3F);
                cp = (cp << 6) | (static_cast<unsigned char>(s[i+2]) & 0x3F);
                i += 3;
            } else if ((c & 0xF8) == 0xF0 && i + 3 < s.size()) {
                cp = (c & 0x07);
                cp = (cp << 6) | (static_cast<unsigned char>(s[i+1]) & 0x3F);
                cp = (cp << 6) | (static_cast<unsigned char>(s[i+2]) & 0x3F);
                cp = (cp << 6) | (static_cast<unsigned char>(s[i+3]) & 0x3F);
                i += 4;
            } else {
                cp = '?'; ++i;  // malformed UTF-8 -> replacement char
            }
            // Emit UTF-16LE: a surrogate pair for astral code points (> 0xFFFF),
            // matching dwgBufferW::putUCSText and the UTF16 reader's paired
            // scalar decoding. The count is UTF16 units, not UTF8 bytes.
            if (cp > 0xFFFF) {
                cp -= 0x10000;
                units.push_back(static_cast<std::uint16_t>(0xD800 + ((cp >> 10) & 0x3FF)));
                units.push_back(static_cast<std::uint16_t>(0xDC00 + (cp & 0x3FF)));
            } else {
                units.push_back(static_cast<std::uint16_t>(cp & 0xFFFF));
            }
        }
        if (units.size() > std::numeric_limits<std::uint16_t>::max())
            return false;
        buf->putRawShort16(static_cast<std::uint16_t>(units.size()));
        for (std::uint16_t u : units) {
            buf->putRawChar8(static_cast<std::uint8_t>(u & 0xFF));
            buf->putRawChar8(static_cast<std::uint8_t>((u >> 8) & 0xFF));
        }
    } else {
        // Use the enclosing object's file-codepage profile, not this codec-
        // free payload scratch buffer. Keep the established legacy RS length
        // convention unchanged; the ODA legacy RC/RS discrepancy is separate.
        const std::string bytes = textProfile.encodeCodePageText(s);
        // Legacy converters use '?' when a Unicode scalar cannot be
        // represented. Distinguish that substitution from a literal '?' so
        // representable strings keep their established codepage behavior.
        if (bytes.find('?') != std::string::npos) {
            for (std::size_t i = 0; i < s.size();) {
                const auto lead = static_cast<unsigned char>(s[i]);
                const std::size_t length = lead < 0x80u ? 1u : lead < 0xe0u ? 2u : lead < 0xf0u ? 3u : 4u;
                if (length > 1u && textProfile.encodeCodePageText(s.substr(i, length)) == "?")
                    return false;
                i += length;
            }
        }
        if (bytes.size() > std::numeric_limits<std::uint16_t>::max())
            return false;
        buf->putRawShort16(static_cast<std::uint16_t>(bytes.size()));
        buf->putRawChar8(0);                     // code page (0 = default)
        if (!bytes.empty())
            buf->putBytes(reinterpret_cast<const std::uint8_t*>(bytes.data()),
                          bytes.size());
    }
    return true;
}

// XRECORD (AcDbXrecord) encoder.  Inverts parseDwg above.  Body: BL
// numDataBytes + variable typed-pair sequence + (R2000+) BS cloning.
// Handle stream: common prefix (parentHandle + reactors + xdic) + handles
// from m_handleValues where the recorded DXF code is 0 (the post-body
// handle refs the parser appends with code 0 to flag their stream origin).
// Parsed DWG records use m_dataEntries for the ordered data-block sequence;
// the older m_values/m_handleValues views remain a construction fallback.
bool DRW_XRecord::encodeDwg(DRW::Version version, dwgBufferW *buf,
                             dwgBufferW *strBuf,
                             dwgBufferW *handleBuf) const {
    if (buf == nullptr || !canReplayDwgRawData(version)
        || !dwgSafety::validReactorCount(numReactors)
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || xDictFlag > 1
        || (version > DRW::AC1014 && !validUnsignedBitShort(m_cloning)))
        return false;
    (void)strBuf;                                // XRECORD uses inline strings
    dwgBufferW *const handleDest =
        (handleBuf != nullptr && version > DRW::AC1014) ? handleBuf : buf;
    const bool separateHandles = handleDest != buf;
    dwgBufferW stagedBody;
    dwgBufferW stagedHandles;
    try {
        stagedBody = *buf;
        if (separateHandles)
            stagedHandles = *handleDest;
        dwgBufferW *const bodyOut = &stagedBody;
        dwgBufferW *const handleOut = separateHandles
            ? &stagedHandles : bodyOut;

        // Build the data block into a scratch buffer first so we can prefix
        // it with its size in bytes (a BL count).  The scratch buffer starts
        // byte-aligned; emitting bit-bound primitives into it would skew the
        // byte count, but XRECORD's data section uses raw* primitives only,
        // so the scratch byte size is exactly what the parser's dataEnd
        // arithmetic expects.
        dwgBufferW data;

        auto emitValue = [&](const DRW_Variant& v) -> bool {
            const int code = v.code();
            const bool supportedCode = xRecordCodeIsHandle(code)
                || xRecordCodeIsString(code) || xRecordCodeIsPoint3D(code)
                || xRecordCodeIsDouble(code) || xRecordCodeIsByte(code)
                || xRecordCodeIsBool(code) || xRecordCodeIsInt16(code)
                || xRecordCodeIsInt32(code) || (code >= 160 && code <= 169)
                || xRecordCodeIsBinary(code);
            if (!supportedCode)
                return false;
            if (xRecordCodeIsBinary(code)) {
                if (v.type() != DRW_Variant::BINARY) return false;
                const std::vector<std::uint8_t>* raw = v.binary();
                if (raw == nullptr || raw->empty()) {
                    data.putRawShort16(static_cast<std::uint16_t>(code));
                    data.putRawChar8(0);
                    return true;
                }
                // XRECORD binary values use one-byte lengths. Preserve a larger
                // logical value as consecutive pairs instead of truncating it.
                for (std::size_t offset = 0; offset < raw->size();) {
                    const std::size_t chunk = std::min<std::size_t>(
                        raw->size() - offset, 255u);
                    data.putRawShort16(static_cast<std::uint16_t>(code));
                    data.putRawChar8(static_cast<std::uint8_t>(chunk));
                    data.putBytes(raw->data() + offset, chunk);
                    offset += chunk;
                }
                return true;
            }
            data.putRawShort16(static_cast<std::uint16_t>(code));
            if (xRecordCodeIsHandle(code)) {
                if (v.type() == DRW_Variant::INTEGER64)
                    data.putRawLong64(static_cast<std::uint64_t>(v.i64_val()));
                else if (v.type() == DRW_Variant::INTEGER && v.i_val() >= 0)
                    data.putRawLong64(static_cast<std::uint64_t>(v.i_val()));
                else return false;
            } else if (xRecordCodeIsString(code)) {
                if (v.type() != DRW_Variant::STRING || v.content.s == nullptr)
                    return false;
                return writeXRecordText(version, &data, *v.content.s, *buf);
            } else if (xRecordCodeIsPoint3D(code)) {
                if (v.type() != DRW_Variant::COORD) return false;
                DRW_Coord *c = v.coord();
                if (c == nullptr || !std::isfinite(c->x)
                    || !std::isfinite(c->y) || !std::isfinite(c->z))
                    return false;
                data.putRawDouble(c->x);
                data.putRawDouble(c->y);
                data.putRawDouble(c->z);
            } else if (xRecordCodeIsDouble(code)) {
                if (v.type() != DRW_Variant::DOUBLE) return false;
                const double value = v.d_val();
                if (!std::isfinite(value))
                    return false;
                data.putRawDouble(value);
            } else if (xRecordCodeIsByte(code) || xRecordCodeIsBool(code)) {
                const int limit = xRecordCodeIsBool(code) ? 1 : 255;
                if (v.type() != DRW_Variant::INTEGER || v.i_val() < 0 || v.i_val() > limit)
                    return false;
                data.putRawChar8(static_cast<std::uint8_t>(v.i_val()));
            } else if (xRecordCodeIsInt16(code)) {
                if (v.type() != DRW_Variant::INTEGER
                    || v.i_val() < std::numeric_limits<std::int16_t>::min()
                    || v.i_val() > std::numeric_limits<std::int16_t>::max())
                    return false;
                data.putRawShort16(static_cast<std::uint16_t>(v.i_val()));
            } else if (xRecordCodeIsInt32(code)) {
                if (v.type() != DRW_Variant::INTEGER) return false;
                data.putRawLong32(static_cast<std::uint32_t>(v.i_val()));
            } else if (code >= 160 && code <= 169) {
                if (v.type() == DRW_Variant::INTEGER64)
                    data.putRawLong64(static_cast<std::uint64_t>(v.i64_val()));
                else if (v.type() == DRW_Variant::INTEGER)
                    data.putRawLong64(static_cast<std::uint64_t>(static_cast<std::int64_t>(v.i_val())));
                else return false;
            } else {
                // Unhandled — emit zero bytes so the size still matches.  The
                // parser logs the same case and bails out.
            }
            return true;
        };

        if (m_rawDataValid) {
            if (!m_rawData.empty())
                data.putBytes(m_rawData.data(), m_rawData.size());
        } else if (!m_dataEntries.empty()) {
            for (const auto& entry : m_dataEntries) {
                if (!emitValue(entry))
                    return false;
            }
        } else {
            for (const auto& v : m_values) {
                if (!emitValue(v))
                    return false;
            }

            // Data-block handles — entries in m_handleValues with non-zero code.
            for (const auto& hv : m_handleValues) {
                if (hv.first == 0)
                    continue;                        // belongs to handle stream
                if (!xRecordCodeIsHandle(hv.first))
                    return false;
                data.putRawShort16(static_cast<std::uint16_t>(hv.first));
                data.putRawLong64(static_cast<std::uint64_t>(hv.second));
            }
        }

        // Emit numDataBytes then the accumulated data section.
        if (data.size() > static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max()))
            return false;
        bodyOut->putBitLong(static_cast<std::int32_t>(data.size()));
        if (data.size() > 0)
            bodyOut->putBytes(data.data().data(), data.size());

        // Cloning short (R2000+).
        if (version > DRW::AC1014)
            bodyOut->putBitShort(static_cast<std::uint16_t>(m_cloning));

        // Common handle prefix per object base spec.
        putCommonObjectHandlePrefix(
            handleOut, static_cast<std::uint32_t>(parentHandle), numReactors,
            xDictFlag,
            &reactorHandles, xDictHandle);

        // Trailing handle refs — those m_handleValues entries the parser
        // tagged with code 0 (handle-stream origin).  Emit as soft pointers
        // so getOffsetHandle in the parser resolves to the same ref.
        for (const auto& hv : m_handleValues) {
            if (hv.first != 0)
                continue;
            handleOut->putHandle(makeRefW(hv.second, DRW::DwgSoftPointer));
        }
        if (!bodyOut->isGood() || !handleOut->isGood())
            return false;

        buf->swap(stagedBody);
        if (separateHandles)
            handleDest->swap(stagedHandles);
        return true;
    } catch (...) {
        return false;
    }
}

bool DRW_Field::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    reset();
    m_dwgPayloadComplete = false;
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        m_dwgPayloadComplete = false;
        return false;
    };
    if (buf == nullptr)
        return fail();

    try {
    dwgBuffer stringBuffer = *buf;
    dwgBuffer *stringBuf = version > DRW::AC1018 ? &stringBuffer : buf;
    const bool ret = DRW_TableEntry::parseDwg(version, buf, stringBuf, bs);
    DRW_DBG("\n***************************** parsing Field **********************************\n");
    if (!ret)
        return fail();

    dwgBuffer bodyBuffer = *buf;
    dwgBuffer bodyStringBuffer = *stringBuf;
    dwgBuffer *bodyBuf = version > DRW::AC1018 ? &bodyBuffer : buf;
    dwgBuffer *bodyStringBuf = version > DRW::AC1018
        ? &bodyStringBuffer : buf;
    std::uint32_t bodyEnd = objSize;
    std::uint32_t stringEnd = objSize;
    if (version > DRW::AC1018) {
        std::uint64_t stringStartBit = 0;
        std::uint64_t stringEndBit = 0;
        if (!stringBuf->getR2007StringStreamBounds(
                objSize, stringStartBit, stringEndBit)
            || stringStartBit > std::numeric_limits<std::uint32_t>::max()
            || stringEndBit > std::numeric_limits<std::uint32_t>::max())
            return fail();
        bodyEnd = static_cast<std::uint32_t>(stringStartBit);
        stringEnd = static_cast<std::uint32_t>(stringEndBit);
    }
    const auto bodyFits = [&]() {
        return bodyBuf->isGood() && bodyStringBuf->isGood()
            && objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd)
            && objectBodyFitsSize(currentObjectDwgBit(bodyStringBuf),
                                   stringEnd);
    };
    const auto readLong = [&](std::int32_t& value) {
        return readBitLongWithinBody(bodyBuf, version, bodyEnd, value);
    };
    const auto readText = [&](UTF8STRING& value) {
        return readVariableTextWithinBounds(bodyBuf, bodyStringBuf, version,
                                            bodyEnd, stringEnd, value);
    };

    auto finishSoft = [&]() {
        m_dwgPayloadComplete = false;
        if (!bodyFits())
            return fail();
        *buf = *bodyBuf;
        if (stringBuf != buf)
            *stringBuf = *bodyStringBuf;
        dwgBuffer handleStorage = buf->forkIndependent();
        dwgBuffer *handleBuf = version > DRW::AC1018 ? &handleStorage : buf;
        std::uint64_t handleEndBit = 0;
        if (!getDwgHandleEndBit(version, *handleBuf, handleEndBit))
            return fail();
        seekObjectHandleStream(version, handleBuf, objSize);
        std::uint32_t parsedParentHandle = 0;
        std::vector<std::uint32_t> parsedReactors;
        std::uint32_t parsedXDictHandle = 0;
        if (!handleBuf->isGood()
            || !readObjectCommonHandles(handleBuf, version, handle, numReactors,
                                        xDictFlag, &parsedParentHandle,
                                        &parsedReactors, &parsedXDictHandle,
                                        handleEndBit)
            || !buf->isGood() || !stringBuf->isGood()
            || !handleBuf->isGood())
            return fail();
        parentHandle = parsedParentHandle;
        reactorHandles = std::move(parsedReactors);
        xDictHandle = parsedXDictHandle;
        return true;
    };

    if (!readText(m_evaluatorId) || !readText(m_fieldCode))
        return fail();

    std::int32_t parsedChildren = 0;
    std::int32_t parsedObjects = 0;
    if (!readLong(parsedChildren) || !readLong(parsedObjects)
        || parsedChildren < 0 || parsedObjects < 0)
        return fail();
    const auto numChildren = static_cast<std::uint32_t>(parsedChildren);
    const auto numObjects = static_cast<std::uint32_t>(parsedObjects);
    if (numChildren > DRW_Field::kMaxItems
        || numObjects > DRW_Field::kMaxItems) {
        DRW_DBG("FIELD handle counts out of range\n");
        return fail();
    }

    if (version < DRW::AC1021)
        if (!readText(m_formatString))
            return fail();

    if (!readLong(m_evaluationOptionFlags) || !readLong(m_filingOptionFlags) ||
        !readLong(m_fieldStateFlags) || !readLong(m_evaluationStatusFlags) ||
        !readLong(m_evaluationErrorCode) || !readText(m_evaluationErrorMessage))
      return fail();

    bool valueHasHandle = false;
    const CadValueReadResult valueResult =
        readCadValue(version, bodyBuf, bodyStringBuf, bodyEnd, stringEnd,
                     m_value, valueHasHandle, true);
    if (valueResult == CadValueReadResult::Unsupported) {
      DRW_DBG("FIELD value payload unsupported; keeping FIELD shell\n");
      return finishSoft();
    }
    if (valueResult != CadValueReadResult::Ok ||
        valueHasHandle !=
            DRW_Field::cadValueHasDwgObjectHandle(version, m_value))
      return fail();
    if (!readText(m_valueString) || !readLong(m_valueStringLength))
      return fail();

    std::int32_t parsedChildValues = 0;
    if (!readLong(parsedChildValues))
      return fail();
    if (parsedChildValues < 0) {
      // The encoded BL is bounded, but the signed representation lies outside
      // the nonnegative count domain. Do not reinterpret it or allocate from
      // it; preserve only the incomplete raw FIELD shell.
      DRW_DBG("FIELD child value count out of range\n");
      return finishSoft();
    }
    const auto numChildValues = static_cast<std::uint32_t>(parsedChildValues);
    if (numChildValues > DRW_Field::kMaxItems) {
      DRW_DBG("FIELD child value count out of range\n");
      // The object frame is already bounded and the shared body cursor has
      // validated the count word. Do not guess an array shape (real AC1021
      // FIELD records can carry producer-specific/undecodable child values);
      // retain the frame as an incomplete raw FIELD shell instead.
      return finishSoft();
    }

    m_childValues.clear();
    if (!DRW::reserve(m_childValues, static_cast<int>(numChildValues)))
      return fail();
    for (std::uint32_t i = 0; i < numChildValues; ++i) {
      dwgBuffer bodyProbe = bodyBuf->forkIndependent();
      dwgBuffer stringProbe = bodyStringBuf->forkIndependent();
      dwgBuffer *textProbe = version > DRW::AC1018 ? &stringProbe : &bodyProbe;
      ChildValue childValue;
      if (!readVariableTextWithinBounds(&bodyProbe, textProbe, version, bodyEnd,
                                        stringEnd, childValue.m_key))
        return fail();
      bool childHasHandle = false;
      const CadValueReadResult childResult =
          readCadValue(version, &bodyProbe, textProbe, bodyEnd, stringEnd,
                       childValue.m_value, childHasHandle);
      if (childResult == CadValueReadResult::Unsupported) {
        DRW_DBG("FIELD child value payload unsupported; keeping FIELD shell\n");
        return finishSoft();
      }
      if (childResult != CadValueReadResult::Ok ||
          childHasHandle != DRW_Field::cadValueHasDwgObjectHandle(
                                version, childValue.m_value) ||
          !bodyProbe.isGood() || !textProbe->isGood() ||
          !objectBodyFitsSize(currentObjectDwgBit(&bodyProbe), bodyEnd) ||
          !objectBodyFitsSize(currentObjectDwgBit(textProbe), stringEnd))
        return fail();
      *bodyBuf = bodyProbe;
      if (version > DRW::AC1018)
        *bodyStringBuf = stringProbe;
      m_childValues.push_back(std::move(childValue));
    }

    if (version > DRW::AC1018) {
      std::uint64_t bodyBit = currentObjectDwgBit(bodyBuf);
      bool bodyTailIsAlignment = bodyBit <= bodyEnd
          && bodyEnd - bodyBit < 8u;
      dwgBuffer padding = bodyBuf->forkIndependent();
      while (bodyTailIsAlignment && bodyBit < bodyEnd) {
        if (padding.getBit() != 0u || !padding.isGood()) {
          bodyTailIsAlignment = false;
          break;
        }
        bodyBit = currentObjectDwgBit(&padding);
      }
      if (!bodyTailIsAlignment) {
        DRW_DBG("FIELD has an unmodeled object-data tail; keeping raw shell; bits=");
        if (currentObjectDwgBit(bodyBuf) <= bodyEnd)
          DRW_DBG(static_cast<unsigned long long>(
              bodyEnd - currentObjectDwgBit(bodyBuf)));
        else
          DRW_DBG("invalid");
        DRW_DBG("\n");
        return finishSoft();
      }
    }

    if (!bodyFits())
        return fail();
    if (version > DRW::AC1018) {
        // Keep unexplained detached-string data raw. A short zero tail matches
        // current writer alignment; it does not prove semantic completeness.
        dwgBuffer stringTail = bodyStringBuf->forkIndependent();
        if (!consumeZeroPaddingWithinBounds(&stringTail, stringEnd, 7u)) {
            DRW_DBG("FIELD has unmodeled detached-string data; keeping raw shell\n");
            return finishSoft();
        }
    }
    *buf = *bodyBuf;
    if (stringBuf != buf)
        *stringBuf = *bodyStringBuf;

    dwgBuffer handleStorage = buf->forkIndependent();
    dwgBuffer *handleBuf = version > DRW::AC1018 ? &handleStorage : buf;
    std::uint64_t handleEndBit = 0;
    if (!getDwgHandleEndBit(version, *handleBuf, handleEndBit))
        return fail();
    seekObjectHandleStream(version, handleBuf, objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!handleBuf->isGood() ||
        !readObjectCommonHandles(handleBuf, version, handle, numReactors, xDictFlag,
                                 &parsedParentHandle, &parsedReactors,
                                 &parsedXDictHandle, handleEndBit))
      return fail();

    dwgBuffer fieldHandleBuffer = handleBuf->forkIndependent();
    if (valueHasHandle && !readCadValueHandle(version, &fieldHandleBuffer,
                                               handleEndBit, m_value))
      return fail();
    for (ChildValue &childValue : m_childValues) {
      const bool childHasHandle =
          DRW_Field::cadValueHasDwgObjectHandle(version, childValue.m_value);
      if (childHasHandle && !readCadValueHandle(version, &fieldHandleBuffer,
                                                handleEndBit,
                                                childValue.m_value))
        return fail();
    }

    std::vector<std::uint32_t> parsedChildHandles;
    if (!DRW::reserve(parsedChildHandles, static_cast<int>(numChildren)))
      return fail();
    std::vector<std::uint32_t> parsedObjectHandles;
    if (!DRW::reserve(parsedObjectHandles, static_cast<int>(numObjects)))
        return fail();
    const DwgReferencePolicy childPolicy =
        dwgReferencePolicy(version, DwgReferenceKind::ChildField);
    const DwgReferencePolicy objectPolicy =
        dwgReferencePolicy(version, DwgReferenceKind::Object);
    if (!childPolicy.hasHandleStreamSlot || !objectPolicy.hasHandleStreamSlot)
        return fail();
    for (std::uint32_t i = 0; i < numChildren; ++i) {
        dwgHandle childH;
        if (!readDwgObjectHandleWithinFrame(version, fieldHandleBuffer, true, childH))
            return fail();
        if (childH.ref == DRW::NoHandle ||
            childH.code != childPolicy.wireHandleCode)
            return fail();
        parsedChildHandles.push_back(childH.ref);
    }

    for (std::uint32_t i = 0; i < numObjects; ++i) {
        dwgHandle objectH;
        if (!readDwgObjectHandleWithinFrame(version, fieldHandleBuffer, true, objectH))
            return fail();
        if (objectH.ref == DRW::NoHandle ||
            objectH.code != objectPolicy.wireHandleCode)
            return fail();
        parsedObjectHandles.push_back(objectH.ref);
    }

    // Retain unclaimed handle tails as raw. ODA §20.1 permits arbitrary
    // values in the exact byte-alignment bits.
    if (version >= DRW::AC1015 &&
        !consumeObjectHandleAlignmentPaddingWithinBounds(&fieldHandleBuffer,
                                                         handleEndBit)) {
        // Earlier body and handle cursors alias. Restore the existing saved
        // pre-handle cursor before finishSoft checks and rereads common links.
        if (version < DRW::AC1021)
            *buf = handleStorage;
        return finishSoft();
    }

    if (!buf->isGood() || !stringBuf->isGood() || !fieldHandleBuffer.isGood())
        return fail();
    *handleBuf = fieldHandleBuffer;

    m_childHandles = std::move(parsedChildHandles);
    m_objectHandles = std::move(parsedObjectHandles);
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    m_dwgPayloadComplete = true;

    DRW_DBG("field evaluator: "); DRW_DBG(m_evaluatorId.c_str());
    DRW_DBG(" children: "); DRW_DBG(static_cast<int>(m_childHandles.size()));
    DRW_DBG(" objects: "); DRW_DBG(static_cast<int>(m_objectHandles.size()));
    DRW_DBG(" child values: "); DRW_DBG(static_cast<int>(m_childValues.size())); DRW_DBG("\n");
    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_FieldList::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    reset();
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    if (buf == nullptr || version < DRW::AC1015)
        return fail();

    try {
    dwgBuffer stringBuffer = *buf;
    bool ret = DRW_TableEntry::parseDwg(version, buf, &stringBuffer, bs);
    DRW_DBG("\n***************************** parsing FieldList ******************************\n");
    if (!ret)
        return fail();

    dwgBuffer bodyBuffer = *buf;
    dwgBuffer bodyStringBuffer = stringBuffer;
    dwgBuffer *bodyBuf = version > DRW::AC1018 ? &bodyBuffer : buf;
    dwgBuffer *bodyStringBuf = version > DRW::AC1018
        ? &bodyStringBuffer : buf;
    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, bodyStringBuffer, objSize, bodyEnd, stringEnd))
        return fail();

    std::int32_t parsedFieldCount = 0;
    bool parsedUnknown = false;
    if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, parsedFieldCount)
        || !readBitWithinBody(bodyBuf, version, bodyEnd, parsedUnknown)
        || parsedFieldCount < 0
        || static_cast<std::uint32_t>(parsedFieldCount) > DRW_Field::kMaxItems
        || !bodyBuf->isGood()
        || !bodyStringBuf->isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodyStringBuf), stringEnd))
        return fail();
    const auto numFields = static_cast<std::uint32_t>(parsedFieldCount);

    dwgBuffer handleBuffer = buf->forkIndependent();
    dwgBuffer *handleBuf = version > DRW::AC1018 ? &handleBuffer : buf;
    std::uint64_t handleEndBit = 0;
    if (!getDwgHandleEndBit(version, *handleBuf, handleEndBit))
        return fail();
    seekObjectHandleStream(version, handleBuf, objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!handleBuf->isGood()
        || !this->readDwgObjectCommonHandles(version, handleBuf, &parsedParentHandle, &parsedReactors, &parsedXDictHandle))
        return fail();

    if (static_cast<std::uint64_t>(numFields)
            > minimumHandleCountBudgetWithin(handleBuf, handleEndBit))
        return fail();

    std::vector<std::uint32_t> fieldHandles;
    if (!DRW::reserve(fieldHandles, static_cast<int>(numFields)))
        return fail();
    const DRW_Field::DwgReferencePolicy fieldPolicy =
        DRW_Field::dwgReferencePolicy(
            version, DRW_Field::DwgReferenceKind::FieldListMember);
    if (!fieldPolicy.hasHandleStreamSlot)
        return fail();
    for (std::uint32_t i = 0; i < numFields; ++i) {
        dwgHandle fieldH;
        if (!readDwgObjectHandleWithinFrame(version, *handleBuf, false, fieldH)
            || (fieldH.ref == DRW::NoHandle
                ? !fieldPolicy.allowsNull ||
                      fieldH.code != DRW::DwgNullReference || fieldH.size != 0
                : fieldH.code != fieldPolicy.wireHandleCode))
            return fail();
        fieldHandles.push_back(fieldH.ref);
    }
    if (!buf->isGood() || !bodyStringBuf->isGood() || !handleBuf->isGood())
        return fail();

    m_unknown = parsedUnknown ? 1 : 0;
    m_fieldHandles = std::move(fieldHandles);
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    m_dwgEntriesComplete = true;
    DRW_DBG("fieldlist fields: "); DRW_DBG(static_cast<int>(m_fieldHandles.size())); DRW_DBG("\n");
    return buf->isGood() ? true : fail();
    } catch (...) {
        return fail();
    }
}

// DATATABLE (AcDbDataTable) — ODA / libreDWG dwg2.spec DATATABLE, cross-checked
// against dwgTs parseDataTable.  Layout (both oracles agree):
//   BS flags; BL num_cols; BL num_rows; T table_name;
//   REPEAT num_cols { BL type; T text; REPEAT num_rows { BL data_long;
//                                                        BD data_double;
//                                                        T data_string } }
// The body is a DEBUG_CLASS in libreDWG ("(varies) TODO"): its cell layout is
// only partially documented. Decode the reliable prefix first, then walk the
// body only through bounded primitive/string readers. A count or budget that
// ends on a record boundary can gracefully degrade to the raw shelf; an
// incomplete primitive or string fails closed so the caller cannot publish a
// desynchronized record.
bool DRW_DataTable::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    reset();
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    if (buf == nullptr)
        return fail();
    try {
    dwgBuffer sBuff = *buf;
    dwgBuffer *sBuf = buf;
    if (version > DRW::AC1018)     // 2007+ keep strings in a separate stream
        sBuf = &sBuff;
    bool ret = DRW_TableEntry::parseDwg(version, buf, sBuf, bs);
    DRW_DBG("\n***************************** parsing DataTable ******************************\n");
    if (!ret)
        return fail();

    std::uint32_t bodyEnd = objSize;
    std::uint32_t stringEnd = objSize;
    if (version > DRW::AC1018 && objSize != 0) {
        std::uint64_t stringStartBit = 0;
        std::uint64_t stringEndBit = 0;
        if (!buf->getR2007StringStreamBounds(objSize, stringStartBit,
                                              stringEndBit)
            || stringStartBit > objSize || stringEndBit > objSize
            || currentObjectDwgBit(sBuf) != stringStartBit) {
            return fail();
        }
        bodyEnd = static_cast<std::uint32_t>(stringStartBit);
        stringEnd = static_cast<std::uint32_t>(stringEndBit);
    }
    auto finishSoft = [&]() {
        if (!buf->isGood() || !sBuf->isGood()
            || !objectBodyFitsSize(currentObjectDwgBit(buf), bodyEnd)
            || !objectBodyFitsSize(currentObjectDwgBit(sBuf), stringEnd))
            return fail();
        dwgBuffer handleBuffer = buf->forkIndependent();
        dwgBuffer *handleBuf = version > DRW::AC1018
            ? &handleBuffer : buf;
        seekObjectHandleStream(version, handleBuf, objSize);
        std::uint32_t parsedParentHandle = 0;
        std::vector<std::uint32_t> parsedReactors;
        std::uint32_t parsedXDictHandle = 0;
        if (!handleBuf->isGood()
            || !this->readDwgObjectCommonHandles(version, handleBuf, &parsedParentHandle, &parsedReactors, &parsedXDictHandle))
            return fail();
        parentHandle = parsedParentHandle;
        reactorHandles = std::move(parsedReactors);
        xDictHandle = parsedXDictHandle;
        return true;
    };

    const auto readText = [version, buf, sBuf, bodyEnd, stringEnd](UTF8STRING& value) {
        return readVariableTextWithinBounds(buf, sBuf, version, bodyEnd,
                                            stringEnd, value);
    };
    std::int32_t parsedFlags = 0;
    const auto readLong = [version, buf, bodyEnd](std::int32_t& value) {
        return readBitLongWithinBody(buf, version, bodyEnd, value);
    };
    if (!readBitShortWithinBody(buf, version, bodyEnd, parsedFlags))
        return fail();
    std::int32_t rawCols = 0;
    std::int32_t rawRows = 0;
    if (!readLong(rawCols) || !readLong(rawRows)
        || !readText(tableName))
        return fail();
    flags = parsedFlags;

    columnCount = rawCols < 0 ? 0 : rawCols;
    rowCount = rawRows < 0 ? 0 : rawRows;

    // Bound both counts before the body walk.  isValidAssocCount rejects
    // negatives and absurd counts (>100000) that a corrupt/misaligned body
    // would otherwise turn into an unbounded loop.  Prefix stays decoded.
    if (!isValidAssocCount(columnCount) || !isValidAssocCount(rowCount)) {
        DRW_DBG("DATATABLE column/row count out of range; keeping shell\n");
        return finishSoft();
    }

    const auto bodyFits = [buf, sBuf, bodyEnd, stringEnd]() {
        return objectBodyFitsSize(currentObjectDwgBit(buf), bodyEnd)
            && objectBodyFitsSize(currentObjectDwgBit(sBuf), stringEnd);
    };
    const auto bodyHasBits = [buf, version, bodyEnd](std::uint64_t minimumBits) {
        return dictionaryBitRangeAvailable(buf, version, bodyEnd,
                                           minimumBits);
    };
    // A column needs at least one compressed BL in the data stream. Each row
    // needs a BL and a BD there; use this lower bound before nested reserves.
    // The actual text payload remains validated by the stream readers below.
    std::uint64_t bodyRecordBudget =
        minimumObjectRecordBudget(buf, bodyEnd);
    if (static_cast<std::uint64_t>(columnCount) > bodyRecordBudget)
        return finishSoft();
    bodyRecordBudget -= static_cast<std::uint64_t>(columnCount);
    columns.clear();
    if (!DRW::reserve(columns, columnCount))
        return fail();
    for (std::int32_t c = 0;
         c < columnCount && buf->isGood() && bodyHasBits(2); ++c) {
        Column col;
        if (!readLong(col.type) || !readText(col.text))
            return fail();
        if (static_cast<std::uint64_t>(rowCount) > bodyRecordBudget / 2u)
            return finishSoft();
        bodyRecordBudget -= static_cast<std::uint64_t>(rowCount) * 2u;
        if (!DRW::reserve(col.rows, rowCount))
            return fail();
        for (std::int32_t r = 0;
             r < rowCount && buf->isGood() && bodyHasBits(4); ++r) {
            Row row;
            if (!readLong(row.dataLong)
                || !readBitDoubleWithinBody(buf, version, bodyEnd,
                                             row.dataDouble)
                || !std::isfinite(row.dataDouble)
                || !readText(row.dataString))
                return fail();
            col.rows.push_back(std::move(row));
        }
        columns.push_back(std::move(col));
    }

    // A variable DATATABLE body may end before all declared cells. Preserve
    // the decoded prefix, but never let the primary cursor cross its object
    // boundary while locating the common handle stream.
    if (!buf->isGood() || !sBuf->isGood())
        return fail();
    if (!bodyFits())
        return finishSoft();

    DRW_DBG("datatable flags: "); DRW_DBG(flags);
    DRW_DBG(" cols: "); DRW_DBG(columnCount);
    DRW_DBG(" rows: "); DRW_DBG(rowCount);
    DRW_DBG(" name: "); DRW_DBG(tableName.c_str()); DRW_DBG("\n");

    dwgBuffer handleBuffer = buf->forkIndependent();
    dwgBuffer *handleBuf = version > DRW::AC1018 ? &handleBuffer : buf;
    seekObjectHandleStream(version, handleBuf, objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!handleBuf->isGood()
        || !this->readDwgObjectCommonHandles(version, handleBuf, &parsedParentHandle, &parsedReactors, &parsedXDictHandle))
        return fail();
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    return true;
    } catch (...) {
        return fail();
    }
}

// DATATABLE's DXF representation is substantially more descriptive than its
// partially documented DWG body. Keep the typed projection deliberately
// literal: the type/name pair starts a column, its supported scalar group
// supplies ordered row values, and group 360 handles are retained separately
// for later graph resolution. Unknown semantic relationships are not inferred.
bool DRW_DataTable::isDxfPayloadWritable() const noexcept {
    if (columnCount < 0 || rowCount < 0
        || static_cast<std::size_t>(columnCount)
            > dwgSafety::MaxOwnedObjectCount
        || static_cast<std::size_t>(rowCount)
            > dwgSafety::MaxOwnedObjectCount
        || static_cast<std::size_t>(columnCount) != columns.size()
        || rowHandles.size() != static_cast<std::size_t>(rowCount))
        return false;
    for (const auto& column : columns) {
        if ((column.type != 1 && column.type != 2 && column.type != 6)
            || column.rows.size() != static_cast<std::size_t>(rowCount))
            return false;
        for (const auto& row : column.rows)
            if (column.type == 2 && !std::isfinite(row.dataDouble))
                return false;
    }
    for (const auto handle : rowHandles)
        if (handle == 0u || handle == DRW::NoHandle)
            return false;
    return true;
}

bool DRW_DataTable::parseCode(int code,
                              const std::unique_ptr<dxfReader>& reader) {
    if (!reader)
        return false;
    try {
        const auto readString = [this, &reader](UTF8STRING& destination) {
            if (!reader->chargeTypedVariantNode())
                return false;
            UTF8STRING value = reader->getUtf8String();
            if (value.size() > std::numeric_limits<std::size_t>::max()
                                   - dxfRetainedStringBytes
                || !retainDxfReadBytes(dxfRetainedStringLease,
                                       reader->retainedByteBudget(),
                                       value.size()))
                return false;
            dxfRetainedStringBytes += value.size();
            destination = std::move(value);
            return true;
        };
        switch (code) {
        case 70:
            if ((dxfSeenFields & 0x01u) != 0u) {
                dxfProjectionComplete = false;
                return true;
            }
            flags = reader->getInt32();
            dxfSeenFields |= 0x01u;
            return true;
        case 90:
            if ((dxfSeenFields & 0x02u) != 0u) {
                dxfProjectionComplete = false;
                return true;
            }
            columnCount = reader->getInt32();
            dxfSeenFields |= 0x02u;
            return columnCount >= 0
                && static_cast<std::size_t>(columnCount)
                       <= dwgSafety::MaxOwnedObjectCount;
        case 91:
            if ((dxfSeenFields & 0x04u) != 0u) {
                dxfProjectionComplete = false;
                return true;
            }
            rowCount = reader->getInt32();
            dxfSeenFields |= 0x04u;
            return rowCount >= 0
                && static_cast<std::size_t>(rowCount)
                       <= dwgSafety::MaxOwnedObjectCount;
        case 1:
            if ((dxfSeenFields & 0x08u) != 0u) {
                dxfProjectionComplete = false;
                return true;
            }
            if (!readString(tableName))
                return false;
            dxfSeenFields |= 0x08u;
            return true;
        case 92: {
            if (columns.size() >= dwgSafety::MaxOwnedObjectCount)
                return false;
            if (!dxfColumnNameSeen.empty()
                && !dxfColumnNameSeen.back())
                dxfProjectionComplete = false;
            Column column;
            column.type = reader->getInt32();
            if (column.type != 1 && column.type != 2 && column.type != 6)
                dxfProjectionComplete = false;
            columns.push_back(std::move(column));
            dxfColumnNameSeen.push_back(false);
            dxfColumn = static_cast<int>(columns.size() - 1u);
            return true;
        }
        case 2:
            if (dxfColumn < 0
                || static_cast<std::size_t>(dxfColumn) >= columns.size()
                || static_cast<std::size_t>(dxfColumn)
                       >= dxfColumnNameSeen.size())
                return false;
            if (dxfColumnNameSeen[static_cast<std::size_t>(dxfColumn)]) {
                dxfProjectionComplete = false;
                return true;
            }
            if (!readString(columns[static_cast<std::size_t>(dxfColumn)].text))
                return false;
            dxfColumnNameSeen[static_cast<std::size_t>(dxfColumn)] = true;
            return true;
        case 40:
        case 93:
        case 3: {
            if (dxfColumn < 0
                || static_cast<std::size_t>(dxfColumn) >= columns.size())
                return false;
            auto& column = columns[static_cast<std::size_t>(dxfColumn)];
            const bool typeMatches = (column.type == 2 && code == 40)
                || (column.type == 1 && code == 93)
                || (column.type == 6 && code == 3);
            if (!typeMatches) {
                dxfProjectionComplete = false;
                return true;
            }
            if (column.rows.size() >= dwgSafety::MaxOwnedObjectCount
                || dxfStoredCellCount >= dwgSafety::MaxOwnedObjectCount
                || (rowCount >= 0
                    && column.rows.size() >= static_cast<std::size_t>(rowCount))) {
                dxfProjectionComplete = false;
                return true;
            }
            Row row;
            if (code == 40) {
                const double value = reader->getDouble();
                if (!std::isfinite(value)) {
                    dxfProjectionComplete = false;
                    return true;
                }
                row.dataDouble = value;
            } else if (code == 93) {
                row.dataLong = reader->getInt32();
            } else if (!readString(row.dataString)) {
                return false;
            }
            column.rows.push_back(std::move(row));
            ++dxfStoredCellCount;
            return true;
        }
        case 360: {
            if (!reader->isValidHandleString())
                return false;
            if (rowHandles.size() >= dwgSafety::MaxOwnedObjectCount
                || (rowCount >= 0
                    && rowHandles.size() >= static_cast<std::size_t>(rowCount))) {
                dxfProjectionComplete = false;
                return true;
            }
            const std::uint32_t target = reader->getHandleString();
            if (target == 0u || target == DRW::NoHandle
                || target == handle
                || target == static_cast<std::uint32_t>(parentHandle)
                || !dxfRowHandleSet.insert(target).second) {
                dxfProjectionComplete = false;
            }
            rowHandles.push_back(target);
            return true;
        }
        default: {
            if (DRW_TableEntry::parseCode(code, reader))
                return true;
            dxfProjectionComplete = false;
            return true;
        }
        }
    } catch (...) {
        return false;
    }
}

bool DRW_RasterVariables::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    switch (code) {
    case 90:
        m_classVersion = reader->getInt32();
        break;
    case 70:
        m_imageFrame = reader->getInt32();
        break;
    case 71:
        m_imageQuality = reader->getInt32();
        break;
    case 72:
        m_units = reader->getInt32();
        break;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
    return true;
}

bool DRW_RasterVariables::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    reset();
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    if (buf == nullptr)
        return fail();
    try {
    dwgBuffer stringBuffer = *buf;
    bool ret = DRW_TableEntry::parseDwg(version, buf, &stringBuffer, bs);
    DRW_DBG("\n***************************** parsing RasterVariables ************************\n");
    if (!ret)
        return fail();

    std::int32_t parsedClassVersion = 0;
    std::int32_t parsedImageFrame = 0;
    std::int32_t parsedImageQuality = 0;
    std::int32_t parsedUnits = 0;
    dwgBuffer bodyBuffer = *buf;
    dwgBuffer bodyStringBuffer = stringBuffer;
    dwgBuffer *bodyBuf = version > DRW::AC1018 ? &bodyBuffer : buf;
    dwgBuffer *bodyStringBuf = version > DRW::AC1018
        ? &bodyStringBuffer : buf;
    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, bodyStringBuffer, objSize, bodyEnd, stringEnd))
        return fail();
    if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, parsedClassVersion)
        || !readBitShortWithinBody(bodyBuf, version, bodyEnd, parsedImageFrame)
        || !readBitShortWithinBody(bodyBuf, version, bodyEnd, parsedImageQuality)
        || !readBitShortWithinBody(bodyBuf, version, bodyEnd, parsedUnits)
        || !bodyBuf->isGood()
        || !bodyStringBuf->isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodyStringBuf), stringEnd))
        return fail();

    dwgBuffer hBuff = *buf;
    dwgBuffer *hBuf = version > DRW::AC1018 ? &hBuff : buf;
    seekObjectHandleStream(version, hBuf, objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!hBuf->isGood()
        || !this->readDwgObjectCommonHandles(version, hBuf, &parsedParentHandle, &parsedReactors, &parsedXDictHandle)
        || !buf->isGood() || !hBuf->isGood())
        return fail();

    m_classVersion = parsedClassVersion;
    m_imageFrame = parsedImageFrame;
    m_imageQuality = parsedImageQuality;
    m_units = parsedUnits;
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;

    DRW_DBG("raster variables classVersion: "); DRW_DBG(m_classVersion);
    DRW_DBG(" frame: "); DRW_DBG(m_imageFrame);
    DRW_DBG(" quality: "); DRW_DBG(m_imageQuality);
    DRW_DBG(" units: "); DRW_DBG(m_units); DRW_DBG("\n");
    return true;
    } catch (...) {
        return fail();
    }
}
