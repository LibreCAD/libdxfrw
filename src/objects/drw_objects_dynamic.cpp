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
using drw_detail::consumeObjectHandleAlignmentPaddingWithinBounds;
using drw_detail::consumeZeroPaddingWithinBounds;
using drw_detail::countFitsObjectBody;
using drw_detail::currentObjectDwgBit;
using drw_detail::dictionaryBitRangeAvailable;
using drw_detail::isValidAssocCount;
using drw_detail::kMaxAssocItems;
using drw_detail::kMaxAssocValueParams;
using drw_detail::objectBodyDataEnd;
using drw_detail::objectBodyFitsSize;
using drw_detail::objectCurrentBit;
using drw_detail::objectHandleStreamEndBit;
using drw_detail::read2RawDoubleWithinBody;
using drw_detail::read3BitDoubleWithinBody;
using drw_detail::readBitDoubleWithinBody;
using drw_detail::readBitLongWithinBody;
using drw_detail::readBitShortWithinBody;
using drw_detail::readBitWithinBody;
using drw_detail::readBoundedObjectHandle;
using drw_detail::readObjectCommonHandles;
using drw_detail::readObjectHandleRef;
using drw_detail::readObjectHandleRefTransactional;
using drw_detail::readSBitShortWithinBody;
using drw_detail::readVariableTextWithinBounds;

namespace {

bool dynBlockContains(const std::string& s, const char* sub) {
    return s.find(sub) != std::string::npos;
}

bool dynBlockEndsWith(const std::string& s, const char* suf) {
    const std::size_t n = std::char_traits<char>::length(suf);
    return s.size() >= n && s.compare(s.size() - n, n, suf) == 0;
}

} // namespace

// True for every dynamic-block custom-class recName.  The dynamic-block classes
// all carry a PARAMETER / ACTION / GRIP suffix (or COMPONENT), or are one of the
// named singletons; the structural BLOCK_HEADER / BLOCK_CONTROL / BLOCK_RECORD
// table objects (which never reach the custom-class dispatch anyway) are rejected
// explicitly.
bool DRW_DynamicBlockObject::isDynamicBlockRecName(const UTF8STRING& rn) {
    if (rn.empty() || rn == "BLOCK" || rn == "BLOCK_HEADER"
        || rn == "BLOCK_CONTROL" || rn == "BLOCK_RECORD")
        return false;
    if (!dynBlockContains(rn, "BLOCK"))
        return false;
    return dynBlockEndsWith(rn, "PARAMETER")
        || dynBlockEndsWith(rn, "ACTION")
        || dynBlockEndsWith(rn, "GRIP")
        || dynBlockEndsWith(rn, "COMPONENT")
        || dynBlockContains(rn, "GRIPLOCATIONCOMPONENT")
        || dynBlockContains(rn, "PROXYNODE")
        || dynBlockContains(rn, "PURGEPREVENTER")
        || dynBlockContains(rn, "PARAMDEPENDENCYBODY")
        || dynBlockContains(rn, "PROPERTIESTABLE")
        || dynBlockContains(rn, "REPRESENTATION");
}

// Map a dynamic-block recName to how much of its body layout is reliably known.
DRW_DynamicBlockObject::Kind DRW_DynamicBlockObject::classify(const UTF8STRING& rn) {
    if (rn == "BLOCKPARAMDEPENDENCYBODY")
        return Kind::ParameterDependencyBody;
    // Bare first: HANDLE_UNKNOWN_BITS classes (leading unknown bits would
    // misalign any body walk) and the non-evalexpr singletons -> shell only.
    if (dynBlockContains(rn, "PURGEPREVENTER")
        || dynBlockContains(rn, "PARAMDEPENDENCYBODY")
        || dynBlockContains(rn, "REPRESENTATION")
        || dynBlockContains(rn, "USERPARAMETER")           // AcDbBlockUserParameter
        || dynBlockContains(rn, "PROPERTIESTABLEGRIP")     // HANDLE_UNKNOWN_BITS
        || rn == "BLOCKPROPERTIESTABLE")
        return dynBlockContains(rn, "PURGEPREVENTER")
            ? Kind::PurgePreventer : Kind::Bare;
    // Full-decode validation classes (both oracles / dwgread agree on the body).
    if (rn == "BLOCKMOVEACTION")
        return Kind::MoveAction;
    if (rn == "BLOCKSCALEACTION")
        return Kind::ScaleAction;
    if (rn == "BLOCKSTRETCHACTION")
        return Kind::StretchAction;
    if (rn == "BLOCKFLIPACTION")
        return Kind::FlipAction;
    if (rn == "BLOCKROTATEACTION")
        return Kind::RotateAction;
    if (rn == "BLOCKARRAYACTION")
        return Kind::ArrayAction;
    if (rn == "BLOCKLOOKUPACTION")
        return Kind::LookupAction;
    if (rn == "BLOCKPOLARSTRETCHACTION")
        return Kind::PolarStretchAction;
    if (rn == "BLOCKPOINTPARAMETER")
        return Kind::PointParameter;
    if (rn == "BLOCKBASEPOINTPARAMETER")
        return Kind::BasePointParameter;
    if (rn == "BLOCKLOOKUPPARAMETER")
        return Kind::LookupParameter;
    if (rn == "BLOCKFLIPPARAMETER")
        return Kind::FlipParameter;
    if (rn == "BLOCKROTATIONPARAMETER")
        return Kind::RotationParameter;
    if (rn == "BLOCKLINEARPARAMETER")
        return Kind::LinearParameter;
    if (rn == "BLOCKPOLARPARAMETER")
        return Kind::PolarParameter;
    if (rn == "BLOCKALIGNMENTPARAMETER")
        return Kind::AlignmentParameter;
    if (rn == "BLOCKXYPARAMETER")
        return Kind::XYParameter;
    if (rn == "BLOCKALIGNEDCONSTRAINTPARAMETER")
        return Kind::AlignedConstraintParameter;
    if (rn == "BLOCKHORIZONTALCONSTRAINTPARAMETER")
        return Kind::HorizontalConstraintParameter;
    if (rn == "BLOCKVERTICALCONSTRAINTPARAMETER")
        return Kind::VerticalConstraintParameter;
    if (rn == "BLOCKANGULARCONSTRAINTPARAMETER")
        return Kind::AngularConstraintParameter;
    if (rn == "BLOCKDIAMETRICCONSTRAINTPARAMETER")
        return Kind::DiametricConstraintParameter;
    if (rn == "BLOCKRADIALCONSTRAINTPARAMETER")
        return Kind::RadialConstraintParameter;
    if (rn == "BLOCKVISIBILITYPARAMETER")
        return Kind::VisibilityParameter;
    // Evalexpr-only.
    if (dynBlockContains(rn, "PROXYNODE"))
        return Kind::EvalExprOnly;
    if (dynBlockContains(rn, "GRIPLOCATIONCOMPONENT")
        || dynBlockEndsWith(rn, "COMPONENT"))
        return Kind::GripLocationComponent;
    // Element-based families (evalexpr + AcDbBlockElement prefix).
    if (dynBlockEndsWith(rn, "GRIP"))
        return Kind::Grip;
    if (dynBlockEndsWith(rn, "ACTION"))
        return Kind::Action;
    if (dynBlockEndsWith(rn, "PARAMETER"))
        return Kind::Parameter;
    return Kind::EvalExprOnly;
}

void DRW_DynamicBlockObject::reset() {
    DRW_TableEntry::reset();
    tType = DRW::DYNAMICBLOCKOBJECT;
    m_evalExprParsed = false;
    m_parentId = 0;
    m_major = 0;
    m_minor = 0;
    m_valueCode = 0;
    m_valueDouble = 0.0;
    m_hasValueDouble = false;
    m_valueHandle = 0;
    m_nodeId = 0;
    m_purgeFlag = 0;
    m_purgeBlockHandle = 0;
    m_elementParsed = false;
    m_elementName.clear();
    m_elementMajor = 0;
    m_elementMinor = 0;
    m_eed1071 = 0;
    m_showProperties = false;
    m_chainActions = false;
    m_gripType = 0;
    m_gripExpr.clear();
    m_gripValue91 = 0;
    m_gripValue92 = 0;
    m_gripLocation = DRW_Coord();
    m_gripValue280 = false;
    m_gripValue93 = 0;
    m_gripCombinedState = 0;
    m_gripHasOrientation = false;
    m_gripOrientation = DRW_Coord();
    m_defPoint = DRW_Coord();
    m_propertyInfo1Count = 0;
    m_propertyInfo1Codes.clear();
    m_propertyInfo1Names.clear();
    m_propertyInfo2Count = 0;
    m_propertyInfo2Codes.clear();
    m_propertyInfo2Names.clear();
    m_propertyInfoCount = 0;
    m_parameterValue170 = 0;
    m_parameterValue171 = 0;
    m_parameterValue93 = 0;
    m_firstPoint = DRW_Coord();
    m_secondPoint = DRW_Coord();
    for (auto& codes : m_twoPointPropertyCodes)
        codes.clear();
    for (auto& names : m_twoPointPropertyNames)
        names.clear();
    m_propertyStates.fill(0);
    m_parameterBaseLocation = 0;
    m_flipCaption.clear();
    m_flipDescription.clear();
    m_flipBaseStateName.clear();
    m_flipFlippedStateName.clear();
    m_flipCaptionLocation = DRW_Coord();
    m_flipTooltip.clear();
    m_flipValue96 = 0;
    m_rotationBaseAnglePoint = DRW_Coord();
    m_rotationAngleName.clear();
    m_rotationAngleDescription.clear();
    m_rotationAngle = 0.0;
    m_rotationValueSetFlags = 0;
    m_rotationMinimum = 0.0;
    m_rotationMaximum = 0.0;
    m_rotationIncrement = 0.0;
    m_rotationDeclaredValueCount = 0;
    m_rotationValues.clear();
    m_linearDistanceName.clear();
    m_linearDistanceDescription.clear();
    m_parameterValueDescription.clear();
    m_linearDistance = 0.0;
    m_linearValue96 = 0;
    m_linearValue141 = 0.0;
    m_linearValue142 = 0.0;
    m_linearValue143 = 0.0;
    m_linearDeclaredValueCount = 0;
    m_linearValues.clear();
    m_polarAngleName.clear();
    m_polarAngleDescription.clear();
    m_polarDistanceName.clear();
    m_polarDistanceDescription.clear();
    m_polarOffset = 0.0;
    m_polarAngleValueSetFlags = 0;
    m_polarAngleMinimum = 0.0;
    m_polarAngleMaximum = 0.0;
    m_polarAngleIncrement = 0.0;
    m_polarAngleDeclaredValueCount = 0;
    m_polarAngleValues.clear();
    m_polarDistanceValueSetFlags = 0;
    m_polarDistanceMinimum = 0.0;
    m_polarDistanceMaximum = 0.0;
    m_polarDistanceIncrement = 0.0;
    m_polarDistanceDeclaredValueCount = 0;
    m_polarDistanceValues.clear();
    m_alignPerpendicular = false;
    m_xyXLabel.clear();
    m_xyXDescription.clear();
    m_xyYLabel.clear();
    m_xyYDescription.clear();
    m_xyXValue = 0.0;
    m_xyYValue = 0.0;
    m_xyXValueSetFlags = 0;
    m_xyXMinimum = 0.0;
    m_xyXMaximum = 0.0;
    m_xyXIncrement = 0.0;
    m_xyXDeclaredValueCount = 0;
    m_xyXValues.clear();
    m_xyYValueSetFlags = 0;
    m_xyYMinimum = 0.0;
    m_xyYMaximum = 0.0;
    m_xyYIncrement = 0.0;
    m_xyYDeclaredValueCount = 0;
    m_xyYValues.clear();
    m_constraintDependencyHandle = 0;
    m_constraintExpressionName.clear();
    m_constraintExpressionDescription.clear();
    m_constraintValue = 0.0;
    m_constraintValueSetFlags = 0;
    m_constraintMinimum = 0.0;
    m_constraintMaximum = 0.0;
    m_constraintIncrement = 0.0;
    m_constraintDeclaredValueCount = 0;
    m_constraintValues.clear();
    m_angularCenterPoint = DRW_Coord();
    m_angularEndPoint = DRW_Coord();
    m_angularOrientationOnBothGrips = false;
    m_positionName.clear();
    m_positionDescription.clear();
    m_labelPoint = DRW_Coord();
    m_point = DRW_Coord();
    m_basePoint = DRW_Coord();
    m_lookupIndex = 0;
    m_lookupName.clear();
    m_lookupDescription.clear();
    m_lookupUnknownText.clear();
    m_isInitialized = false;
    m_visibilityName.clear();
    m_visibilityDescription.clear();
    m_unknownBool = false;
    m_blockCount = 0;
    m_stateCount = 0;
    m_stateNames.clear();
    m_blockHandles.clear();
    m_stateBlockHandles.clear();
    m_stateParameterHandles.clear();
    m_displayLocation = DRW_Coord();
    m_dependencyCount = 0;
    m_actionCount = 0;
    m_dependencyHandles.clear();
    m_actionIndexes.clear();
    m_connectionNames.clear();
    m_connectionCodes.clear();
    m_actionOffsetX = 0.0;
    m_actionOffsetY = 0.0;
    m_angleOffset = 0.0;
    m_rotateActionOffset = DRW_Coord();
    m_rotateBaseConnectionNames.clear();
    m_rotateBaseConnectionCodes.clear();
    m_rotateActionDependent = false;
    m_rotateActionBasePoint = DRW_Coord();
    m_rotateConnectionCode = 0;
    m_rotateConnectionName.clear();
    m_arrayColumnOffset = 0.0;
    m_arrayRowOffset = 0.0;
    m_lookupRowCount = 0;
    m_lookupColumnCount = 0;
    m_lookupExpressions.clear();
    m_lookupConnectionCodes.clear();
    m_lookupConnectionNames.clear();
    m_lookupEntryFlags282.clear();
    m_lookupEntryFlags281.clear();
    m_lookupFlag280 = false;
    m_polarStretchPointCount = 0;
    m_polarStretchPoints.clear();
    m_polarStretchHandleCount = 0;
    m_polarStretchHandles.clear();
    m_polarStretchHandleShorts.clear();
    m_polarStretchCodeCount = 0;
    m_polarStretchCodes.clear();
    m_scaleOffset = DRW_Coord();
    m_baseConnectionNames.clear();
    m_baseConnectionCodes.clear();
    m_scaleDependent = false;
    m_scaleBasePoint = DRW_Coord();
    m_scaleConnectionNames.clear();
    m_scaleConnectionCodes.clear();
    m_stretchPointCount = 0;
    m_stretchPoints.clear();
    m_handleReferenceCount = 0;
    m_handleReferenceHandles.clear();
    m_handleReferenceIndexCounts.clear();
    m_handleReferenceIndexes.clear();
    m_codeReferenceCount = 0;
    m_codeReferenceCodes.clear();
    m_codeReferenceIndexCounts.clear();
    m_codeReferenceIndexes.clear();
    m_adbVersion = 0;
    m_dimensionBaseVersion = 0;
    m_dependencyName.clear();
    m_classVersion = 0;
    m_bodyFullyDecoded = false;
}

// Dynamic-block object body decode.  Layout per libreDWG dwg2.spec
// (AcDbEvalExpr_fields / AcDbBlockElement_fields / AcDbBlockParameter_fields /
// AcDbBlockAction_fields / BLOCKVISIBILITYPARAMETER / verified
// BLOCK*ACTION subclasses),
// cross-checked against LibreDWG on the pinned AC1027 sample. Its JSON and DXF
// exporters disagree on some dynamic-block numeric fields, so neither is yet
// a field-level oracle for serialization. Handle-reference vectors (deps /
// blocks / params) live in the handle stream: their COUNT is read inline in
// the data stream, then the handles are decoded after common handles.  Every
// read is isGood()-guarded and every count is bounded.  A short body still
// degrades to the raw shelf; a short declared handle stream is structural and
// fails the typed parse transactionally.
bool DRW_DynamicBlockObject::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    const auto fail = [this, buf, version, bs]() {
        if (m_kind == Kind::LookupAction
            && DRW_DBGGL == DRW_dbg::Level::Debug) {
            std::uint64_t handleStreamEndBit = 0;
            const bool hasHandleStreamEnd = buf != nullptr
                && objectHandleStreamEndBit(*buf, version, objSize, bs,
                                            handleStreamEndBit);
            DRW_DBG("WARNING: DynamicBlock lookup-action parse failed: ");
            DRW_DBG(m_recordName.c_str());
            DRW_DBG(" dataBit=");
            DRW_DBG(buf != nullptr ? currentObjectDwgBit(buf) : 0u);
            DRW_DBG(" objectSizeBit=");
            DRW_DBG(objSize);
            DRW_DBG(" handleBits=");
            DRW_DBG(bs);
            DRW_DBG(" handleStreamEndBit=");
            DRW_DBG(hasHandleStreamEnd ? handleStreamEndBit : 0u);
            DRW_DBG(" rows=");
            DRW_DBG(m_lookupRowCount);
            DRW_DBG(" columns=");
            DRW_DBG(m_lookupColumnCount);
            DRW_DBG(" expressionsRead=");
            DRW_DBG(static_cast<std::uint64_t>(m_lookupExpressions.size()));
            DRW_DBG(" connectionSetsRead=");
            DRW_DBG(static_cast<std::uint64_t>(
                m_lookupConnectionCodes.size()));
            DRW_DBG("\n");
        }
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
    dwgBuffer *sBuf = version > DRW::AC1018 ? &sBuff : buf;   // 2007+ string stream
    bool ret = DRW_TableEntry::parseDwg(version, buf, sBuf, bs);
    DRW_DBG("\n***************************** parsing DynamicBlock shell ****************\n");
    if (!ret)
        return fail();

    // For R2007+ the data cursor must stop at the beginning of the detached
    // string stream. A missing string stream is represented by the cursor at
    // objSize, so it does not have a footer to subtract.
    std::uint32_t dynamicBodyEnd = objSize;
    std::uint32_t dynamicStringEnd = objSize;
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
        dynamicBodyEnd = static_cast<std::uint32_t>(stringStartBit);
        dynamicStringEnd = static_cast<std::uint32_t>(stringEndBit);
    }
    if (dynamicBodyEnd == 0)
        return fail();

    const auto bodyFits = [buf, sBuf, dynamicBodyEnd, dynamicStringEnd]() {
        return objectBodyFitsSize(currentObjectDwgBit(buf), dynamicBodyEnd)
            && objectBodyFitsSize(currentObjectDwgBit(sBuf), dynamicStringEnd);
    };
    if (!bodyFits())
        return fail();

    const auto readDynamicTextWithinBounds =
        [version, dynamicBodyEnd, dynamicStringEnd](
            dwgBuffer *bodyBuffer, dwgBuffer *stringBuffer,
            UTF8STRING& value) {
            return readVariableTextWithinBounds(
                bodyBuffer, stringBuffer, version, dynamicBodyEnd,
                version > DRW::AC1018 ? dynamicStringEnd : dynamicBodyEnd,
                value);
        };

    // Common + object-specific handles live in the handle stream; read a copy so
    // the data-stream walk is unaffected.  This also positions hBuff for the rare
    // evalexpr value_code==91 handle case.  Seek hBuff to objSize explicitly for
    // BOTH versions (not seekObjectHandleStream, which is a no-op for <=AC1018):
    // the body here is decoded only partially (Bare early-return, deferred handle
    // vectors), so buf never reaches the handle stream on its own, and the no-op
    // seek would leave hBuff at body-start -> garbage owner/reactor handles on
    // R2000/R2004. objSize is the handle-stream bit offset at every version
    // (same technique as the ACAD_TABLE <=AC1018 fix).
    dwgBuffer hBuff = *buf;
    std::uint64_t handleEndBit = 0;
    if (!objectHandleStreamEndBit(*buf, version, objSize, bs, handleEndBit))
        return fail();
    if (!hBuff.setPosition(objSize >> 3)) {
        return fail();
    }
    hBuff.setBitPos(objSize & 7);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!readObjectCommonHandles(&hBuff, version, handle, numReactors, xDictFlag,
                                 &parsedParentHandle, &parsedReactors,
                                 &parsedXDictHandle, handleEndBit)) {
        return fail();
    }
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;

    const auto handleEntriesFit = [&hBuff, handleEndBit](std::uint64_t count) {
        std::uint64_t currentBit = 0;
        if (!objectCurrentBit(hBuff, currentBit) || currentBit > handleEndBit)
            return false;
        return count <= (handleEndBit - currentBit) / 8u;
    };
    const auto handleCountFits = [&handleEntriesFit](std::int32_t count) {
        return isValidAssocCount(count)
            && handleEntriesFit(static_cast<std::uint64_t>(count));
    };
    const auto readDynamicHandle = [handleEndBit](dwgBuffer *handleBuffer) {
        return readObjectHandleRef(handleBuffer, handleEndBit);
    };
    const auto readDynamicHandleTransactional =
        [handleEndBit](dwgBuffer *handleBuffer, std::uint32_t& value) {
            return readObjectHandleRefTransactional(handleBuffer, value,
                                                    handleEndBit);
        };

    if (m_kind == Kind::PurgePreventer) {
        // libreDWG dwg2.spec: AcDbDynamicBlockPurgePreventer contains a BS
        // flag followed by one code-5 block handle.  Decode on independent
        // cursors so a truncated body cannot publish partial metadata.
        dwgBuffer bodyProbe = *buf;
        dwgBuffer handleProbe = hBuff;
        std::int32_t purgeFlag = 0;
        dwgHandle blockHandle;
        if (!readBitShortWithinBody(&bodyProbe, version, dynamicBodyEnd,
                                    purgeFlag)
            || purgeFlag < 0
            || purgeFlag > std::numeric_limits<std::uint16_t>::max()
            || !readBoundedObjectHandle(handleProbe, 0, false, blockHandle,
                                        handleEndBit)
            || blockHandle.code != 5
            || !bodyProbe.isGood() || !handleProbe.isGood())
            return fail();
        *buf = bodyProbe;
        m_purgeFlag = static_cast<std::uint16_t>(purgeFlag);
        m_purgeBlockHandle = blockHandle.ref;
        m_bodyFullyDecoded = true;
        return true;
    }

    // Bare classes: shell + handle only (leading unknown bits would misalign a
    // body walk); the raw shelf preserves the full byte image regardless.
    if (m_kind == Kind::Bare)
        return true;

    if (m_kind == Kind::ParameterDependencyBody) {
        // BLOCKPARAMDEPENDENCYBODY has a split body: the two version fields
        // and class version are in the data stream, while name is in the
        // R2007+ string stream. Decode both streams speculatively so a short
        // field cannot consume the footer or publish partial state.
        dwgBuffer bodyProbe = *buf;
        dwgBuffer stringProbe = *sBuf;
        const bool modernStrings = version > DRW::AC1018;
        const std::uint32_t bodyEnd = [&]() {
            if (!modernStrings)
                return objSize;
            std::uint32_t end = 0;
            return objectBodyDataEnd(version, &stringProbe, objSize, end)
                ? end : 0;
        }();
        if (modernStrings && bodyEnd == 0)
            return fail();

        std::int32_t adbVersion = 0;
        std::int32_t dimensionBaseVersion = 0;
        std::int32_t classVersion = 0;
        UTF8STRING dependencyName;
        dwgBuffer *textProbe = modernStrings ? &stringProbe : &bodyProbe;
        const std::uint32_t fieldEnd = modernStrings ? bodyEnd : objSize;
        if (!readBitShortWithinBody(&bodyProbe, version, fieldEnd,
                                    adbVersion)
            || !readBitShortWithinBody(&bodyProbe, version, fieldEnd,
                                       dimensionBaseVersion)
            || !readDynamicTextWithinBounds(&bodyProbe, textProbe,
                                            dependencyName)
            || !readBitShortWithinBody(&bodyProbe, version, fieldEnd,
                                       classVersion)
            || !bodyProbe.isGood() || !textProbe->isGood()
            || !objectBodyFitsSize(currentObjectDwgBit(&bodyProbe), fieldEnd)
            || (modernStrings
                && !objectBodyFitsSize(currentObjectDwgBit(textProbe),
                                       dynamicStringEnd)))
            return fail();

        *buf = bodyProbe;
        if (modernStrings)
            *sBuf = stringProbe;
        m_adbVersion = adbVersion;
        m_dimensionBaseVersion = dimensionBaseVersion;
        m_dependencyName = std::move(dependencyName);
        m_classVersion = classVersion;
        m_bodyFullyDecoded = true;
        return true;
    }

    // ---- AcDbEvalExpr prefix (every non-Bare class) --------------------------
    // Keep the prefix on independent cursors.  Besides preventing a malformed
    // value selector from consuming the next field, this makes the public
    // typed/raw admission decision atomic for all eval-expression classes.
    dwgBuffer bodyProbe = *buf;
    dwgBuffer stringProbe = *sBuf;
    dwgBuffer handleProbe = hBuff;
    const auto readDynamicPrefixText = [&](UTF8STRING& value) {
        if (version > DRW::AC1018)
            return readDynamicTextWithinBounds(
                &bodyProbe, &stringProbe, value);
        return readDynamicTextWithinBounds(&bodyProbe, &bodyProbe, value);
    };
    std::int32_t parentId = 0;
    std::int32_t major = 0;
    std::int32_t minor = 0;
    std::int32_t valueCode = 0;
    std::int32_t nodeId = 0;
    std::uint32_t valueHandle = 0;
    double valueDouble = 0.0;
    bool hasValueDouble = false;
    UTF8STRING valueText;
    if (!readBitLongWithinBody(&bodyProbe, version, dynamicBodyEnd, parentId)
        || !readBitLongWithinBody(&bodyProbe, version, dynamicBodyEnd, major)
        || !readBitLongWithinBody(&bodyProbe, version, dynamicBodyEnd, minor)
        || !readSBitShortWithinBody(&bodyProbe, version, dynamicBodyEnd,
                                    valueCode))
        return fail();

    switch (valueCode) { // value-code switch
    case 40: {
        if (!readBitDoubleWithinBody(&bodyProbe, version, dynamicBodyEnd,
                                     valueDouble))
            return fail();
        hasValueDouble = true;
        break;
    }
    case 10:
    case 11: {
        DRW_Coord value;
        if (!read2RawDoubleWithinBody(&bodyProbe, version, dynamicBodyEnd,
                                      value))
            return fail();
        break;
    }
    case 1:
        if (!readDynamicPrefixText(valueText))
            return fail();
        break;
    case 90: {
        std::int32_t value = 0;
        if (!readBitLongWithinBody(&bodyProbe, version, dynamicBodyEnd,
                                   value))
            return fail();
        break;
    }
    case 91:
        // The value is a handle in the deferred object handle stream.  Keep it
        // typed, and fail the shell if the stream is truncated.
        if (!readDynamicHandleTransactional(&handleProbe, valueHandle))
            return fail();
        break;
    case 70: {
        std::int32_t value = 0;
        if (!readBitShortWithinBody(&bodyProbe, version, dynamicBodyEnd,
                                    value))
            return fail();
        break;
    }
    default:
        break;
    }
    if (!readBitLongWithinBody(&bodyProbe, version, dynamicBodyEnd, nodeId))
        return fail();
    if (!bodyProbe.isGood() || !stringProbe.isGood()
        || !handleProbe.isGood())
        return fail();

    *buf = bodyProbe;
    if (version > DRW::AC1018)
        *sBuf = stringProbe;
    hBuff = handleProbe;
    m_parentId = static_cast<std::uint32_t>(parentId);
    m_major = static_cast<std::uint32_t>(major);
    m_minor = static_cast<std::uint32_t>(minor);
    m_valueCode = static_cast<std::int16_t>(valueCode);
    m_valueDouble = valueDouble;
    m_hasValueDouble = hasValueDouble;
    m_valueHandle = valueHandle;
    m_nodeId = static_cast<std::uint32_t>(nodeId);
    m_evalExprParsed = true;

    if (m_kind == Kind::EvalExprOnly) {
        // The dynamic-block proxy node has no derived payload after its
        // AcDbEvalExpr prefix in the observed AC1024 profile.  Treat it as a
        // complete body only when both object streams and the common handle
        // stream end exactly at their declared boundaries; otherwise retain
        // the typed prefix but leave output qualification closed.
        const bool observedAc1024ProxyNode = version == DRW::AC1024
            && m_recordName == "ACDB_DYNAMICBLOCKPROXYNODE";
        m_bodyFullyDecoded = observedAc1024ProxyNode
            && consumeZeroPaddingWithinBounds(buf, dynamicBodyEnd, 7u)
            && consumeZeroPaddingWithinBounds(sBuf, dynamicStringEnd, 7u)
            && consumeObjectHandleAlignmentPaddingWithinBounds(
                &hBuff, handleEndBit);
        if (observedAc1024ProxyNode && !m_bodyFullyDecoded
            && DRW_DBGGL == DRW_dbg::Level::Debug) {
            const std::uint64_t bodyPosition = currentObjectDwgBit(buf);
            const std::uint64_t stringPosition = currentObjectDwgBit(sBuf);
            const std::uint64_t handlePosition = currentObjectDwgBit(&hBuff);
            DRW_DBG("WARNING: DynamicBlock EvalExprOnly body span remains open: ");
            DRW_DBG(m_recordName.c_str());
            DRW_DBG(" data=");
            DRW_DBG(bodyPosition);
            DRW_DBG("/");
            DRW_DBG(dynamicBodyEnd);
            DRW_DBG(" strings=");
            DRW_DBG(stringPosition);
            DRW_DBG("/");
            DRW_DBG(dynamicStringEnd);
            DRW_DBG(" handles=");
            DRW_DBG(handlePosition);
            DRW_DBG("/");
            DRW_DBG(handleEndBit);
            DRW_DBG("\n");
        }
        return true;
    }

    if (m_kind == Kind::GripLocationComponent) {
        // AcDbBlockGripExpr: grip_type BL(91) + grip_expr T(300).
        dwgBuffer gripBodyProbe = *buf;
        dwgBuffer gripStringProbe = *sBuf;
        std::int32_t gripType = 0;
        UTF8STRING gripExpr;
        if (!readBitLongWithinBody(&gripBodyProbe, version, dynamicBodyEnd,
                                   gripType)
            || !readDynamicTextWithinBounds(
                &gripBodyProbe, version > DRW::AC1018
                    ? &gripStringProbe : &gripBodyProbe,
                gripExpr))
            return fail();
        *buf = gripBodyProbe;
        if (version > DRW::AC1018)
            *sBuf = gripStringProbe;
        m_gripType = gripType;
        m_gripExpr = std::move(gripExpr);
        const std::uint64_t bodyPosition =
            currentObjectDwgBit(&gripBodyProbe);
        const std::uint64_t stringPosition = version > DRW::AC1018
            ? currentObjectDwgBit(&gripStringProbe) : bodyPosition;
        m_bodyFullyDecoded = bodyPosition == dynamicBodyEnd
            && stringPosition == dynamicStringEnd;
        return true;
    }

    // ---- AcDbBlockElement prefix (grip / parameter / action classes) ---------
    dwgBuffer elementBodyProbe = *buf;
    dwgBuffer elementStringProbe = *sBuf;
    UTF8STRING elementName;
    std::int32_t elementMajor = 0;
    std::int32_t elementMinor = 0;
    std::int32_t eed1071 = 0;
    dwgBuffer *elementTextProbe = version > DRW::AC1018
        ? &elementStringProbe : &elementBodyProbe;
    if (!readDynamicTextWithinBounds(
            &elementBodyProbe, elementTextProbe, elementName)
        || !readBitLongWithinBody(&elementBodyProbe, version, dynamicBodyEnd,
                                  elementMajor)
        || !readBitLongWithinBody(&elementBodyProbe, version, dynamicBodyEnd,
                                  elementMinor)
        || !readBitLongWithinBody(&elementBodyProbe, version, dynamicBodyEnd,
                                  eed1071))
        return fail();
    if (!elementBodyProbe.isGood() || !elementStringProbe.isGood()
        || !bodyFits())
        return fail();
    *buf = elementBodyProbe;
    if (version > DRW::AC1018)
        *sBuf = elementStringProbe;
    m_elementName = std::move(elementName);
    m_elementMajor = static_cast<std::uint32_t>(elementMajor);
    m_elementMinor = static_cast<std::uint32_t>(elementMinor);
    m_eed1071 = eed1071;
    m_elementParsed = true;

    // AcDbBlockGrip body.  Most grips stop after the common body; linear and
    // alignment grips add orientation, while flip grips add combined state and
    // orientation.  The class name selects the suffix without consuming bits
    // from rotation, visibility, polar, or XY grips.
    if (m_kind == Kind::Grip) {
        dwgBuffer gripProbe = *buf;
        std::int32_t gripValue91 = 0;
        std::int32_t gripValue92 = 0;
        DRW_Coord gripLocation;
        bool gripValue280 = false;
        std::int32_t gripValue93 = 0;
        if (!readBitLongWithinBody(&gripProbe, version, dynamicBodyEnd,
                                   gripValue91)
            || !readBitLongWithinBody(&gripProbe, version, dynamicBodyEnd,
                                      gripValue92)
            || !read3BitDoubleWithinBody(&gripProbe, version, dynamicBodyEnd,
                                         gripLocation)
            || !readBitWithinBody(&gripProbe, version, dynamicBodyEnd,
                                  gripValue280)
            || !readBitLongWithinBody(&gripProbe, version, dynamicBodyEnd,
                                      gripValue93))
            return fail();
        std::int32_t gripCombinedState = 0;
        bool gripHasOrientation = false;
        DRW_Coord gripOrientation;
        if (m_recordName == "BLOCKFLIPGRIP") {
            if (!readBitLongWithinBody(&gripProbe, version, dynamicBodyEnd,
                                       gripCombinedState))
                return fail();
            gripHasOrientation = true;
        } else if (m_recordName == "BLOCKLINEARGRIP"
                   || m_recordName == "BLOCKALIGNMENTGRIP") {
            gripHasOrientation = true;
        }
        if (gripHasOrientation
            && !read3BitDoubleWithinBody(&gripProbe, version, dynamicBodyEnd,
                                          gripOrientation))
            return fail();
        *buf = gripProbe;
        m_gripValue91 = gripValue91;
        m_gripValue92 = gripValue92;
        m_gripLocation = gripLocation;
        m_gripValue280 = gripValue280;
        m_gripValue93 = gripValue93;
        m_gripCombinedState = gripCombinedState;
        m_gripHasOrientation = gripHasOrientation;
        m_gripOrientation = gripOrientation;
        m_bodyFullyDecoded = buf->isGood() && sBuf->isGood()
            && hBuff.isGood() && bodyFits();
        return m_bodyFullyDecoded;
    }

    // AcDbBlockAction classes extend AcDbBlockElement DIRECTLY (no
    // AcDbBlockParameter bits) — display_location follows element immediately.
    if (m_kind == Kind::Action || m_kind == Kind::MoveAction
        || m_kind == Kind::ScaleAction || m_kind == Kind::StretchAction
        || m_kind == Kind::FlipAction || m_kind == Kind::RotateAction
        || m_kind == Kind::ArrayAction || m_kind == Kind::LookupAction
        || m_kind == Kind::PolarStretchAction) {
        // Prefix-only for a plain action; the full body is decoded for the
        // action subclasses with verified layouts below.
        if (m_kind == Kind::Action)
            return true;
        // AcDbBlockAction: display_location 3BD, num_deps BL, dependency
        // handles (deferred), num_actions BL, and action indexes BL[].
        dwgBuffer actionProbe = *buf;
        DRW_Coord displayLocation;
        std::int32_t dependencyCount = 0;
        std::int32_t actionCount = 0;
        if (!read3BitDoubleWithinBody(&actionProbe, version, dynamicBodyEnd,
                                      displayLocation)
            || !readBitLongWithinBody(&actionProbe, version, dynamicBodyEnd,
                                      dependencyCount)
            || !isValidAssocCount(dependencyCount)
            || !handleCountFits(dependencyCount)
            || !readBitLongWithinBody(&actionProbe, version, dynamicBodyEnd,
                                      actionCount)
            || !isValidAssocCount(actionCount)
            || !countFitsObjectBody(&actionProbe, version, dynamicBodyEnd,
                                    actionCount, 2u))
            return fail();
        std::vector<std::int32_t> actionIndexes;
        if (!DRW::reserve(actionIndexes, actionCount))
            return fail();
        for (std::int32_t a = 0; a < actionCount; ++a) {
            std::int32_t actionIndex = 0;
            if (!readBitLongWithinBody(&actionProbe, version, dynamicBodyEnd,
                                       actionIndex))
                return fail();
            actionIndexes.push_back(actionIndex);
        }
        *buf = actionProbe;
        m_displayLocation = displayLocation;
        m_dependencyCount = dependencyCount;
        m_actionCount = actionCount;
        m_actionIndexes = std::move(actionIndexes);
        const auto readActionText = [this, buf, sBuf, version,
                                     dynamicBodyEnd, dynamicStringEnd,
                                     &readDynamicTextWithinBounds](
                                         UTF8STRING& value) {
            dwgBuffer *textBuffer =
                version > DRW::AC1018 ? sBuf : buf;
            const bool parsed = readDynamicTextWithinBounds(
                buf, textBuffer, value);
            if (!parsed && m_kind == Kind::LookupAction
                && DRW_DBGGL == DRW_dbg::Level::Debug) {
                DRW_DBG("WARNING: DynamicBlock lookup-action text read ");
                DRW_DBG("failed: dataBit=");
                DRW_DBG(buf != nullptr ? currentObjectDwgBit(buf) : 0u);
                DRW_DBG(" stringBit=");
                DRW_DBG(textBuffer != nullptr
                            ? currentObjectDwgBit(textBuffer)
                            : 0u);
                DRW_DBG(" dataEndBit=");
                DRW_DBG(dynamicBodyEnd);
                DRW_DBG(" stringEndBit=");
                DRW_DBG(dynamicStringEnd);
                DRW_DBG(" bodyGood=");
                DRW_DBG(buf != nullptr && buf->isGood());
                DRW_DBG(" stringGood=");
                DRW_DBG(textBuffer != nullptr && textBuffer->isGood());
                DRW_DBG("\n");
            }
            return parsed;
        };
        auto readConnection = [buf, version, dynamicBodyEnd,
                               &readActionText](
                                  std::vector<std::int32_t>& codes,
                                  std::vector<UTF8STRING>& names) {
            std::int32_t code = 0;
            UTF8STRING name;
            if (!readBitLongWithinBody(buf, version, dynamicBodyEnd, code)
                || !readActionText(name))
                return false;
            codes.push_back(code); // BL code
            names.push_back(std::move(name)); // T name
            return true;
        };
        if (m_kind == Kind::FlipAction) {
            // AcDbBlockFlipAction: four code/name connection points.
            for (int cp = 0; cp < 4; ++cp) {
                if (!readConnection(m_connectionCodes, m_connectionNames))
                    return fail();
            }
        } else if (m_kind == Kind::RotateAction) {
            // AcDbBlockActionWithBasePt followed by the rotation connection.
            if (!read3BitDoubleWithinBody(buf, version, dynamicBodyEnd,
                                          m_rotateActionOffset))
                return fail();
            for (int cp = 0; cp < 2; ++cp) {
                if (!readConnection(m_rotateBaseConnectionCodes,
                                    m_rotateBaseConnectionNames))
                    return fail();
            }
            if (!readBitWithinBody(buf, version, dynamicBodyEnd,
                                   m_rotateActionDependent)
                || !read3BitDoubleWithinBody(buf, version, dynamicBodyEnd,
                                             m_rotateActionBasePoint)
                || !readBitLongWithinBody(buf, version, dynamicBodyEnd,
                                          m_rotateConnectionCode)
                || !readActionText(m_rotateConnectionName))
                return fail();
        } else if (m_kind == Kind::ArrayAction) {
            for (int cp = 0; cp < 4; ++cp) {
                if (!readConnection(m_connectionCodes, m_connectionNames))
                    return fail();
            }
            if (!readBitDoubleWithinBody(buf, version, dynamicBodyEnd,
                                         m_arrayColumnOffset)
                || !readBitDoubleWithinBody(buf, version, dynamicBodyEnd,
                                            m_arrayRowOffset))
                return fail();
        } else if (m_kind == Kind::LookupAction) {
            // ACadSharp's BLOCKLOOKUPACTION reader models the row-major
            // expression grid separately from the per-column lookup metadata.
            // The selected AC1024 sample also lands exactly on both declared
            // object-stream ends with this layout. Keep this admission scoped
            // to AC1024 until equivalent source-bound evidence exists for
            // other versions.
            const bool ac1024ColumnLayout = version == DRW::AC1024;
            if (!readBitLongWithinBody(buf, version, dynamicBodyEnd,
                                       m_lookupRowCount)
                || !readBitLongWithinBody(buf, version, dynamicBodyEnd,
                                          m_lookupColumnCount)
                || !isValidAssocCount(m_lookupRowCount)
                || !isValidAssocCount(m_lookupColumnCount))
                return fail();
            const std::uint64_t entryCount =
                static_cast<std::uint64_t>(m_lookupRowCount)
                * static_cast<std::uint64_t>(m_lookupColumnCount);
            if (entryCount > static_cast<std::uint64_t>(kMaxAssocItems))
                return fail();
            const std::int32_t inlineRecordCount = ac1024ColumnLayout
                ? m_lookupColumnCount : static_cast<std::int32_t>(entryCount);
            if (!countFitsObjectBody(
                    buf, version, dynamicBodyEnd,
                    inlineRecordCount, 8u)) {
                if (DRW_DBGGL == DRW_dbg::Level::Debug) {
                    constexpr std::uint64_t kProbeEntryLimit = 512u;
                    constexpr std::int32_t kProbeColumnLimit = 64;
                    dwgBuffer candidateBody = buf->forkIndependent();
                    dwgBuffer candidateStrings = sBuf->forkIndependent();
                    const bool candidateEligible =
                        version > DRW::AC1018
                        && entryCount <= kProbeEntryLimit
                        && m_lookupColumnCount <= kProbeColumnLimit;
                    const char *candidateStage = "probe-skipped";
                    std::uint64_t candidateIndex = 0;
                    bool candidateComplete = false;
                    if (candidateEligible) {
                        const auto skipCandidateText = [&]() {
                            const std::uint64_t before =
                                currentObjectDwgBit(&candidateStrings);
                            std::int32_t units = 0;
                            std::uint64_t payloadBits = 0;
                            if (before >= dynamicStringEnd
                                || !readBitShortWithinBody(
                                    &candidateStrings, version,
                                    dynamicStringEnd, units)
                                || units < 0
                                || !dwgSafety::multiply(
                                    static_cast<std::uint64_t>(units), 16u,
                                    payloadBits)
                                || !dictionaryBitRangeAvailable(
                                    &candidateStrings, version,
                                    dynamicStringEnd, payloadBits)
                                || payloadBits > static_cast<std::uint64_t>(
                                    std::numeric_limits<std::int32_t>::max()))
                                return false;
                            return candidateStrings.moveBitPos(
                                       static_cast<std::int32_t>(payloadBits))
                                && candidateStrings.isGood()
                                && objectBodyFitsSize(
                                    currentObjectDwgBit(&candidateStrings),
                                    dynamicStringEnd);
                        };
                        candidateStage = "row-values";
                        bool candidateGood = true;
                        for (std::uint64_t rowValue = 0;
                             rowValue < entryCount && candidateGood;
                             ++rowValue) {
                            candidateIndex = rowValue;
                            candidateGood = skipCandidateText();
                        }
                        bool ignoredFinalFlag = false;
                        if (candidateGood) {
                            candidateStage = "column-records";
                            for (std::int32_t column = 0;
                                 column < m_lookupColumnCount && candidateGood;
                                 ++column) {
                                candidateIndex =
                                    static_cast<std::uint64_t>(column);
                                std::int32_t ignored = 0;
                                bool ignoredFlag = false;
                                candidateGood =
                                    readBitLongWithinBody(
                                        &candidateBody, version,
                                        dynamicBodyEnd, ignored)
                                    && readBitLongWithinBody(
                                        &candidateBody, version,
                                        dynamicBodyEnd, ignored)
                                    && readBitLongWithinBody(
                                        &candidateBody, version,
                                        dynamicBodyEnd, ignored)
                                    && readBitWithinBody(
                                        &candidateBody, version,
                                        dynamicBodyEnd, ignoredFlag)
                                    && skipCandidateText()
                                    && readBitWithinBody(
                                        &candidateBody, version,
                                        dynamicBodyEnd, ignoredFlag)
                                    && skipCandidateText();
                            }
                        }
                        if (candidateGood) {
                            candidateStage = "final-flag";
                            candidateGood = readBitWithinBody(
                                &candidateBody, version, dynamicBodyEnd,
                                ignoredFinalFlag);
                        }
                        const std::uint64_t candidateDataBit =
                            currentObjectDwgBit(&candidateBody);
                        const std::uint64_t candidateStringBit =
                            currentObjectDwgBit(&candidateStrings);
                        candidateComplete = candidateGood
                            && candidateBody.isGood()
                            && candidateStrings.isGood()
                            && candidateDataBit <= dynamicBodyEnd
                            && candidateStringBit <= dynamicStringEnd
                            && dynamicBodyEnd <= objSize
                            && dynamicStringEnd <= objSize
                            && candidateDataBit < objSize;
                    }
                    DRW_DBG("WARNING: DynamicBlock lookup-action ");
                    DRW_DBG("grid preflight rejected: rows=");
                    DRW_DBG(m_lookupRowCount);
                    DRW_DBG(" columns=");
                    DRW_DBG(m_lookupColumnCount);
                    DRW_DBG(" entries=");
                    DRW_DBG(entryCount);
                    DRW_DBG(" inlineRecords=");
                    DRW_DBG(inlineRecordCount);
                    DRW_DBG(" minimumBitsPerRecord=8 dataBit=");
                    DRW_DBG(currentObjectDwgBit(buf));
                    DRW_DBG(" dataEndBit=");
                    DRW_DBG(dynamicBodyEnd);
                    DRW_DBG(" candidate=");
                    DRW_DBG(candidateEligible ? "attempted" : "skipped");
                    DRW_DBG(" candidateStage=");
                    DRW_DBG(candidateStage);
                    DRW_DBG(" candidateIndex=");
                    DRW_DBG(candidateIndex);
                    DRW_DBG(" candidateComplete=");
                    DRW_DBG(candidateComplete);
                    DRW_DBG(" candidateDataBit=");
                    DRW_DBG(currentObjectDwgBit(&candidateBody));
                    DRW_DBG(" candidateStringBit=");
                    DRW_DBG(currentObjectDwgBit(&candidateStrings));
                    DRW_DBG(" stringEndBit=");
                    DRW_DBG(dynamicStringEnd);
                    DRW_DBG(" handleStartBit=");
                    DRW_DBG(objSize);
                    DRW_DBG(" handleEndBit=");
                    DRW_DBG(handleEndBit);
                    DRW_DBG("\n");
                }
                return fail();
            }
            if (!DRW::reserve(m_lookupExpressions,
                              static_cast<int>(entryCount)))
                return fail();
            if (ac1024ColumnLayout) {
                for (std::uint64_t entry = 0;
                     entry < entryCount; ++entry) {
                    UTF8STRING expression;
                    if (!readActionText(expression))
                        return fail();
                    m_lookupExpressions.push_back(std::move(expression));
                }
                if (!DRW::reserve(m_lookupConnectionCodes,
                                  m_lookupColumnCount)
                    || !DRW::reserve(m_lookupConnectionNames,
                                     m_lookupColumnCount)
                    || !DRW::reserve(m_lookupEntryFlags282,
                                     m_lookupColumnCount)
                    || !DRW::reserve(m_lookupEntryFlags281,
                                     m_lookupColumnCount))
                    return fail();
                for (std::int32_t column = 0;
                     column < m_lookupColumnCount; ++column) {
                    std::vector<std::int32_t> codes;
                    std::vector<UTF8STRING> names;
                    codes.reserve(3u);
                    names.reserve(2u);
                    for (int codeIndex = 0; codeIndex < 3; ++codeIndex) {
                        std::int32_t code = 0;
                        if (!readBitLongWithinBody(buf, version,
                                                   dynamicBodyEnd, code))
                            return fail();
                        codes.push_back(code);
                    }
                    bool flag282 = false;
                    bool flag281 = false;
                    UTF8STRING unmatchedName;
                    UTF8STRING connectionName;
                    if (!readBitWithinBody(buf, version, dynamicBodyEnd,
                                           flag282)
                        || !readActionText(unmatchedName)
                        || !readBitWithinBody(buf, version, dynamicBodyEnd,
                                              flag281)
                        || !readActionText(connectionName))
                        return fail();
                    names.push_back(std::move(unmatchedName));
                    names.push_back(std::move(connectionName));
                    m_lookupConnectionCodes.push_back(std::move(codes));
                    m_lookupConnectionNames.push_back(std::move(names));
                    m_lookupEntryFlags282.push_back(flag282);
                    m_lookupEntryFlags281.push_back(flag281);
                }
                if (!readBitWithinBody(buf, version, dynamicBodyEnd,
                                       m_lookupFlag280)
                    || currentObjectDwgBit(buf) != dynamicBodyEnd
                    || currentObjectDwgBit(sBuf) != dynamicStringEnd)
                    return fail();
            } else {
                if (!DRW::reserve(m_lookupConnectionCodes,
                                  static_cast<int>(entryCount))
                    || !DRW::reserve(m_lookupConnectionNames,
                                     static_cast<int>(entryCount))
                    || !DRW::reserve(m_lookupEntryFlags282,
                                     static_cast<int>(entryCount))
                    || !DRW::reserve(m_lookupEntryFlags281,
                                     static_cast<int>(entryCount)))
                    return fail();
                for (std::uint64_t entry = 0;
                     entry < entryCount; ++entry) {
                    UTF8STRING expression;
                    if (!readActionText(expression))
                        return fail();
                    m_lookupExpressions.push_back(std::move(expression));
                    std::vector<std::int32_t> codes;
                    std::vector<UTF8STRING> names;
                    codes.reserve(3u);
                    names.reserve(3u);
                    for (int cp = 0; cp < 3; ++cp) {
                        if (!readConnection(codes, names))
                            return fail();
                    }
                    m_lookupConnectionCodes.push_back(std::move(codes));
                    m_lookupConnectionNames.push_back(std::move(names));
                    bool flag282 = false;
                    bool flag281 = false;
                    if (!readBitWithinBody(buf, version, dynamicBodyEnd,
                                           flag282)
                        || !readBitWithinBody(buf, version, dynamicBodyEnd,
                                              flag281))
                        return fail();
                    m_lookupEntryFlags282.push_back(flag282);
                    m_lookupEntryFlags281.push_back(flag281);
                }
                if (!readBitWithinBody(buf, version, dynamicBodyEnd,
                                       m_lookupFlag280))
                    return fail();
            }
        } else if (m_kind == Kind::PolarStretchAction) {
            for (int cp = 0; cp < 6; ++cp) {
                if (!readConnection(m_connectionCodes, m_connectionNames))
                    return fail();
            }
            if (!readBitLongWithinBody(buf, version, dynamicBodyEnd,
                                       m_polarStretchPointCount)
                || !isValidAssocCount(m_polarStretchPointCount)
                || !countFitsObjectBody(buf, version, dynamicBodyEnd,
                                        m_polarStretchPointCount, 128u))
                return fail();
            if (!DRW::reserve(m_polarStretchPoints,
                              m_polarStretchPointCount))
                return fail();
            for (std::int32_t i = 0; i < m_polarStretchPointCount; ++i) {
                DRW_Coord point;
                if (!read2RawDoubleWithinBody(buf, version, dynamicBodyEnd,
                                              point))
                    return fail();
                m_polarStretchPoints.push_back(point);
            }
            if (!readBitLongWithinBody(buf, version, dynamicBodyEnd,
                                       m_polarStretchHandleCount)
                || !isValidAssocCount(m_polarStretchHandleCount)
                || !handleEntriesFit(
                       static_cast<std::uint64_t>(m_dependencyCount)
                       + static_cast<std::uint64_t>(m_polarStretchHandleCount)))
                return fail();
            m_polarStretchHandles.clear();
            if (!DRW::reserve(m_polarStretchHandles,
                              m_polarStretchHandleCount)
                || !DRW::reserve(m_polarStretchHandleShorts,
                                 m_polarStretchHandleCount))
                return fail();
            for (std::int32_t i = 0; i < m_polarStretchHandleCount; ++i)
                m_polarStretchHandles.push_back(0);
            for (std::int32_t i = 0; i < m_polarStretchHandleCount; ++i) {
                std::int32_t handleShort = 0;
                if (!readBitShortWithinBody(buf, version, dynamicBodyEnd,
                                            handleShort))
                    return fail();
                m_polarStretchHandleShorts.push_back(
                    static_cast<std::int16_t>(handleShort));
            }
            if (!readBitLongWithinBody(buf, version, dynamicBodyEnd,
                                       m_polarStretchCodeCount)
                || !isValidAssocCount(m_polarStretchCodeCount)
                || !countFitsObjectBody(buf, version, dynamicBodyEnd,
                                        m_polarStretchCodeCount, 2u))
                return fail();
            if (!DRW::reserve(m_polarStretchCodes,
                              m_polarStretchCodeCount))
                return fail();
            for (std::int32_t i = 0; i < m_polarStretchCodeCount; ++i) {
                std::int32_t code = 0;
                if (!readBitLongWithinBody(buf, version, dynamicBodyEnd,
                                           code))
                    return fail();
                m_polarStretchCodes.push_back(code);
            }
        } else if (m_kind == Kind::ScaleAction) {
            if (!read3BitDoubleWithinBody(buf, version, dynamicBodyEnd,
                                          m_scaleOffset))              // 3BD offset
                return fail();
            for (int cp = 0; cp < 2; ++cp) {
                if (!readConnection(m_baseConnectionCodes,
                                    m_baseConnectionNames))
                    return fail();
            }
            if (!readBitWithinBody(buf, version, dynamicBodyEnd,
                                   m_scaleDependent)                 // B dependent
                || !read3BitDoubleWithinBody(buf, version, dynamicBodyEnd,
                                             m_scaleBasePoint))       // 3BD base point
                return fail();
            for (int cp = 0; cp < 3; ++cp) {
                if (!readConnection(m_scaleConnectionCodes,
                                    m_scaleConnectionNames))
                    return fail();
            }
        } else if (m_kind == Kind::StretchAction) {
            for (int cp = 0; cp < 2; ++cp) {
                if (!readConnection(m_connectionCodes, m_connectionNames))
                    return fail();
            }
            if (!readBitLongWithinBody(buf, version, dynamicBodyEnd,
                                       m_stretchPointCount)              // BL points
                || !isValidAssocCount(m_stretchPointCount)
                || !countFitsObjectBody(buf, version, dynamicBodyEnd,
                                        m_stretchPointCount, 128u))
                return fail();
            if (!DRW::reserve(m_stretchPoints, m_stretchPointCount))
                return fail();
            for (std::int32_t i = 0; i < m_stretchPointCount; ++i) {
                DRW_Coord point;
                if (!read2RawDoubleWithinBody(buf, version, dynamicBodyEnd,
                                              point))
                    return fail();
                m_stretchPoints.push_back(point);                 // 2RD point
            }

            if (!readBitLongWithinBody(buf, version, dynamicBodyEnd,
                                       m_handleReferenceCount)           // BL refs
                || !isValidAssocCount(m_handleReferenceCount)
                || !countFitsObjectBody(
                       buf, version, dynamicBodyEnd,
                       m_handleReferenceCount,
                       version <= DRW::AC1018 ? 10u : 2u))
                return fail();
            if (version > DRW::AC1018
                && !handleEntriesFit(
                       static_cast<std::uint64_t>(m_dependencyCount)
                       + static_cast<std::uint64_t>(m_handleReferenceCount)))
                return fail();
            if (!DRW::reserve(m_handleReferenceHandles,
                              m_handleReferenceCount)
                || !DRW::reserve(m_handleReferenceIndexCounts,
                                 m_handleReferenceCount)
                || !DRW::reserve(m_handleReferenceIndexes,
                                 m_handleReferenceCount))
                return fail();
            for (std::int32_t i = 0;
                 i < m_handleReferenceCount && buf->isGood(); ++i) {
                std::uint32_t ref = 0;
                if (version <= DRW::AC1018)
                    if (!readObjectHandleRefTransactional(buf, ref,
                                                          dynamicBodyEnd))
                        return fail();                            // inline legacy
                std::int32_t indexCount = 0;
                if (!readBitShortWithinBody(buf, version, dynamicBodyEnd,
                                            indexCount)
                    || !isValidAssocCount(indexCount)
                    || !countFitsObjectBody(buf, version, dynamicBodyEnd,
                                            indexCount, 2u))
                    return fail();
                std::vector<std::int32_t> indexes;
                if (!DRW::reserve(indexes, indexCount))
                    return fail();
                for (std::int32_t j = 0; j < indexCount; ++j) {
                    std::int32_t index = 0;
                    if (!readBitLongWithinBody(buf, version, dynamicBodyEnd,
                                               index))
                        return fail();
                    indexes.push_back(index);
                }
                m_handleReferenceHandles.push_back(ref);
                m_handleReferenceIndexCounts.push_back(indexCount);
                m_handleReferenceIndexes.push_back(std::move(indexes));
            }

            if (!readBitLongWithinBody(buf, version, dynamicBodyEnd,
                                       m_codeReferenceCount)             // BL codes
                || !isValidAssocCount(m_codeReferenceCount)
                || !countFitsObjectBody(buf, version, dynamicBodyEnd,
                                        m_codeReferenceCount, 4u))
                return fail();
            if (!DRW::reserve(m_codeReferenceCodes, m_codeReferenceCount)
                || !DRW::reserve(m_codeReferenceIndexCounts,
                                 m_codeReferenceCount)
                || !DRW::reserve(m_codeReferenceIndexes,
                                 m_codeReferenceCount))
                return fail();
            for (std::int32_t i = 0;
                 i < m_codeReferenceCount && buf->isGood(); ++i) {
                std::int32_t code = 0;
                std::int32_t indexCount = 0;
                if (!readBitLongWithinBody(buf, version, dynamicBodyEnd,
                                           code)
                    || !readBitShortWithinBody(buf, version, dynamicBodyEnd,
                                               indexCount)
                    || !isValidAssocCount(indexCount)
                    || !countFitsObjectBody(buf, version, dynamicBodyEnd,
                                            indexCount, 2u))
                    return fail();
                std::vector<std::int32_t> indexes;
                if (!DRW::reserve(indexes, indexCount))
                    return fail();
                for (std::int32_t j = 0; j < indexCount; ++j) {
                    std::int32_t index = 0;
                    if (!readBitLongWithinBody(buf, version, dynamicBodyEnd,
                                               index))
                        return fail();
                    indexes.push_back(index);
                }
                m_codeReferenceCodes.push_back(code);
                m_codeReferenceIndexCounts.push_back(indexCount);
                m_codeReferenceIndexes.push_back(std::move(indexes));
            }
            if (!readBitDoubleWithinBody(buf, version, dynamicBodyEnd,
                                         m_actionOffsetX)              // BD (140)
                || !readBitDoubleWithinBody(buf, version, dynamicBodyEnd,
                                            m_actionOffsetY))           // BD (141)
                return fail();
            m_angleOffset = 0.0;
            dwgBuffer angleProbe = buf->forkIndependent();
            double angleOffset = 0.0;
            if (readBitDoubleWithinBody(&angleProbe, version, dynamicBodyEnd,
                                        angleOffset)) {
                *buf = angleProbe;
                m_angleOffset = angleOffset;
            }
        } else {
            // AcDbBlockMoveAction: 2 connection points and three BD offsets.
            for (int cp = 0; cp < 2; ++cp) {
                if (!readConnection(m_connectionCodes, m_connectionNames))
                    return fail();
            }
            if (!readBitDoubleWithinBody(buf, version, dynamicBodyEnd,
                                         m_actionOffsetX)                // BD (140)
                || !readBitDoubleWithinBody(buf, version, dynamicBodyEnd,
                                            m_actionOffsetY))             // BD (141)
                return fail();
            m_angleOffset = 0.0;
            dwgBuffer angleProbe = buf->forkIndependent();
            double angleOffset = 0.0;
            if (readBitDoubleWithinBody(&angleProbe, version, dynamicBodyEnd,
                                        angleOffset)) {
                *buf = angleProbe;
                m_angleOffset = angleOffset;
            }
        }
        m_bodyFullyDecoded = buf->isGood() && sBuf->isGood() && bodyFits();
        if (!m_bodyFullyDecoded)
            return true;
        dwgBuffer actionHandleProbe = hBuff;
        std::vector<std::uint32_t> dependencyHandles;
        if (!DRW::reserve(dependencyHandles, m_dependencyCount))
            return fail();
        for (std::int32_t i = 0; i < m_dependencyCount; ++i) {
            std::uint32_t ref = 0;
            if (!readDynamicHandleTransactional(&actionHandleProbe, ref))
                return fail();
            dependencyHandles.push_back(ref);
        }
        std::vector<std::uint32_t> handleReferenceHandles =
            m_handleReferenceHandles;
        if (m_kind == Kind::StretchAction && version > DRW::AC1018) {
            for (std::size_t i = 0; i < handleReferenceHandles.size(); ++i) {
                if (!readDynamicHandleTransactional(
                        &actionHandleProbe, handleReferenceHandles[i]))
                    return fail();
            }
        }
        std::vector<std::uint32_t> polarStretchHandles = m_polarStretchHandles;
        if (m_kind == Kind::PolarStretchAction) {
            for (std::size_t i = 0; i < polarStretchHandles.size(); ++i) {
                if (!readDynamicHandleTransactional(
                        &actionHandleProbe, polarStretchHandles[i]))
                    return fail();
            }
        }
        hBuff = actionHandleProbe;
        m_dependencyHandles = std::move(dependencyHandles);
        m_handleReferenceHandles = std::move(handleReferenceHandles);
        m_polarStretchHandles = std::move(polarStretchHandles);
        return true;
    }

    // AcDbBlockParameter: show_properties B(280) + chain_actions B(281).
    // (Parameter / VisibilityParameter both extend AcDbBlockParameter.)
    if (!readBitWithinBody(buf, version, dynamicBodyEnd, m_showProperties)
        || !readBitWithinBody(buf, version, dynamicBodyEnd, m_chainActions))
        return fail();

    const auto readDynamicText = [buf, sBuf, version,
                                  &readDynamicTextWithinBounds](
                                     UTF8STRING& value) {
        return readDynamicTextWithinBounds(
            buf, version > DRW::AC1018 ? sBuf : buf, value);
    };

    auto readPropertyInfo = [buf, sBuf, version, dynamicBodyEnd,
                             dynamicStringEnd,
                             &readDynamicText](
                                std::int32_t& count,
                                std::vector<std::int32_t>& codes,
                                std::vector<UTF8STRING>& names) {
        if (!readBitLongWithinBody(buf, version, dynamicBodyEnd, count))
            return false;
        if (!isValidAssocCount(count))
            return false;
        const std::uint32_t minimumBodyBits = sBuf == buf ? 4u : 2u;
        if (!countFitsObjectBody(buf, version, dynamicBodyEnd, count,
                                 minimumBodyBits)
            || (sBuf != buf
                && !countFitsObjectBody(sBuf, version, dynamicStringEnd,
                                         count, 2u)))
            return false;
        codes.clear();
        names.clear();
        if (!DRW::reserve(codes, count)
            || !DRW::reserve(names, count))
            return false;
        for (std::int32_t i = 0; i < count && buf->isGood(); ++i) {
            std::int32_t code = 0;
            UTF8STRING name;
            if (!readBitLongWithinBody(buf, version, dynamicBodyEnd, code)
                || !readDynamicText(name))
                return false;
            codes.push_back(code);
            names.push_back(std::move(name));
        }
        return buf->isGood() && sBuf->isGood();
    };

    auto readTwoPointBody = [buf, sBuf, version, dynamicBodyEnd,
                             dynamicStringEnd,
                             &readDynamicText, this]() {
        if (!read3BitDoubleWithinBody(buf, version, dynamicBodyEnd,
                                      m_firstPoint)
            || !read3BitDoubleWithinBody(buf, version, dynamicBodyEnd,
                                         m_secondPoint))
            return false;
        for (std::size_t group = 0; group < m_twoPointPropertyCodes.size();
             ++group) {
            std::int32_t count = 0;
            if (!readBitShortWithinBody(buf, version, dynamicBodyEnd, count)
                || !isValidAssocCount(count))
                return false;
            const std::uint32_t minimumBodyBits = sBuf == buf ? 4u : 2u;
            if (!countFitsObjectBody(buf, version, dynamicBodyEnd, count,
                                     minimumBodyBits)
                || (sBuf != buf
                    && !countFitsObjectBody(sBuf, version, dynamicStringEnd,
                                            count,
                                            2u)))
                return false;
            auto& codes = m_twoPointPropertyCodes[group];
            auto& names = m_twoPointPropertyNames[group];
            codes.clear();
            names.clear();
            if (!DRW::reserve(codes, count)
                || !DRW::reserve(names, count))
                return false;
            for (std::int32_t i = 0; i < count && buf->isGood(); ++i) {
                std::int32_t code = 0;
                UTF8STRING name;
                if (!readBitLongWithinBody(buf, version, dynamicBodyEnd, code)
                    || !readDynamicText(name))
                    return false;
                codes.push_back(code);
                names.push_back(std::move(name));
            }
        }
        for (auto& state : m_propertyStates) {
            if (!readBitLongWithinBody(buf, version, dynamicBodyEnd, state))
                return false;
        }
        std::int32_t baseLocation = 0;
        if (!readBitShortWithinBody(buf, version, dynamicBodyEnd,
                                    baseLocation))
            return false;
        m_parameterBaseLocation = static_cast<std::int16_t>(baseLocation);
        return true;
    };

    auto readDynamicValueSet = [buf, version, dynamicBodyEnd](
                                   std::int32_t& flags, double& minimum,
                                   double& maximum, double& increment,
                                   std::uint16_t& declaredCount,
                                   std::vector<double>& values) {
        std::int32_t count = 0;
        if (!readBitLongWithinBody(buf, version, dynamicBodyEnd, flags)
            || !readBitDoubleWithinBody(buf, version, dynamicBodyEnd,
                                        minimum)
            || !readBitDoubleWithinBody(buf, version, dynamicBodyEnd,
                                        maximum)
            || !readBitDoubleWithinBody(buf, version, dynamicBodyEnd,
                                        increment)
            || !readBitShortWithinBody(buf, version, dynamicBodyEnd, count)
            || !isValidAssocCount(count, kMaxAssocValueParams)
            || !countFitsObjectBody(buf, version, dynamicBodyEnd, count, 2u))
            return false;

        std::vector<double> parsedValues;
        if (!DRW::reserve(parsedValues, count))
            return false;
        for (std::int32_t i = 0; i < count; ++i) {
            double value = 0.0;
            if (!readBitDoubleWithinBody(buf, version, dynamicBodyEnd,
                                         value))
                return false;
            parsedValues.push_back(value);
        }
        declaredCount = static_cast<std::uint16_t>(count);
        values = std::move(parsedValues);
        return true;
    };

    if (m_kind == Kind::Parameter)
        return true;

    if (m_kind == Kind::BasePointParameter || m_kind == Kind::LookupParameter) {
        // The base-point/lookup variant uses the compact one-point prefix:
        // location, value170, value171, and value93.  It does not contain the
        // two property-info records used by BLOCKPOINTPARAMETER and visibility.
        std::int32_t value170 = 0;
        std::int32_t value171 = 0;
        if (!read3BitDoubleWithinBody(buf, version, dynamicBodyEnd,
                                      m_defPoint)
            || !readBitShortWithinBody(buf, version, dynamicBodyEnd, value170)
            || !readBitShortWithinBody(buf, version, dynamicBodyEnd, value171)
            || !readBitLongWithinBody(buf, version, dynamicBodyEnd,
                                      m_parameterValue93))
            return fail();
        m_parameterValue170 = static_cast<std::int16_t>(value170);
        m_parameterValue171 = static_cast<std::int16_t>(value171);

        if (m_kind == Kind::BasePointParameter) {
            if (!read3BitDoubleWithinBody(buf, version, dynamicBodyEnd,
                                          m_point)
                || !read3BitDoubleWithinBody(buf, version, dynamicBodyEnd,
                                             m_basePoint))
                return fail();
            m_bodyFullyDecoded = buf->isGood() && sBuf->isGood() && bodyFits();
            return true;
        }

        if (!readBitLongWithinBody(buf, version, dynamicBodyEnd, m_lookupIndex)
            || !readDynamicText(m_lookupName)
            || !readDynamicText(m_lookupDescription)
            || !readDynamicText(m_lookupUnknownText))
            return fail();
        m_bodyFullyDecoded = buf->isGood() && sBuf->isGood() && bodyFits();
        return true;
    }

    if (m_kind == Kind::PointParameter || m_kind == Kind::VisibilityParameter) {
        // AcDbBlock1PtParameter: def_pt 3BD + prop1/prop2 PropInfo +
        // num_propinfos.  The property-info count is metadata, while each
        // connection count is bounded because it controls a read loop.
        if (!read3BitDoubleWithinBody(buf, version, dynamicBodyEnd,
                                      m_defPoint))
            return fail();
        if (!readPropertyInfo(m_propertyInfo1Count, m_propertyInfo1Codes,
                              m_propertyInfo1Names)
            || !readPropertyInfo(m_propertyInfo2Count, m_propertyInfo2Codes,
                                 m_propertyInfo2Names))
            return fail();
        if (!readBitLongWithinBody(buf, version, dynamicBodyEnd,
                                   m_propertyInfoCount)
            || !isValidAssocCount(m_propertyInfoCount))
            return fail();

        if (m_kind == Kind::PointParameter) {
            if (!readDynamicText(m_positionName)
                || !readDynamicText(m_positionDescription))
                return fail();
            if (!read3BitDoubleWithinBody(buf, version, dynamicBodyEnd,
                                          m_labelPoint))
                return fail();
            m_bodyFullyDecoded = buf->isGood() && sBuf->isGood() && bodyFits();
            return true;
        }

        // AcDbBlockVisibilityParameter body.
        if (!readBitWithinBody(buf, version, dynamicBodyEnd,
                               m_isInitialized) // B is_initialized (281)
            || !readDynamicText(m_visibilityName) // T blockvisi_name (301)
            || !readDynamicText(m_visibilityDescription)) // T blockvisi_desc (302)
            return fail();
        if (!readBitWithinBody(buf, version, dynamicBodyEnd, m_unknownBool)
            || !readBitLongWithinBody(buf, version, dynamicBodyEnd,
                                      m_blockCount)) // BL num_blocks (93)
            return fail();
        if (!handleCountFits(m_blockCount))
            return fail();
        if (!readBitLongWithinBody(buf, version, dynamicBodyEnd,
                                   m_stateCount) // BL num_states (92)
            || !isValidAssocCount(m_stateCount)
            || !countFitsObjectBody(buf, version, dynamicBodyEnd,
                                    m_stateCount, 4u)
                || (sBuf != buf
                    && !countFitsObjectBody(sBuf, version, dynamicStringEnd,
                                             m_stateCount, 2u)))
            return fail();
        m_stateNames.clear();
        if (!DRW::reserve(m_stateNames, m_stateCount))
            return fail();
        std::vector<std::int32_t> stateBlockCounts;
        std::vector<std::int32_t> stateParameterCounts;
        if (!DRW::reserve(stateBlockCounts, m_stateCount)
            || !DRW::reserve(stateParameterCounts, m_stateCount))
            return fail();
        for (std::int32_t s = 0; s < m_stateCount && buf->isGood(); ++s) {
            UTF8STRING stateName;
            if (!readDynamicText(stateName))
                return fail();
            m_stateNames.push_back(std::move(stateName)); // T name (303)
            std::int32_t stateBlocks = 0;
            if (!readBitLongWithinBody(buf, version, dynamicBodyEnd,
                                       stateBlocks)) // BL num_blocks (94)
                return fail();
            std::int32_t stateParams = 0;
            if (!readBitLongWithinBody(buf, version, dynamicBodyEnd,
                                       stateParams)) // BL num_params (95)
                return fail();
            if (!isValidAssocCount(stateBlocks)
                || !isValidAssocCount(stateParams))
                return fail();
            stateBlockCounts.push_back(stateBlocks);
            stateParameterCounts.push_back(stateParams);
        }
        m_bodyFullyDecoded = buf->isGood() && sBuf->isGood() && bodyFits();
        if (!m_bodyFullyDecoded)
            return fail();

        auto readDeferredHandles = [&hBuff, handleEndBit,
                                    &readDynamicHandle](
                                       std::int32_t count,
                                       std::vector<std::uint32_t>& out) {
            std::uint64_t currentBit = 0;
            if (!isValidAssocCount(count)
                || !objectCurrentBit(hBuff, currentBit)
                || currentBit > handleEndBit
                || static_cast<std::uint64_t>(count)
                       > (handleEndBit - currentBit) / 8u)
                return false;
            out.clear();
            if (!DRW::reserve(out, count))
                return false;
            for (std::int32_t i = 0; i < count; ++i) {
                const std::uint32_t ref = readDynamicHandle(&hBuff);
                if (!hBuff.isGood())
                    return false;
                out.push_back(ref);
            }
            return true;
        };

        std::vector<std::uint32_t> blockHandles;
        if (!readDeferredHandles(m_blockCount, blockHandles)) {
            return fail();
        }
        std::vector<std::vector<std::uint32_t>> stateBlockHandles;
        std::vector<std::vector<std::uint32_t>> stateParameterHandles;
        if (!DRW::resize(stateBlockHandles,
                         static_cast<int>(stateBlockCounts.size()))
            || !DRW::resize(stateParameterHandles,
                            static_cast<int>(stateParameterCounts.size())))
            return fail();
        for (std::size_t i = 0; i < stateBlockCounts.size(); ++i) {
            if (!readDeferredHandles(stateBlockCounts[i], stateBlockHandles[i])
                || !readDeferredHandles(stateParameterCounts[i],
                                         stateParameterHandles[i])) {
                return fail();
            }
        }
        m_blockHandles = std::move(blockHandles);
        m_stateBlockHandles = std::move(stateBlockHandles);
        m_stateParameterHandles = std::move(stateParameterHandles);
        return true;
    }

    if (m_kind == Kind::FlipParameter || m_kind == Kind::RotationParameter
        || m_kind == Kind::LinearParameter || m_kind == Kind::PolarParameter
        || m_kind == Kind::AlignmentParameter || m_kind == Kind::XYParameter
        || m_kind == Kind::AlignedConstraintParameter
        || m_kind == Kind::HorizontalConstraintParameter
        || m_kind == Kind::VerticalConstraintParameter
        || m_kind == Kind::AngularConstraintParameter
        || m_kind == Kind::DiametricConstraintParameter
        || m_kind == Kind::RadialConstraintParameter) {
        if (!readTwoPointBody())
            return fail();

        if (m_kind == Kind::FlipParameter) {
            if (!readDynamicText(m_flipCaption)
                || !readDynamicText(m_flipDescription)
                || !readDynamicText(m_flipBaseStateName)
                || !readDynamicText(m_flipFlippedStateName)
                || !read3BitDoubleWithinBody(buf, version, dynamicBodyEnd,
                                             m_flipCaptionLocation)
                || !readDynamicText(m_flipTooltip)
                || !readBitLongWithinBody(buf, version, dynamicBodyEnd,
                                          m_flipValue96))
                return fail();
        } else if (m_kind == Kind::RotationParameter) {
            if (!read3BitDoubleWithinBody(buf, version, dynamicBodyEnd,
                                          m_rotationBaseAnglePoint)
                || !readDynamicText(m_rotationAngleName)
                || !readDynamicText(m_rotationAngleDescription)
                || !readBitDoubleWithinBody(buf, version, dynamicBodyEnd,
                                            m_rotationAngle)
                || !readDynamicValueSet(
                    m_rotationValueSetFlags, m_rotationMinimum,
                    m_rotationMaximum, m_rotationIncrement,
                    m_rotationDeclaredValueCount, m_rotationValues))
                return fail();
        } else if (m_kind == Kind::LinearParameter) {
            if (!readDynamicText(m_linearDistanceName)
                || !readDynamicText(m_linearDistanceDescription)
                || !readBitDoubleWithinBody(buf, version, dynamicBodyEnd,
                                            m_linearDistance)
                || !readDynamicValueSet(
                    m_linearValue96, m_linearValue141, m_linearValue142,
                    m_linearValue143, m_linearDeclaredValueCount,
                    m_linearValues))
                return fail();
        } else if (m_kind == Kind::PolarParameter) {
            if (!readDynamicText(m_polarAngleName)
                || !readDynamicText(m_polarAngleDescription)
                || !readDynamicText(m_polarDistanceName)
                || !readDynamicText(m_polarDistanceDescription)
                || !readBitDoubleWithinBody(buf, version, dynamicBodyEnd,
                                            m_polarOffset)
                || !readDynamicValueSet(
                    m_polarAngleValueSetFlags, m_polarAngleMinimum,
                    m_polarAngleMaximum, m_polarAngleIncrement,
                    m_polarAngleDeclaredValueCount, m_polarAngleValues)
                || !readDynamicValueSet(
                    m_polarDistanceValueSetFlags, m_polarDistanceMinimum,
                    m_polarDistanceMaximum, m_polarDistanceIncrement,
                    m_polarDistanceDeclaredValueCount,
                    m_polarDistanceValues))
                return fail();
        } else if (m_kind == Kind::XYParameter) {
            if (!readDynamicText(m_xyXLabel)
                || !readDynamicText(m_xyXDescription)
                || !readDynamicText(m_xyYLabel)
                || !readDynamicText(m_xyYDescription)
                || !readBitDoubleWithinBody(buf, version, dynamicBodyEnd,
                                            m_xyXValue)
                || !readBitDoubleWithinBody(buf, version, dynamicBodyEnd,
                                            m_xyYValue)
                || !readDynamicValueSet(
                    m_xyXValueSetFlags, m_xyXMinimum, m_xyXMaximum,
                    m_xyXIncrement, m_xyXDeclaredValueCount, m_xyXValues)
                || !readDynamicValueSet(
                    m_xyYValueSetFlags, m_xyYMinimum, m_xyYMaximum,
                    m_xyYIncrement, m_xyYDeclaredValueCount, m_xyYValues))
                return fail();
        } else if (m_kind == Kind::AngularConstraintParameter) {
            if (!read3BitDoubleWithinBody(buf, version, dynamicBodyEnd,
                                          m_angularCenterPoint)
                || !read3BitDoubleWithinBody(buf, version, dynamicBodyEnd,
                                             m_angularEndPoint)
                || !readDynamicText(m_constraintExpressionName)
                || !readDynamicText(m_constraintExpressionDescription)
                || !readBitDoubleWithinBody(buf, version, dynamicBodyEnd,
                                            m_constraintValue)
                || !readBitWithinBody(
                    buf, version, dynamicBodyEnd,
                    m_angularOrientationOnBothGrips)
                || !readDynamicValueSet(
                    m_constraintValueSetFlags, m_constraintMinimum,
                    m_constraintMaximum, m_constraintIncrement,
                    m_constraintDeclaredValueCount, m_constraintValues))
                return fail();
            if (version <= DRW::AC1018 || objSize == 0) {
                if (!readObjectHandleRefTransactional(
                        buf, m_constraintDependencyHandle, dynamicBodyEnd))
                    return fail();
            } else if (!readDynamicHandleTransactional(
                           &hBuff, m_constraintDependencyHandle)) {
                return fail();
            }
            m_bodyFullyDecoded = buf->isGood() && sBuf->isGood()
                && hBuff.isGood() && bodyFits();
            return true;
        } else if (m_kind == Kind::AlignedConstraintParameter
                   || m_kind == Kind::HorizontalConstraintParameter
                || m_kind == Kind::VerticalConstraintParameter
                   || m_kind == Kind::DiametricConstraintParameter
                   || m_kind == Kind::RadialConstraintParameter) {
            if (!readDynamicText(m_constraintExpressionName)
                || !readDynamicText(m_constraintExpressionDescription)
                || !readBitDoubleWithinBody(buf, version, dynamicBodyEnd,
                                            m_constraintValue)
                || !readDynamicValueSet(
                    m_constraintValueSetFlags, m_constraintMinimum,
                    m_constraintMaximum, m_constraintIncrement,
                    m_constraintDeclaredValueCount, m_constraintValues))
                return fail();
            // The spec places dependency after the constraint suffix.  In
            // legacy files it is inline here; R2007+ stores it in hBuff.
            if (version <= DRW::AC1018 || objSize == 0) {
                if (!readObjectHandleRefTransactional(
                        buf, m_constraintDependencyHandle, dynamicBodyEnd))
                    return fail();
            } else if (!readDynamicHandleTransactional(
                           &hBuff, m_constraintDependencyHandle)) {
                return fail();
            }
            m_bodyFullyDecoded = buf->isGood() && sBuf->isGood()
                && hBuff.isGood() && bodyFits();
            return true;
        } else {
            if (!readBitWithinBody(buf, version, dynamicBodyEnd,
                                   m_alignPerpendicular))
                return fail();
        }
        m_bodyFullyDecoded = buf->isGood() && sBuf->isGood() && bodyFits();
        return true;
    }

    return true;
    } catch (...) {
        return fail();
    }
}
