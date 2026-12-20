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
#include "drw_object_parse_failure.h"
#include "intern/dxfretainedfields.h"

using drw_detail::currentObjectDwgBit;
using drw_detail::objectBodyFitsSize;
using drw_detail::objectCurrentBit;
using drw_detail::objectHandleStreamEndBit;
using drw_detail::readBitDoubleWithinBody;
using drw_detail::readBitLongWithinBody;
using drw_detail::readBitShortWithinBody;
using drw_detail::readBitWithinBody;
using drw_detail::readBoundedObjectHandle;
using drw_detail::readBoundedObjectHandleList;
using drw_detail::readCmColorWithinBounds;
using drw_detail::readObjectCommonHandles;
using drw_detail::readRawCharWithinBody;
using drw_detail::readRawLong32WithinBody;
using drw_detail::readSBitShortWithinBody;
using drw_detail::readTableEntryXrefFlagsWithinBody;
using drw_detail::readVariableTextWithinBounds;
using drw_detail::resolveR2007StreamBounds;
using drw_detail::seekObjectHandleStream;
using drw_detail::validR2007DwgCmcMetadata;

namespace {

// DXF group-code angles are represented in degrees.  The DWG DIMJOGANG
// scalar uses the radians representation used by the DWG API value.
constexpr double kDimstyleRadiansToDegrees =
    57.295779513082320876798154814105;

bool dimstyleColorHasDxfProjection(
        const DRW_DwgCmcColorMetadata& metadata,
        std::uint32_t color) noexcept {
    if (color > 256u)
        return false;
    if (!metadata.present)
        return !metadata.hasRgb && metadata.rgb24 == -1
            && metadata.flags == 0u && metadata.rawIndex == 0u
            && metadata.colorName.empty() && metadata.bookName.empty();
    if (!validR2007DwgCmcMetadata(metadata) || metadata.hasRgb
        || metadata.rgb24 != -1 || metadata.flags != 0u
        || !metadata.colorName.empty() || !metadata.bookName.empty())
        return false;
    switch (metadata.method) {
    case dwgColor::BYLAYER:
        return color == 256u;
    case dwgColor::BYBLOCK:
        return color == 0u;
    case dwgColor::ACIS:
        return color >= 1u && color <= 255u;
    default:
        return false;
    }
}

} // namespace

void populateVbaProjectSectionView(DRW_RawDwgSection& section) {
    section.m_hasVbaProjectView = false;
    section.m_vbaProject = {};
    if (section.m_name != "AcDb:VBAProject")
        return;

    const std::size_t headerSize = std::min<std::size_t>(16,
                                                          section.m_data.size());
    if (headerSize > static_cast<std::size_t>(std::numeric_limits<int>::max())
        || !DRW::resize(section.m_vbaProject.m_header,
                        static_cast<int>(headerSize)))
        return;
    std::copy_n(section.m_data.cbegin(), headerSize,
                section.m_vbaProject.m_header.begin());

    const bool hasTrailingValue = section.m_data.size() >= headerSize + 4;
    const std::size_t trailingOffset = hasTrailingValue
        ? section.m_data.size() - 4
        : section.m_data.size();
    const std::size_t projectDataSize = trailingOffset - headerSize;
    if (projectDataSize > static_cast<std::size_t>(std::numeric_limits<int>::max())
        || !DRW::resize(section.m_vbaProject.m_projectData,
                        static_cast<int>(projectDataSize)))
        return;
    std::copy_n(section.m_data.cbegin() + static_cast<std::ptrdiff_t>(headerSize),
                projectDataSize,
                section.m_vbaProject.m_projectData.begin());
    if (hasTrailingValue) {
        const std::uint32_t raw =
            static_cast<std::uint32_t>(section.m_data[trailingOffset])
            | (static_cast<std::uint32_t>(section.m_data[trailingOffset + 1])
               << 8)
            | (static_cast<std::uint32_t>(section.m_data[trailingOffset + 2])
               << 16)
            | (static_cast<std::uint32_t>(section.m_data[trailingOffset + 3])
               << 24);
        section.m_vbaProject.m_trailingValue = raw <= 0x7fffffffU
            ? static_cast<std::int32_t>(raw)
            : static_cast<std::int32_t>(
                  static_cast<std::int64_t>(raw) - 0x100000000LL);
        section.m_vbaProject.m_hasTrailingValue = true;
    }
    section.m_hasVbaProjectView = true;
}

//! Base class for tables entries
/*!
*  Base class for tables entries
*  @author Rallaz
*/
bool DRW_TableEntry::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    try {
    const bool coordinate = (code >= 1010 && code <= 1013)
        || (code >= 1020 && code <= 1023) || (code >= 1030 && code <= 1033);
    if (!coordinate || !reader->followsXdataPointComponent()) {
        if (curr != nullptr)
            DRW_DBG("WARNING: incomplete table XDATA point retained with zero defaults\n");
        curr = nullptr;
        currCoordMask = 0;
    }
    switch (code) {
    case DRW::dxfCode::HANDLE:
        if (!reader->isValidHandleString() || !reader->registerSelfHandle())
            return false;
        handle = reader->getHandleString();
        break;
    case DRW::dxfCode::OWNER_HANDLE:
        parentHandle = reader->getHandleString();
        break;
    case 2:
        if (!replaceDxfReadRetainedString(reader, m_dxfRetainedStringLease,
                                          m_dxfRetainedNameBytes, name,
                                          reader->getUtf8String()))
            return false;
        break;
    case 70:
        flags = reader->getInt32();
        break;
    case 102:
        return parseDxfGroups(code, reader);
    case 1000:
    case 1001:
    case 1002:
    case 1003:
    case 1004:
    case 1005:
        if (!reader->chargeTypedVariantNode())
            return false;
        {
            DxfReadRetainedLeaseCheckpoint retainedCheckpoint(
                m_dxfRetainedStringLease);
            std::string value = reader->takeString();
            if (!retainDxfReadBytes(m_dxfRetainedStringLease,
                                    reader->retainedByteBudget(), value.size()))
                return false;
            if (!appendExtData(std::make_unique<DRW_Variant>(
                    code, std::move(value))))
                return false;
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
        // Preserve legacy out-of-order components, but never overwrite an
        // earlier tuple, merge different coordinate roles, or cross an APPID.
        // Incomplete/duplicate components remain bounded zero-filled tuples
        // under tolerant reading, with a diagnostic trace instead of a new
        // record-level rejection policy.
        if (curr == nullptr || curr->code() != pointCode
            || (currCoordMask & present) != 0) {
            if (curr != nullptr || component != 0)
                DRW_DBG("WARNING: unordered/incomplete table XDATA point retained\n");
            if (!reader->chargeTypedVariantNode())
                return false;
            auto value = std::make_unique<DRW_Variant>(
                pointCode, DRW_Coord(0.0, 0.0, 0.0));
            curr = value.get();
            currCoordMask = 0;
            if (!appendExtData(std::move(value))) {
                curr = nullptr;
                return false;
            }
        }
        if (component == 0)
            curr->setCoordX(reader->getDouble());
        else if (component == 1)
            curr->setCoordY(reader->getDouble());
        else
            curr->setCoordZ(reader->getDouble());
        currCoordMask |= present;
        if (currCoordMask == 7) {
            curr = nullptr;
            currCoordMask = 0;
        }
        break;
    }
    case 1040:
    case 1041:
    case 1042:
        if (!reader->chargeTypedVariantNode())
            return false;
        if (!appendExtData(std::make_unique<DRW_Variant>(code, reader->getDouble())))
            return false;
        break;
    case 1070:
    case 1071:
        if (!reader->chargeTypedVariantNode())
            return false;
        if (!appendExtData(std::make_unique<DRW_Variant>(code, reader->getInt32())))
            return false;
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

bool DRW_TableEntry::replaceDxfRetainedStringField(
    const std::unique_ptr<dxfReader>& reader, std::size_t& ownerBytes,
    std::string& destination, std::string value) {
    return replaceDxfReadRetainedString(
        reader, m_dxfRetainedStringLease, ownerBytes, destination,
        std::move(value));
}

bool DRW_TableEntry::replaceDxfRetainedStringBytes(
    const std::unique_ptr<dxfReader>& reader, std::size_t& ownerBytes,
    std::size_t newOwnerBytes) {
    return dxfRetained::replaceDxfRetainedStringBytes(
        reader, m_dxfRetainedStringLease, ownerBytes, newOwnerBytes);
}

bool DRW_TableEntry::appendDxfRetainedStringField(
    const std::unique_ptr<dxfReader>& reader, std::size_t& ownerBytes,
    std::vector<std::string>& destination, std::string value) {
    return dxfRetained::appendDxfRetainedStringField(
        reader, m_dxfRetainedStringLease, ownerBytes, destination,
        std::move(value));
}

bool DRW_TableEntry::retainDxfRetainedStringBytes(
    const std::unique_ptr<dxfReader>& reader, std::size_t& ownerBytes,
    std::size_t valueBytes) {
    if (reader == nullptr)
        return false;
    const auto budget = reader->retainedByteBudget();
    if (budget != nullptr
        && valueBytes > (std::numeric_limits<std::size_t>::max)()
            - ownerBytes) {
        budget->reject();
        return false;
    }

    DxfReadRetainedLeaseCheckpoint checkpoint(m_dxfRetainedStringLease);
    if (!retainDxfReadBytes(m_dxfRetainedStringLease, budget, valueBytes))
        return false;
    if (budget != nullptr)
        ownerBytes += valueBytes;
    checkpoint.commit();
    return true;
}

bool DRW_TableEntry::replaceDxfRetainedNameField(
    const std::unique_ptr<dxfReader>& reader, std::string value) {
    return replaceDxfRetainedStringField(
        reader, m_dxfRetainedNameBytes, name, std::move(value));
}

bool DRW_TableEntry::replaceDxfRetainedNameAndStringField(
    const std::unique_ptr<dxfReader>& reader,
    std::size_t& secondaryOwnerBytes, std::string& secondaryDestination,
    std::string nameValue, std::string secondaryValue) {
    if (reader == nullptr)
        return false;

    const std::size_t maxBytes = (std::numeric_limits<std::size_t>::max)();
    if (m_dxfRetainedNameBytes > maxBytes - secondaryOwnerBytes) {
        const auto budget = reader->retainedByteBudget();
        if (budget != nullptr)
            budget->reject();
        return false;
    }
    const std::size_t oldOwnerBytes =
        m_dxfRetainedNameBytes + secondaryOwnerBytes;
    if (nameValue.size() > maxBytes - secondaryValue.size()) {
        const auto budget = reader->retainedByteBudget();
        if (budget != nullptr)
            budget->reject();
        return false;
    }
    const std::size_t newOwnerBytes =
        nameValue.size() + secondaryValue.size();

    if (oldOwnerBytes != 0u) {
        if (m_dxfRetainedStringLease == nullptr
            || oldOwnerBytes > m_dxfRetainedStringLease->bytes()) {
            const auto budget = reader->retainedByteBudget();
            if (budget != nullptr)
                budget->reject();
            return false;
        }
    }

    DxfReadRetainedLeaseCheckpoint checkpoint(m_dxfRetainedStringLease);
    if (!retainDxfReadBytes(m_dxfRetainedStringLease,
                            reader->retainedByteBudget(), newOwnerBytes))
        return false;
    if (oldOwnerBytes != 0u
        && !m_dxfRetainedStringLease->resizeTo(
            m_dxfRetainedStringLease->bytes() - oldOwnerBytes))
        return false;

    const std::size_t nameBytes = nameValue.size();
    const std::size_t secondaryBytes = secondaryValue.size();
    name.swap(nameValue);
    secondaryDestination.swap(secondaryValue);
    const bool budgeted = reader->retainedByteBudget() != nullptr;
    m_dxfRetainedNameBytes = budgeted ? nameBytes : 0u;
    secondaryOwnerBytes = budgeted ? secondaryBytes : 0u;
    checkpoint.commit();
    return true;
}

bool DRW_TableEntry::releaseDxfRetainedStringBytes(
    std::size_t bytes) noexcept {
    if (bytes == 0u)
        return true;
    if (m_dxfRetainedStringLease == nullptr
        || bytes > m_dxfRetainedStringLease->bytes()) {
        if (m_dxfRetainedStringLease != nullptr
            && m_dxfRetainedStringLease->budget() != nullptr)
            m_dxfRetainedStringLease->budget()->reject();
        return false;
    }
    return m_dxfRetainedStringLease->resizeTo(
        m_dxfRetainedStringLease->bytes() - bytes);
}

bool DRW_TableEntry::parseDxfGroups(int code,
                                    const std::unique_ptr<dxfReader>& reader) {
    return dxfRetained::readApplicationGroup(code, reader, m_dxfRetainedStringLease,
                                             appData, reactorHandles, xDictHandle);
}


bool DRW_TableEntry::readDwgNameWithSource(DRW::Version version,
    dwgBuffer* bodyBuf, dwgBuffer* stringBuf, std::uint32_t bodyEnd,
    std::uint32_t stringEnd, std::int16_t encodedType, std::int16_t expectedType,
    std::uint32_t handle, UTF8STRING& parsedName,
    std::shared_ptr<const DRW_DwgTableNameSource>& sourceResult) {
    sourceResult.reset();
    parsedName.clear();
    if (bodyBuf == nullptr || stringBuf == nullptr)
        return false;
    dwgBuffer nameSource = stringBuf->forkIndependent();
    const auto nameStartBit = currentObjectDwgBit(&nameSource);
    std::uint32_t nameIssues = 0u;
    {
        // Isolate this field even if a common EED string already raised the
        // same bit. A before/after bitwise delta would silently miss it.
        struct NameIssueScope {
            DRW_TextCodec* codec;
            std::uint32_t previous;
            explicit NameIssueScope(DRW_TextCodec* value) : codec(value),
                previous(value ? value->accumulatedDecodeIssues() : 0u) {
                if (codec) codec->resetAccumulatedDecodeIssues();
            }
            ~NameIssueScope() { if (codec) codec->mergeDecodeIssues(previous); }
        } observations(stringBuf->decoder);
        if (!readVariableTextWithinBounds(bodyBuf, stringBuf, version,
                                          bodyEnd, stringEnd, parsedName))
            return false;
        if (observations.codec) {
            nameIssues = observations.codec->accumulatedDecodeIssues();
            if (version <= DRW::AC1018) {
                // Even an empty/ASCII name carries its legacy source-profile
                // uncertainty. Converter observations otherwise report these
                // selection issues only after consuming non-ASCII bytes.
                using Issue = DRW::DxfTextIssue;
                switch (observations.codec->declaredCodePageSelection().kind) {
                case DRW_CodePageKind::Unknown:
                    nameIssues |= DRW::dxfTextIssueMask(Issue::UnknownCodePage); break;
                case DRW_CodePageKind::Unavailable:
                    nameIssues |= DRW::dxfTextIssueMask(Issue::UnavailableCodePage); break;
                case DRW_CodePageKind::CompatibilityAlias:
                    nameIssues |= DRW::dxfTextIssueMask(Issue::CompatibilityCodePage); break;
                case DRW_CodePageKind::Unspecified:
                    nameIssues |= DRW::dxfTextIssueMask(Issue::UnspecifiedCodePage); break;
                default: break;
                }
                observations.codec->mergeDecodeIssues(nameIssues);
            }
        }
    }
    const auto nameEndBit = currentObjectDwgBit(stringBuf);
    const auto retainNameSource = [&]() {
        // BS-counted TV/TU fields are bounded by 65535 source units. Keep a
        // separate absolute retained-owner ceiling rather than copying an
        // entire surrounding object or trusting the decoded name's size.
        constexpr std::size_t maxBytes = 512u * 1024u;
        if (nameEndBit < nameStartBit
            || nameEndBit - nameStartBit > (131074u * 8u)
            || parsedName.size() > maxBytes)
            return false;
        auto source = std::make_shared<DRW_DwgTableNameSource>();
        source->handle = handle;
        source->version = version;
        source->name = parsedName;
        source->issues = nameIssues;
        source->startBit = nameStartBit;
        source->bitCount = nameEndBit - nameStartBit;
        dwgBuffer widthProbe = nameSource.forkIndependent();
        const auto units = source->bitCount != 0u ? widthProbe.getBitShort() : 0u;
        const bool canonicalWidth = source->bitCount != 0u && widthProbe.isGood()
            && currentObjectDwgBit(&widthProbe)
                + static_cast<std::uint64_t>(units) * (version > DRW::AC1018 ? 16u : 8u)
                == nameEndBit;
        if (stringBuf->decoder) {
            source->codePage = stringBuf->decoder->getCodePage();
            // A tolerant body parse under another fixed table type cannot
            // qualify the declared name profile.
            source->profileBound = encodedType == expectedType && canonicalWidth
                && stringBuf->decoder->hasSourceVersion()
                && stringBuf->decoder->getSourceVersion() == version
                && !stringBuf->decoder->isDxfFormat();
        }
        const auto bytes = static_cast<std::size_t>((source->bitCount + 7u) / 8u);
        if (source->codePage.size() > 128u
            || sizeof(DRW_DwgTableNameSource) + 2u * sizeof(void*) + source->name.size()
                + source->codePage.size() + bytes + 2u > maxBytes)
            return false;
        source->encodedField.resize(bytes, 0u);
        const auto whole = static_cast<std::size_t>(source->bitCount / 8u);
        for (std::size_t index = 0u; index < whole; ++index)
            source->encodedField[index] = nameSource.getRawChar8();
        for (unsigned bit = 0u; bit < source->bitCount % 8u; ++bit)
            source->encodedField[whole] |= static_cast<std::uint8_t>(
                nameSource.getBit() << (7u - bit));
        if (!nameSource.isGood() || currentObjectDwgBit(&nameSource) != nameEndBit)
            return false;
        sourceResult = std::move(source);
        return true;
    };

    return retainNameSource();
}

bool DRW_TableEntry::parseDwg(DRW::Version version, dwgBuffer *buf,
                              dwgBuffer *strBuf, std::uint32_t bs) {
    try {
        return parseDwgImpl(version, buf, strBuf, bs);
    } catch (...) {
        reset();
        if (buf != nullptr)
            buf->invalidate();
        if (strBuf != nullptr && strBuf != buf)
            strBuf->invalidate();
        return false;
    }
}

bool DRW_TableEntry::parseDwgImpl(DRW::Version version, dwgBuffer *buf,
                                  dwgBuffer *strBuf, std::uint32_t bs){
DRW_DBG("\n***************************** parsing table entry *********************************************\n");
    if (buf == nullptr || !buf->isGood()
        || (strBuf != nullptr && !strBuf->isGood()))
        return false;
    objSize=0;
    hasDsData=0;
    oType = buf->getObjType(version);
    if (!buf->isGood())
        return false;
    DRW_DBG("Object type: "); DRW_DBG(oType); DRW_DBG(", "); DRW_DBGH(oType);
    if (version > DRW::AC1014 && version < DRW::AC1024) {//2000 to 2007
        std::uint32_t parsedObjectSize = 0;
        if (!readRawLong32WithinBody(buf, version, 0, parsedObjectSize))
            return false;
        objSize = parsedObjectSize;  //RL 32bits object size in bits
        DRW_DBG(" Object size: "); DRW_DBG(objSize); DRW_DBG("\n");
    }
    if (version > DRW::AC1021) {//2010+
        handleStreamBitSize = bs;
        const std::uint64_t sizeBytes = buf->size();
        constexpr std::uint64_t maxObjectBytes =
            std::numeric_limits<std::uint32_t>::max() / 8u;
        if (sizeBytes > maxObjectBytes) {
            buf->invalidate();
            return false;
        }
        const std::uint64_t totalBits = sizeBytes * 8u;
        if (bs > totalBits) {
            buf->invalidate();
            return false;
        }
        // A non-empty frame must leave at least one bit for the object data
        // portion. DwgObjectFrame enforces the same invariant before typed
        // dispatch; keep direct object parsers fail-closed as well.
        if (sizeBytes != 0 && bs == totalBits) {
            buf->invalidate();
            return false;
        }
        objSize = static_cast<std::uint32_t>(totalBits - bs);
        DRW_DBG(" Object size: "); DRW_DBG(objSize); DRW_DBG("\n");
    }
    if (strBuf != nullptr && version > DRW::AC1018) {//2007+
        if (!strBuf->seekR2007StringStream(objSize))
            return false;
        DRW_DBG(" strBuf strbit pos 2007: "); DRW_DBG(strBuf->getPosition()); DRW_DBG(" strBuf bpos 2007: "); DRW_DBG(strBuf->getBitPos()); DRW_DBG("\n");
        DRW_DBG("strBuf start pos 2007: "); DRW_DBG(strBuf->getPosition()); DRW_DBG(" strBuf bpos 2007: "); DRW_DBG(strBuf->getBitPos()); DRW_DBG("\n");
    }

    std::uint64_t eedEndBit = std::numeric_limits<std::uint64_t>::max();
    if (version > DRW::AC1018 && strBuf != nullptr) {
        eedEndBit = currentObjectDwgBit(strBuf);
    } else if (version >= DRW::AC1015 && objSize != 0) {
        eedEndBit = objSize;
    }

    dwgBuffer handleProbe = buf->forkIndependent();
    dwgHandle ho;
    if (!readBoundedObjectHandle(handleProbe, 0, false, ho)) {
        buf->invalidate();
        return false;
    }
    *buf = handleProbe;
    handle = ho.ref;
    DRW_DBG("TableEntry Handle: "); DRW_DBGHL(ho.code, ho.size, ho.ref);
    std::vector<DwgEedChunk> eedChunks;
    if (!readDwgEed(version, *buf, eedChunks, eedEndBit)) {
        DRW_DBG("TableEntry EED parse failed for handle ");
        DRW_DBG(handle); DRW_DBG(" at bit ");
        DRW_DBG(buf->getPosition() * 8u + buf->getBitPos());
        DRW_DBG(" end="); DRW_DBG(eedEndBit); DRW_DBG("\n");
        return false;
    }
    if (!coalesceDwgEedChunksByApp(eedChunks))
        return false;
    std::vector<std::unique_ptr<DRW_Variant>> parsedExtData;
    std::vector<PendingHandleRef> parsedAppIdResolutions;
    std::vector<PendingHandleRef> parsedLayerRefResolutions;
    try {
        for (DwgEedChunk& chunk : eedChunks) {
            const std::size_t appIndex =
                extData.size() + parsedExtData.size();
            parsedExtData.push_back(
                std::make_unique<DRW_Variant>(1001, std::string{}));
            parsedAppIdResolutions.push_back({appIndex, chunk.appHandle});
            for (DRW_Variant& item : chunk.items) {
                parsedExtData.push_back(
                    std::make_unique<DRW_Variant>(std::move(item)));
            }
            for (const DwgEedHandleRef& ref : chunk.layerRefs) {
                parsedLayerRefResolutions.push_back(
                    {appIndex + 1 + ref.itemIndex, ref.handleRef});
            }
        }
    } catch (...) {
        return false;
    }
    if (version < DRW::AC1015) {//14-
        std::uint32_t parsedObjectSize = 0;
        if (!readRawLong32WithinBody(buf, version, 0, parsedObjectSize))
            return false;
        objSize = parsedObjectSize;  //RL 32bits size in bits
    }
    DRW_DBG(" objSize in bits: "); DRW_DBG(objSize);

    std::int32_t parsedNumReactors = 0;
    if (!readBitLongWithinBody(buf, version, objSize, parsedNumReactors)
        || !dwgSafety::validReactorCount(parsedNumReactors))
        return false;
    numReactors = parsedNumReactors;
    DRW_DBG(", numReactors: "); DRW_DBG(numReactors); DRW_DBG("\n");
    if (version > DRW::AC1015) {//2004+
        bool parsedXDictFlag = false;
        if (!readBitWithinBody(buf, version, objSize, parsedXDictFlag))
            return false;
        xDictFlag = parsedXDictFlag ? 1 : 0;
        DRW_DBG("xDictFlag: "); DRW_DBG(xDictFlag);
    }
    if (version > DRW::AC1024) {//2013+
        bool parsedHasDsData = false;
        if (!readBitWithinBody(buf, version, objSize, parsedHasDsData))
            return false;
        hasDsData = parsedHasDsData ? 1 : 0;
        DRW_DBG(" Have binary data: "); DRW_DBG(hasDsData); DRW_DBG("\n");
    }
    if (!buf->isGood())
        return false;

    const std::size_t oldExtDataSize = extData.size();
    const std::size_t oldAppResolutionSize =
        pendingAppIdResolutions.size();
    const std::size_t oldLayerResolutionSize =
        pendingLayerRefResolutions.size();
    const auto rollbackEed = [this, oldExtDataSize,
                              oldAppResolutionSize, oldLayerResolutionSize]() {
        while (extData.size() > oldExtDataSize) {
            delete extData.back();
            extData.pop_back();
        }
        pendingAppIdResolutions.resize(oldAppResolutionSize);
        pendingLayerRefResolutions.resize(oldLayerResolutionSize);
    };
    if (parsedExtData.size() > kMaxExtendedDataItems
        || extData.size() > kMaxExtendedDataItems
        || parsedExtData.size() > kMaxExtendedDataItems - extData.size())
        return false;
    try {
        for (auto& value : parsedExtData) {
            if (!appendExtData(std::move(value))) {
                rollbackEed();
                return false;
            }
        }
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

bool DRW_TableEntry::parseDwgCommonHandleData(
    DRW::Version version, dwgBuffer *buf, bool includeLegacyObjectSize,
    bool imageDefParentHardOwner) {
    if (buf == nullptr || !buf->isGood())
        return false;

    dwgBuffer handleBuffer = buf->forkIndependent();
    seekObjectHandleStream(version, &handleBuffer, objSize,
                           includeLegacyObjectSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!handleBuffer.isGood()
        || !this->readDwgObjectCommonHandles(version, &handleBuffer,
                                       &parsedParentHandle,
                                       &parsedReactors,
                                       &parsedXDictHandle,
                                       imageDefParentHardOwner)) {
        return false;
    }

    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    // R2007+ provides an independently bounded tail. Retaining legacy inline
    // tails as unknown keeps an opaque zero from becoming a no-link claim.
    commonLinkTailValidated = version > DRW::AC1018;
    return true;
}

bool DRW_TableEntry::readDwgObjectCommonHandles(
    DRW::Version version, dwgBuffer *buf, std::uint32_t *parentHandle,
    std::vector<std::uint32_t> *reactorHandles,
    std::uint32_t *xDictHandle,
    bool imageDefParentHardOwner, bool legacyDictionaryRoles) const {
    if (buf == nullptr)
        return false;
    std::uint64_t endBit = 0;
    if (!getDwgHandleEndBit(version, *buf, endBit))
        return false;
    const bool validateLegacyDictionaryGroupRoles =
        (version == DRW::AC1012 || version == DRW::AC1014)
        && (legacyDictionaryRoles || oType == DRW_Dictionary::kDwgFixedType
            || oType == DRW_Group::kDwgFixedType);
    // These public models retain object references as uint32_t. Do not let a
    // wider common-tail handle alias a different low-32-bit object.
    const bool requireRepresentableHandles =
        oType == DRW_Dictionary::kDwgFixedType
        || oType == DRW_Group::kDwgFixedType
        || legacyDictionaryRoles;
    return readObjectCommonHandles(buf, version, handle, numReactors, xDictFlag,
                                   parentHandle, reactorHandles, xDictHandle,
                                   endBit,
                                   validateLegacyDictionaryGroupRoles,
                                   imageDefParentHardOwner,
                                   oType == DRW::DwgDimStyleObjectType,
                                   requireRepresentableHandles);
}

bool DRW_TableEntry::getDwgHandleEndBit(
    DRW::Version version, const dwgBuffer& buf, std::uint64_t& endBit) const {
    return objectHandleStreamEndBit(buf, version, objSize,
                                    handleStreamBitSize, endBit);
}

bool DRW_TableEntry::readDwgObjectHandleWithinFrame(
    DRW::Version version, dwgBuffer& buf, bool offset,
    dwgHandle& value) const {
    std::uint64_t endBit = 0;
    return getDwgHandleEndBit(version, buf, endBit)
        && readBoundedObjectHandle(buf, handle, offset, value, endBit);
}

bool DRW_TableEntry::readDwgObjectHandleListWithinFrame(
    DRW::Version version, dwgBuffer& buf, std::int32_t count, bool offset,
    std::vector<std::uint32_t>* values) const {
    std::uint64_t endBit = 0;
    return getDwgHandleEndBit(version, buf, endBit)
        && readBoundedObjectHandleList(buf, handle, count, offset, values,
                                       endBit);
}

//! Class to handle dimstyle entries
/*!
*  Class to handle ldim style symbol table entries
*  @author Rallaz
*/
bool DRW_Dimstyle::canWriteDxfDimensionColors() const noexcept {
    return dimstyleColorHasDxfProjection(
               dimColorCmc[0], static_cast<std::uint32_t>(dimclrd))
        && dimstyleColorHasDxfProjection(
               dimColorCmc[1], static_cast<std::uint32_t>(dimclre))
        && dimstyleColorHasDxfProjection(
               dimColorCmc[2], static_cast<std::uint32_t>(dimclrt));
}

bool DRW_Dimstyle::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    // Older LibreCAD DXF writers used 347/348 for extension linetypes.
    constexpr std::uint16_t kDxfLegacyDimltex2 = 0x0800;
    const auto retainDxfHandle = [&reader](dwgHandle& target) {
        target = dwgHandle{};
        if (!reader->isValidHandleString())
            return;
        target.code = 5;
        target.ref = reader->getHandleString();
        target.ref64 = target.ref;
    };
    switch (code) {
    case 105:
        if (!reader->isValidHandleString())
            return false;
        handle = reader->getHandleString();
        break;
    case 3:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedTextBytes[0], dimpost,
                reader->getUtf8String()))
            return false;
        break;
    case 4:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedTextBytes[1], dimapost,
                reader->getUtf8String()))
            return false;
        break;
    case 5:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedTextBytes[2], dimblk,
                reader->getUtf8String()))
            return false;
        break;
    case 6:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedTextBytes[3], dimblk1,
                reader->getUtf8String()))
            return false;
        break;
    case 7:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedTextBytes[4], dimblk2,
                reader->getUtf8String()))
            return false;
        break;
    case 40:
        dimscale = reader->getDouble();
        break;
    case 41:
        dimasz = reader->getDouble();
        break;
    case 42:
        dimexo = reader->getDouble();
        break;
    case 43:
        dimdli = reader->getDouble();
        break;
    case 44:
        dimexe = reader->getDouble();
        break;
    case 45:
        dimrnd = reader->getDouble();
        break;
    case 46:
        dimdle = reader->getDouble();
        break;
    case 47:
        dimtp = reader->getDouble();
        break;
    case 48:
        dimtm = reader->getDouble();
        break;
    case 70:
        if ((m_dxfDimensionPresence & kDxfDxfEntryFlagsSeen) == 0) {
            // Autodesk defines the first occurrence as table-entry flags.
            m_dxfDimensionPresence |= kDxfDxfEntryFlagsSeen;
            return DRW_TableEntry::parseCode(code, reader);
        }
        // ezdxf documents a second R2007+ group 70 as the unofficial
        // DIMTFILLCLR ACI index. Preserve that peer profile, but reject older
        // files, out-of-range indices, and further occurrences rather than
        // guessing at additional meanings.
        if ((m_dxfDimensionPresence & kDxfDxfFillColorSeen) != 0
            || reader->getSourceVersion() < DRW::AC1021)
            return false;
        dimtfillclr = reader->getInt32();
        if (dimtfillclr < 0 || dimtfillclr > 256)
            return false;
        dimtfillclrRgb = -1;
        dimtfillclrMethod = 0;
        dimtfillclrFlags = 0;
        dimtfillclrRawIndex = 0;
        dimtfillclrName.clear();
        dimtfillclrBookName.clear();
        m_dxfDimensionPresence |= kDxfDxfFillColorSeen;
        break;
    case 69:
        dimtfill = reader->getInt32();
        if (dimtfill < 0 || dimtfill > 2)
            return false;
        break;
    case 49:
        dimfxl = reader->getDouble();
        break;
    case 50:
        dimjogang = reader->getDouble();
        if (!std::isfinite(dimjogang)
            || (dimjogang != 0.0
                && (dimjogang < 5.0 || dimjogang > 90.0)))
            return false;
        break;
    case 140:
        dimtxt = reader->getDouble();
        break;
    case 141:
        dimcen = reader->getDouble();
        break;
    case 142:
        dimtsz = reader->getDouble();
        break;
    case 143:
        dimaltf = reader->getDouble();
        break;
    case 144:
        dimlfac = reader->getDouble();
        break;
    case 145:
        dimtvp = reader->getDouble();
        break;
    case 146:
        dimtfac = reader->getDouble();
        break;
    case 147:
        dimgap = reader->getDouble();
        break;
    case 148:
        dimaltrnd = reader->getDouble();
        break;
    case 71:
        dimtol = reader->getInt32();
        break;
    case 72:
        dimlim = reader->getInt32();
        break;
    case 73:
        dimtih = reader->getInt32();
        break;
    case 74:
        dimtoh = reader->getInt32();
        break;
    case 75:
        dimse1 = reader->getInt32();
        break;
    case 76:
        dimse2 = reader->getInt32();
        break;
    case 77:
        dimtad = reader->getInt32();
        break;
    case 78:
        dimzin = reader->getInt32();
        break;
    case 79:
        dimazin = reader->getInt32();
        break;
    case 90:
        dimarcsym = reader->getInt32();
        if (dimarcsym < 0 || dimarcsym > 2)
            return false;
        break;
    case 170:
        dimalt = reader->getInt32();
        break;
    case 171:
        dimaltd = reader->getInt32();
        break;
    case 172:
        dimtofl = reader->getInt32();
        break;
    case 173:
        dimsah = reader->getInt32();
        break;
    case 174:
        dimtix = reader->getInt32();
        break;
    case 175:
        dimsoxd = reader->getInt32();
        break;
    case 176:
        dimclrd = reader->getInt32();
        dimColorCmc[0] = {};
        break;
    case 177:
        dimclre = reader->getInt32();
        dimColorCmc[1] = {};
        break;
    case 178:
        dimclrt = reader->getInt32();
        dimColorCmc[2] = {};
        break;
    case 179:
        dimadec = reader->getInt32();
        break;
    case 270:
        dimunit = reader->getInt32();
        m_dxfDimensionPresence |= kDxfLegacyDimunit;
        break;
    case 271:
        dimdec = reader->getInt32();
        break;
    case 272:
        dimtdec = reader->getInt32();
        break;
    case 273:
        dimaltu = reader->getInt32();
        break;
    case 274:
        dimalttd = reader->getInt32();
        break;
    case 275:
        dimaunit = reader->getInt32();
        break;
    case 276:
        dimfrac = reader->getInt32();
        m_dxfDimensionPresence |= kDxfModernDimfrac;
        break;
    case 277:
        dimlunit = reader->getInt32();
        m_dxfDimensionPresence |= kDxfModernDimlunit;
        break;
    case 278:
        dimdsep = reader->getInt32();
        break;
    case 279:
        dimtmove = reader->getInt32();
        m_dxfDimensionPresence |= kDxfModernDimtmove;
        break;
    case 280:
        dimjust = reader->getInt32();
        break;
    case 281:
        dimsd1 = reader->getInt32();
        break;
    case 282:
        dimsd2 = reader->getInt32();
        break;
    case 283:
        dimtolj = reader->getInt32();
        break;
    case 284:
        dimtzin = reader->getInt32();
        break;
    case 285:
        dimaltz = reader->getInt32();
        break;
    case 286:
        dimaltttz = reader->getInt32();
        break;
    case 287:
        dimfit = reader->getInt32();
        m_dxfDimensionPresence |= kDxfLegacyDimfit;
        break;
    case 288:
        dimupt = reader->getInt32();
        break;
    case 289:
        dimatfit = reader->getInt32();
        m_dxfDimensionPresence |= kDxfModernDimatfit;
        break;
    case 290:
        dimfxlon = reader->getInt32();
        if (dimfxlon != 0 && dimfxlon != 1)
            return false;
        break;
    case 292: // Legacy LibreCAD compatibility spelling.
    case 294: // LibreDWG compatibility spelling.
    case 295: {
        const int value = reader->getInt32();
        if (value < 0 || value > 1)
            return false;
        dimtxtdirection = value;
        break;
    }
    case 340:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedTextBytes[5], dimtxsty,
                reader->getUtf8String()))
            return false;
        retainDxfHandle(dimtxstyH);
        break;
    case 341:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedTextBytes[6], dimldrblk,
                reader->getUtf8String()))
            return false;
        retainDxfHandle(dimldrblkH);
        break;
    case 342:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedTextBytes[2], dimblk,
                reader->getUtf8String()))
            return false;
        retainDxfHandle(dimblkH);
        break;
    case 343:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedTextBytes[3], dimblk1,
                reader->getUtf8String()))
            return false;
        retainDxfHandle(dimblk1H);
        break;
    case 344:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedTextBytes[4], dimblk2,
                reader->getUtf8String()))
            return false;
        retainDxfHandle(dimblk2H);
        break;
    case 345:
        retainDxfHandle(dimltypeH);
        m_dxfDimensionPresence |= kDxfDxfDimltype;
        break;
    case 346:
        if ((m_dxfDimensionPresence & kDxfLegacyDimltex2) != 0)
            return false;
        retainDxfHandle(dimltex1H);
        m_dxfDimensionPresence |= kDxfDxfDimltex1;
        break;
    case 347:
        if ((m_dxfDimensionPresence & kDxfLegacyDimltex2) != 0) {
            retainDxfHandle(dimltex1H);
            m_dxfDimensionPresence |= kDxfDxfDimltex1;
        } else {
            retainDxfHandle(dimltex2H);
            m_dxfDimensionPresence |= kDxfDxfDimltex2;
        }
        break;
    case 348:
        // LibreCAD's older writer used 347/348 instead of 346/347. Do
        // not silently choose between conflicting modern and legacy pairs.
        if ((m_dxfDimensionPresence
             & (kDxfDxfDimltex1 | kDxfLegacyDimltex2)) != 0)
            return false;
        if ((m_dxfDimensionPresence & kDxfDxfDimltex2) != 0) {
            dimltex1H = dimltex2H;
            m_dxfDimensionPresence |= kDxfDxfDimltex1;
        }
        retainDxfHandle(dimltex2H);
        m_dxfDimensionPresence |= kDxfDxfDimltex2 | kDxfLegacyDimltex2;
        break;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }

    return true;
}

void DRW_Dimstyle::finalizeDxfDimensionVariables(
    DRW::Version sourceVersion) {
    m_dxfDimensionSourceVersion = sourceVersion;
    if (sourceVersion < DRW::AC1021) {
        m_dxfDimensionPresence &= 0x003Fu;
        dimltypeH = dimltex1H = dimltex2H = dwgHandle{};
    }
    const bool hasModernUnit =
        (m_dxfDimensionPresence
         & (kDxfModernDimfrac | kDxfModernDimlunit)) != 0;
    const bool hasModernFit =
        (m_dxfDimensionPresence
         & (kDxfModernDimatfit | kDxfModernDimtmove)) != 0;

    if (!hasModernUnit
        && (m_dxfDimensionPresence & kDxfLegacyDimunit) != 0) {
        const drwDimvarMigration::ModernDimensionUnit mapped =
            drwDimvarMigration::fromLegacyUnit(dimunit);
        dimlunit = mapped.linearUnit;
        dimfrac = mapped.fraction;
    }
    if (!hasModernFit
        && (m_dxfDimensionPresence & kDxfLegacyDimfit) != 0) {
        const drwDimvarMigration::ModernDimensionFit mapped =
            drwDimvarMigration::fromLegacyFit(dimfit);
        dimatfit = mapped.textArrowFit;
        dimtmove = mapped.textMove;
    }
}

bool DRW_Dimstyle::resolveLegacyDxfDimensionVariables(
    int& unit, int& fit) const {
    const bool hasModernUnit =
        (m_dxfDimensionPresence
         & (kDxfModernDimfrac | kDxfModernDimlunit)) != 0;
    const bool hasModernFit =
        (m_dxfDimensionPresence
         & (kDxfModernDimatfit | kDxfModernDimtmove)) != 0;
    const bool modernSource = m_dxfDimensionSourceVersion >= DRW::AC1015;

    if (modernSource || hasModernUnit) {
        if (!drwDimvarMigration::toLegacyUnit(dimlunit, dimfrac, unit))
            return false;
    } else {
        unit = dimunit;
        if (!drwDimvarMigration::isLegacyUnit(unit))
            return false;
    }
    if (modernSource || hasModernFit) {
        if (!drwDimvarMigration::toLegacyFit(dimatfit, dimtmove, fit))
            return false;
    } else {
        fit = dimfit;
        if (!drwDimvarMigration::isLegacyFit(fit))
            return false;
    }
    return true;
}

// Populate the vars map from the parsed struct fields using EXACTLY the $DIM
// keys / DXF codes the LibreCAD createDimStyle consumer reads. Idempotent: the
// `if (!get(key))` guard never clobbers a value already present (DWG override
// path or DXF group-105 handles). (Phase 3A.0)
void DRW_Dimstyle::syncStructToVars() {
    (void)syncStructToVarsImpl(nullptr);
}

bool DRW_Dimstyle::syncStructToVarsForDxfRead(dxfReader& reader) {
    return syncStructToVarsImpl(&reader);
}

bool DRW_Dimstyle::syncStructToVarsImpl(dxfReader* reader) {
    bool admitted = true;
    const auto addIfAbsent = [&](const char* key, auto addValue) {
        if (!admitted || get(key))
            return;
        if (reader != nullptr && !reader->chargeTypedVariantNode()) {
            admitted = false;
            return;
        }
        addValue();
    };
    auto addDouble = [&](const char* key, int code, double value) {
        addIfAbsent(key, [&]() { add(key, code, value); });
    };
    auto addInt = [&](const char* key, int code, int value) {
        addIfAbsent(key, [&]() { add(key, code, value); });
    };
    auto addStr = [&](const char* key, int code, const std::string& value) {
        addIfAbsent(key, [&]() { add(key, code, value); });
    };

    // Doubles.
    addDouble("$DIMSCALE", 40, dimscale);
    addDouble("$DIMASZ", 41, dimasz);
    addDouble("$DIMEXO", 42, dimexo);
    addDouble("$DIMEXE", 44, dimexe);
    addDouble("$DIMFXL", 49, dimfxl);
    addDouble("$DIMJOGANG", 50, dimjogang);
    addInt("$DIMTFILL", 69, dimtfill);
    if (dimtfillclr != 0 || hasDxfDimensionFillColor())
        addInt("$DIMTFILLCLR", 70, dimtfillclr);
    addInt("$DIMARCSYM", 90, dimarcsym);
    addDouble("$DIMDLE", 46, dimdle);
    addDouble("$DIMDLI", 43, dimdli);
    addDouble("$DIMGAP", 147, dimgap);
    addDouble("$DIMTXT", 140, dimtxt);
    addDouble("$DIMTVP", 145, dimtvp);
    addDouble("$DIMRND", 45, dimrnd);
    addDouble("$DIMALTRND", 148, dimaltrnd);
    addDouble("$DIMCEN", 141, dimcen);
    addDouble("$DIMTM", 48, dimtm);
    addDouble("$DIMTP", 47, dimtp);
    addDouble("$DIMTFAC", 146, dimtfac);
    addDouble("$DIMTSZ", 142, dimtsz);
    addDouble("$DIMLFAC", 144, dimlfac);
    addDouble("$DIMALTF", 143, dimaltf);

    // Ints.
    addInt("$DIMSOXD", 175, dimsoxd);
    addInt("$DIMSAH", 173, dimsah);
    addInt("$DIMFXLON", 290, dimfxlon);
    addInt("$DIMSE1", 75, dimse1);
    addInt("$DIMSE2", 76, dimse2);
    addInt("$DIMTOFL", 172, dimtofl);
    addInt("$DIMTOH", 74, dimtoh);
    addInt("$DIMTIH", 73, dimtih);
    addInt("$DIMJUST", 280, dimjust);
    addInt("$DIMTAD", 77, dimtad);
    addInt("$DIMTIX", 174, dimtix);
    addInt("$DIMUPT", 288, dimupt);
    addInt("$DIMTMOVE", 279, dimtmove);
    addInt("$DIMATFIT", 289, dimatfit);
    addInt("$DIMZIN", 78, dimzin);
    addInt("$DIMAZIN", 79, dimazin);
    addInt("$DIMTZIN", 284, dimtzin);
    addInt("$DIMALTZ", 285, dimaltz);
    addInt("$DIMALTTZ", 286, dimaltttz);
    addInt("$DIMLUNIT", 277, dimlunit);
    addInt("$DIMDSEP", 278, dimdsep);
    addInt("$DIMDEC", 271, dimdec);
    addInt("$DIMALT", 170, dimalt);
    addInt("$DIMALTU", 273, dimaltu);
    addInt("$DIMALTD", 171, dimaltd);
    addInt("$DIMAUNIT", 275, dimaunit);
    addInt("$DIMADEC", 179, dimadec);
    addInt("$DIMFRAC", 276, dimfrac);
    addInt("$DIMTDEC", 272, dimtdec);
    addInt("$DIMALTTD", 274, dimalttd);
    addInt("$DIMTOL", 71, dimtol);
    addInt("$DIMTOLJ", 283, dimtolj);
    addInt("$DIMLIM", 72, dimlim);
    addInt("$DIMLWD", 371, dimlwd);
    addInt("$DIMLWE", 372, dimlwe);
    addInt("$DIMTXTDIRECTION", 295, dimtxtdirection);
    // Color ints — createDimStyle calls numberToColor(var->i_val()).
    addInt("$DIMCLRD", 176, dimclrd);
    addInt("$DIMCLRE", 177, dimclre);
    addInt("$DIMCLRT", 178, dimclrt);

    // Strings.
    addStr("$DIMPOST", 3, dimpost);
    addStr("$DIMAPOST", 4, dimapost);
    addStr("$DIMTXSTY", 340, dimtxsty);   // NAME; consumer runs prepareTextStyleName
    addStr("$DIMLDRBLK", 341, dimldrblk);
    addStr("$DIMBLK", 5, dimblk);
    addStr("$DIMBLK1", 6, dimblk1);
    addStr("$DIMBLK2", 7, dimblk2);
    return admitted;
}

namespace {

// ODA §20.4.68. R13/R14 and R2000+ share field runs but place them
// differently and use different widths for several of the integers.
struct DimstyleBodyReader {
    DRW::Version version;
    dwgBuffer* body;
    dwgBuffer* strings;
    std::uint32_t bodyEnd;
    std::uint32_t stringEnd;

    bool text(UTF8STRING& value) const {
        return readVariableTextWithinBounds(body, strings, version, bodyEnd, stringEnd, value);
    }
    bool number(double& value) const {
        return readBitDoubleWithinBody(body, version, bodyEnd, value) && std::isfinite(value);
    }
    bool flag(int& value) const {
        bool bit = false;
        if (!readBitWithinBody(body, version, bodyEnd, bit))
            return false;
        value = bit ? 1 : 0;
        return true;
    }
    bool byte(int& value) const {
        std::uint8_t raw = 0;
        if (!readRawCharWithinBody(body, version, bodyEnd, raw))
            return false;
        value = raw;
        return true;
    }
    bool integer(int& value) const {
        std::int32_t raw = 0;
        if (!readBitShortWithinBody(body, version, bodyEnd, raw))
            return false;
        value = raw;
        return true;
    }
    bool lineWeight(int& value) const {
        std::int32_t raw = 0;
        if (!readSBitShortWithinBody(body, version, bodyEnd, raw))
            return false;
        value = raw;
        return true;
    }

    bool color(int& index, DRW_DwgCmcColorMetadata& cmc) const {
        std::uint32_t value = 0;
        if (!readCmColorWithinBounds(body, strings, version, bodyEnd, stringEnd,
                                     value, &cmc.rgb24, &cmc.colorName, &cmc.bookName,
                                     &cmc.hasRgb, &cmc.method, &cmc.flags, &cmc.rawIndex))
            return false;
        index = static_cast<int>(value);
        cmc.present = version >= DRW::AC1018;
        if (!cmc.present)
            cmc.rawIndex = 0;
        return true;
    }

    bool dimensionColors(DRW_Dimstyle& d) const {
        // R13/R14 keep only the index. R2000 also retains the color method.
        DRW_DwgCmcColorMetadata ignored;
        auto read = [&](int& index, std::size_t slot) {
            return color(index, version < DRW::AC1015 ? ignored : d.dimColorCmc[slot]);
        };
        return read(d.dimclrd, 0) && read(d.dimclre, 1) && read(d.dimclrt, 2);
    }

    bool extensionAndFill(DRW_Dimstyle& d) const {
        DRW_DwgCmcColorMetadata fill;
        if (!number(d.dimfxl) || !number(d.dimjogang)
            || !integer(d.dimtfill) || !color(d.dimtfillclr, fill))
            return false;
        d.dimjogang *= kDimstyleRadiansToDegrees;
        d.dimtfillclrRgb = fill.rgb24;
        d.dimtfillclrName = std::move(fill.colorName);
        d.dimtfillclrBookName = std::move(fill.bookName);
        d.dimtfillclrMethod = fill.method;
        d.dimtfillclrFlags = fill.flags;
        d.dimtfillclrRawIndex = fill.rawIndex;
        return true;
    }

    bool dimensionSizes(DRW_Dimstyle& d) const {
        return number(d.dimscale) && number(d.dimasz) && number(d.dimexo)
            && number(d.dimdli) && number(d.dimexe) && number(d.dimrnd)
            && number(d.dimdle) && number(d.dimtp) && number(d.dimtm);
    }
    bool textAndScale(DRW_Dimstyle& d) const {
        return number(d.dimtxt) && number(d.dimcen) && number(d.dimtsz)
            && number(d.dimaltf) && number(d.dimlfac) && number(d.dimtvp)
            && number(d.dimtfac) && number(d.dimgap);
    }
    bool toleranceFlags(DRW_Dimstyle& d) const {
        return flag(d.dimtol) && flag(d.dimlim) && flag(d.dimtih)
            && flag(d.dimtoh) && flag(d.dimse1) && flag(d.dimse2);
    }
    bool placementFlags(DRW_Dimstyle& d) const {
        return flag(d.dimtofl) && flag(d.dimsah) && flag(d.dimtix) && flag(d.dimsoxd);
    }

    bool readR13R14(DRW_Dimstyle& d) const {
        return toleranceFlags(d) && flag(d.dimalt) && placementFlags(d)
            && byte(d.dimaltd) && byte(d.dimzin) && flag(d.dimsd1) && flag(d.dimsd2)
            && byte(d.dimtolj) && byte(d.dimjust) && byte(d.dimfit) && flag(d.dimupt)
            && byte(d.dimtzin) && byte(d.dimaltz) && byte(d.dimaltttz) && byte(d.dimtad)
            && integer(d.dimunit) && integer(d.dimaunit) && integer(d.dimdec)
            && integer(d.dimtdec) && integer(d.dimaltu) && integer(d.dimalttd)
            && dimensionSizes(d) && textAndScale(d) && text(d.dimpost) && text(d.dimapost)
            && text(d.dimblk) && text(d.dimblk1) && text(d.dimblk2) && dimensionColors(d);
    }

    bool readR2000Plus(DRW_Dimstyle& d) const {
        if (!text(d.dimpost) || !text(d.dimapost) || !dimensionSizes(d))
            return false;
        if (version >= DRW::AC1021 && !extensionAndFill(d))
            return false;
        if (!toleranceFlags(d) || !integer(d.dimtad) || !integer(d.dimzin)
            || !integer(d.dimazin) || (version >= DRW::AC1021 && !integer(d.dimarcsym)))
            return false;
        if (!textAndScale(d) || !number(d.dimaltrnd) || !flag(d.dimalt)
            || !integer(d.dimaltd) || !placementFlags(d) || !dimensionColors(d))
            return false;
        if (!integer(d.dimadec) || !integer(d.dimdec) || !integer(d.dimtdec)
            || !integer(d.dimaltu) || !integer(d.dimalttd) || !integer(d.dimaunit)
            || !integer(d.dimfrac) || !integer(d.dimlunit) || !integer(d.dimdsep)
            || !integer(d.dimtmove) || !integer(d.dimjust) || !flag(d.dimsd1)
            || !flag(d.dimsd2) || !integer(d.dimtolj) || !integer(d.dimtzin)
            || !integer(d.dimaltz) || !integer(d.dimaltttz)
            || !flag(d.dimupt) || !integer(d.dimatfit))
            return false;
        d.dimfit = d.dimatfit;
        if (version >= DRW::AC1021 && !flag(d.dimfxlon))
            return false;
        if (version >= DRW::AC1024
            && (!flag(d.dimtxtdirection) || !number(d.dimaltmzf) || !text(d.dimaltmzs)
                || !number(d.dimmzf) || !text(d.dimmzs)))
            return false;
        return lineWeight(d.dimlwd) && lineWeight(d.dimlwe);
    }

    bool read(DRW_Dimstyle& d, std::uint32_t objectSize) const {
        const bool legacy = version < DRW::AC1015;
        bool ignoredFinalFlag = false;
        return readTableEntryXrefFlagsWithinBody(body, version, bodyEnd, d.flags)
            && (legacy ? readR13R14(d) : readR2000Plus(d))
            && readBitWithinBody(body, version, bodyEnd, ignoredFinalFlag)
            && body->isGood() && strings->isGood()
            && objectBodyFitsSize(currentObjectDwgBit(body), legacy ? bodyEnd : objectSize)
            && objectBodyFitsSize(currentObjectDwgBit(strings), legacy ? stringEnd : objectSize);
    }
};

bool readDimstylePointers(DRW_Dimstyle& d, DRW::Version version, dwgBuffer& handles,
                          std::uint64_t end, std::vector<DRW_DwgSubrecordRange>& spans) {
    const auto read = [&](const char* name, dwgHandle& field) {
        std::uint64_t startBit = 0, endBit = 0;
        if (!objectCurrentBit(handles, startBit)
            || !readBoundedObjectHandle(handles, d.handle, false, field, end)
            || !objectCurrentBit(handles, endBit) || endBit < startBit)
            return false;
        const bool canonicalNull = field.ref == 0u && field.rawCode == DRW::DwgNullReference;
        if (field.rawCode != DRW::DwgHardPointer && !canonicalNull) {
            DRW_DBG("DIMSTYLE body hard-pointer role mismatch for ");
            DRW_DBG(name); DRW_DBG(": raw code ");
            DRW_DBG(static_cast<unsigned int>(field.rawCode));
            DRW_DBG(" target "); DRW_DBG(field.ref); DRW_DBG("\n");
            return false;
        }
        DRW_DwgSubrecordRange span;
        span.m_name = name;
        span.m_startBit = startBit;
        span.m_bitSize = endBit - startBit;
        span.m_version = version;
        span.m_rawHandleCode = field.rawCode;
        span.m_parseComplete = true;
        spans.push_back(std::move(span));
        return true;
    };
    if (!read("xrefBlock", d.xrefBlockHandle) || !read("dimtxsty", d.dimtxstyH))
        return false;
    if (version >= DRW::AC1015
        && (!read("leaderBlock", d.dimldrblkH) || !read("dimblk", d.dimblkH)
            || !read("dimblk1", d.dimblk1H) || !read("dimblk2", d.dimblk2H)))
        return false;
    return version < DRW::AC1021
        || (read("dimltype", d.dimltypeH) && read("dimltex1", d.dimltex1H)
            && read("dimltex2", d.dimltex2H));
}

} // namespace

bool DRW_Dimstyle::parseDwg(DRW::Version version, dwgBuffer* buf, std::uint32_t bs) {
    reset();
    const auto fail = drw_detail::makeDwgObjectParseFailure(buf, [this]() { reset(); });
    if (!buf)
        return fail();
    try {
        DRW_Dimstyle parsed;
        parsed.reset();
        const bool separate = version > DRW::AC1018;
        dwgBuffer stringCopy = *buf;
        dwgBuffer* strings = separate ? &stringCopy : buf;
        if (!parsed.DRW_TableEntry::parseDwg(version, buf, strings, bs))
            return fail();
        DRW_DBG("\n***************************** parsing dimension style **************************************\n");
        std::uint32_t bodyEnd = 0, stringEnd = 0;
        if (!resolveR2007StreamBounds(version, stringCopy, parsed.objSize, bodyEnd, stringEnd)
            || !readVariableTextWithinBounds(buf, strings, version, bodyEnd, stringEnd, parsed.name))
            return fail();
        // Pre-R13 import retains only the name and common header.
        if (version < DRW::AC1012) {
            *this = std::move(parsed);
            return true;
        }

        dwgBuffer bodyCopy = *buf, bodyStrings = *strings;
        DimstyleBodyReader reader{version, separate ? &bodyCopy : buf,
                                  separate ? &bodyStrings : buf, bodyEnd, stringEnd};
        if (!reader.read(parsed, parsed.objSize))
            return fail();

        dwgBuffer handleCopy = *buf;
        dwgBuffer* handles = separate ? &handleCopy : buf;
        std::uint64_t end = 0;
        if (!objectHandleStreamEndBit(*handles, version, parsed.objSize, bs, end))
            return fail();
        seekObjectHandleStream(version, handles, parsed.objSize);
        if (!handles->isGood()
            || !readObjectCommonHandles(handles, version, parsed.handle,
                                        parsed.numReactors, parsed.xDictFlag,
                                        &parsed.parentHandle, &parsed.reactorHandles,
                                        &parsed.xDictHandle, end, false, false, true)
            || !readDimstylePointers(parsed, version, *handles, end, parsed.m_dwgHandleFieldSpans)
            || !buf->isGood() || !handles->isGood())
            return fail();
        parsed.syncStructToVars();
        *this = std::move(parsed);
        return true;
    } catch (...) {
        return fail();
    }
}

//! Class to handle line type entries
/*!
*  Class to handle line type symbol table entries
*  @author Rallaz
*/
