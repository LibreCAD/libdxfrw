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

using drw_detail::Kind;
using drw_detail::associativeActionValueKind;
using drw_detail::consumeObjectHandleAlignmentPaddingWithinBounds;
using drw_detail::consumeZeroPaddingWithinBounds;
using drw_detail::countFitsObjectBody;
using drw_detail::currentObjectDwgBit;
using drw_detail::dictionaryBitRangeAvailable;
using drw_detail::equalsAsciiCaseInsensitive;
using drw_detail::isAssociativeConstrainedArc;
using drw_detail::isAssociativeConstrainedBoundedLine;
using drw_detail::isAssociativeConstrainedCircle;
using drw_detail::isAssociativeConstrainedDatumLine;
using drw_detail::isAssociativeConstrainedImplicitPoint;
using drw_detail::isAssociativeConstrainedRigidSet;
using drw_detail::isAssociativeDistanceConstraint;
using drw_detail::isAssociativeHorizontalConstraint;
using drw_detail::isAssociativeRadiusDiameterConstraint;
using drw_detail::isAssociativeVerticalConstraint;
using drw_detail::isPlainAssociativeGeometricalConstraint;
using drw_detail::isValidAssocCount;
using drw_detail::kMaxAssocConstraintClassNameUnits;
using drw_detail::kMaxAssocValueParams;
using drw_detail::kMaxCadValueBytes;
using drw_detail::makeAssocPrefixStatus;
using drw_detail::minimumHandleCountBudgetWithin;
using drw_detail::objectBodyDataEnd;
using drw_detail::objectBodyFitsSize;
using drw_detail::objectHandleStreamEndBit;
using drw_detail::prefixStatusFromGood;
using drw_detail::read3BitDoubleWithinBody;
using drw_detail::readAssocConstraintClassNameWithinBounds;
using drw_detail::readBitDoubleWithinBody;
using drw_detail::readBitLongWithinBody;
using drw_detail::readBitShortWithinBody;
using drw_detail::readBitWithinBody;
using drw_detail::readBoundedObjectHandle;
using drw_detail::readObjectCommonHandles;
using drw_detail::readObjectHandleRef;
using drw_detail::readObjectHandleRefTransactional;
using drw_detail::readRawCharWithinBody;
using drw_detail::readSBitShortWithinBody;
using drw_detail::readVariableTextWithinBounds;
using drw_detail::seekObjectHandleStream;
using drw_detail::skipAssocActionParamPrefix;

bool DRW_AssociativeObject::parseDwgConstraintCandidate(
        DRW::Version version, dwgBuffer *buf, std::uint32_t bs,
        DRW_ConstraintGroupCandidate* candidate, bool* candidateParsed) {
    if (candidateParsed != nullptr)
        *candidateParsed = false;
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
    dwgBuffer *sBuf = version > DRW::AC1018 ? &sBuff : buf;
    bool ret = DRW_TableEntry::parseDwg(version, buf, sBuf, bs);
    DRW_DBG("\n***************************** parsing ACDBASSOC shell *******************\n");
    if (!ret)
        return fail();

    std::uint32_t objectDataEnd = 0;
    const bool objectDataEndKnown = objectBodyDataEnd(
        version, sBuf, objSize, objectDataEnd);
    const std::uint32_t boundedBodyEnd = objectDataEndKnown
        ? objectDataEnd : objSize;
    std::uint32_t stringDataEnd = objSize;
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
        stringDataEnd = static_cast<std::uint32_t>(stringEndBit);
    }

    const auto bodyFits = [buf, sBuf, boundedBodyEnd, stringDataEnd]() {
        return objectBodyFitsSize(currentObjectDwgBit(buf), boundedBodyEnd)
            && objectBodyFitsSize(currentObjectDwgBit(sBuf), stringDataEnd);
    };
    if (!bodyFits() && version > DRW::AC1018)
        return fail();

    dwgBuffer hBuff = *buf;
    std::uint64_t handleEndBit = 0;
    if (!objectHandleStreamEndBit(*buf, version, objSize, bs, handleEndBit))
        return fail();
    seekObjectHandleStream(version, &hBuff, objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    const bool commonHandlesOk = hBuff.isGood()
        && readObjectCommonHandles(&hBuff, version, handle, numReactors, xDictFlag,
                                   &parsedParentHandle, &parsedReactors,
                                   &parsedXDictHandle, handleEndBit);
    bool geomEdgeTailIncomplete = false;
    // AC1018 and earlier associative subclasses may place opaque extension
    // data before the legacy inline handles. Preserve that raw-shell path;
    // R2007+ has an addressable object-data boundary and can fail strictly.
    if (version > DRW::AC1018 && !commonHandlesOk) {
        return fail();
    }
    const auto readHandle = [handleEndBit](dwgBuffer *handleBuffer) {
        return readObjectHandleRef(handleBuffer, handleEndBit);
    };
    const auto readHandleTransactional =
        [handleEndBit](dwgBuffer *handleBuffer, std::uint32_t& value) {
            return readObjectHandleRefTransactional(handleBuffer, value,
                                                    handleEndBit);
        };
    const auto readHandleTransactionalWithCode =
        [handleEndBit](dwgBuffer *handleBuffer, std::uint32_t& value,
                       std::uint8_t expectedCode, bool nullAllowed) {
            if (handleBuffer == nullptr || !handleBuffer->isGood())
                return false;
            dwgBuffer probe = handleBuffer->forkIndependent();
            dwgHandle parsed;
            if (!readBoundedObjectHandle(probe, 0u, false, parsed,
                                         handleEndBit))
                return false;
            if (parsed.code != expectedCode
                && !(nullAllowed && parsed.ref == 0u)) {
                DRW_DBG("Associative handle role mismatch code/ref/expected=");
                DRW_DBG(static_cast<unsigned>(parsed.code)); DRW_DBG("/");
                DRW_DBG(parsed.ref); DRW_DBG("/");
                DRW_DBG(static_cast<unsigned>(expectedCode));
                DRW_DBG("\n");
                return false;
            }
            value = parsed.ref;
            *handleBuffer = probe;
            return true;
        };
    auto appendPrefixStatus = [&](DRW_AssociativePrefixStatus::Kind kind,
                                  std::uint64_t startBit,
                                  DRW_AssociativePrefixStatus::ParseStatus status,
                                  std::uint16_t classVersion,
                                  size_t decodedHandleCount = 0,
                                  size_t decodedValueCount = 0,
                                  std::int32_t decodedCountValue = 0) {
        m_prefixStatuses.push_back(makeAssocPrefixStatus(
            kind, startBit, currentObjectDwgBit(buf), status, classVersion,
            decodedHandleCount, decodedValueCount, decodedCountValue));
    };
    auto readHandleVector = [&](std::vector<std::uint32_t>& target, std::int32_t count) {
        if (!isValidAssocCount(count))
            return false;
        if (target.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())
            || static_cast<std::size_t>(count)
                   > static_cast<std::size_t>(std::numeric_limits<int>::max())
                       - target.size()
            || !DRW::reserve(
                   target,
                   static_cast<int>(target.size()
                                    + static_cast<std::size_t>(count))))
            return false;
        for (std::int32_t i = 0; i < count; ++i)
            target.push_back(readHandle(&hBuff));
        return hBuff.isGood();
    };
    auto readOwnedRefs = [&](std::vector<DRW_AssociativeHandleRef>& target, std::int32_t count) {
        if (!isValidAssocCount(count))
            return false;
        if (target.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())
            || static_cast<std::size_t>(count)
                   > static_cast<std::size_t>(std::numeric_limits<int>::max())
                       - target.size()
            || !DRW::reserve(
                   target,
                   static_cast<int>(target.size()
                                    + static_cast<std::size_t>(count))))
            return false;
        for (std::int32_t i = 0; i < count; ++i) {
            DRW_AssociativeHandleRef ref;
            if (!readBitWithinBody(buf, version, boundedBodyEnd,
                                   ref.m_isOwned))
                return false;
            ref.m_handle = readHandle(&hBuff);
            target.push_back(ref);
        }
        return buf->isGood() && hBuff.isGood();
    };
    auto readActionFields = [&]() {
        const std::uint64_t startBit = currentObjectDwgBit(buf);
        const bool separateStringBuffer = sBuf != buf;
        dwgBuffer bodyProbe = *buf;
        dwgBuffer stringProbe = *sBuf;
        dwgBuffer handleProbe = hBuff;
        dwgBuffer *textProbe = separateStringBuffer ? &stringProbe : &bodyProbe;
        std::int32_t classVersion = 0;
        std::int32_t geometryStatus = 0;
        std::int32_t actionIndex = 0;
        std::int32_t maxDependencyIndex = 0;
        std::int32_t dependencyCount = 0;
        std::int32_t ownedParamCount = 0;
        std::int32_t valueCount = 0;
        std::uint32_t owningNetworkHandle = 0;
        std::uint32_t actionBodyHandle = 0;
        std::vector<DRW_AssociativeHandleRef> dependencies;
        std::vector<std::uint32_t> ownedParams;
        std::vector<DRW_AssociativePrefixStatus> valueStatuses;
        size_t decodedHandleCount = 0;
        size_t decodedValueCount = 0;
        size_t ownedParamPrefixCount = 0;

        auto readValueVariant = [&]() {
            std::int32_t groupCode = 0;
            if (!readSBitShortWithinBody(&bodyProbe, version, objectDataEnd,
                                         groupCode))
                return false;
            switch (associativeActionValueKind(groupCode)) {
            case Kind::Real: {
                double value = 0.0;
                return readBitDoubleWithinBody(
                    &bodyProbe, version, objectDataEnd, value);
            }
            case Kind::Int32: {
                std::int32_t value = 0;
                return readBitLongWithinBody(
                    &bodyProbe, version, objectDataEnd, value);
            }
            case Kind::Int16: {
                std::int32_t value = 0;
                return readBitShortWithinBody(
                    &bodyProbe, version, objectDataEnd, value);
            }
            case Kind::String: {
                UTF8STRING value;
                return readVariableTextWithinBounds(
                    &bodyProbe, textProbe, version, boundedBodyEnd,
                    stringDataEnd, value);
            }
            case Kind::Handle: {
                std::uint32_t value = 0;
                if (!readHandleTransactional(&handleProbe, value))
                    return false;
                ++decodedHandleCount;
                return true;
            }
            case Kind::ObjectId:
            case Kind::Int8:
            case Kind::Int64:
            case Kind::Point3d:
            case Kind::Bool:
            case Kind::Binary:
            case Kind::Invalid:
                // The associative-action value payload grammar is not
                // established here.  Do not claim a complete typed prefix
                // without consuming a value; the generic group-code kind is
                // not authority for this consumer's DWG wire layout.
                return false;
            }
            return false;
        };
        auto readValueParam = [&]() {
            std::int32_t ignoredValue = 0;
            if (!readBitLongWithinBody(&bodyProbe, version, objectDataEnd,
                                       ignoredValue))
                return false;
            UTF8STRING ignoredName;
            if (!readVariableTextWithinBounds(
                    &bodyProbe, textProbe, version, boundedBodyEnd,
                    stringDataEnd, ignoredName)
                || !readBitLongWithinBody(&bodyProbe, version, objectDataEnd,
                                           ignoredValue))
                return false;
            std::int32_t varCount = 0;
            if (!readBitLongWithinBody(&bodyProbe, version, objectDataEnd,
                                       varCount)
                || !isValidAssocCount(varCount, kMaxAssocValueParams)
                || !countFitsObjectBody(&bodyProbe, version, objectDataEnd,
                                        varCount, 2u))
                return false;
            const std::uint64_t minimumHandles =
                static_cast<std::uint64_t>(varCount) + 1u;
            if (minimumHandles > minimumHandleCountBudgetWithin(&handleProbe, handleEndBit))
                return false;
            for (std::int32_t i = 0; i < varCount; ++i) {
                if (!readValueVariant())
                    return false;
                std::uint32_t ignoredHandle = 0;
                if (!readHandleTransactional(&handleProbe, ignoredHandle))
                    return false;
                ++decodedHandleCount;
            }
            std::uint32_t ignoredHandle = 0;
            if (!readHandleTransactional(&handleProbe, ignoredHandle))
                return false;
            ++decodedHandleCount;
            return true;
        };

        bool complete =
            objectDataEndKnown
            && readBitShortWithinBody(&bodyProbe, version, objectDataEnd,
                                      classVersion)
            && readBitLongWithinBody(&bodyProbe, version, objectDataEnd,
                                     geometryStatus)
            && readHandleTransactional(&handleProbe, owningNetworkHandle)
            && readHandleTransactional(&handleProbe, actionBodyHandle)
            && readBitLongWithinBody(&bodyProbe, version, objectDataEnd,
                                     actionIndex)
            && readBitLongWithinBody(&bodyProbe, version, objectDataEnd,
                                     maxDependencyIndex)
            && readBitLongWithinBody(&bodyProbe, version, objectDataEnd,
                                     dependencyCount)
            && isValidAssocCount(dependencyCount)
            && countFitsObjectBody(&bodyProbe, version, objectDataEnd,
                                   dependencyCount, 1u)
            && static_cast<std::uint64_t>(dependencyCount)
                   <= minimumHandleCountBudgetWithin(&handleProbe, handleEndBit);
        if (complete) {
            decodedHandleCount = 2;
            if (!DRW::reserve(dependencies, dependencyCount))
                return false;
            for (std::int32_t i = 0; i < dependencyCount; ++i) {
                bool owned = false;
                std::uint32_t dependencyHandle = 0;
                    if (!readBitWithinBody(&bodyProbe, version, objectDataEnd,
                                           owned)
                        || !readHandleTransactional(&handleProbe,
                                                    dependencyHandle)) {
                    complete = false;
                    break;
                }
                dependencies.push_back({owned, dependencyHandle});
                ++decodedHandleCount;
            }
        }
        if (complete && classVersion > 1) {
            std::int32_t ignoredVersion = 0;
            complete =
                readBitShortWithinBody(&bodyProbe, version, objectDataEnd,
                                       ignoredVersion)
                && readBitLongWithinBody(&bodyProbe, version, objectDataEnd,
                                         ownedParamCount)
                && isValidAssocCount(ownedParamCount)
                && static_cast<std::uint64_t>(ownedParamCount)
                       <= minimumHandleCountBudgetWithin(&handleProbe, handleEndBit);
            if (complete) {
                if (!DRW::reserve(ownedParams, ownedParamCount))
                    return false;
                for (std::int32_t i = 0; i < ownedParamCount; ++i) {
                    std::uint32_t value = 0;
                    if (!readHandleTransactional(&handleProbe, value)) {
                        complete = false;
                        break;
                    }
                    ownedParams.push_back(value);
                    ++decodedHandleCount;
                }
                ownedParamPrefixCount = static_cast<size_t>(ownedParamCount);
            }
            if (complete) {
                std::int32_t ignoredVersion = 0;
                complete =
                    readBitShortWithinBody(&bodyProbe, version, objectDataEnd,
                                           ignoredVersion)
                    && readBitLongWithinBody(&bodyProbe, version,
                                             objectDataEnd, valueCount)
                    && isValidAssocCount(valueCount, kMaxAssocValueParams)
                    && countFitsObjectBody(&bodyProbe, version,
                                           objectDataEnd, valueCount, 8u);
            }
            if (complete) {
                for (std::int32_t i = 0; i < valueCount; ++i) {
                    const std::uint64_t valueStartBit =
                        currentObjectDwgBit(&bodyProbe);
                    const size_t valueStartHandleCount = decodedHandleCount;
                    if (!readValueParam()) {
                        valueStatuses.push_back(makeAssocPrefixStatus(
                            DRW_AssociativePrefixStatus::Kind::AcDbAssocAction,
                            valueStartBit, currentObjectDwgBit(&bodyProbe),
                            DRW_AssociativePrefixStatus::ParseStatus::Partial,
                            static_cast<std::uint16_t>(classVersion),
                            decodedHandleCount - valueStartHandleCount, 1,
                            valueCount));
                        complete = false;
                        break;
                    }
                    ++decodedValueCount;
                    valueStatuses.push_back(makeAssocPrefixStatus(
                        DRW_AssociativePrefixStatus::Kind::AcDbAssocAction,
                        valueStartBit, currentObjectDwgBit(&bodyProbe),
                        DRW_AssociativePrefixStatus::ParseStatus::Complete,
                        static_cast<std::uint16_t>(classVersion),
                        decodedHandleCount - valueStartHandleCount, 1,
                        valueCount));
                }
            }
        }
        complete = complete && bodyProbe.isGood() && textProbe->isGood()
            && handleProbe.isGood()
            && objectBodyFitsSize(currentObjectDwgBit(&bodyProbe),
                                  objectDataEnd)
            && objectBodyFitsSize(currentObjectDwgBit(textProbe),
                                  stringDataEnd);
        const auto actionStatus = makeAssocPrefixStatus(
            DRW_AssociativePrefixStatus::Kind::AcDbAssocAction, startBit,
            currentObjectDwgBit(&bodyProbe), prefixStatusFromGood(complete),
            static_cast<std::uint16_t>(classVersion), decodedHandleCount,
            decodedValueCount, dependencyCount);
        if (!complete) {
            m_prefixStatuses.push_back(actionStatus);
            return false;
        }
        *buf = bodyProbe;
        if (separateStringBuffer)
            *sBuf = stringProbe;
        hBuff = handleProbe;
        m_classVersion = static_cast<std::uint16_t>(classVersion);
        m_geometryStatus = geometryStatus;
        m_owningNetworkHandle = owningNetworkHandle;
        m_actionBodyHandle = actionBodyHandle;
        m_actionIndex = actionIndex;
        m_maxDependencyIndex = maxDependencyIndex;
        m_dependencies = std::move(dependencies);
        m_ownedParams = std::move(ownedParams);
        m_ownedParamPrefixCount = ownedParamPrefixCount;
        m_valueParamCount = static_cast<size_t>(valueCount);
        m_valueParamsParsed = classVersion > 1;
        m_prefixStatuses.insert(m_prefixStatuses.end(), valueStatuses.begin(),
                                valueStatuses.end());
        m_prefixStatuses.push_back(actionStatus);
        return true;
    };
    auto readDependencyFields = [&]() {
        const std::uint64_t startBit = currentObjectDwgBit(buf);
        const bool separateStringBuffer = sBuf != buf;
        dwgBuffer bodyProbe = *buf;
        dwgBuffer stringProbe = *sBuf;
        dwgBuffer handleProbe = hBuff;
        dwgBuffer *textProbe = separateStringBuffer ? &stringProbe : &bodyProbe;
        std::int32_t classVersion = 0;
        std::int32_t status = 0;
        std::int32_t order = 0;
        bool isReadDependency = false;
        bool isWriteDependency = false;
        bool isAttachedToObject = false;
        bool isDelegatingToOwningAction = false;
        bool hasName = false;
        UTF8STRING dependencyName;
        std::uint32_t dependencyHandle = 0;
        std::uint32_t readDependencyHandle = 0;
        std::uint32_t nodeHandle = 0;
        std::uint32_t dependencyBodyHandle = 0;
        std::int32_t dependencyBodyId = 0;
        // The three physical AC1024 inputs decode as 4/4/4/3. Their target,
        // reactor, and ownership relations corroborate these field roles,
        // despite the conflicting LibreDWG schema constants. Keep mismatches
        // readable but ineligible for complete output.
        const bool validateAc1024ValueDependencyHandleCodes =
            version == DRW::AC1024
            && m_recordName == "ACDBASSOCVALUEDEPENDENCY";
        bool dependencyHandleCodesMatch = true;
        std::size_t dependencyHandleFieldIndex = 0u;
        const auto readDependencyHandleWithRole =
            [&](std::uint32_t& value, std::uint8_t expectedCode) {
            if (!validateAc1024ValueDependencyHandleCodes)
                return readHandleTransactional(&handleProbe, value);
            static const char* const fieldNames[] = {
                "dep_on", "readdep", "node", "dep_body"};
            const std::size_t fieldIndex = dependencyHandleFieldIndex++;
            if (!handleProbe.isGood())
                return false;
            dwgBuffer probe = handleProbe.forkIndependent();
            dwgHandle parsed;
            if (!readBoundedObjectHandle(probe, 0u, false, parsed,
                                         handleEndBit))
                return false;
            if (parsed.code != expectedCode) {
                dependencyHandleCodesMatch = false;
                const char* const fieldName = fieldIndex
                        < sizeof(fieldNames) / sizeof(fieldNames[0])
                    ? fieldNames[fieldIndex] : "unknown";
                DRW_DBG("AC1024 value-dependency handle code mismatch field/actual/expected/ref=");
                DRW_DBG(fieldName); DRW_DBG("/");
                DRW_DBG(static_cast<unsigned>(parsed.code)); DRW_DBG("/");
                DRW_DBG(static_cast<unsigned>(expectedCode)); DRW_DBG("/");
                DRW_DBG(parsed.ref); DRW_DBG("\n");
            }
            value = parsed.ref;
            handleProbe = probe;
            return true;
        };
        const bool complete =
            objectDataEndKnown
            && readBitShortWithinBody(&bodyProbe, version, objectDataEnd,
                                   classVersion)
            && classVersion >= 0 && classVersion <= 3
            && readBitLongWithinBody(&bodyProbe, version, objectDataEnd, status)
            && readBitWithinBody(&bodyProbe, version, objectDataEnd,
                                 isReadDependency)
            && readBitWithinBody(&bodyProbe, version, objectDataEnd,
                                 isWriteDependency)
            && readBitWithinBody(&bodyProbe, version, objectDataEnd,
                                 isAttachedToObject)
            && readBitWithinBody(&bodyProbe, version, objectDataEnd,
                                 isDelegatingToOwningAction)
            && readBitLongWithinBody(&bodyProbe, version, objectDataEnd, order)
            && readDependencyHandleWithRole(dependencyHandle, 4u)
            && readBitWithinBody(&bodyProbe, version, objectDataEnd, hasName)
            && (!hasName || readVariableTextWithinBounds(
                &bodyProbe, textProbe, version, boundedBodyEnd,
                stringDataEnd, dependencyName))
            && readDependencyHandleWithRole(readDependencyHandle, 4u)
            && readDependencyHandleWithRole(nodeHandle, 4u)
            && readDependencyHandleWithRole(dependencyBodyHandle, 3u)
            && readBitLongWithinBody(&bodyProbe, version, objectDataEnd,
                                     dependencyBodyId)
            && bodyProbe.isGood() && textProbe->isGood()
            && handleProbe.isGood()
            && objectBodyFitsSize(currentObjectDwgBit(&bodyProbe),
                                  objectDataEnd)
            && objectBodyFitsSize(currentObjectDwgBit(textProbe),
                                  stringDataEnd);
        if (complete) {
            *buf = bodyProbe;
            if (separateStringBuffer)
                *sBuf = stringProbe;
            hBuff = handleProbe;
            m_classVersion = static_cast<std::uint16_t>(classVersion);
            m_status = status;
            m_dependencyFieldsParsed = true;
            m_dependencyIsRead = isReadDependency;
            m_dependencyIsWrite = isWriteDependency;
            m_dependencyIsAttachedToObject = isAttachedToObject;
            m_dependencyIsDelegatingToOwningAction =
                isDelegatingToOwningAction;
            m_dependencyOrder = order;
            m_dependencyNamePresent = hasName;
            m_dependencyName = std::move(dependencyName);
            m_dependencyHandle = dependencyHandle;
            m_readDependencyHandle = readDependencyHandle;
            m_dependencyNodeHandle = nodeHandle;
            m_dependencyBodyHandle = dependencyBodyHandle;
            m_dependencyBodyId = dependencyBodyId;
            m_dependencyWireComplete = dependencyHandleCodesMatch;
            // Preserve the historical public alias while retaining the exact
            // node and dependency-body references in their dedicated fields.
            m_writeDependencyHandle = nodeHandle;
        }
        appendPrefixStatus(
            DRW_AssociativePrefixStatus::Kind::AcDbAssocDependency, startBit,
            prefixStatusFromGood(complete), m_classVersion, 4, 0, 0);
        return complete;
    };

    // Route the shell body by class-name suffix, mirroring dwgTs
    // readAssociativityBody (which infers behaviour from the class /
    // objectType and defaults unknown subclasses to a raw shell). The
    // exact-name branches below keep the extended-field decoders
    // (network / geom-dependency / aligned-dim action body / vertex &
    // osnap action params / perssubent); every other ACDBASSOC* falls
    // through to a suffix-inferred common prefix and is preserved verbatim
    // by the raw shelf. m_recordName (== the associativity class name) is
    // always set, so the kind stays queryable even for undecoded subclasses.
    const std::string& rn = m_recordName;
    const auto endsWith = [](const std::string& s, const char* suffix) {
        const std::string suf(suffix);
        return s.size() >= suf.size()
            && s.compare(s.size() - suf.size(), suf.size(), suf) == 0;
    };

    if (rn == "ACDBASSOCNETWORK") {
        if (!readActionFields())
            return fail();
        const std::uint64_t networkStartBit = currentObjectDwgBit(buf);
        if (version <= DRW::AC1018) {
            std::int32_t ignoredNetworkVersion = 0;
            std::int32_t actionCount = 0;
            if (!readBitShortWithinBody(buf, version, boundedBodyEnd,
                                        ignoredNetworkVersion)
                || !readBitLongWithinBody(buf, version, boundedBodyEnd,
                                          m_actionIndex)
                || !readBitLongWithinBody(buf, version, boundedBodyEnd,
                                          actionCount))
                return fail();
            if (!isValidAssocCount(actionCount)) {
                appendPrefixStatus(
                    DRW_AssociativePrefixStatus::Kind::AcDbAssocNetwork,
                    networkStartBit,
                    DRW_AssociativePrefixStatus::ParseStatus::BoundedCountOverflow,
                    m_classVersion, 0, 0, actionCount);
            } else if (readOwnedRefs(m_actions, actionCount)) {
                std::int32_t ownedActionCount = 0;
                if (!readBitLongWithinBody(buf, version, boundedBodyEnd,
                                           ownedActionCount))
                    return fail();
                if (!isValidAssocCount(ownedActionCount)) {
                    appendPrefixStatus(
                        DRW_AssociativePrefixStatus::Kind::AcDbAssocNetwork,
                        networkStartBit,
                        DRW_AssociativePrefixStatus::ParseStatus::BoundedCountOverflow,
                        m_classVersion, m_actions.size(), 0,
                        ownedActionCount);
                } else {
                    const bool complete = readHandleVector(
                        m_ownedActions, ownedActionCount) && bodyFits();
                    appendPrefixStatus(
                        DRW_AssociativePrefixStatus::Kind::AcDbAssocNetwork,
                        networkStartBit, prefixStatusFromGood(complete),
                        m_classVersion,
                        m_actions.size() + m_ownedActions.size(), 0,
                        actionCount);
                }
            } else {
                appendPrefixStatus(
                    DRW_AssociativePrefixStatus::Kind::AcDbAssocNetwork,
                    networkStartBit,
                    DRW_AssociativePrefixStatus::ParseStatus::Partial,
                    m_classVersion, 0, 0, actionCount);
            }
        } else {
            dwgBuffer bodyProbe = *buf;
            dwgBuffer handleProbe = hBuff;
            std::int32_t networkVersion = 0;
            std::int32_t networkActionIndex = 0;
            std::int32_t actionCount = 0;
            std::int32_t ownedActionCount = 0;
            std::vector<DRW_AssociativeHandleRef> actions;
            std::vector<std::uint32_t> ownedActions;
            size_t decodedHandleCount = 0;
            bool complete =
                objectDataEndKnown
                && readBitShortWithinBody(
                    &bodyProbe, version, objectDataEnd, networkVersion)
                && readBitLongWithinBody(
                    &bodyProbe, version, objectDataEnd,
                    networkActionIndex)
                && readBitLongWithinBody(
                    &bodyProbe, version, objectDataEnd, actionCount)
                && isValidAssocCount(actionCount)
                && countFitsObjectBody(&bodyProbe, version, objectDataEnd,
                                       actionCount, 1u)
                && static_cast<std::uint64_t>(actionCount)
                       <= minimumHandleCountBudgetWithin(&handleProbe, handleEndBit);
            if (complete) {
                if (!DRW::reserve(actions, actionCount))
                    complete = false;
                if (complete) {
                    for (std::int32_t i = 0; i < actionCount; ++i) {
                        bool isOwned = false;
                        std::uint32_t actionHandle = 0;
                        if (!readBitWithinBody(&bodyProbe, version,
                                               objectDataEnd, isOwned)
                            || !(((version == DRW::AC1024
                                   && m_classVersion == 1u)
                                  || (version == DRW::AC1032
                                      && m_classVersion == 2u))
                                ? readHandleTransactionalWithCode(
                                      &handleProbe, actionHandle,
                                      isOwned ? DRW::DwgHardOwnership
                                              : DRW::DwgSoftPointer,
                                      true)
                                : readHandleTransactional(&handleProbe,
                                                          actionHandle))) {
                            complete = false;
                            break;
                        }
                        actions.push_back({isOwned, actionHandle});
                        ++decodedHandleCount;
                    }
                }
            }
            if (complete) {
                complete =
                    readBitLongWithinBody(&bodyProbe, version, objectDataEnd,
                                          ownedActionCount)
                    && isValidAssocCount(ownedActionCount)
                    && static_cast<std::uint64_t>(ownedActionCount)
                           <= minimumHandleCountBudgetWithin(&handleProbe, handleEndBit);
            }
            if (complete) {
                if (!DRW::reserve(ownedActions, ownedActionCount))
                    complete = false;
                if (complete) {
                    for (std::int32_t i = 0; i < ownedActionCount; ++i) {
                        std::uint32_t actionHandle = 0;
                        const bool requireSoftPointer =
                            version == DRW::AC1032
                            && m_classVersion == 2u;
                        const bool handleRead = requireSoftPointer
                            ? readHandleTransactionalWithCode(
                                  &handleProbe, actionHandle,
                                  DRW::DwgSoftPointer, true)
                            : readHandleTransactional(&handleProbe,
                                                      actionHandle);
                        if (!handleRead) {
                            complete = false;
                            break;
                        }
                        ownedActions.push_back(actionHandle);
                        ++decodedHandleCount;
                    }
                }
            }
            complete = complete && bodyProbe.isGood() && handleProbe.isGood()
                && objectBodyFitsSize(currentObjectDwgBit(&bodyProbe),
                                      objectDataEnd);
            const auto networkStatus = makeAssocPrefixStatus(
                DRW_AssociativePrefixStatus::Kind::AcDbAssocNetwork,
                networkStartBit, currentObjectDwgBit(&bodyProbe),
                prefixStatusFromGood(complete), m_classVersion,
                decodedHandleCount, 0, actionCount);
            if (!complete) {
                m_prefixStatuses.push_back(networkStatus);
                return fail();
            }
            *buf = bodyProbe;
            hBuff = handleProbe;
            if (version == DRW::AC1024) {
                m_networkVersion = networkVersion;
                m_networkActionIndex = networkActionIndex;
                m_networkFieldsParsed = true;
            } else if (version == DRW::AC1032
                       || (version == DRW::AC1027
                           && m_classVersion == 2u)) {
                // Physical AC1027/AC1032 class-version-2 candidates and the
                // LibreDWG peer expose these as distinct fields. Retain the
                // decoded values without promoting either version to the
                // qualified writer profile; m_networkFieldsParsed stays
                // false.
                m_networkVersion = networkVersion;
                m_networkActionIndex = networkActionIndex;
            } else {
                // Preserve the legacy projection on unqualified versions;
                // only AC1024 has independent source-backed field bindings.
                m_actionIndex = networkActionIndex;
            }
            m_actions = std::move(actions);
            m_ownedActions = std::move(ownedActions);
            m_prefixStatuses.push_back(networkStatus);
        }
    } else if (rn == "ACDBASSOCGEOMDEPENDENCY") {
        if (!readDependencyFields())
            return fail();
        const std::uint64_t geomStartBit = currentObjectDwgBit(buf);
        const bool separateStringBuffer = sBuf != buf;
        dwgBuffer bodyProbe = *buf;
        dwgBuffer stringProbe = *sBuf;
        dwgBuffer *textProbe = separateStringBuffer ? &stringProbe : &bodyProbe;
        std::int32_t geomClassVersion = 0;
        bool enabled = false;
        bool dependentOnCompoundObject = false;
        UTF8STRING persistentSubentityClassName;
        std::int32_t persistentSubentityClassVersion = 0;
        std::int32_t persistentSubentityIndex1 = 0;
        std::int32_t persistentSubentityIndex2 = 0;
        bool edgeTailParsed = false;
        // The source-bounded AC1024 Edge profile has an additional BS/BL/BL
        // tail before the compound flag. Keep the version gate narrow and
        // preserve a raw/incomplete prefix if that candidate does not fit.
        const bool decodeAc1024EdgeTail =
            version == DRW::AC1024
            && m_recordName == "ACDBASSOCGEOMDEPENDENCY";
        bool complete =
            objectDataEndKnown
            && readBitShortWithinBody(&bodyProbe, version, objectDataEnd,
                                       geomClassVersion)
            && readBitWithinBody(&bodyProbe, version, objectDataEnd, enabled)
            && readVariableTextWithinBounds(
                &bodyProbe, textProbe, version, boundedBodyEnd,
                stringDataEnd, persistentSubentityClassName);
        const bool edgeTailExpected = complete && decodeAc1024EdgeTail
            && persistentSubentityClassName == "AcDbAssocEdgePersSubentId";
        if (edgeTailExpected) {
            dwgBuffer edgeProbe = bodyProbe;
            edgeTailParsed =
                readBitShortWithinBody(&edgeProbe, version, objectDataEnd,
                                       persistentSubentityClassVersion)
                && persistentSubentityClassVersion >= 0
                && persistentSubentityClassVersion
                       <= std::numeric_limits<std::uint16_t>::max()
                && readBitLongWithinBody(&edgeProbe, version, objectDataEnd,
                                         persistentSubentityIndex1)
                && readBitLongWithinBody(&edgeProbe, version, objectDataEnd,
                                         persistentSubentityIndex2)
                && readBitWithinBody(&edgeProbe, version, objectDataEnd,
                                     dependentOnCompoundObject)
                && edgeProbe.isGood()
                && objectBodyFitsSize(currentObjectDwgBit(&edgeProbe),
                                      objectDataEnd);
            if (edgeTailParsed) {
                bodyProbe = edgeProbe;
            } else {
                // Retain the common prefix for diagnostics/raw preservation,
                // but never mark an unrecognized Edge tail complete.
                geomEdgeTailIncomplete = true;
                complete = readBitWithinBody(
                    &bodyProbe, version, objectDataEnd,
                    dependentOnCompoundObject);
            }
        } else if (complete) {
            complete = readBitWithinBody(
                &bodyProbe, version, objectDataEnd,
                dependentOnCompoundObject);
        }
        complete = complete && bodyProbe.isGood() && textProbe->isGood()
            && objectBodyFitsSize(currentObjectDwgBit(&bodyProbe),
                                  objectDataEnd)
            && objectBodyFitsSize(currentObjectDwgBit(textProbe),
                                  stringDataEnd);
        if (!complete)
            return fail();
        *buf = bodyProbe;
        if (separateStringBuffer)
            *sBuf = stringProbe;
        m_geomDependencyFieldsParsed = true;
        m_geomClassVersion = geomClassVersion;
        m_geomEnabled = enabled;
        m_geomPersistentSubentityClassName =
            std::move(persistentSubentityClassName);
        if (edgeTailParsed
            && m_geomPersistentSubentityClassName
                == "AcDbAssocEdgePersSubentId") {
            m_geomPersistentSubentityFieldsParsed = true;
            m_geomPersistentSubentityClassVersion =
                persistentSubentityClassVersion;
            m_geomPersistentSubentityIndex1 = persistentSubentityIndex1;
            m_geomPersistentSubentityIndex2 = persistentSubentityIndex2;
        }
        m_geomDependentOnCompoundObject = dependentOnCompoundObject;
        appendPrefixStatus(
            DRW_AssociativePrefixStatus::Kind::AcDbAssocGeomDependency,
            geomStartBit, prefixStatusFromGood(complete), m_geomClassVersion,
            0, 4, 0);
    } else if (rn == "ACDBASSOCDIMDEPENDENCYBODY"
               || rn == "ASSOCDIMDEPENDENCYBODY") {
        const std::uint64_t startBit = currentObjectDwgBit(buf);
        const bool separateStringBuffer = sBuf != buf;
        dwgBuffer bodyProbe = *buf;
        dwgBuffer stringProbe = *sBuf;
        dwgBuffer *textProbe = separateStringBuffer ? &stringProbe
                                                    : &bodyProbe;
        const std::uint32_t bodyEnd = objectDataEndKnown
            ? objectDataEnd : boundedBodyEnd;
        std::int32_t dependencyBodyVersion = 0;
        std::int32_t dimBaseVersion = 0;
        std::int32_t classVersion = 0;
        UTF8STRING bodyName;
        const bool modern = version > DRW::AC1018;
        const bool complete = (!modern || objectDataEndKnown)
            && readBitShortWithinBody(&bodyProbe, version, bodyEnd,
                                      dependencyBodyVersion)
            && readBitShortWithinBody(&bodyProbe, version, bodyEnd,
                                      dimBaseVersion)
            && readVariableTextWithinBounds(
                &bodyProbe, textProbe, version, boundedBodyEnd,
                stringDataEnd, bodyName)
            && readBitShortWithinBody(&bodyProbe, version, bodyEnd,
                                      classVersion)
            && dependencyBodyVersion >= 0
            && dimBaseVersion >= 0
            && classVersion >= 0
            && dependencyBodyVersion
                   <= std::numeric_limits<std::uint16_t>::max()
            && dimBaseVersion <= std::numeric_limits<std::uint16_t>::max()
            && classVersion <= std::numeric_limits<std::uint16_t>::max()
            && bodyProbe.isGood() && textProbe->isGood()
            && objectBodyFitsSize(currentObjectDwgBit(&bodyProbe), bodyEnd)
            && objectBodyFitsSize(currentObjectDwgBit(textProbe),
                                  stringDataEnd);
        const auto status = makeAssocPrefixStatus(
            DRW_AssociativePrefixStatus::Kind::AcDbAssocDependencyBody,
            startBit,
            complete ? currentObjectDwgBit(&bodyProbe) : currentObjectDwgBit(buf),
            prefixStatusFromGood(complete),
            static_cast<std::uint16_t>(std::max(0, classVersion)),
            0, complete ? 4u : 0u, 0);
        m_prefixStatuses.push_back(status);
        if (!complete)
            return fail();

        *buf = bodyProbe;
        if (separateStringBuffer)
            *sBuf = stringProbe;
        m_dependencyBodyVersion =
            static_cast<std::uint16_t>(dependencyBodyVersion);
        m_dimBaseVersion = static_cast<std::uint16_t>(dimBaseVersion);
        m_classVersion = static_cast<std::uint16_t>(classVersion);
        name = std::move(bodyName);
        m_dimensionDependencyBodyParsed = true;
        DRW_DBG("ACDBASSOCDIMDEPENDENCYBODY span/handle/owner/versions/name=");
        DRW_DBG(startBit); DRW_DBG("/");
        DRW_DBG(currentObjectDwgBit(buf)); DRW_DBG("/");
        DRW_DBG(handle); DRW_DBG("/");
        DRW_DBG(parsedParentHandle); DRW_DBG("/");
        DRW_DBG(m_dependencyBodyVersion); DRW_DBG("/");
        DRW_DBG(m_dimBaseVersion); DRW_DBG("/");
        DRW_DBG(m_classVersion); DRW_DBG("/");
        DRW_DBG(name.c_str()); DRW_DBG("\n");
    } else if (m_recordName == "ACDBASSOCALIGNEDDIMACTIONBODY") {
        const std::uint64_t startBit = currentObjectDwgBit(buf);
        dwgBuffer bodyProbe = *buf;
        dwgBuffer handleProbe = hBuff;
        std::int32_t classVersion = 0;
        std::int32_t ignoredActionBodyVersion = 0;
        std::uint32_t dependencyHandle = 0;
        std::uint32_t rNodeHandle = 0;
        std::uint32_t dNodeHandle = 0;
        const std::uint32_t bodyEnd = objectDataEndKnown
            ? objectDataEnd : objSize;
        const auto readShort = [&]() {
            return readBitShortWithinBody(&bodyProbe, version, bodyEnd,
                                          classVersion);
        };
        const auto readLong = [&]() {
            return readBitLongWithinBody(&bodyProbe, version, bodyEnd,
                                         ignoredActionBodyVersion);
        };
        const bool modern = version > DRW::AC1018;
        const bool complete = readShort()
            && readHandleTransactional(&handleProbe, dependencyHandle)
            && readLong()
            && readHandleTransactional(&handleProbe, rNodeHandle)
            && readHandleTransactional(&handleProbe, dNodeHandle)
            && bodyProbe.isGood() && handleProbe.isGood()
            && (!modern || (objectDataEndKnown
                            && objectBodyFitsSize(
                                currentObjectDwgBit(&bodyProbe), bodyEnd)));
        const auto status = makeAssocPrefixStatus(
            DRW_AssociativePrefixStatus::Kind::AcDbAssocActionBody,
            startBit, currentObjectDwgBit(&bodyProbe),
            prefixStatusFromGood(complete),
            static_cast<std::uint16_t>(std::max(0, classVersion)), 3, 0, 0);
        if (!complete) {
            m_prefixStatuses.push_back(status);
            if (modern)
                return fail();
        } else {
            *buf = bodyProbe;
            hBuff = handleProbe;
            m_classVersion = static_cast<std::uint16_t>(classVersion);
            m_dependencyHandle = dependencyHandle;
            m_rNodeHandle = rNodeHandle;
            m_dNodeHandle = dNodeHandle;
            m_prefixStatuses.push_back(status);
        }
    } else if (m_recordName == "ACDBASSOCVERTEXACTIONPARAM") {
        const std::uint64_t prefixStartBit = currentObjectDwgBit(buf);
        const bool separateStringBuffer = sBuf != buf;
        dwgBuffer bodyProbe = *buf;
        dwgBuffer stringProbe = *sBuf;
        dwgBuffer handleProbe = hBuff;
        dwgBuffer *textProbe = separateStringBuffer ? &stringProbe : &bodyProbe;
        std::int32_t ignoredVersion = 0;
        std::int32_t ignoredAapVersion = 0;
        std::int32_t dependencyClassVersion = 0;
        std::uint32_t dependencyHandle = 0;
        std::size_t decodedHandleCount = 0u;
        const auto readDependencyHandle = [&]() {
            if (!readHandleTransactional(&handleProbe, dependencyHandle))
                return false;
            ++decodedHandleCount;
            return true;
        };
        UTF8STRING ignoredName;
        const bool prefixParsed =
            readBitShortWithinBody(&bodyProbe, version, boundedBodyEnd,
                                   ignoredVersion)
            && (version < DRW::AC1027
                || readBitLongWithinBody(&bodyProbe, version, boundedBodyEnd,
                                         ignoredAapVersion))
            && readVariableTextWithinBounds(&bodyProbe, textProbe, version,
                                            boundedBodyEnd, stringDataEnd,
                                            ignoredName);
        const std::uint64_t prefixEndBit = currentObjectDwgBit(&bodyProbe);
        const bool bodyParsed =
            prefixParsed
            && readBitLongWithinBody(&bodyProbe, version, boundedBodyEnd,
                                     ignoredAapVersion)
            && readDependencyHandle()
            && readBitLongWithinBody(&bodyProbe, version, boundedBodyEnd,
                                     dependencyClassVersion)
            && dependencyClassVersion >= 0
            && dependencyClassVersion
                   <= std::numeric_limits<std::uint16_t>::max()
            && read3BitDoubleWithinBody(&bodyProbe, version, boundedBodyEnd,
                                        m_point)
            && bodyProbe.isGood() && textProbe->isGood()
            && handleProbe.isGood()
            && objectBodyFitsSize(currentObjectDwgBit(&bodyProbe),
                                  boundedBodyEnd)
            && objectBodyFitsSize(currentObjectDwgBit(textProbe),
                                  stringDataEnd);
        if (!bodyParsed)
            return fail();

        *buf = bodyProbe;
        if (separateStringBuffer)
            *sBuf = stringProbe;
        hBuff = handleProbe;
        m_actionParamPrefixParsed = true;
        m_singleDependencyActionParamParsed = true;
        m_dependencyHandle = dependencyHandle;
        m_classVersion = static_cast<std::uint16_t>(dependencyClassVersion);
        m_prefixStatuses.push_back(makeAssocPrefixStatus(
            DRW_AssociativePrefixStatus::Kind::AcDbAssocActionParam,
            prefixStartBit, prefixEndBit,
            DRW_AssociativePrefixStatus::ParseStatus::Complete,
            m_classVersion, decodedHandleCount, 0, 0));
    } else if (m_recordName == "ACDBASSOCOSNAPPOINTREFACTIONPARAM") {
        const std::uint64_t prefixStartBit = currentObjectDwgBit(buf);
        const bool separateStringBuffer = sBuf != buf;
        dwgBuffer bodyProbe = *buf;
        dwgBuffer stringProbe = *sBuf;
        dwgBuffer handleProbe = hBuff;
        dwgBuffer *textProbe = separateStringBuffer ? &stringProbe : &bodyProbe;
        std::int32_t ignoredVersion = 0;
        std::int32_t ignoredAapVersion = 0;
        std::int32_t compoundClassVersion = 0;
        std::int32_t compoundBs1 = 0;
        std::int32_t compoundParamCount = 0;
        std::int32_t childStatus = 0;
        std::int32_t childId = 0;
        std::int32_t childTailValue = 0;
        std::int32_t parsedStatus = 0;
        std::uint8_t parsedOsnapMode = 0;
        double parsedParameter = 0.0;
        std::size_t decodedHandleCount = 0u;
        const auto readDecodedHandle = [&](std::uint32_t& value) {
            if (!readHandleTransactional(&handleProbe, value))
                return false;
            ++decodedHandleCount;
            return true;
        };
        UTF8STRING ignoredName;
        const bool prefixParsed =
            readBitShortWithinBody(&bodyProbe, version, boundedBodyEnd,
                                   ignoredVersion)
            && (version < DRW::AC1027
                || readBitLongWithinBody(&bodyProbe, version, boundedBodyEnd,
                                         ignoredAapVersion))
            && readVariableTextWithinBounds(&bodyProbe, textProbe, version,
                                            boundedBodyEnd, stringDataEnd,
                                            ignoredName)
            && readBitShortWithinBody(&bodyProbe, version, boundedBodyEnd,
                                      compoundClassVersion)
            && readBitShortWithinBody(&bodyProbe, version, boundedBodyEnd,
                                      compoundBs1)
            && readBitLongWithinBody(&bodyProbe, version, boundedBodyEnd,
                                     compoundParamCount)
            && isValidAssocCount(compoundParamCount)
            && static_cast<std::uint64_t>(compoundParamCount)
                   <= minimumHandleCountBudgetWithin(&handleProbe, handleEndBit);
        (void)compoundBs1;
        bool hasChildParam = false;
        bool bodyParsed = prefixParsed;
        if (bodyParsed) {
            for (std::int32_t i = 0; i < compoundParamCount; ++i) {
                std::uint32_t ignoredHandle = 0;
                if (!readDecodedHandle(ignoredHandle)) {
                    bodyParsed = false;
                    break;
                }
            }
        }
        if (bodyParsed)
            bodyParsed = readBitWithinBody(&bodyProbe, version, boundedBodyEnd,
                                           hasChildParam);
        if (bodyParsed && hasChildParam) {
            bodyParsed = readBitShortWithinBody(&bodyProbe, version,
                                                boundedBodyEnd,
                                                childStatus)
                && readBitLongWithinBody(&bodyProbe, version, boundedBodyEnd,
                                         childId);
            std::uint32_t ignoredHandle = 0;
            if (bodyParsed)
                bodyParsed = readDecodedHandle(ignoredHandle);
        }
        if (bodyParsed && childId != 0) {
            std::uint32_t ignoredHandle = 0;
            bodyParsed = readDecodedHandle(ignoredHandle)
                && readBitLongWithinBody(&bodyProbe, version, boundedBodyEnd,
                                         childTailValue)
                && readDecodedHandle(ignoredHandle);
        }
        bodyParsed = bodyParsed
            && readBitShortWithinBody(&bodyProbe, version, boundedBodyEnd,
                                      parsedStatus)
            && readRawCharWithinBody(&bodyProbe, version, boundedBodyEnd,
                                     parsedOsnapMode)
            && readBitDoubleWithinBody(&bodyProbe, version, boundedBodyEnd,
                                       parsedParameter)
            && bodyProbe.isGood() && textProbe->isGood()
            && handleProbe.isGood()
            && objectBodyFitsSize(currentObjectDwgBit(&bodyProbe),
                                  boundedBodyEnd)
            && objectBodyFitsSize(currentObjectDwgBit(textProbe),
                                  stringDataEnd);
        if (!bodyParsed)
            return fail();

        *buf = bodyProbe;
        if (separateStringBuffer)
            *sBuf = stringProbe;
        hBuff = handleProbe;
        m_actionParamPrefixParsed = true;
        m_compoundActionParamParsed = true;
        m_status = parsedStatus;
        m_osnapMode = parsedOsnapMode;
        m_parameter = parsedParameter;
        m_prefixStatuses.push_back(makeAssocPrefixStatus(
            DRW_AssociativePrefixStatus::Kind::AcDbAssocActionParam,
            prefixStartBit, currentObjectDwgBit(&bodyProbe),
            DRW_AssociativePrefixStatus::ParseStatus::Complete,
            static_cast<std::uint16_t>(std::max(0, compoundClassVersion)),
            decodedHandleCount, 0, compoundParamCount));
    } else if (rn == "ACDBPERSSUBENTMANAGER") {
        // Match the bare manager by class metadata, not a global numeric
        // object type. ACDBASSOCPERSSUBENTMANAGER is a different class and
        // intentionally falls through to the opaque-shell path below.
        // The currently decoded longer prefix is:
        // class_version, unknown_0, unknown_2, numassocsteps,
        // numassocsubents, num_steps + steps[], num_subents + subents[].
        // The vectors are scalar BL values; only the following common handle
        // stream contains object references.
        const bool hasAbsentStringFooter = version > DRW::AC1018
            && objSize != 0 && boundedBodyEnd == objSize
            && currentObjectDwgBit(sBuf) == objSize;
        // ODA section 20.1: only R2007+ has the string-presence footer bit.
        // Exclude that bit from modern body limits; legacy RL values already
        // identify the full pre-handles boundary.
        const std::uint32_t bodyEndBit = version > DRW::AC1018
            ? boundedBodyEnd - (hasAbsentStringFooter ? 1u : 0u)
            : boundedBodyEnd;
        const std::uint64_t prefixStartBit = currentObjectDwgBit(buf);
        const auto readBodyBitLongFrom = [&](dwgBuffer *input,
                                             std::int32_t& value) {
            const std::uint64_t startBit = currentObjectDwgBit(input);
            const bool good = bodyEndBit != 0
                && readBitLongWithinBody(input, version, bodyEndBit, value);
            DRW_DBG("PERSUBENTMGR BL start/end/limit/good/value=");
            DRW_DBG(startBit); DRW_DBG("/");
            DRW_DBG(currentObjectDwgBit(input)); DRW_DBG("/");
            DRW_DBG(bodyEndBit); DRW_DBG("/"); DRW_DBG(good ? 1 : 0);
            if (good) { DRW_DBG("/"); DRW_DBG(value); }
            DRW_DBG("\n");
            return good;
        };
        const auto readBodyBitLong = [&](std::int32_t& value) {
            return readBodyBitLongFrom(buf, value);
        };
        const auto readBodyCount = [&](std::uint32_t& value) {
            std::int32_t parsed = 0;
            if (!readBodyBitLong(parsed) || !isValidAssocCount(parsed))
                return false;
            value = static_cast<std::uint32_t>(parsed);
            return true;
        };
        const auto readBodyVector = [&](std::vector<std::uint32_t>& values,
                                        std::uint32_t count) {
            if (!DRW::reserve(values, static_cast<int>(count)))
                return false;
            for (std::uint32_t i = 0; i < count; ++i) {
                std::int32_t value = 0;
                if (!readBodyBitLong(value) || value < 0)
                    return false;
                values.push_back(static_cast<std::uint32_t>(value));
            }
            return true;
        };
        if (version <= DRW::AC1018) {
            bool admittedLegacyAc1015Prefix = false;
            if (version == DRW::AC1015 && objSize != 0
                && objectDataEndKnown) {
                dwgBuffer legacyProbe = *buf;
                std::int32_t classVersion = 0;
                std::int32_t unknown0 = 0;
                std::int32_t unknown2 = 0;
                std::int32_t associationSteps = 0;
                std::int32_t associationSubentities = 0;
                std::int32_t stepCount = 0;
                std::array<std::int32_t, 2> steps{};
                const bool prefixParsed =
                    readBodyBitLongFrom(&legacyProbe, classVersion)
                    && readBodyBitLongFrom(&legacyProbe, unknown0)
                    && readBodyBitLongFrom(&legacyProbe, unknown2)
                    && readBodyBitLongFrom(&legacyProbe, associationSteps)
                    && readBodyBitLongFrom(&legacyProbe,
                                           associationSubentities)
                    && readBodyBitLongFrom(&legacyProbe, stepCount)
                    && stepCount == 2
                    && readBodyBitLongFrom(&legacyProbe, steps[0])
                    && readBodyBitLongFrom(&legacyProbe, steps[1]);
                const bool exactPhysicalPrefix = prefixParsed
                    && classVersion == 2 && unknown0 == 0 && unknown2 == 2
                    && associationSteps == 4
                    && associationSubentities == 0
                    && steps[0] == 3 && steps[1] == 4
                    && currentObjectDwgBit(&legacyProbe) == bodyEndBit;
                if (exactPhysicalPrefix) {
                    *buf = legacyProbe;
                    m_classVersion = static_cast<std::uint16_t>(classVersion);
                    m_persistentUnknown0 =
                        static_cast<std::uint32_t>(unknown0);
                    m_persistentUnknown2 =
                        static_cast<std::uint32_t>(unknown2);
                    m_persistentAssocStepCount =
                        static_cast<std::uint32_t>(associationSteps);
                    m_persistentAssocSubentityCount =
                        static_cast<std::uint32_t>(associationSubentities);
                    m_persistentSteps = {3u, 4u};
                    appendPrefixStatus(
                        DRW_AssociativePrefixStatus::Kind::AcDbAssocActionBody,
                        prefixStartBit,
                        DRW_AssociativePrefixStatus::ParseStatus::Partial,
                        m_classVersion, 0, m_persistentSteps.size(), -1);
                    m_prefixStatuses.back().m_sourceAssumption =
                        "AC1015 class-version-2 source profile [2,0,2,4,0,2,3,4] reaches the RL pre-handles boundary; trailing count is not decoded";
                    admittedLegacyAc1015Prefix = true;
                }
            }
            if (!admittedLegacyAc1015Prefix) {
                appendPrefixStatus(
                    DRW_AssociativePrefixStatus::Kind::AcDbAssocActionBody,
                    currentObjectDwgBit(buf),
                    DRW_AssociativePrefixStatus::ParseStatus::Missing,
                    m_classVersion);
            }
        } else if (objSize == 0) {
            return fail();
        } else {
            std::int32_t classVersion = 0;
            std::int32_t unknown0 = 0;
            std::int32_t unknown2 = 0;
            if (!readBodyBitLong(classVersion) || classVersion < 0
                || classVersion > 3 || !readBodyBitLong(unknown0)
                || unknown0 < 0 || !readBodyBitLong(unknown2)
                || unknown2 < 0
                || !readBodyCount(m_persistentAssocStepCount)
                || !readBodyCount(m_persistentAssocSubentityCount)) {
                appendPrefixStatus(
                    DRW_AssociativePrefixStatus::Kind::AcDbAssocActionBody,
                    currentObjectDwgBit(buf),
                    DRW_AssociativePrefixStatus::ParseStatus::Partial,
                    m_classVersion);
                return fail();
            }
            m_classVersion = static_cast<std::uint16_t>(classVersion);
            m_persistentUnknown0 = static_cast<std::uint32_t>(unknown0);
            m_persistentUnknown2 = static_cast<std::uint32_t>(unknown2);
            std::uint32_t stepCount = 0;
            std::uint32_t subentityCount = 0;
            // ACadRust 0.6.8's runtime PERSUBENTMGR route reads the five
            // scalar prefix values, then consumes a flat BL tail. Its
            // hash-bound AC1027/AC1032 observations contain one two-bit BL
            // zero after [2,0,2,0,0], but the reader does not establish
            // whether that zero is a count or another scalar. Publish only
            // the bounded prefix and leave those bits opaque.
            dwgBuffer opaqueTailProbe = buf->forkIndependent();
            std::int32_t opaqueTailValue = -1;
            const bool exactOpaqueZeroTail =
                bodyEndBit >= currentObjectDwgBit(buf)
                && bodyEndBit - currentObjectDwgBit(buf) == 2u
                && readBitLongWithinBody(&opaqueTailProbe, version,
                                         bodyEndBit, opaqueTailValue)
                && opaqueTailValue == 0
                && currentObjectDwgBit(&opaqueTailProbe) == bodyEndBit;
            const bool abbreviatedAc1027OrAc1032Prefix =
                (version == DRW::AC1027 || version == DRW::AC1032)
                && classVersion == 2 && unknown0 == 0 && unknown2 == 2
                && m_persistentAssocStepCount == 0u
                && m_persistentAssocSubentityCount == 0u
                && exactOpaqueZeroTail;
            if (abbreviatedAc1027OrAc1032Prefix) {
                appendPrefixStatus(
                    DRW_AssociativePrefixStatus::Kind::AcDbAssocActionBody,
                    prefixStartBit,
                    DRW_AssociativePrefixStatus::ParseStatus::Partial,
                    m_classVersion, 0, 0, -1);
                m_prefixStatuses.back().m_sourceAssumption =
                    version == DRW::AC1027
                    ? "AC1027 class-version-2 source prefix [2,0,2,0,0] has a bounded two-bit BL-zero tail; ACadRust 0.6.8 consumes the tail as a flat scalar run without establishing its role"
                    : "AC1032 class-version-2 source prefix [2,0,2,0,0] has a bounded two-bit BL-zero tail; ACadRust 0.6.8 consumes the tail as a flat scalar run without establishing its role";
            } else if (!readBodyCount(stepCount)
                       || !readBodyVector(m_persistentSteps, stepCount)) {
                appendPrefixStatus(
                    DRW_AssociativePrefixStatus::Kind::AcDbAssocActionBody,
                    currentObjectDwgBit(buf),
                    DRW_AssociativePrefixStatus::ParseStatus::Partial,
                    m_classVersion);
                return fail();
            }
            // These source-matched prefixes end at the independently bounded
            // pre-handles region. Keep them partial and leave the disputed
            // trailing count undecoded; a DXF projection does not establish
            // the meaning of any remaining DWG bits.
            const bool abbreviatedAc1021Prefix = version == DRW::AC1021
                && classVersion == 2 && unknown0 == 0 && unknown2 == 2
                && m_persistentAssocSubentityCount == 0u
                && hasAbsentStringFooter
                && currentObjectDwgBit(buf) == bodyEndBit;
            const bool abbreviatedAc1024Prefix = version == DRW::AC1024
                && classVersion == 2 && unknown0 == 0 && unknown2 == 2
                && m_persistentAssocSubentityCount == 0u
                && stepCount == 2u
                && m_persistentSteps.size() == 2u
                && ((m_persistentAssocStepCount == 2u
                     && m_persistentSteps[0] == 1u
                     && m_persistentSteps[1] == 2u)
                    || (m_persistentAssocStepCount == 4u
                        && m_persistentSteps[0] == 3u
                        && m_persistentSteps[1] == 4u))
                && hasAbsentStringFooter
                && currentObjectDwgBit(buf) == bodyEndBit;
            const bool abbreviatedSourcePrefix = abbreviatedAc1021Prefix
                || abbreviatedAc1024Prefix;
            if (!abbreviatedAc1027OrAc1032Prefix
                && !abbreviatedSourcePrefix
                && (!readBodyCount(subentityCount)
                    || !readBodyVector(m_persistentSubentityIds, subentityCount)))
                return fail();
            if (!abbreviatedAc1027OrAc1032Prefix) {
                // Staying within the bounded body proves only that these
                // fields did not overrun it. Mark the prefix complete only
                // when the decoded fields consume the body; otherwise the
                // remainder must stay an unvalidated opaque tail.
                const bool bodyFullyConsumed =
                    currentObjectDwgBit(buf) == bodyEndBit;
                const bool completePrefix = bodyFits() && bodyFullyConsumed
                    && !abbreviatedSourcePrefix;
                appendPrefixStatus(
                    DRW_AssociativePrefixStatus::Kind::AcDbAssocActionBody,
                    prefixStartBit,
                    completePrefix
                        ? DRW_AssociativePrefixStatus::ParseStatus::Complete
                        : DRW_AssociativePrefixStatus::ParseStatus::Partial,
                    m_classVersion, 0,
                    m_persistentSteps.size()
                        + m_persistentSubentityIds.size(),
                    abbreviatedSourcePrefix
                        ? -1 : static_cast<std::int32_t>(subentityCount));
            }
            if (abbreviatedSourcePrefix) {
                m_prefixStatuses.back().m_sourceAssumption = abbreviatedAc1024Prefix
                    ? (m_persistentAssocStepCount == 4u
                        ? "AC1024 class-version-2 source prefix with association-step count 4 and steps [3,4] ends before the string-presence bit; final subentity count is not decoded"
                        : "AC1024 class-version-2 source prefix with steps [1,2] ends before the string-presence bit; final subentity count is not decoded")
                    : "AC1021 class-version-2 source prefix ends before the string-presence bit; final subentity count is not decoded";
            }
        }
        // The manager's num_subents is a scalar-vector count, not the
        // repeated 330 handle count used by DXF. Do not consume hBuff here;
        // commonHandlesOk above owns that stream and publishes its owner,
        // reactors, and extension dictionary below.
    } else if (rn == "ACDBASSOC2DCONSTRAINTGROUP"
               && version == DRW::AC1024) {
        if (!readActionFields())
            return fail();

        const std::uint64_t groupStartBit = currentObjectDwgBit(buf);
        dwgBuffer bodyProbe = *buf;
        dwgBuffer handleProbe = hBuff;
        std::int32_t groupVersion = 0;
        bool groupFlag = false;
        std::array<DRW_Coord, 3> workplane{};
        std::uint32_t groupReference = 0u;
        std::int32_t actionCount = 0;
        std::int32_t nextNodeId = 0;
        std::int32_t nodeCount = 0;
        std::vector<std::uint32_t> actions;
        std::vector<DRW_AssociativeConstraintNode> constraintNodes;
        size_t decodedHandleCount = 0u;
        size_t groupStage = 0u;
        bool boundedCountOverflow = false;
        bool allocationFailure = false;
        bool constraintNodesParsed = false;
        dwgBuffer groupStringProbe = *sBuf;
        const auto groupStep = [&groupStage](bool ok) {
            if (ok)
                ++groupStage;
            return ok;
        };
        bool complete = objectDataEndKnown
            && groupStep(readBitLongWithinBody(&bodyProbe, version,
                                               objectDataEnd, groupVersion))
            && groupStep(readBitWithinBody(&bodyProbe, version, objectDataEnd,
                                           groupFlag))
            && groupStep(read3BitDoubleWithinBody(
                &bodyProbe, version, objectDataEnd, workplane[0]))
            && groupStep(read3BitDoubleWithinBody(
                &bodyProbe, version, objectDataEnd, workplane[1]))
            && groupStep(read3BitDoubleWithinBody(
                &bodyProbe, version, objectDataEnd, workplane[2]))
            && groupStep(readHandleTransactionalWithCode(
                &handleProbe, groupReference, DRW::DwgSoftPointer, true))
            && groupStep(readBitLongWithinBody(&bodyProbe, version,
                                               objectDataEnd, actionCount));
        const bool actionCountRead = complete;
        if (complete) {
            if (!isValidAssocCount(actionCount)) {
                boundedCountOverflow = true;
                complete = false;
            } else if (static_cast<std::uint64_t>(actionCount)
                       > minimumHandleCountBudgetWithin(&handleProbe,
                                                       handleEndBit)) {
                complete = false;
            } else {
                ++groupStage;
            }
        }
        if (complete) {
            if (!DRW::reserve(actions, actionCount)) {
                complete = false;
                allocationFailure = true;
            }
            for (std::int32_t i = 0; complete && i < actionCount; ++i) {
                std::uint32_t actionHandle = 0u;
                // The AC1024 source handle stream uses hard-ownership code 3
                // for this field, matching its DXF 360 carrier. A peer schema
                // labels the handle code 4, so retain the empirically read
                // source role for this exact profile instead of copying that
                // inconsistent declaration.
                if (!readHandleTransactionalWithCode(
                        &handleProbe, actionHandle, DRW::DwgHardOwnership,
                        false)
                    || actionHandle == 0u) {
                    complete = false;
                    break;
                }
                actions.push_back(actionHandle);
                ++decodedHandleCount;
            }
            if (complete)
                ++groupStage;
        }
        bool nextNodeIdRead = false;
        bool nodeCountRead = false;
        // The same-input AC1024 peer run shows a next-node-ID seed immediately
        // before the inline node count. The seed is not the node count. Keep
        // nonempty tails raw until their detached class names and class-specific
        // data are decoded.
        if (complete && groupVersion != 0 && groupVersion != 2)
            complete = false;
        if (complete) {
            nextNodeIdRead = readBitLongWithinBody(
                &bodyProbe, version, objectDataEnd, nextNodeId);
            complete = nextNodeIdRead && nextNodeId >= 0;
        }
        if (complete) {
            if (groupVersion == 2 && nextNodeId != 0) {
                // A nonzero seed can begin the alternate registered layout.
                // Treat it as an inline list only when a positive bounded
                // count is followed by a fully decoded inline node sequence.
                dwgBuffer countProbe = bodyProbe.forkIndependent();
                std::int32_t candidateCount = 0;
                if (readBitLongWithinBody(&countProbe, version,
                                          objectDataEnd, candidateCount)
                    && candidateCount > 0) {
                    bodyProbe = countProbe;
                    nodeCount = candidateCount;
                    nodeCountRead = true;
                } else {
                    complete = false;
                }
            } else {
                nodeCountRead = readBitLongWithinBody(
                    &bodyProbe, version, objectDataEnd, nodeCount);
            }
            complete = nodeCountRead;
            if (complete && !isValidAssocCount(nodeCount)) {
                boundedCountOverflow = true;
                complete = false;
            } else if (complete
                       && !countFitsObjectBody(&bodyProbe, version,
                                               objectDataEnd, nodeCount,
                                               groupVersion == 0 ? 16u : 24u)) {
                complete = false;
            } else if (complete) {
                ++groupStage;
            }
        }
        if (complete && groupVersion == 0 && nodeCount == 0) {
            constraintNodesParsed = consumeZeroPaddingWithinBounds(
                &groupStringProbe, stringDataEnd, 7u);
            complete = constraintNodesParsed;
        }
        const bool inlineNodeList = groupVersion == 0
            || (groupVersion == 2 && nodeCount > 0);
        if (complete && inlineNodeList && nodeCount > 0) {
            if (!DRW::reserve(constraintNodes, nodeCount)) {
                complete = false;
                allocationFailure = true;
            }
            for (std::int32_t i = 0; complete && i < nodeCount; ++i) {
                dwgBuffer nodeBodyProbe = bodyProbe.forkIndependent();
                dwgBuffer nodeStringProbe = groupStringProbe.forkIndependent();
                DRW_AssociativeConstraintNode node;
                std::int32_t connectionCount = 0;
                UTF8STRING className;
                if (!readAssocConstraintClassNameWithinBounds(
                        &nodeBodyProbe, &nodeStringProbe, version,
                        objectDataEnd, stringDataEnd, className)
                    || !readBitLongWithinBody(&nodeBodyProbe, version,
                                              objectDataEnd, node.m_nodeId)) {
                    complete = false;
                    break;
                }
                if (groupVersion == 2) {
                    node.m_hasStatus = readRawCharWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        node.m_status);
                    complete = node.m_hasStatus;
                }
                if (complete)
                    complete = readBitLongWithinBody(
                        &nodeBodyProbe, version, objectDataEnd,
                        connectionCount);
                if (!complete)
                    break;
                if (!isValidAssocCount(connectionCount)) {
                    boundedCountOverflow = true;
                    complete = false;
                    break;
                }
                if (!countFitsObjectBody(&nodeBodyProbe, version,
                                         objectDataEnd, connectionCount,
                                         8u)) {
                    complete = false;
                    break;
                }
                if (!DRW::reserve(node.m_connections, connectionCount)) {
                    complete = false;
                    allocationFailure = true;
                    break;
                }
                bool connectionsRead = true;
                for (std::int32_t connectionIndex = 0;
                     connectionsRead && connectionIndex < connectionCount;
                     ++connectionIndex) {
                    std::int32_t connection = 0;
                    connectionsRead = readBitLongWithinBody(
                        &nodeBodyProbe, version, objectDataEnd, connection);
                    if (connectionsRead)
                        node.m_connections.push_back(connection);
                }
                if (!connectionsRead) {
                    complete = false;
                    break;
                }
                node.m_className = std::move(className);
                if (!isPlainAssociativeGeometricalConstraint(
                        node.m_className)) {
                    if (isAssociativeConstrainedImplicitPoint(
                            node.m_className)) {
                        dwgBuffer nodeHandleProbe =
                            handleProbe.forkIndependent();
                        dwgHandle geometryDependency;
                        std::int32_t geometryNodeId = 0;
                        DRW_Coord point;
                        std::uint8_t pointType = 0;
                        std::int32_t pointIndex = 0;
                        std::int32_t curveNodeId = 0;
                        const bool handleRead = readBoundedObjectHandle(
                            nodeHandleProbe, 0u, false, geometryDependency,
                            handleEndBit)
                            && geometryDependency.code
                                   == DRW::DwgSoftPointer;
                        const bool pointPresent = handleRead
                            && geometryDependency.ref64 != 0u;
                        bool implicitPointParsed = handleRead
                            && readBitLongWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                geometryNodeId)
                            && (!pointPresent
                                || read3BitDoubleWithinBody(
                                    &nodeBodyProbe, version, objectDataEnd,
                                    point))
                            && readRawCharWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                pointType)
                            && readBitLongWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                pointIndex)
                            && readBitLongWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                curveNodeId);
                        if (!implicitPointParsed) {
                            constraintNodes.push_back(std::move(node));
                            complete = false;
                            break;
                        }
                        node.m_dataKind =
                            DRW_AssociativeConstraintNode::DataKind::ImplicitPoint;
                        node.m_hasGeometryDependency = true;
                        node.m_geometryDependencyCode =
                            geometryDependency.code;
                        node.m_geometryDependencyHandle =
                            geometryDependency.ref64;
                        node.m_geometryNodeId = geometryNodeId;
                        node.m_hasPoint = pointPresent;
                        if (pointPresent)
                            node.m_point = point;
                        node.m_pointType = pointType;
                        node.m_pointIndex = pointIndex;
                        node.m_curveNodeId = curveNodeId;
                        node.m_classDataParsed = true;
                        constraintNodes.push_back(std::move(node));
                        bodyProbe = nodeBodyProbe;
                        groupStringProbe = nodeStringProbe;
                        handleProbe = nodeHandleProbe;
                        ++decodedHandleCount;
                        continue;
                    }
                    if (isAssociativeConstrainedBoundedLine(
                            node.m_className)) {
                        dwgBuffer nodeHandleProbe =
                            handleProbe.forkIndependent();
                        dwgHandle geometryDependency;
                        std::int32_t geometryNodeId = 0;
                        DRW_Coord point;
                        DRW_Coord direction;
                        bool isRay = false;
                        DRW_Coord startPoint;
                        DRW_Coord endPoint;
                        const bool handleRead = readBoundedObjectHandle(
                            nodeHandleProbe, 0u, false, geometryDependency,
                            handleEndBit)
                            && geometryDependency.code
                                   == DRW::DwgSoftPointer
                            && geometryDependency.ref64 != 0u;
                        const bool boundedLineParsed = handleRead
                            && readBitLongWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                geometryNodeId)
                            && read3BitDoubleWithinBody(
                                &nodeBodyProbe, version, objectDataEnd, point)
                            && read3BitDoubleWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                direction)
                            && readBitWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                isRay)
                            && read3BitDoubleWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                startPoint)
                            && read3BitDoubleWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                endPoint);
                        if (!boundedLineParsed) {
                            constraintNodes.push_back(std::move(node));
                            complete = false;
                            break;
                        }
                        node.m_dataKind =
                            DRW_AssociativeConstraintNode::DataKind::BoundedLine;
                        node.m_hasGeometryDependency = true;
                        node.m_geometryDependencyCode =
                            geometryDependency.code;
                        node.m_geometryDependencyHandle =
                            geometryDependency.ref64;
                        node.m_geometryNodeId = geometryNodeId;
                        node.m_hasPoint = true;
                        node.m_point = point;
                        node.m_direction = direction;
                        node.m_isRay = isRay;
                        node.m_startPoint = startPoint;
                        node.m_endPoint = endPoint;
                        node.m_classDataParsed = true;
                        constraintNodes.push_back(std::move(node));
                        bodyProbe = nodeBodyProbe;
                        groupStringProbe = nodeStringProbe;
                        handleProbe = nodeHandleProbe;
                        ++decodedHandleCount;
                        continue;
                    }
                    if (isAssociativeConstrainedCircle(node.m_className)) {
                        dwgBuffer nodeHandleProbe =
                            handleProbe.forkIndependent();
                        dwgHandle geometryDependency;
                        std::int32_t geometryNodeId = 0;
                        DRW_Coord center;
                        DRW_Coord normal;
                        DRW_Coord direction;
                        double radius = 0.0;
                        double startParameter = 0.0;
                        double endParameter = 0.0;
                        const bool handleRead = readBoundedObjectHandle(
                            nodeHandleProbe, 0u, false, geometryDependency,
                            handleEndBit)
                            && geometryDependency.code == DRW::DwgSoftPointer
                            && geometryDependency.ref64 != 0u;
                        const bool circleParsed = handleRead
                            && readBitLongWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                geometryNodeId)
                            && read3BitDoubleWithinBody(
                                &nodeBodyProbe, version, objectDataEnd, center)
                            && read3BitDoubleWithinBody(
                                &nodeBodyProbe, version, objectDataEnd, normal)
                            && read3BitDoubleWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                direction)
                            && readBitDoubleWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                radius)
                            && readBitDoubleWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                startParameter)
                            && readBitDoubleWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                endParameter);
                        if (!circleParsed) {
                            constraintNodes.push_back(std::move(node));
                            complete = false;
                            break;
                        }
                        node.m_dataKind =
                            DRW_AssociativeConstraintNode::DataKind::Circle;
                        node.m_hasGeometryDependency = true;
                        node.m_geometryDependencyCode =
                            geometryDependency.code;
                        node.m_geometryDependencyHandle =
                            geometryDependency.ref64;
                        node.m_geometryNodeId = geometryNodeId;
                        node.m_center = center;
                        node.m_normal = normal;
                        node.m_direction = direction;
                        node.m_radius = radius;
                        node.m_startParameter = startParameter;
                        node.m_endParameter = endParameter;
                        node.m_hasReserved = false;
                        node.m_reserved = 0.0;
                        node.m_classDataParsed = true;
                        DRW_DBG("AC1024 constrained circle decoded id=");
                        DRW_DBG(node.m_nodeId); DRW_DBG(" dependency=");
                        DRW_DBG(node.m_geometryDependencyHandle);
                        DRW_DBG(" center="); DRW_DBG(center.x); DRW_DBG(",");
                        DRW_DBG(center.y); DRW_DBG(","); DRW_DBG(center.z);
                        DRW_DBG(" normal="); DRW_DBG(normal.x);
                        DRW_DBG(","); DRW_DBG(normal.y); DRW_DBG(",");
                        DRW_DBG(normal.z); DRW_DBG(" direction=");
                        DRW_DBG(direction.x); DRW_DBG(",");
                        DRW_DBG(direction.y); DRW_DBG(",");
                        DRW_DBG(direction.z); DRW_DBG(" radius=");
                        DRW_DBG(radius); DRW_DBG(" params=");
                        DRW_DBG(startParameter); DRW_DBG(",");
                        DRW_DBG(endParameter); DRW_DBG(" bodyBit=");
                        DRW_DBG(currentObjectDwgBit(&nodeBodyProbe));
                        DRW_DBG(" handleBit=");
                        DRW_DBG(currentObjectDwgBit(&nodeHandleProbe));
                        DRW_DBG("\n");
                        constraintNodes.push_back(std::move(node));
                        bodyProbe = nodeBodyProbe;
                        groupStringProbe = nodeStringProbe;
                        handleProbe = nodeHandleProbe;
                        ++decodedHandleCount;
                        continue;
                    }
                    if (isAssociativeConstrainedArc(node.m_className)) {
                        dwgBuffer nodeHandleProbe =
                            handleProbe.forkIndependent();
                        dwgHandle geometryDependency;
                        std::int32_t geometryNodeId = 0;
                        DRW_Coord center;
                        DRW_Coord normal;
                        DRW_Coord direction;
                        double radius = 0.0;
                        double startParameter = 0.0;
                        double endParameter = 0.0;
                        DRW_Coord startPoint;
                        DRW_Coord endPoint;
                        const bool handleRead = readBoundedObjectHandle(
                            nodeHandleProbe, 0u, false, geometryDependency,
                            handleEndBit)
                            && geometryDependency.code
                                   == DRW::DwgSoftPointer
                            && geometryDependency.ref64 != 0u;
                        const bool arcParsed = handleRead
                            && readBitLongWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                geometryNodeId)
                            && read3BitDoubleWithinBody(
                                &nodeBodyProbe, version, objectDataEnd, center)
                            && read3BitDoubleWithinBody(
                                &nodeBodyProbe, version, objectDataEnd, normal)
                            && read3BitDoubleWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                direction)
                            && readBitDoubleWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                radius)
                            && readBitDoubleWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                startParameter)
                            && readBitDoubleWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                endParameter)
                            // The AC1024 version-0 inline profile omits the
                            // reserved double used by the later registry form.
                            && read3BitDoubleWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                startPoint)
                            && read3BitDoubleWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                endPoint);
                        if (!arcParsed) {
                            constraintNodes.push_back(std::move(node));
                            complete = false;
                            break;
                        }
                        node.m_dataKind =
                            DRW_AssociativeConstraintNode::DataKind::Arc;
                        node.m_hasGeometryDependency = true;
                        node.m_geometryDependencyCode =
                            geometryDependency.code;
                        node.m_geometryDependencyHandle =
                            geometryDependency.ref64;
                        node.m_geometryNodeId = geometryNodeId;
                        node.m_center = center;
                        node.m_normal = normal;
                        node.m_direction = direction;
                        node.m_radius = radius;
                        node.m_startParameter = startParameter;
                        node.m_endParameter = endParameter;
                        node.m_hasReserved = false;
                        node.m_reserved = 0.0;
                        node.m_startPoint = startPoint;
                        node.m_endPoint = endPoint;
                        node.m_classDataParsed = true;
                        DRW_DBG("AC1024 constrained arc decoded id=");
                        DRW_DBG(node.m_nodeId); DRW_DBG(" dependency=");
                        DRW_DBG(node.m_geometryDependencyHandle);
                        DRW_DBG(" center="); DRW_DBG(center.x); DRW_DBG(",");
                        DRW_DBG(center.y); DRW_DBG(","); DRW_DBG(center.z);
                        DRW_DBG(" normal="); DRW_DBG(normal.x); DRW_DBG(",");
                        DRW_DBG(normal.y); DRW_DBG(","); DRW_DBG(normal.z);
                        DRW_DBG(" direction="); DRW_DBG(direction.x);
                        DRW_DBG(","); DRW_DBG(direction.y); DRW_DBG(",");
                        DRW_DBG(direction.z); DRW_DBG(" radius=");
                        DRW_DBG(radius); DRW_DBG(" params=");
                        DRW_DBG(startParameter); DRW_DBG(",");
                        DRW_DBG(endParameter); DRW_DBG(" start=");
                        DRW_DBG(startPoint.x); DRW_DBG(",");
                        DRW_DBG(startPoint.y); DRW_DBG(",");
                        DRW_DBG(startPoint.z); DRW_DBG(" end=");
                        DRW_DBG(endPoint.x); DRW_DBG(",");
                        DRW_DBG(endPoint.y); DRW_DBG(",");
                        DRW_DBG(endPoint.z); DRW_DBG("\n");
                        constraintNodes.push_back(std::move(node));
                        bodyProbe = nodeBodyProbe;
                        groupStringProbe = nodeStringProbe;
                        handleProbe = nodeHandleProbe;
                        ++decodedHandleCount;
                        continue;
                    }
                    if (isAssociativeDistanceConstraint(node.m_className)) {
                        dwgBuffer nodeHandleProbe =
                            handleProbe.forkIndependent();
                        dwgHandle valueDependency;
                        dwgHandle dimensionDependency;
                        std::int32_t ownerId = 0;
                        bool implied = false;
                        bool active = false;
                        std::uint8_t directionType = 0u;
                        DRW_Coord distance;
                        const bool handlesRead =
                            readBoundedObjectHandle(
                                nodeHandleProbe, 0u, false, valueDependency,
                                handleEndBit)
                            && valueDependency.code == DRW::DwgHardPointer
                            && valueDependency.ref64 != 0u
                            && readBoundedObjectHandle(
                                nodeHandleProbe, 0u, false,
                                dimensionDependency, handleEndBit)
                            && dimensionDependency.code
                                   == DRW::DwgHardPointer
                            && dimensionDependency.ref64 != 0u;
                        const bool distanceParsed = handlesRead
                            && readBitLongWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                ownerId)
                            && readBitWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                implied)
                            && (groupVersion != 2
                                || readBitWithinBody(
                                    &nodeBodyProbe, version, objectDataEnd,
                                    active))
                            && readRawCharWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                directionType)
                            && (directionType == 0u
                                || read3BitDoubleWithinBody(
                                    &nodeBodyProbe, version, objectDataEnd,
                                    distance));
                        if (!distanceParsed) {
                            constraintNodes.push_back(std::move(node));
                            complete = false;
                            break;
                        }
                        node.m_dataKind =
                            DRW_AssociativeConstraintNode::DataKind::Distance;
                        node.m_ownerId = ownerId;
                        node.m_isImplied = implied;
                        node.m_hasActiveFlag = groupVersion == 2;
                        node.m_isActive = active;
                        node.m_hasValueDependencyHandle = true;
                        node.m_valueDependencyCode =
                            valueDependency.code;
                        node.m_valueDependencyHandle =
                            valueDependency.ref64;
                        node.m_hasDimensionDependencyHandle = true;
                        node.m_dimensionDependencyCode =
                            dimensionDependency.code;
                        node.m_dimensionDependencyHandle =
                            dimensionDependency.ref64;
                        node.m_directionType = directionType;
                        node.m_hasDistance = directionType != 0u;
                        if (node.m_hasDistance)
                            node.m_distance = distance;
                        node.m_classDataParsed = true;
                        DRW_DBG("AC1024 distance constraint decoded id=");
                        DRW_DBG(node.m_nodeId); DRW_DBG(" owner=");
                        DRW_DBG(ownerId); DRW_DBG(" implied=");
                        DRW_DBG(implied); DRW_DBG(" dependencies=");
                        DRW_DBG(static_cast<unsigned>(
                            valueDependency.code));
                        DRW_DBG("/"); DRW_DBG(valueDependency.ref64);
                        DRW_DBG(",");
                        DRW_DBG(static_cast<unsigned>(
                            dimensionDependency.code));
                        DRW_DBG("/"); DRW_DBG(dimensionDependency.ref64);
                        DRW_DBG(" directionType=");
                        DRW_DBG(static_cast<unsigned>(directionType));
                        DRW_DBG(" hasDistance=");
                        DRW_DBG(node.m_hasDistance);
                        if (node.m_hasDistance) {
                            DRW_DBG(" distance=");
                            DRW_DBG(distance.x); DRW_DBG(",");
                            DRW_DBG(distance.y); DRW_DBG(",");
                            DRW_DBG(distance.z);
                        }
                        DRW_DBG(" bodyBit=");
                        DRW_DBG(currentObjectDwgBit(&nodeBodyProbe));
                        DRW_DBG(" handleBit=");
                        DRW_DBG(currentObjectDwgBit(&nodeHandleProbe));
                        DRW_DBG("\n");
                        constraintNodes.push_back(std::move(node));
                        bodyProbe = nodeBodyProbe;
                        groupStringProbe = nodeStringProbe;
                        handleProbe = nodeHandleProbe;
                        decodedHandleCount += 2u;
                        continue;
                    }
                    if (isAssociativeVerticalConstraint(
                            node.m_className)) {
                        std::int32_t ownerId = 0;
                        bool implied = false;
                        bool active = false;
                        std::int32_t datumLineIndex = 0;
                        const std::uint64_t bodyStartBit =
                            currentObjectDwgBit(&nodeBodyProbe);
                        const bool verticalParsed =
                            readBitLongWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                ownerId)
                            && readBitWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                implied)
                            && (groupVersion != 2
                                || readBitWithinBody(
                                    &nodeBodyProbe, version, objectDataEnd,
                                    active))
                            && readBitLongWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                datumLineIndex);
                        if (!verticalParsed) {
                            constraintNodes.push_back(std::move(node));
                            complete = false;
                            break;
                        }
                        node.m_dataKind =
                            DRW_AssociativeConstraintNode::DataKind::Vertical;
                        node.m_ownerId = ownerId;
                        node.m_isImplied = implied;
                        node.m_hasActiveFlag = groupVersion == 2;
                        node.m_isActive = active;
                        node.m_hasDatumLineIndex = true;
                        node.m_datumLineIndex = datumLineIndex;
                        node.m_classDataParsed = true;
                        DRW_DBG("AC1024 vertical constraint decoded id=");
                        DRW_DBG(node.m_nodeId); DRW_DBG(" owner=");
                        DRW_DBG(ownerId); DRW_DBG(" implied=");
                        DRW_DBG(implied); DRW_DBG(" datumLineIndex=");
                        DRW_DBG(datumLineIndex); DRW_DBG(" bodyStartBit=");
                        DRW_DBG(bodyStartBit); DRW_DBG(" bodyEndBit=");
                        DRW_DBG(currentObjectDwgBit(&nodeBodyProbe));
                        DRW_DBG(" handleBit=");
                        DRW_DBG(currentObjectDwgBit(&handleProbe));
                        DRW_DBG("\n");
                        constraintNodes.push_back(std::move(node));
                        bodyProbe = nodeBodyProbe;
                        groupStringProbe = nodeStringProbe;
                        continue;
                    }
                    if (isAssociativeHorizontalConstraint(
                            node.m_className)) {
                        std::int32_t ownerId = 0;
                        bool implied = false;
                        bool active = false;
                        std::int32_t datumLineIndex = 0;
                        const bool horizontalParsed =
                            readBitLongWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                ownerId)
                            && readBitWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                implied)
                            && (groupVersion != 2
                                || readBitWithinBody(
                                    &nodeBodyProbe, version, objectDataEnd,
                                    active))
                            && readBitLongWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                datumLineIndex);
                        if (!horizontalParsed) {
                            constraintNodes.push_back(std::move(node));
                            complete = false;
                            break;
                        }
                        node.m_dataKind =
                            DRW_AssociativeConstraintNode::DataKind::Horizontal;
                        node.m_ownerId = ownerId;
                        node.m_isImplied = implied;
                        node.m_hasActiveFlag = groupVersion == 2;
                        node.m_isActive = active;
                        node.m_hasDatumLineIndex = true;
                        node.m_datumLineIndex = datumLineIndex;
                        node.m_classDataParsed = true;
                        DRW_DBG("AC1024 horizontal constraint decoded id=");
                        DRW_DBG(node.m_nodeId); DRW_DBG(" owner=");
                        DRW_DBG(ownerId); DRW_DBG(" implied=");
                        DRW_DBG(implied); DRW_DBG(" datumLineIndex=");
                        DRW_DBG(datumLineIndex); DRW_DBG(" bodyBit=");
                        DRW_DBG(currentObjectDwgBit(&nodeBodyProbe));
                        DRW_DBG(" handleBit=");
                        DRW_DBG(currentObjectDwgBit(&handleProbe));
                        DRW_DBG("\n");
                        constraintNodes.push_back(std::move(node));
                        bodyProbe = nodeBodyProbe;
                        groupStringProbe = nodeStringProbe;
                        continue;
                    }
                    if (isAssociativeRadiusDiameterConstraint(
                            node.m_className)) {
                        dwgBuffer radiusHandleProbe =
                            handleProbe.forkIndependent();
                        std::int32_t ownerId = 0;
                        bool implied = false;
                        bool active = false;
                        std::uint8_t mode = 0u;
                        dwgHandle valueDependency;
                        dwgHandle dimensionDependency;
                        const bool radiusDiameterParsed =
                            readBitLongWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                ownerId)
                            && readBitWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                implied)
                            && (groupVersion != 2
                                || readBitWithinBody(
                                    &nodeBodyProbe, version, objectDataEnd,
                                    active))
                            && readBoundedObjectHandle(
                                radiusHandleProbe, 0u, false,
                                valueDependency, handleEndBit)
                            && valueDependency.code == DRW::DwgHardPointer
                            && valueDependency.ref64 != 0u
                            && readBoundedObjectHandle(
                                radiusHandleProbe, 0u, false,
                                dimensionDependency, handleEndBit)
                            && dimensionDependency.code
                                   == DRW::DwgHardPointer
                            && dimensionDependency.ref64 != 0u
                            && readRawCharWithinBody(
                                &nodeBodyProbe, version, objectDataEnd, mode)
                            && mode <= 3u;
                        if (!radiusDiameterParsed) {
                            constraintNodes.push_back(std::move(node));
                            complete = false;
                            break;
                        }
                        node.m_dataKind =
                            DRW_AssociativeConstraintNode::DataKind::RadiusDiameter;
                        node.m_ownerId = ownerId;
                        node.m_isImplied = implied;
                        node.m_hasActiveFlag = groupVersion == 2;
                        node.m_isActive = active;
                        node.m_hasValueDependencyHandle = true;
                        node.m_valueDependencyCode = valueDependency.code;
                        node.m_valueDependencyHandle = valueDependency.ref64;
                        node.m_hasDimensionDependencyHandle = true;
                        node.m_dimensionDependencyCode =
                            dimensionDependency.code;
                        node.m_dimensionDependencyHandle =
                            dimensionDependency.ref64;
                        node.m_radiusDiameterMode = mode;
                        node.m_classDataParsed = true;
                        DRW_DBG("AC1024 radius/diameter constraint decoded id=");
                        DRW_DBG(node.m_nodeId); DRW_DBG(" owner=");
                        DRW_DBG(ownerId); DRW_DBG(" implied=");
                        DRW_DBG(implied); DRW_DBG(" mode=");
                        DRW_DBG(static_cast<unsigned>(mode));
                        DRW_DBG(" valueDependency=");
                        DRW_DBG(static_cast<unsigned>(valueDependency.code));
                        DRW_DBG("/"); DRW_DBG(valueDependency.ref64);
                        DRW_DBG(" dimensionDependency=");
                        DRW_DBG(static_cast<unsigned>(
                            dimensionDependency.code));
                        DRW_DBG("/"); DRW_DBG(dimensionDependency.ref64);
                        DRW_DBG(" bodyBit=");
                        DRW_DBG(currentObjectDwgBit(&nodeBodyProbe));
                        DRW_DBG(" handleBit=");
                        DRW_DBG(currentObjectDwgBit(&radiusHandleProbe));
                        DRW_DBG("\n");
                        constraintNodes.push_back(std::move(node));
                        bodyProbe = nodeBodyProbe;
                        groupStringProbe = nodeStringProbe;
                        handleProbe = radiusHandleProbe;
                        decodedHandleCount += 2u;
                        continue;
                    }
                    if (isAssociativeConstrainedDatumLine(
                            node.m_className)) {
                        dwgBuffer datumLineHandleProbe =
                            handleProbe.forkIndependent();
                        dwgHandle geometryDependency;
                        std::int32_t geometryNodeId = 0;
                        DRW_Coord point;
                        DRW_Coord direction;
                        const bool lineParsed =
                            readBoundedObjectHandle(
                                datumLineHandleProbe, 0u, false,
                                geometryDependency, handleEndBit)
                            && geometryDependency.code == DRW::DwgSoftPointer
                            && geometryDependency.ref64 == 0u
                            && readBitLongWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                geometryNodeId)
                            && read3BitDoubleWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                point)
                            && read3BitDoubleWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                direction)
                            && std::isfinite(point.x)
                            && std::isfinite(point.y)
                            && std::isfinite(point.z)
                            && std::isfinite(direction.x)
                            && std::isfinite(direction.y)
                            && std::isfinite(direction.z)
                            && (direction.x != 0.0 || direction.y != 0.0
                                || direction.z != 0.0);
                        if (!lineParsed) {
                            constraintNodes.push_back(std::move(node));
                            complete = false;
                            break;
                        }
                        node.m_dataKind =
                            DRW_AssociativeConstraintNode::DataKind::Line;
                        node.m_hasGeometryDependency = true;
                        node.m_geometryDependencyCode =
                            geometryDependency.code;
                        node.m_geometryDependencyHandle =
                            geometryDependency.ref64;
                        node.m_geometryNodeId = geometryNodeId;
                        node.m_hasPoint = true;
                        node.m_point = point;
                        node.m_direction = direction;
                        node.m_isRay = false;
                        node.m_classDataParsed = true;
                        DRW_DBG("AC1024 constrained datum line decoded id=");
                        DRW_DBG(node.m_nodeId); DRW_DBG(" dependency=");
                        DRW_DBG(static_cast<unsigned>(
                            geometryDependency.code));
                        DRW_DBG("/"); DRW_DBG(geometryDependency.ref64);
                        DRW_DBG(" geometryNodeId=");
                        DRW_DBG(geometryNodeId); DRW_DBG(" point=");
                        DRW_DBG(point.x); DRW_DBG(","); DRW_DBG(point.y);
                        DRW_DBG(","); DRW_DBG(point.z);
                        DRW_DBG(" direction="); DRW_DBG(direction.x);
                        DRW_DBG(","); DRW_DBG(direction.y); DRW_DBG(",");
                        DRW_DBG(direction.z); DRW_DBG(" bodyBit=");
                        DRW_DBG(currentObjectDwgBit(&nodeBodyProbe));
                        DRW_DBG(" handleBit=");
                        DRW_DBG(currentObjectDwgBit(&datumLineHandleProbe));
                        DRW_DBG("\n");
                        constraintNodes.push_back(std::move(node));
                        bodyProbe = nodeBodyProbe;
                        groupStringProbe = nodeStringProbe;
                        handleProbe = datumLineHandleProbe;
                        ++decodedHandleCount;
                        continue;
                    }
                    if (isAssociativeConstrainedRigidSet(
                            node.m_className)) {
                        dwgBuffer rigidHandleProbe =
                            handleProbe.forkIndependent();
                        dwgHandle geometryDependency;
                        std::int32_t geometryNodeId = 0;
                        bool reserved = false;
                        std::array<double, 16> transform{};
                        std::int32_t geometryCount = -1;
                        std::vector<std::int32_t> geometryIds;
                        const std::uint64_t bodyStartBit =
                            currentObjectDwgBit(&nodeBodyProbe);
                        const std::uint64_t handleStartBit =
                            currentObjectDwgBit(&rigidHandleProbe);
                        bool rigidSetParsed = readBoundedObjectHandle(
                                rigidHandleProbe, 0u, false,
                                geometryDependency, handleEndBit)
                            && geometryDependency.code
                                   == DRW::DwgSoftPointer
                            && geometryDependency.ref64 == 0u
                            && readBitLongWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                geometryNodeId)
                            && readBitWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                reserved);
                        for (double& value : transform) {
                            if (!rigidSetParsed)
                                break;
                            rigidSetParsed = readBitDoubleWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                value);
                        }
                        if (rigidSetParsed) {
                            rigidSetParsed = readBitLongWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                geometryCount);
                            if (rigidSetParsed
                                && !isValidAssocCount(geometryCount)) {
                                boundedCountOverflow = true;
                                rigidSetParsed = false;
                            }
                        }
                        if (rigidSetParsed) {
                            rigidSetParsed = countFitsObjectBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                geometryCount, 8u);
                        }
                        if (rigidSetParsed
                            && !DRW::reserve(geometryIds, geometryCount)) {
                            allocationFailure = true;
                            rigidSetParsed = false;
                        }
                        for (std::int32_t index = 0;
                             rigidSetParsed && index < geometryCount; ++index) {
                            std::int32_t geometryId = 0;
                            rigidSetParsed = readBitLongWithinBody(
                                &nodeBodyProbe, version, objectDataEnd,
                                geometryId);
                            if (rigidSetParsed)
                                geometryIds.push_back(geometryId);
                        }
                        if (!rigidSetParsed) {
                            constraintNodes.push_back(std::move(node));
                            complete = false;
                            break;
                        }
                        node.m_dataKind =
                            DRW_AssociativeConstraintNode::DataKind::RigidSet;
                        node.m_hasGeometryDependency = true;
                        node.m_geometryDependencyCode =
                            geometryDependency.code;
                        node.m_geometryDependencyHandle =
                            geometryDependency.ref64;
                        node.m_geometryNodeId = geometryNodeId;
                        node.m_hasRigidSetReservedFlag = true;
                        node.m_rigidSetReservedFlag = reserved;
                        node.m_hasRigidSetTransform = true;
                        node.m_rigidSetTransform = transform;
                        node.m_rigidSetGeometryIds =
                            std::move(geometryIds);
                        node.m_classDataParsed = true;
                        DRW_DBG("AC1024 constrained rigid set decoded id=");
                        DRW_DBG(node.m_nodeId); DRW_DBG(" dependency=");
                        DRW_DBG(static_cast<unsigned>(geometryDependency.code));
                        DRW_DBG("/"); DRW_DBG(geometryDependency.ref64);
                        DRW_DBG(" geometryNodeId=");
                        DRW_DBG(geometryNodeId); DRW_DBG(" reserved=");
                        DRW_DBG(reserved); DRW_DBG(" transform=");
                        for (std::size_t index = 0;
                             index < transform.size(); ++index) {
                            if (index != 0u)
                                DRW_DBG(",");
                            DRW_DBG(transform[index]);
                        }
                        DRW_DBG(" geometryIds=");
                        for (std::size_t index = 0;
                             index < node.m_rigidSetGeometryIds.size();
                             ++index) {
                            if (index != 0u)
                                DRW_DBG(",");
                            DRW_DBG(node.m_rigidSetGeometryIds[index]);
                        }
                        DRW_DBG(" bodyStartBit="); DRW_DBG(bodyStartBit);
                        DRW_DBG(" bodyEndBit=");
                        DRW_DBG(currentObjectDwgBit(&nodeBodyProbe));
                        DRW_DBG(" handleStartBit=");
                        DRW_DBG(handleStartBit); DRW_DBG(" handleEndBit=");
                        DRW_DBG(currentObjectDwgBit(&rigidHandleProbe));
                        DRW_DBG("\n");
                        constraintNodes.push_back(std::move(node));
                        bodyProbe = nodeBodyProbe;
                        groupStringProbe = nodeStringProbe;
                        handleProbe = rigidHandleProbe;
                        ++decodedHandleCount;
                        continue;
                    }
                    // The common node envelope is known, but the following
                    // class body is not. Keep this node prefix and preserve
                    // the remaining group bytes without guessing its span.
                    DRW_DBG("AC1024 unsupported constraint node class=");
                    DRW_DBG(node.m_className.c_str()); DRW_DBG(" id=");
                    DRW_DBG(node.m_nodeId); DRW_DBG("\n");
                    constraintNodes.push_back(std::move(node));
                    bodyProbe = nodeBodyProbe;
                    groupStringProbe = nodeStringProbe;
                    complete = false;
                    break;
                }

                bool implied = false;
                bool active = false;
                if (!readBitLongWithinBody(&nodeBodyProbe, version,
                                           objectDataEnd, node.m_ownerId)
                    || !readBitWithinBody(&nodeBodyProbe, version,
                                          objectDataEnd, implied)
                    || (groupVersion == 2
                        && !readBitWithinBody(&nodeBodyProbe, version,
                                              objectDataEnd, active))) {
                    node.m_classDataParsed = false;
                    constraintNodes.push_back(std::move(node));
                    complete = false;
                    break;
                }
                node.m_dataKind =
                    DRW_AssociativeConstraintNode::DataKind::Geometrical;
                node.m_isImplied = implied;
                // The legacy inline layout has no active bit. Preserve its
                // absence instead of synthesizing a value.
                node.m_hasActiveFlag = groupVersion == 2;
                node.m_isActive = active;
                node.m_classDataParsed = true;
                if (equalsAsciiCaseInsensitive(
                        node.m_className, "AcParallelConstraint")) {
                    DRW_DBG("AC1024 parallel constraint decoded id=");
                    DRW_DBG(node.m_nodeId); DRW_DBG(" owner=");
                    DRW_DBG(node.m_ownerId); DRW_DBG(" implied=");
                    DRW_DBG(node.m_isImplied); DRW_DBG(" activePresent=");
                    DRW_DBG(node.m_hasActiveFlag); DRW_DBG(" bodyBit=");
                    DRW_DBG(currentObjectDwgBit(&nodeBodyProbe));
                    DRW_DBG(" handleBit=");
                    DRW_DBG(currentObjectDwgBit(&handleProbe));
                    DRW_DBG("\n");
                }
                constraintNodes.push_back(std::move(node));
                bodyProbe = nodeBodyProbe;
                groupStringProbe = nodeStringProbe;
            }
            if (complete) {
                const bool allNodesDecoded = constraintNodes.size()
                    == static_cast<std::size_t>(nodeCount);
                const bool bodyAtEnd =
                    currentObjectDwgBit(&bodyProbe) == objectDataEnd;
                const bool stringPaddingConsumed =
                    consumeZeroPaddingWithinBounds(&groupStringProbe,
                                                   stringDataEnd, 7u);
                constraintNodesParsed = allNodesDecoded && bodyAtEnd
                    && stringPaddingConsumed;
                complete = constraintNodesParsed;
            }
        }
        // This version-2 zero-seed/zero-count case remains the only accepted
        // version-2 node profile. Nonempty or registry forms stay raw.
        if (complete && groupVersion == 2 && nodeCount == 0
            && nextNodeId == 0) {
            constraintNodesParsed = consumeZeroPaddingWithinBounds(
                &groupStringProbe, stringDataEnd, 7u);
            complete = constraintNodesParsed;
        }
        else if (complete && groupVersion == 2 && nodeCount == 0)
            complete = false;
        const bool prefixWithinBounds = bodyProbe.isGood()
            && handleProbe.isGood()
            && objectBodyFitsSize(currentObjectDwgBit(&bodyProbe),
                                  objectDataEnd);
        complete = complete && prefixWithinBounds;
        const auto groupParseStatus = complete
            ? DRW_AssociativePrefixStatus::ParseStatus::Complete
            : boundedCountOverflow
                ? DRW_AssociativePrefixStatus::ParseStatus::BoundedCountOverflow
                : DRW_AssociativePrefixStatus::ParseStatus::Partial;
        auto groupStatus = makeAssocPrefixStatus(
            DRW_AssociativePrefixStatus::Kind::AcDbAssoc2dConstraintGroup,
            groupStartBit, currentObjectDwgBit(&bodyProbe),
            groupParseStatus, m_classVersion,
            decodedHandleCount + (groupReference != 0u ? 1u : 0u),
            constraintNodes.size(), nodeCountRead ? nodeCount : -1);
        groupStatus.m_sourceAssumption =
            "AC1024 ACDBASSOC2DCONSTRAINTGROUP fixed header and bounded action handles; version-0 nodes and fully consumed version-2 inline nodes are decoded, while registry or unsupported tails remain raw";
        if (!complete) {
            DRW_DBG("ACDBASSOC2DCONSTRAINTGROUP decode partial stage=");
            DRW_DBG(groupStage); DRW_DBG(" bodyBit=");
            DRW_DBG(currentObjectDwgBit(&bodyProbe));
            DRW_DBG(" nextNodeIdRead/value=");
            DRW_DBG(nextNodeIdRead); DRW_DBG("/"); DRW_DBG(nextNodeId);
            DRW_DBG(" nodeCountRead/value=");
            DRW_DBG(nodeCountRead); DRW_DBG("/"); DRW_DBG(nodeCount);
            DRW_DBG(" nodesDecoded="); DRW_DBG(constraintNodes.size());
            DRW_DBG(" nodesParsed="); DRW_DBG(constraintNodesParsed);
            const auto typedNodeCount = std::count_if(
                constraintNodes.begin(), constraintNodes.end(),
                [](const DRW_AssociativeConstraintNode& node) {
                    return node.m_classDataParsed;
                });
            DRW_DBG(" typedNodes="); DRW_DBG(typedNodeCount);
            if (!constraintNodes.empty()) {
                DRW_DBG(" firstClass=");
                DRW_DBG(constraintNodes.front().m_className.c_str());
                if (typedNodeCount > 0) {
                    const auto lastTypedNode = std::find_if(
                        constraintNodes.rbegin(), constraintNodes.rend(),
                        [](const DRW_AssociativeConstraintNode& node) {
                            return node.m_classDataParsed;
                        });
                    DRW_DBG(" lastTypedClass=");
                    DRW_DBG(lastTypedNode->m_className.c_str());
                }
            }
            DRW_DBG(" handleBit=");
            DRW_DBG(currentObjectDwgBit(&handleProbe)); DRW_DBG("\n");
            if (!prefixWithinBounds || allocationFailure) {
                m_prefixStatuses.push_back(groupStatus);
                return fail();
            }
            m_constraintGroupVersion = groupVersion;
            m_constraintGroupFlag = groupFlag;
            m_constraintWorkplane = workplane;
            m_constraintGroupReference = groupReference;
            m_constraintActionCount = actionCountRead ? actionCount : 0;
            m_constraintActionsParsed = actionCountRead
                && isValidAssocCount(actionCount)
                && actions.size() == static_cast<std::size_t>(actionCount);
            m_constraintActions = std::move(actions);
            m_constraintNextNodeIdRead = nextNodeIdRead;
            m_constraintNextNodeId = nextNodeIdRead ? nextNodeId : 0;
            m_constraintNodeCount = nodeCountRead ? nodeCount : 0;
            m_constraintNodesParsed = constraintNodesParsed;
            m_constraintNodes = std::move(constraintNodes);
            m_prefixStatuses.push_back(groupStatus);
            if (commonHandlesOk) {
                parentHandle = parsedParentHandle;
                reactorHandles = std::move(parsedReactors);
                xDictHandle = parsedXDictHandle;
            }
            DRW_DBG("ACDBASSOC2DCONSTRAINTGROUP handles parent/owningNetwork/actions=");
            DRW_DBG(parentHandle); DRW_DBG("/");
            DRW_DBG(m_owningNetworkHandle); DRW_DBG("/");
            DRW_DBG(m_constraintActions.size()); DRW_DBG(" first/last=");
            if (!m_constraintActions.empty()) {
                DRW_DBG(m_constraintActions.front()); DRW_DBG("/");
                DRW_DBG(m_constraintActions.back());
            }
            DRW_DBG("\n");
            return true;
        }

        *buf = bodyProbe;
        hBuff = handleProbe;
        m_constraintGroupBodyParsed = true;
        m_constraintGroupVersion = groupVersion;
        m_constraintGroupFlag = groupFlag;
        m_constraintWorkplane = workplane;
        m_constraintGroupReference = groupReference;
        m_constraintActionCount = actionCount;
        m_constraintActionsParsed = true;
        m_constraintActions = std::move(actions);
        m_constraintNextNodeIdRead = true;
        m_constraintNextNodeId = nextNodeId;
        m_constraintNodeCount = nodeCount;
        m_constraintNodesParsed = constraintNodesParsed;
        m_constraintNodes = std::move(constraintNodes);
        *sBuf = groupStringProbe;
        m_prefixStatuses.push_back(groupStatus);
        DRW_DBG("ACDBASSOC2DCONSTRAINTGROUP version/actions/nodeCount=");
        DRW_DBG(m_constraintGroupVersion); DRW_DBG("/");
        DRW_DBG(m_constraintActions.size()); DRW_DBG("/");
        DRW_DBG(m_constraintNodeCount); DRW_DBG(" nodesDecoded=");
        DRW_DBG(m_constraintNodes.size()); DRW_DBG(" nodesParsed=");
        DRW_DBG(m_constraintNodesParsed); DRW_DBG("\n");
    } else if (rn == "ACDBASSOC2DCONSTRAINTGROUP"
               && version == DRW::AC1032) {
        if (!readActionFields())
            return fail();

        // The AutoCAD 2024 source at 0x2A8 and an independent primitive walk
        // agree with the peer's fixed-prefix candidate. Keep its remaining
        // node table opaque: LibreDWG fails there and its schema is disputed.
        const std::uint64_t groupStart = currentObjectDwgBit(buf);
        dwgBuffer bodyProbe = buf->forkIndependent();
        dwgBuffer handleProbe = hBuff.forkIndependent();
        std::int32_t groupVersion = 0;
        bool groupFlag = false;
        std::array<DRW_Coord, 3> workplane{};
        std::uint32_t groupReference = 0u;
        std::int32_t actionCount = 0;
        std::vector<std::uint32_t> actions;
        bool prefixComplete = m_classVersion == 2u && objectDataEndKnown
            && readBitLongWithinBody(&bodyProbe, version, objectDataEnd,
                                     groupVersion)
            && groupVersion == 2
            && readBitWithinBody(&bodyProbe, version, objectDataEnd, groupFlag)
            && read3BitDoubleWithinBody(&bodyProbe, version, objectDataEnd,
                                        workplane[0])
            && read3BitDoubleWithinBody(&bodyProbe, version, objectDataEnd,
                                        workplane[1])
            && read3BitDoubleWithinBody(&bodyProbe, version, objectDataEnd,
                                        workplane[2])
            && readHandleTransactionalWithCode(&handleProbe, groupReference,
                                               DRW::DwgHardOwnership, true)
            && groupReference == 0u
            && readBitLongWithinBody(&bodyProbe, version, objectDataEnd,
                                     actionCount)
            && actionCount == 2
            && static_cast<std::uint64_t>(actionCount)
                   <= minimumHandleCountBudgetWithin(&handleProbe, handleEndBit);
        if (prefixComplete) {
            if (!DRW::reserve(actions, actionCount))
                return fail();
            for (std::int32_t i = 0; i < actionCount; ++i) {
                std::uint32_t action = 0u;
                if (!readHandleTransactionalWithCode(
                        &handleProbe, action, DRW::DwgHardOwnership, false)
                    || action == 0u
                    || std::find(actions.begin(), actions.end(), action)
                           != actions.end()) {
                    prefixComplete = false;
                    break;
                }
                actions.push_back(action);
            }
        }
        if (prefixComplete) {
            m_constraintGroupVersion = groupVersion;
            m_constraintGroupFlag = groupFlag;
            m_constraintWorkplane = workplane;
            m_constraintGroupReference = groupReference;
            m_constraintActionCount = actionCount;
            m_constraintActions = std::move(actions);
            m_constraintActionsParsed = true;
            DRW_DBG("AC1032 constraint-group candidate version/flag/actions=");
            DRW_DBG(groupVersion); DRW_DBG("/"); DRW_DBG(groupFlag);
            DRW_DBG("/"); DRW_DBG(actionCount); DRW_DBG(" handles=");
            DRW_DBG(m_constraintActions[0]); DRW_DBG("/");
            DRW_DBG(m_constraintActions[1]); DRW_DBG("\n");
        }
        // The peer-interpreted AC1032 registered-node header has a distinct
        // root and class-name table. Only expose its seed after the complete
        // bounded registry is structurally consistent. String slots remain
        // opaque and node bodies remain in the raw carrier.
        dwgBuffer registryBody = bodyProbe.forkIndependent();
        dwgBuffer registryText = sBuf->forkIndependent();
        std::int32_t nextNodeId = 0, rootId = 0, rootConnections = 0;
        std::int32_t classCount = 0, registeredCount = 0;
        bool rootFlag = false;
        constexpr std::int32_t maxCandidateRegistryItems = 256;
        std::vector<UTF8STRING> candidateClassNames;
        std::array<std::int32_t, maxCandidateRegistryItems> candidateClasses{};
        std::array<bool, maxCandidateRegistryItems> candidateFlags{};
        bool registryComplete = prefixComplete
            && readBitLongWithinBody(&registryBody, version, objectDataEnd,
                                     nextNodeId)
            && nextNodeId > 0
            && readBitLongWithinBody(&registryBody, version, objectDataEnd,
                                     rootId) && rootId == 0
            && readBitLongWithinBody(&registryBody, version, objectDataEnd,
                                     rootConnections) && rootConnections == 0
            && readBitWithinBody(&registryBody, version, objectDataEnd,
                                 rootFlag) && !rootFlag
            && readBitLongWithinBody(&registryBody, version, objectDataEnd,
                                     classCount)
            && classCount > 0 && classCount <= maxCandidateRegistryItems;
        for (std::int32_t i = 0; registryComplete && i < classCount; ++i) {
            if (candidate != nullptr) {
                UTF8STRING className;
                registryComplete = readAssocConstraintClassNameWithinBounds(
                    &registryBody, &registryText, version, objectDataEnd,
                    stringDataEnd, className);
                // Only publish the exact ASCII class names witnessed for
                // this candidate. A tolerant TU decoder must not turn an
                // unrecognized or malformed class slot into claimed data.
                registryComplete = registryComplete
                    && (className == "AcConstrainedBoundedLine"
                        || className == "AcConstrainedArc"
                        || className == "AcConstrainedImplicitPoint"
                        || className == "AcPointCurveConstraint"
                        || className == "AcCenterPointConstraint"
                        || className == "AcTangentConstraint");
                if (registryComplete)
                    candidateClassNames.push_back(std::move(className));
                continue;
            }
            std::int32_t codeUnits = 0;
            std::uint64_t textBits = 0;
            registryComplete = readBitShortWithinBody(
                    &registryText, version, stringDataEnd, codeUnits)
                && codeUnits > 0 && codeUnits <= kMaxAssocConstraintClassNameUnits
                && dwgSafety::multiply(static_cast<std::uint64_t>(codeUnits),
                                       16u, textBits)
                && dictionaryBitRangeAvailable(&registryText, version,
                                               stringDataEnd, textBits)
                && textBits <= static_cast<std::uint64_t>(
                       std::numeric_limits<std::int32_t>::max())
                && registryText.moveBitPos(static_cast<std::int32_t>(textBits));
        }
        registryComplete = registryComplete
            && readBitLongWithinBody(&registryBody, version, objectDataEnd,
                                     registeredCount)
            && registeredCount >= 0
            && registeredCount <= maxCandidateRegistryItems
            && countFitsObjectBody(&registryBody, version, objectDataEnd,
                                   registeredCount, 5u);
        std::array<std::int32_t, maxCandidateRegistryItems> seenIds{};
        std::int32_t seenCount = 0;
        for (std::int32_t i = 0; registryComplete && i < registeredCount; ++i) {
            bool registryFlag = false;
            std::int32_t classIndex = 0, nodeId = 0;
            registryComplete = readBitWithinBody(&registryBody, version,
                                                 objectDataEnd, registryFlag)
                && !registryFlag
                && readBitLongWithinBody(&registryBody, version, objectDataEnd,
                                         classIndex)
                && classIndex > 0 && classIndex <= classCount
                && readBitLongWithinBody(&registryBody, version, objectDataEnd,
                                         nodeId)
                && nodeId > 0 && nodeId <= nextNodeId
                && std::find(seenIds.begin(), seenIds.begin() + seenCount,
                             nodeId) == seenIds.begin() + seenCount;
            if (registryComplete)
            {
                const auto position = static_cast<std::size_t>(seenCount++);
                seenIds[position] = nodeId;
                candidateClasses[position] = classIndex;
                candidateFlags[position] = registryFlag;
            }
        }
        if (registryComplete) {
            m_constraintNextNodeIdRead = true;
            m_constraintNextNodeId = nextNodeId;
            DRW_DBG("AC1032 constraint-group candidate seed/classes/registry=");
            DRW_DBG(nextNodeId); DRW_DBG("/"); DRW_DBG(classCount);
            DRW_DBG("/"); DRW_DBG(registeredCount); DRW_DBG("\n");
        }
        bool candidateTextBounded = false;
        if (candidate != nullptr && candidateParsed != nullptr && registryComplete) {
            dwgBuffer candidateTextEnd = registryText.forkIndependent();
            candidateTextBounded = consumeZeroPaddingWithinBounds(
                &candidateTextEnd, stringDataEnd, 7u);
        }
        if (candidateTextBounded) {
            // Decode only the peer-witnessed classes on independent cursors.
            // This remains a candidate: neither the registry/status meanings
            // nor the graph and native constraint behavior are qualified.
            DRW_ConstraintGroupCandidate staged;
            staged.m_sourceHandle = handle;
            staged.m_nextNodeIdCandidate = nextNodeId;
            staged.m_rootId = rootId;
            staged.m_rootConnectionCount = rootConnections;
            staged.m_rootFlag = rootFlag;
            staged.m_classNames = std::move(candidateClassNames);
            dwgBuffer nodeBody = registryBody.forkIndependent();
            dwgBuffer nodeHandles = handleProbe.forkIndependent();
            bool nodesGood = DRW::reserve(staged.m_registeredNodes,
                                           registeredCount);
            for (std::int32_t i = 0; nodesGood && i < registeredCount; ++i) {
                const auto pos = static_cast<std::size_t>(i);
                DRW_ConstraintNodeCandidate node;
                node.m_registryFlag = candidateFlags[pos];
                node.m_classIndex = candidateClasses[pos];
                node.m_fields.m_className = staged.m_classNames[
                    static_cast<std::size_t>(node.m_classIndex - 1)];
                node.m_bodyStartBit = currentObjectDwgBit(&nodeBody);
                node.m_handleStartBit = currentObjectDwgBit(&nodeHandles);
                std::int32_t nodeId = 0, connectionCount = 0;
                nodesGood = readBitLongWithinBody(&nodeBody, version,
                                                  objectDataEnd, nodeId)
                    && nodeId == seenIds[pos]
                    && readBitLongWithinBody(&nodeBody, version,
                                              objectDataEnd, connectionCount)
                    && connectionCount >= 0
                    && connectionCount <= maxCandidateRegistryItems
                    && countFitsObjectBody(&nodeBody, version, objectDataEnd,
                                           connectionCount, 2u)
                    && DRW::reserve(node.m_fields.m_connections,
                                    connectionCount);
                node.m_fields.m_nodeId = nodeId;
                for (std::int32_t j = 0; nodesGood && j < connectionCount; ++j) {
                    std::int32_t connection = 0;
                    nodesGood = readBitLongWithinBody(&nodeBody, version,
                                                       objectDataEnd, connection)
                        && connection >= 0 && connection <= nextNodeId;
                    if (nodesGood)
                        node.m_fields.m_connections.push_back(connection);
                }
                if (nodesGood && dictionaryBitRangeAvailable(
                        &nodeBody, version, objectDataEnd, 8u)) {
                    node.m_statusRaw = nodeBody.getRawChar8();
                    nodesGood = nodeBody.isGood();
                } else {
                    nodesGood = false;
                }
                const auto readGeometryHandle = [&](bool nullable) {
                    dwgHandle ref;
                    if (!readBoundedObjectHandle(nodeHandles, 0u, false, ref,
                                                 handleEndBit)
                        || ref.code != DRW::DwgSoftPointer
                        || (!nullable && ref.ref64 == 0u))
                        return false;
                    node.m_fields.m_hasGeometryDependency = true;
                    node.m_fields.m_geometryDependencyCode = ref.code;
                    node.m_fields.m_geometryDependencyHandle = ref.ref64;
                    return true;
                };
                const auto readVector = [&](DRW_Coord& value) {
                    return read3BitDoubleWithinBody(&nodeBody, version,
                                                    objectDataEnd, value);
                };
                const auto readDouble = [&](double& value) {
                    return readBitDoubleWithinBody(&nodeBody, version,
                                                   objectDataEnd, value);
                };
                const auto& className = node.m_fields.m_className;
                if (nodesGood && className == "AcConstrainedBoundedLine") {
                    node.m_fields.m_dataKind = DRW_AssociativeConstraintNode::DataKind::BoundedLine;
                    node.m_fields.m_hasPoint = true;
                    nodesGood = readGeometryHandle(false)
                        && readBitLongWithinBody(&nodeBody, version, objectDataEnd,
                                                 node.m_fields.m_geometryNodeId)
                        && readVector(node.m_fields.m_point)
                        && readVector(node.m_fields.m_direction)
                        && readBitWithinBody(&nodeBody, version, objectDataEnd,
                                             node.m_fields.m_isRay)
                        && readVector(node.m_fields.m_startPoint)
                        && readVector(node.m_fields.m_endPoint);
                } else if (nodesGood && className == "AcConstrainedArc") {
                    node.m_fields.m_dataKind = DRW_AssociativeConstraintNode::DataKind::Arc;
                    node.m_fields.m_hasReserved = true;
                    nodesGood = readGeometryHandle(false)
                        && readBitLongWithinBody(&nodeBody, version, objectDataEnd,
                                                 node.m_fields.m_geometryNodeId)
                        && readVector(node.m_fields.m_center)
                        && readVector(node.m_fields.m_normal)
                        && readVector(node.m_fields.m_direction)
                        && readDouble(node.m_fields.m_radius)
                        && readDouble(node.m_fields.m_startParameter)
                        && readDouble(node.m_fields.m_endParameter)
                        && readDouble(node.m_fields.m_reserved)
                        && readVector(node.m_fields.m_startPoint)
                        && readVector(node.m_fields.m_endPoint);
                } else if (nodesGood && className == "AcConstrainedImplicitPoint") {
                    node.m_fields.m_dataKind = DRW_AssociativeConstraintNode::DataKind::ImplicitPoint;
                    nodesGood = readGeometryHandle(true)
                        && readBitLongWithinBody(&nodeBody, version, objectDataEnd,
                                                 node.m_fields.m_geometryNodeId);
                    if (nodesGood && node.m_fields.m_geometryDependencyHandle != 0u) {
                        node.m_fields.m_hasPoint = true;
                        nodesGood = readVector(node.m_fields.m_point);
                    }
                    if (nodesGood && dictionaryBitRangeAvailable(
                            &nodeBody, version, objectDataEnd, 8u)) {
                        node.m_fields.m_pointType = nodeBody.getRawChar8();
                        nodesGood = nodeBody.isGood();
                    } else {
                        nodesGood = false;
                    }
                    nodesGood = nodesGood
                        && readBitLongWithinBody(&nodeBody, version, objectDataEnd,
                                                 node.m_fields.m_pointIndex)
                        && readBitLongWithinBody(&nodeBody, version, objectDataEnd,
                                                 node.m_fields.m_curveNodeId);
                } else if (nodesGood && (className == "AcPointCurveConstraint"
                            || className == "AcCenterPointConstraint"
                            || className == "AcTangentConstraint")) {
                    node.m_fields.m_dataKind =
                        DRW_AssociativeConstraintNode::DataKind::Geometrical;
                    node.m_fields.m_hasActiveFlag = true;
                    nodesGood = readBitLongWithinBody(&nodeBody, version, objectDataEnd,
                                                      node.m_fields.m_ownerId)
                        && readBitWithinBody(&nodeBody, version, objectDataEnd,
                                             node.m_fields.m_isImplied)
                        && readBitWithinBody(&nodeBody, version, objectDataEnd,
                                             node.m_fields.m_isActive);
                } else {
                    nodesGood = false;
                }
                if (nodesGood) {
                    // m_classDataParsed stays false: this peer-derived body
                    // is not a completed inline-node or output profile.
                    node.m_bodyEndBit = currentObjectDwgBit(&nodeBody);
                    node.m_handleEndBit = currentObjectDwgBit(&nodeHandles);
                    staged.m_registeredNodes.push_back(std::move(node));
                }
            }
            if (nodesGood && currentObjectDwgBit(&nodeBody) == objectDataEnd) {
                *candidate = std::move(staged);
                *candidateParsed = true;
            }
        }
        auto status = makeAssocPrefixStatus(
            DRW_AssociativePrefixStatus::Kind::AcDbAssoc2dConstraintGroup,
            groupStart, currentObjectDwgBit(
                registryComplete ? &registryBody : &bodyProbe),
            DRW_AssociativePrefixStatus::ParseStatus::Partial,
            m_classVersion, prefixComplete ? 2u : 0u,
            registryComplete ? static_cast<size_t>(registeredCount) : 0u,
            prefixComplete ? actionCount : -1);
        status.m_sourceAssumption =
            "AC1032 class-version-2 two-action fixed-prefix and bounded "
            "peer-interpreted registry candidate; string slots and node "
            "bodies remain opaque and are not output-qualified";
        m_prefixStatuses.push_back(std::move(status));
    } else if (endsWith(rn, "ACTIONPARAM")) {
        // Generic action-param subclass (edge / path / face / object /
        // asmbody / ...): decode the shared AcDbAssocActionParam prefix, then
        // stop — the single/compound tail layouts vary by subclass and are
        // preserved by the raw shelf. Mirrors the VERTEX/OSNAP branches but
        // without the variant-specific tail.
        const std::uint64_t prefixStartBit = currentObjectDwgBit(buf);
        m_actionParamPrefixParsed = skipAssocActionParamPrefix(
            version, buf, sBuf, boundedBodyEnd, objSize);
        appendPrefixStatus(
            DRW_AssociativePrefixStatus::Kind::AcDbAssocActionParam,
            prefixStartBit,
            prefixStatusFromGood(m_actionParamPrefixParsed && bodyFits()),
            m_classVersion, 0, 0, 0);
    } else if (endsWith(rn, "DEPENDENCY")) {
        // ACDBASSOCDEPENDENCY + ACDBASSOCVALUEDEPENDENCY share the
        // AcDbAssocDependency body (dwgTs cases 1228 / 1256).
        if (!readDependencyFields())
            return fail();
        if (version == DRW::AC1024
            && rn == "ACDBASSOCVALUEDEPENDENCY"
            && objectDataEndKnown) {
            const std::uint64_t valueStartBit = currentObjectDwgBit(buf);
            const bool separateStringBuffer = sBuf != buf;
            dwgBuffer bodyProbe = *buf;
            dwgBuffer stringProbe = *sBuf;
            dwgBuffer *textProbe = separateStringBuffer
                ? &stringProbe : &bodyProbe;
            std::int32_t valueClassVersion = 0;
            UTF8STRING valueName;
            std::int32_t valueCode = 0;
            EvalVariantKind valueKind = EvalVariantKind::Unsupported;
            double valueReal = 0.0;
            std::int32_t valueInt32 = 0;
            bool valueComplete = false;
            bool fieldsComplete =
                readBitShortWithinBody(&bodyProbe, version, objectDataEnd,
                                       valueClassVersion)
                && valueClassVersion == 0
                && readVariableTextWithinBounds(
                    &bodyProbe, textProbe, version, boundedBodyEnd,
                    stringDataEnd, valueName)
                && valueName.size() <= kMaxCadValueBytes
                && readBitShortWithinBody(&bodyProbe, version,
                                           objectDataEnd, valueCode);
            if (fieldsComplete && valueCode == 40) {
                valueComplete = readBitDoubleWithinBody(
                    &bodyProbe, version, objectDataEnd, valueReal)
                    && std::isfinite(valueReal);
                valueKind = EvalVariantKind::Real;
            } else if (fieldsComplete && valueCode == 90) {
                valueComplete = readBitLongWithinBody(
                    &bodyProbe, version, objectDataEnd, valueInt32);
                valueKind = EvalVariantKind::Int32;
            }
            fieldsComplete = fieldsComplete && valueComplete
                && bodyProbe.isGood() && textProbe->isGood()
                && objectBodyFitsSize(currentObjectDwgBit(&bodyProbe),
                                      objectDataEnd)
                && objectBodyFitsSize(currentObjectDwgBit(textProbe),
                                      stringDataEnd);
            if (fieldsComplete) {
                *buf = bodyProbe;
                if (separateStringBuffer)
                    *sBuf = stringProbe;
                m_valueDependencyFieldsParsed = true;
                m_valueDependencyClassVersion = valueClassVersion;
                m_valueDependencyName = std::move(valueName);
                m_valueDependencyValueCode = valueCode;
                m_valueDependencyValueKind = valueKind;
                m_valueDependencyValueReal = valueReal;
                m_valueDependencyValueInt32 = valueInt32;
            }
            appendPrefixStatus(
                DRW_AssociativePrefixStatus::Kind::AcDbAssocValueDependency,
                valueStartBit,
                fieldsComplete
                    ? DRW_AssociativePrefixStatus::ParseStatus::Complete
                    : DRW_AssociativePrefixStatus::ParseStatus::Missing,
                static_cast<std::uint16_t>(valueClassVersion), 0, 3u,
                fieldsComplete ? valueCode : 0);
        }
    } else if (rn == "ACDBASSOCVARIABLE") {
        if (!readActionFields())
            return fail();

        const std::uint64_t variableStartBit = currentObjectDwgBit(buf);
        bool fieldsComplete = false;
        bool wireComplete = false;
        std::int32_t variableClassVersion = 0;
        UTF8STRING variableName;
        UTF8STRING variableExpression;
        UTF8STRING variableEvaluator;
        UTF8STRING variableDescription;
        std::int32_t valueCode = 0;
        DRW_AssociativeObject::EvalVariantKind valueKind =
            DRW_AssociativeObject::EvalVariantKind::Unsupported;
        double valueReal = 0.0;
        std::int32_t valueInt32 = 0;
        bool hasT78 = false;
        UTF8STRING t78;
        bool b290 = false;
        std::int32_t ownedDependencyCount = 0;
        std::int32_t suffixMarker = 0;
        bool suffixMarkerPresent = false;
        bool ownedDependenciesParsed = false;
        std::vector<DRW_AssociativeHandleRef> ownedDependencies;

        if (version == DRW::AC1024 && objectDataEndKnown) {
            const bool separateStringBuffer = sBuf != buf;
            dwgBuffer bodyProbe = *buf;
            dwgBuffer stringProbe = *sBuf;
            dwgBuffer *textProbe = separateStringBuffer
                ? &stringProbe : &bodyProbe;
            const auto readText = [&](UTF8STRING& text) {
                // AC1024 stores these text values in the detached string
                // stream. Some valid objects omit the final empty t78 value
                // by ending that stream immediately after the description.
                if (version > DRW::AC1018
                    && currentObjectDwgBit(textProbe) == stringDataEnd) {
                    text.clear();
                    return true;
                }
                if (version > DRW::AC1018) {
                    dwgBuffer lengthProbe = textProbe->forkIndependent();
                    std::int32_t codeUnits = 0;
                    if (!readBitShortWithinBody(
                            &lengthProbe, version, stringDataEnd, codeUnits)
                        || codeUnits < 0
                        || static_cast<std::uint64_t>(codeUnits)
                               > kMaxCadValueBytes / 2u)
                        return false;
                }
                return readVariableTextWithinBounds(
                    &bodyProbe, textProbe, version, boundedBodyEnd,
                    stringDataEnd, text);
            };
            const bool common =
                readBitLongWithinBody(&bodyProbe, version, objectDataEnd,
                                      variableClassVersion)
                && variableClassVersion >= 0
                && variableClassVersion <= 2
                && readText(variableName)
                && readText(variableExpression)
                && readText(variableEvaluator)
                && readText(variableDescription)
                && readSBitShortWithinBody(&bodyProbe, version,
                                            objectDataEnd, valueCode);
            bool valueComplete = false;
            if (common && valueCode == 40) {
                valueComplete = readBitDoubleWithinBody(
                    &bodyProbe, version, objectDataEnd, valueReal);
                valueKind = DRW_AssociativeObject::EvalVariantKind::Real;
            } else if (common && valueCode == 90) {
                valueComplete = readBitLongWithinBody(
                    &bodyProbe, version, objectDataEnd, valueInt32);
                valueKind = DRW_AssociativeObject::EvalVariantKind::Int32;
            }
            fieldsComplete = common && valueComplete
                && readBitWithinBody(&bodyProbe, version, objectDataEnd,
                                     hasT78)
                && readText(t78)
                && readBitWithinBody(&bodyProbe, version, objectDataEnd,
                                     b290)
                && bodyProbe.isGood() && textProbe->isGood()
                && objectBodyFitsSize(currentObjectDwgBit(&bodyProbe),
                                      objectDataEnd)
                && objectBodyFitsSize(currentObjectDwgBit(textProbe),
                                      stringDataEnd);
            if (fieldsComplete) {
                // The three current AC1024 source profiles have two exact
                // suffix forms: BS(0) with no object-specific handle, or
                // BS(1), BS(0) followed by one hard-owned child handle.
                // The second BS is retained as an uninterpreted marker;
                // its class-level meaning is not documented by the ODA spec
                // or the available peer schema.
                dwgBuffer bodySuffixProbe = bodyProbe;
                dwgBuffer handleSuffixProbe = hBuff;
                std::int32_t suffixCount = 0;
                bool suffixComplete = readBitShortWithinBody(
                    &bodySuffixProbe, version, objectDataEnd, suffixCount)
                    && (suffixCount == 0 || suffixCount == 1);
                if (suffixComplete && suffixCount == 1) {
                    suffixMarkerPresent = true;
                    suffixComplete = readBitShortWithinBody(
                        &bodySuffixProbe, version, objectDataEnd,
                        suffixMarker)
                        && suffixMarker == 0;
                }
                suffixComplete = suffixComplete
                    && currentObjectDwgBit(&bodySuffixProbe)
                        == objectDataEnd;
                if (suffixComplete && suffixCount == 1) {
                    dwgHandle child;
                    suffixComplete = readBoundedObjectHandle(
                        handleSuffixProbe, handle, false, child,
                        handleEndBit)
                        && child.code == DRW::DwgHardOwnership
                        && child.ref != 0u && child.ref != DRW::NoHandle;
                    if (suffixComplete)
                        ownedDependencies.push_back({true, child.ref});
                }
                if (suffixComplete)
                    suffixComplete = consumeObjectHandleAlignmentPaddingWithinBounds(
                        &handleSuffixProbe, handleEndBit);
                if (suffixComplete) {
                    ownedDependencyCount = suffixCount;
                    bodyProbe = bodySuffixProbe;
                    hBuff = handleSuffixProbe;
                    wireComplete = consumeZeroPaddingWithinBounds(
                            &bodyProbe, objectDataEnd, 7u)
                        && consumeZeroPaddingWithinBounds(
                            textProbe, stringDataEnd, 7u);
                    ownedDependenciesParsed = wireComplete;
                }
            }
            if (fieldsComplete) {
                *buf = bodyProbe;
                if (separateStringBuffer)
                    *sBuf = stringProbe;
                m_associativeVariableFieldsParsed = true;
                m_associativeVariableWireComplete = wireComplete;
                m_variableOwnedDependenciesParsed =
                    ownedDependenciesParsed;
                m_variableOwnedDependencies = std::move(ownedDependencies);
                m_variableSuffixMarkerPresent = suffixMarkerPresent;
                m_variableSuffixMarker = suffixMarker;
                m_variableClassVersion = variableClassVersion;
                m_variableName = std::move(variableName);
                m_variableExpression = std::move(variableExpression);
                m_variableEvaluator = std::move(variableEvaluator);
                m_variableDescription = std::move(variableDescription);
                m_variableValueParsed = true;
                m_variableValueCode = valueCode;
                m_variableValueKind = valueKind;
                m_variableValueReal = valueReal;
                m_variableValueInt32 = valueInt32;
                m_variableHasT78 = hasT78;
                m_variableT78 = std::move(t78);
                m_variableB290 = b290;
            }
        }
        appendPrefixStatus(
            DRW_AssociativePrefixStatus::Kind::AcDbAssocVariable,
            variableStartBit,
            wireComplete
                ? DRW_AssociativePrefixStatus::ParseStatus::Complete
                : (fieldsComplete
                    ? DRW_AssociativePrefixStatus::ParseStatus::Partial
                    : DRW_AssociativePrefixStatus::ParseStatus::Missing),
            static_cast<std::uint16_t>(variableClassVersion),
            ownedDependenciesParsed ? ownedDependencyCount : 0u,
            fieldsComplete ? 10u : 0u,
            ownedDependenciesParsed ? ownedDependencyCount : 0);
    } else if (endsWith(rn, "ACTION") || endsWith(rn, "NETWORK")
               || endsWith(rn, "VARIABLE")
               || rn.find("2DCONSTRAINTGROUP") != std::string::npos) {
        // Action-bodied subclass (ACDBASSOCACTION / ACDBASSOCVARIABLE /
        // ACDBASSOC2DCONSTRAINTGROUP / ...): decode the AcDbAssocAction
        // prefix, then stop. The per-subclass extension (workplane, group
        // nodes, variable value, ...) is undocumented / polymorphic and is
        // preserved verbatim by the raw shelf.
        if (!readActionFields())
            return fail();
    } else {
        // Any other ACDBASSOC* (surface / array action bodies, unmodeled
        // dependency bodies, array parameters, ...): the shared prefix has
        // already run; record a Missing marker and let the raw shelf preserve
        // the opaque body verbatim (matches dwgTs readAssociativityBody's
        // default -> undefined -> raw-shell path).
        appendPrefixStatus(
            DRW_AssociativePrefixStatus::Kind::AcDbAssocActionBody,
            currentObjectDwgBit(buf),
            DRW_AssociativePrefixStatus::ParseStatus::Missing,
            m_classVersion, 0, 0, 0);
    }

    if (version == DRW::AC1024 && m_dependencyFieldsParsed
        && objectDataEndKnown) {
        const bool valueDependency =
            m_recordName == "ACDBASSOCVALUEDEPENDENCY";
        const bool bodyWireComplete = valueDependency
            ? m_valueDependencyFieldsParsed
                && consumeZeroPaddingWithinBounds(buf, objectDataEnd, 7u)
            : !geomEdgeTailIncomplete
                && consumeZeroPaddingWithinBounds(buf, objectDataEnd, 7u);
        const bool stringWireComplete = valueDependency
            ? m_valueDependencyFieldsParsed
                && consumeZeroPaddingWithinBounds(sBuf, stringDataEnd, 7u)
            : consumeZeroPaddingWithinBounds(sBuf, stringDataEnd, 7u);
        // ODA 5.4.1 §20.1 specifies that the R2010+ handle-stream size
        // includes padding bits so the object stream ends on a byte boundary.
        // Those bits are alignment, not zero-valued data.
        const bool handleWireComplete =
            consumeObjectHandleAlignmentPaddingWithinBounds(
                &hBuff, handleEndBit);
        m_dependencyWireComplete = m_dependencyWireComplete
            && bodyWireComplete && stringWireComplete && handleWireComplete;
    }
    if (commonHandlesOk) {
        parentHandle = parsedParentHandle;
        reactorHandles = std::move(parsedReactors);
        xDictHandle = parsedXDictHandle;
    }
    if (rn == "ACDBASSOC2DCONSTRAINTGROUP") {
        DRW_DBG("ACDBASSOC2DCONSTRAINTGROUP handles parent/owningNetwork/actions=");
        DRW_DBG(parentHandle); DRW_DBG("/");
        DRW_DBG(m_owningNetworkHandle); DRW_DBG("/");
        DRW_DBG(m_constraintActions.size()); DRW_DBG("\n");
    } else if (rn == "ACDBASSOCNETWORK") {
        DRW_DBG("ACDBASSOCNETWORK handles self/parent/owningNetwork/actions=");
        DRW_DBG(handle); DRW_DBG("/"); DRW_DBG(parentHandle); DRW_DBG("/");
        DRW_DBG(m_owningNetworkHandle); DRW_DBG("/");
        DRW_DBG(m_actions.size()); DRW_DBG("\n");
        DRW_DBG("ACDBASSOCNETWORK action indexes base/network version/index parsed=");
        DRW_DBG(m_actionIndex); DRW_DBG("/");
        DRW_DBG(m_networkVersion); DRW_DBG("/");
        DRW_DBG(m_networkActionIndex); DRW_DBG("/");
        DRW_DBG(m_networkFieldsParsed); DRW_DBG("\n");
    }
    DRW_DBG("ACDBASSOC shell: "); DRW_DBG(m_recordName.c_str()); DRW_DBG("\n");
    return ret;
    } catch (...) {
        return fail();
    }
}
