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
using drw_detail::countFitsObjectBody;
using drw_detail::currentObjectDwgBit;
using drw_detail::dictionaryBitRangeAvailable;
using drw_detail::isValidAssocCount;
using drw_detail::kMaxAssocItems;
using drw_detail::kMaxAssocValueParams;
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

namespace {
// R2007+ detaches text from the body. Keep both limits paired with their
// cursors, including when decoding a prefix speculatively.
struct DynamicFields {
    DRW::Version version;
    dwgBuffer *body, *strings;
    std::uint32_t bodyEnd, stringEnd;

    bool fits() const {
        return objectBodyFitsSize(currentObjectDwgBit(body), bodyEnd)
            && objectBodyFitsSize(currentObjectDwgBit(strings), stringEnd);
    }
    bool valid() const {
        return body->isGood() && strings->isGood() && fits();
    }
    bool rowsFit(std::int32_t count, std::uint32_t bits) const {
        return isValidAssocCount(count)
            && countFitsObjectBody(body, version, bodyEnd, count, bits);
    }
    bool namedRowsFit(std::int32_t count, std::uint32_t bits) const {
        return rowsFit(count, bits) && (body == strings
            || countFitsObjectBody(strings, version, stringEnd, count, 2u));
    }
    bool text(UTF8STRING& value) const {
        return readVariableTextWithinBounds(body, strings, version, bodyEnd, stringEnd, value);
    }
    bool integer(std::int32_t& value) const {
        return readBitLongWithinBody(body, version, bodyEnd, value);
    }
    bool small(std::int32_t& value) const {
        return readBitShortWithinBody(body, version, bodyEnd, value);
    }
    bool small(std::int16_t& value) const {
        std::int32_t decoded = 0;
        if (!small(decoded))
            return false;
        value = static_cast<std::int16_t>(decoded);
        return true;
    }
    bool bit(bool& value) const {
        return readBitWithinBody(body, version, bodyEnd, value);
    }
    bool number(double& value) const {
        return readBitDoubleWithinBody(body, version, bodyEnd, value);
    }
    bool point(DRW_Coord& value) const {
        return read3BitDoubleWithinBody(body, version, bodyEnd, value);
    }
    bool indexes(std::int32_t count, std::vector<std::int32_t>& values) const {
        if (!rowsFit(count, 2u) || !DRW::reserve(values, count))
            return false;
        for (std::int32_t i = 0; i < count; ++i) {
            std::int32_t value = 0;
            if (!integer(value))
                return false;
            values.push_back(value);
        }
        return true;
    }
};

struct DynamicPrefix {
    const DynamicFields& live;
    dwgBuffer body, strings;
    DynamicFields fields;

    explicit DynamicPrefix(const DynamicFields& source)
        : live(source), body(*live.body), strings(*live.strings),
          fields{live.version, &body, live.body == live.strings ? &body : &strings,
                 live.bodyEnd, live.stringEnd} {}
    DynamicPrefix(const DynamicPrefix&) = delete;
    DynamicPrefix& operator=(const DynamicPrefix&) = delete;

    void commit() const {
        *live.body = body;
        if (live.body != live.strings)
            *live.strings = strings;
    }
};

struct DynamicBlockReader {
    using Kind = DRW_DynamicBlockObject::Kind;
    using Codes = std::vector<std::int32_t>;
    using Names = std::vector<UTF8STRING>;
    using Handles = std::vector<std::uint32_t>;

    DRW_DynamicBlockObject& d;
    DynamicFields in;
    dwgBuffer& handles;
    std::uint64_t handleEnd;
    std::uint32_t objectSize;

    bool handlesFit(std::uint64_t count) const {
        std::uint64_t current = 0;
        return objectCurrentBit(handles, current) && current <= handleEnd
            && count <= (handleEnd - current) / 8u;
    }
    bool handleCountFits(std::int32_t count) const {
        return isValidAssocCount(count) && handlesFit(static_cast<std::uint64_t>(count));
    }

    // Non-EvalExpr singleton with a BS flag and exactly one code-5 block reference.
    bool purgePreventer() {
        dwgBuffer body = *in.body;
        dwgBuffer refs = handles;
        std::int32_t flag = 0;
        dwgHandle block;
        if (!readBitShortWithinBody(&body, in.version, in.bodyEnd, flag)
            || flag < 0 || flag > std::numeric_limits<std::uint16_t>::max()
            || !readBoundedObjectHandle(refs, 0, false, block, handleEnd)
            || block.code != 5 || !body.isGood() || !refs.isGood())
            return false;
        *in.body = body;
        d.m_purgeFlag = static_cast<std::uint16_t>(flag);
        d.m_purgeBlockHandle = block.ref;
        d.m_bodyFullyDecoded = true;
        return true;
    }

    bool dependencyBody() {
        DynamicPrefix probe(in);
        const auto& p = probe.fields;
        std::int32_t adb = 0, dimension = 0, version = 0;
        UTF8STRING name;
        if (!p.small(adb) || !p.small(dimension) || !p.text(name)
            || !p.small(version) || !p.valid())
            return false;
        probe.commit();
        d.m_adbVersion = adb;
        d.m_dimensionBaseVersion = dimension;
        d.m_dependencyName = std::move(name);
        d.m_classVersion = version;
        d.m_bodyFullyDecoded = true;
        return true;
    }

    bool evalExpr() {
        DynamicPrefix probe(in);
        dwgBuffer refs = handles;
        const auto& p = probe.fields;
        std::int32_t parent = 0, major = 0, minor = 0, selector = 0, node = 0;
        std::uint32_t ref = 0;
        double number = 0;
        UTF8STRING text;
        if (!p.integer(parent) || !p.integer(major) || !p.integer(minor)
            || !readSBitShortWithinBody(p.body, p.version, p.bodyEnd, selector))
            return false;
        // Only selectors 40 and 91 currently publish a typed value.
        std::int32_t integer = 0;
        DRW_Coord point;
        switch (selector) {
        case 40:
            if (!p.number(number))
                return false;
            break;
        case 10:
        case 11:
            if (!read2RawDoubleWithinBody(p.body, p.version, p.bodyEnd, point))
                return false;
            break;
        case 1:
            if (!p.text(text))
                return false;
            break;
        case 90:
            if (!p.integer(integer))
                return false;
            break;
        case 91:
            if (!readObjectHandleRefTransactional(&refs, ref, handleEnd))
                return false;
            break;
        case 70:
            if (!p.small(integer))
                return false;
            break;
        default:
            break;
        }
        if (!p.integer(node) || !probe.body.isGood() || !probe.strings.isGood()
            || !refs.isGood())
            return false;
        probe.commit();
        handles = refs;
        d.m_parentId = static_cast<std::uint32_t>(parent);
        d.m_major = static_cast<std::uint32_t>(major);
        d.m_minor = static_cast<std::uint32_t>(minor);
        d.m_valueCode = static_cast<std::int16_t>(selector);
        d.m_valueDouble = number;
        d.m_hasValueDouble = selector == 40;
        d.m_valueHandle = ref;
        d.m_nodeId = static_cast<std::uint32_t>(node);
        d.m_evalExprParsed = true;
        return true;
    }

    // Only the observed AC1024 proxy has no derived payload. A span mismatch
    // retains the prefix without qualifying the object for output.
    void proxyNode() {
        if (in.version != DRW::AC1024 || d.m_recordName != "ACDB_DYNAMICBLOCKPROXYNODE")
            return;
        d.m_bodyFullyDecoded = consumeZeroPaddingWithinBounds(in.body, in.bodyEnd, 7u)
            && consumeZeroPaddingWithinBounds(in.strings, in.stringEnd, 7u)
            && consumeObjectHandleAlignmentPaddingWithinBounds(&handles, handleEnd);
        if (!d.m_bodyFullyDecoded && DRW_DBGGL == DRW_dbg::Level::Debug) {
            DRW_DBG("WARNING: DynamicBlock EvalExprOnly body span remains open: ");
            DRW_DBG(d.m_recordName.c_str());
            DRW_DBG(" data=");
            DRW_DBG(currentObjectDwgBit(in.body));
            DRW_DBG("/");
            DRW_DBG(in.bodyEnd);
            DRW_DBG(" strings=");
            DRW_DBG(currentObjectDwgBit(in.strings));
            DRW_DBG("/");
            DRW_DBG(in.stringEnd);
            DRW_DBG(" handles=");
            DRW_DBG(currentObjectDwgBit(&handles));
            DRW_DBG("/");
            DRW_DBG(handleEnd);
            DRW_DBG("\n");
        }
    }

    bool gripLocation() {
        DynamicPrefix probe(in);
        std::int32_t type = 0;
        UTF8STRING expression;
        if (!probe.fields.integer(type) || !probe.fields.text(expression))
            return false;
        probe.commit();
        d.m_gripType = type;
        d.m_gripExpr = std::move(expression);
        d.m_bodyFullyDecoded = currentObjectDwgBit(in.body) == in.bodyEnd
            && currentObjectDwgBit(in.strings) == in.stringEnd;
        return true;
    }

    bool element() {
        DynamicPrefix probe(in);
        const auto& p = probe.fields;
        UTF8STRING name;
        std::int32_t major = 0, minor = 0, eed = 0;
        if (!p.text(name) || !p.integer(major) || !p.integer(minor) || !p.integer(eed)
            || !probe.body.isGood() || !probe.strings.isGood() || !in.fits())
            return false;
        probe.commit();
        d.m_elementName = std::move(name);
        d.m_elementMajor = static_cast<std::uint32_t>(major);
        d.m_elementMinor = static_cast<std::uint32_t>(minor);
        d.m_eed1071 = eed;
        d.m_elementParsed = true;
        return true;
    }

    bool grip() {
        dwgBuffer body = *in.body;
        auto p = in;
        p.body = &body;
        const bool flip = d.m_recordName == "BLOCKFLIPGRIP";
        const bool oriented = flip || d.m_recordName == "BLOCKLINEARGRIP"
            || d.m_recordName == "BLOCKALIGNMENTGRIP";
        if (!p.integer(d.m_gripValue91) || !p.integer(d.m_gripValue92)
            || !p.point(d.m_gripLocation) || !p.bit(d.m_gripValue280)
            || !p.integer(d.m_gripValue93) || (flip && !p.integer(d.m_gripCombinedState))
            || (oriented && !p.point(d.m_gripOrientation)))
            return false;
        *in.body = body;
        d.m_gripHasOrientation = oriented;
        d.m_bodyFullyDecoded = in.valid() && handles.isGood();
        return true;
    }

    bool lookupText(UTF8STRING& text) const {
        const bool parsed = in.text(text);
        if (!parsed && DRW_DBGGL == DRW_dbg::Level::Debug) {
            DRW_DBG("WARNING: DynamicBlock lookup-action text read ");
            DRW_DBG("failed: dataBit=");
            DRW_DBG(currentObjectDwgBit(in.body));
            DRW_DBG(" stringBit=");
            DRW_DBG(currentObjectDwgBit(in.strings));
            DRW_DBG(" dataEndBit=");
            DRW_DBG(in.bodyEnd);
            DRW_DBG(" stringEndBit=");
            DRW_DBG(in.stringEnd);
            DRW_DBG(" bodyGood=");
            DRW_DBG(in.body->isGood());
            DRW_DBG(" stringGood=");
            DRW_DBG(in.strings->isGood());
            DRW_DBG("\n");
        }
        return parsed;
    }

    bool connections(std::int32_t count, Codes& codes, Names& names) const {
        for (std::int32_t i = 0; i < count; ++i) {
            std::int32_t code = 0;
            UTF8STRING name;
            if (!in.integer(code)
                || !(d.m_kind == Kind::LookupAction ? lookupText(name) : in.text(name)))
                return false;
            codes.push_back(code);
            names.push_back(std::move(name));
        }
        return true;
    }

    bool skipLookupText(dwgBuffer& strings) const {
        std::int32_t units = 0;
        std::uint64_t bits = 0;
        return currentObjectDwgBit(&strings) < in.stringEnd
            && readBitShortWithinBody(&strings, in.version, in.stringEnd, units)
            && units >= 0 && dwgSafety::multiply(static_cast<std::uint64_t>(units), 16u, bits)
            && dictionaryBitRangeAvailable(&strings, in.version, in.stringEnd, bits)
            && bits <= static_cast<std::uint64_t>(std::numeric_limits<std::int32_t>::max())
            && strings.moveBitPos(static_cast<std::int32_t>(bits)) && strings.isGood()
            && objectBodyFitsSize(currentObjectDwgBit(&strings), in.stringEnd);
    }

    // On a rejected grid, diagnose the column layout with isolated cursors.
    // A successful diagnostic never changes which records are admitted.
    void traceLookupGrid(std::uint64_t entries, std::int32_t records) const {
        dwgBuffer body = in.body->forkIndependent();
        dwgBuffer strings = in.strings->forkIndependent();
        const DynamicFields probe{in.version, &body, &strings, in.bodyEnd, in.stringEnd};
        const bool eligible = in.version > DRW::AC1018 && entries <= 512u
            && d.m_lookupColumnCount <= 64;
        const char *stage = "probe-skipped";
        std::uint64_t index = 0;
        bool complete = false;
        if (eligible) {
            stage = "row-values";
            bool good = true;
            for (std::uint64_t row = 0; row < entries && good; ++row) {
                index = row;
                good = skipLookupText(strings);
            }
            if (good) {
                stage = "column-records";
                for (std::int32_t col = 0; col < d.m_lookupColumnCount && good; ++col) {
                    index = static_cast<std::uint64_t>(col);
                    std::int32_t ignored = 0;
                    bool flag = false;
                    good = probe.integer(ignored) && probe.integer(ignored)
                        && probe.integer(ignored) && probe.bit(flag) && skipLookupText(strings)
                        && probe.bit(flag) && skipLookupText(strings);
                }
            }
            if (good) {
                stage = "final-flag";
                bool flag = false;
                good = probe.bit(flag);
            }
            complete = good && body.isGood() && strings.isGood()
                && currentObjectDwgBit(&body) <= in.bodyEnd
                && currentObjectDwgBit(&strings) <= in.stringEnd
                && in.bodyEnd <= objectSize && in.stringEnd <= objectSize
                && currentObjectDwgBit(&body) < objectSize;
        }
        DRW_DBG("WARNING: DynamicBlock lookup-action ");
        DRW_DBG("grid preflight rejected: rows=");
        DRW_DBG(d.m_lookupRowCount);
        DRW_DBG(" columns=");
        DRW_DBG(d.m_lookupColumnCount);
        DRW_DBG(" entries=");
        DRW_DBG(entries);
        DRW_DBG(" inlineRecords=");
        DRW_DBG(records);
        DRW_DBG(" minimumBitsPerRecord=8 dataBit=");
        DRW_DBG(currentObjectDwgBit(in.body));
        DRW_DBG(" dataEndBit=");
        DRW_DBG(in.bodyEnd);
        DRW_DBG(" candidate=");
        DRW_DBG(eligible ? "attempted" : "skipped");
        DRW_DBG(" candidateStage=");
        DRW_DBG(stage);
        DRW_DBG(" candidateIndex=");
        DRW_DBG(index);
        DRW_DBG(" candidateComplete=");
        DRW_DBG(complete);
        DRW_DBG(" candidateDataBit=");
        DRW_DBG(currentObjectDwgBit(&body));
        DRW_DBG(" candidateStringBit=");
        DRW_DBG(currentObjectDwgBit(&strings));
        DRW_DBG(" stringEndBit=");
        DRW_DBG(in.stringEnd);
        DRW_DBG(" handleStartBit=");
        DRW_DBG(objectSize);
        DRW_DBG(" handleEndBit=");
        DRW_DBG(handleEnd);
        DRW_DBG("\n");
    }

    bool lookupExpression() {
        UTF8STRING expression;
        if (!lookupText(expression))
            return false;
        d.m_lookupExpressions.push_back(std::move(expression));
        return true;
    }

    bool lookupRecord(bool byColumn) {
        if (!byColumn && !lookupExpression())
            return false;
        Codes codes;
        Names names;
        codes.reserve(3u);
        names.reserve(byColumn ? 2u : 3u);
        bool flag282 = false, flag281 = false;
        if (byColumn) {
            for (int i = 0; i < 3; ++i) {
                std::int32_t code = 0;
                if (!in.integer(code))
                    return false;
                codes.push_back(code);
            }
            UTF8STRING unmatched, connection;
            if (!in.bit(flag282) || !lookupText(unmatched)
                || !in.bit(flag281) || !lookupText(connection))
                return false;
            names.push_back(std::move(unmatched));
            names.push_back(std::move(connection));
        } else if (!connections(3, codes, names)) {
            return false;
        }
        d.m_lookupConnectionCodes.push_back(std::move(codes));
        d.m_lookupConnectionNames.push_back(std::move(names));
        if (!byColumn && (!in.bit(flag282) || !in.bit(flag281)))
            return false;
        d.m_lookupEntryFlags282.push_back(flag282);
        d.m_lookupEntryFlags281.push_back(flag281);
        return true;
    }

    bool lookupAction() {
        if (!in.integer(d.m_lookupRowCount) || !in.integer(d.m_lookupColumnCount)
            || !isValidAssocCount(d.m_lookupRowCount) || !isValidAssocCount(d.m_lookupColumnCount))
            return false;
        const auto entries = static_cast<std::uint64_t>(d.m_lookupRowCount)
            * static_cast<std::uint64_t>(d.m_lookupColumnCount);
        if (entries > static_cast<std::uint64_t>(kMaxAssocItems))
            return false;
        // Only the pinned AC1024 sample confirms ACadSharp's separate
        // row-major expression grid followed by per-column metadata.
        const bool byColumn = in.version == DRW::AC1024;
        const auto records = byColumn ? d.m_lookupColumnCount : static_cast<std::int32_t>(entries);
        if (!countFitsObjectBody(in.body, in.version, in.bodyEnd, records, 8u)) {
            if (DRW_DBGGL == DRW_dbg::Level::Debug)
                traceLookupGrid(entries, records);
            return false;
        }
        if (!DRW::reserve(d.m_lookupExpressions, static_cast<int>(entries)))
            return false;
        if (byColumn) {
            for (std::uint64_t i = 0; i < entries; ++i) {
                if (!lookupExpression())
                    return false;
            }
        }
        if (!DRW::reserve(d.m_lookupConnectionCodes, records)
            || !DRW::reserve(d.m_lookupConnectionNames, records)
            || !DRW::reserve(d.m_lookupEntryFlags282, records)
            || !DRW::reserve(d.m_lookupEntryFlags281, records))
            return false;
        for (std::int32_t i = 0; i < records; ++i) {
            if (!lookupRecord(byColumn))
                return false;
        }
        return in.bit(d.m_lookupFlag280) && (!byColumn
            || (currentObjectDwgBit(in.body) == in.bodyEnd
                && currentObjectDwgBit(in.strings) == in.stringEnd));
    }

    bool actionPrefix() {
        dwgBuffer body = *in.body;
        auto p = in;
        p.body = &body;
        DRW_Coord location;
        std::int32_t deps = 0, count = 0;
        Codes indexes;
        if (!p.point(location) || !p.integer(deps) || !handleCountFits(deps)
            || !p.integer(count) || !p.indexes(count, indexes))
            return false;
        *in.body = body;
        d.m_displayLocation = location;
        d.m_dependencyCount = deps;
        d.m_actionCount = count;
        d.m_actionIndexes = std::move(indexes);
        return true;
    }

    bool stretchPoints(std::int32_t& count, std::vector<DRW_Coord>& points) const {
        if (!in.integer(count) || !in.rowsFit(count, 128u) || !DRW::reserve(points, count))
            return false;
        for (std::int32_t i = 0; i < count; ++i) {
            DRW_Coord point;
            if (!read2RawDoubleWithinBody(in.body, in.version, in.bodyEnd, point))
                return false;
            points.push_back(point);
        }
        return true;
    }

    bool polarStretch() {
        auto& count = d.m_polarStretchHandleCount;
        if (!stretchPoints(d.m_polarStretchPointCount, d.m_polarStretchPoints)
            || !in.integer(count) || !isValidAssocCount(count)
            || !handlesFit(static_cast<std::uint64_t>(d.m_dependencyCount)
                           + static_cast<std::uint64_t>(count)))
            return false;
        d.m_polarStretchHandles.clear();
        if (!DRW::reserve(d.m_polarStretchHandles, count)
            || !DRW::reserve(d.m_polarStretchHandleShorts, count))
            return false;
        for (std::int32_t i = 0; i < count; ++i) {
            d.m_polarStretchHandles.push_back(0);
            std::int16_t value = 0;
            if (!in.small(value))
                return false;
            d.m_polarStretchHandleShorts.push_back(value);
        }
        return in.integer(d.m_polarStretchCodeCount)
            && in.indexes(d.m_polarStretchCodeCount, d.m_polarStretchCodes);
    }

    // Both reference forms end with a BS count and its BL indexes. Only
    // R2007+ defers the leading handle to the end of the object.
    template<class References, class ReadRef>
    bool stretchReferences(std::int32_t count, References& refs, Codes& counts,
                           std::vector<Codes>& rows, ReadRef readRef) const {
        if (!DRW::reserve(refs, count) || !DRW::reserve(counts, count)
            || !DRW::reserve(rows, count))
            return false;
        for (std::int32_t i = 0; i < count && in.body->isGood(); ++i) {
            typename References::value_type ref = 0;
            std::int32_t size = 0;
            Codes indexes;
            if (!readRef(ref) || !in.small(size) || !in.indexes(size, indexes))
                return false;
            refs.push_back(ref);
            counts.push_back(size);
            rows.push_back(std::move(indexes));
        }
        return true;
    }

    bool stretch() {
        const bool deferred = in.version > DRW::AC1018;
        auto& handlesCount = d.m_handleReferenceCount;
        auto& codesCount = d.m_codeReferenceCount;
        return stretchPoints(d.m_stretchPointCount, d.m_stretchPoints)
            && in.integer(handlesCount) && in.rowsFit(handlesCount, deferred ? 2u : 10u)
            && (!deferred || handlesFit(static_cast<std::uint64_t>(d.m_dependencyCount)
                                        + static_cast<std::uint64_t>(handlesCount)))
            && stretchReferences(handlesCount, d.m_handleReferenceHandles,
                                 d.m_handleReferenceIndexCounts, d.m_handleReferenceIndexes,
                                 [this, deferred](std::uint32_t& ref) {
                                     return deferred || readObjectHandleRefTransactional(
                                         in.body, ref, in.bodyEnd);
                                 })
            && in.integer(codesCount) && in.rowsFit(codesCount, 4u)
            && stretchReferences(codesCount, d.m_codeReferenceCodes,
                                 d.m_codeReferenceIndexCounts, d.m_codeReferenceIndexes,
                                 [this](std::int32_t& code) { return in.integer(code); });
    }

    bool actionOffsets() {
        if (!in.number(d.m_actionOffsetX) || !in.number(d.m_actionOffsetY))
            return false;
        // MOVE and STRETCH may omit the final angle.
        d.m_angleOffset = 0.0;
        dwgBuffer probe = in.body->forkIndependent();
        double angle = 0;
        if (readBitDoubleWithinBody(&probe, in.version, in.bodyEnd, angle)) {
            *in.body = probe;
            d.m_angleOffset = angle;
        }
        return true;
    }

    bool actionBody() {
        switch (d.m_kind) {
        case Kind::FlipAction:
            return connections(4, d.m_connectionCodes, d.m_connectionNames);
        case Kind::ArrayAction:
            return connections(4, d.m_connectionCodes, d.m_connectionNames)
                && in.number(d.m_arrayColumnOffset) && in.number(d.m_arrayRowOffset);
        case Kind::RotateAction:
            return in.point(d.m_rotateActionOffset)
                && connections(2, d.m_rotateBaseConnectionCodes, d.m_rotateBaseConnectionNames)
                && in.bit(d.m_rotateActionDependent) && in.point(d.m_rotateActionBasePoint)
                && in.integer(d.m_rotateConnectionCode) && in.text(d.m_rotateConnectionName);
        case Kind::ScaleAction:
            return in.point(d.m_scaleOffset)
                && connections(2, d.m_baseConnectionCodes, d.m_baseConnectionNames)
                && in.bit(d.m_scaleDependent) && in.point(d.m_scaleBasePoint)
                && connections(3, d.m_scaleConnectionCodes, d.m_scaleConnectionNames);
        case Kind::LookupAction:
            return lookupAction();
        case Kind::PolarStretchAction:
            return connections(6, d.m_connectionCodes, d.m_connectionNames) && polarStretch();
        case Kind::StretchAction:
        case Kind::MoveAction:
            return connections(2, d.m_connectionCodes, d.m_connectionNames)
                && (d.m_kind == Kind::MoveAction || stretch()) && actionOffsets();
        default:
            return false;
        }
    }

    bool action() {
        if (!actionPrefix() || !actionBody())
            return false;
        d.m_bodyFullyDecoded = in.valid();
        if (!d.m_bodyFullyDecoded)
            return true;
        dwgBuffer probe = handles;
        Handles dependencies;
        if (!DRW::reserve(dependencies, d.m_dependencyCount))
            return false;
        for (std::int32_t i = 0; i < d.m_dependencyCount; ++i) {
            std::uint32_t ref = 0;
            if (!readObjectHandleRefTransactional(&probe, ref, handleEnd))
                return false;
            dependencies.push_back(ref);
        }
        Handles stretchRefs = d.m_handleReferenceHandles;
        if (d.m_kind == Kind::StretchAction && in.version > DRW::AC1018) {
            for (auto& ref : stretchRefs)
                if (!readObjectHandleRefTransactional(&probe, ref, handleEnd))
                    return false;
        }
        Handles polarRefs = d.m_polarStretchHandles;
        if (d.m_kind == Kind::PolarStretchAction) {
            for (auto& ref : polarRefs)
                if (!readObjectHandleRefTransactional(&probe, ref, handleEnd))
                    return false;
        }
        handles = probe;
        d.m_dependencyHandles = std::move(dependencies);
        d.m_handleReferenceHandles = std::move(stretchRefs);
        d.m_polarStretchHandles = std::move(polarRefs);
        return true;
    }

    bool propertyRows(std::int32_t count, Codes& codes, Names& names) const {
        if (!in.namedRowsFit(count, in.body == in.strings ? 4u : 2u))
            return false;
        codes.clear();
        names.clear();
        return DRW::reserve(codes, count) && DRW::reserve(names, count)
            && connections(count, codes, names);
    }

    bool propertyInfo(std::int32_t& count, Codes& codes, Names& names) const {
        return in.integer(count) && propertyRows(count, codes, names)
            && in.body->isGood() && in.strings->isGood();
    }

    bool deferredHandles(std::int32_t count, Handles& refs) {
        if (!handleCountFits(count) || !DRW::reserve(refs, count))
            return false;
        for (std::int32_t i = 0; i < count; ++i) {
            const auto ref = readObjectHandleRef(&handles, handleEnd);
            if (!handles.isGood())
                return false;
            refs.push_back(ref);
        }
        return true;
    }

    bool visibility() {
        if (!in.bit(d.m_isInitialized) || !in.text(d.m_visibilityName)
            || !in.text(d.m_visibilityDescription) || !in.bit(d.m_unknownBool)
            || !in.integer(d.m_blockCount) || !handleCountFits(d.m_blockCount)
            || !in.integer(d.m_stateCount) || !in.namedRowsFit(d.m_stateCount, 4u))
            return false;
        d.m_stateNames.clear();
        Codes blocks, parameters;
        if (!DRW::reserve(d.m_stateNames, d.m_stateCount)
            || !DRW::reserve(blocks, d.m_stateCount)
            || !DRW::reserve(parameters, d.m_stateCount))
            return false;
        for (std::int32_t i = 0; i < d.m_stateCount && in.body->isGood(); ++i) {
            UTF8STRING name;
            if (!in.text(name))
                return false;
            d.m_stateNames.push_back(std::move(name));
            std::int32_t blockCount = 0, paramCount = 0;
            if (!in.integer(blockCount) || !in.integer(paramCount)
                || !isValidAssocCount(blockCount) || !isValidAssocCount(paramCount))
                return false;
            blocks.push_back(blockCount);
            parameters.push_back(paramCount);
        }
        d.m_bodyFullyDecoded = in.valid();
        if (!d.m_bodyFullyDecoded)
            return false;

        // The handle stream starts with the global block list and then
        // interleaves the block and parameter lists for each state.
        Handles refs;
        std::vector<Handles> stateBlocks, stateParameters;
        if (!deferredHandles(d.m_blockCount, refs)
            || !DRW::resize(stateBlocks, d.m_stateCount)
            || !DRW::resize(stateParameters, d.m_stateCount))
            return false;
        for (std::size_t i = 0; i < blocks.size(); ++i) {
            if (!deferredHandles(blocks[i], stateBlocks[i])
                || !deferredHandles(parameters[i], stateParameters[i]))
                return false;
        }
        d.m_blockHandles = std::move(refs);
        d.m_stateBlockHandles = std::move(stateBlocks);
        d.m_stateParameterHandles = std::move(stateParameters);
        return true;
    }

    bool onePoint() {
        if (!in.point(d.m_defPoint))
            return false;
        if (d.m_kind == Kind::BasePointParameter || d.m_kind == Kind::LookupParameter) {
            // These variants replace both property rows with two short values.
            if (!in.small(d.m_parameterValue170) || !in.small(d.m_parameterValue171)
                || !in.integer(d.m_parameterValue93))
                return false;
            if (d.m_kind == Kind::BasePointParameter)
                return in.point(d.m_point) && in.point(d.m_basePoint);
            return in.integer(d.m_lookupIndex) && in.text(d.m_lookupName)
                && in.text(d.m_lookupDescription) && in.text(d.m_lookupUnknownText);
        }
        if (!propertyInfo(d.m_propertyInfo1Count, d.m_propertyInfo1Codes, d.m_propertyInfo1Names)
            || !propertyInfo(d.m_propertyInfo2Count, d.m_propertyInfo2Codes, d.m_propertyInfo2Names)
            || !in.integer(d.m_propertyInfoCount) || !isValidAssocCount(d.m_propertyInfoCount))
            return false;
        if (d.m_kind == Kind::VisibilityParameter)
            return visibility();
        return in.text(d.m_positionName) && in.text(d.m_positionDescription)
            && in.point(d.m_labelPoint);
    }

    bool twoPointPrefix() {
        if (!in.point(d.m_firstPoint) || !in.point(d.m_secondPoint))
            return false;
        for (std::size_t i = 0; i < d.m_twoPointPropertyCodes.size(); ++i) {
            std::int32_t count = 0;
            if (!in.small(count)
                || !propertyRows(count, d.m_twoPointPropertyCodes[i], d.m_twoPointPropertyNames[i]))
                return false;
        }
        for (auto& state : d.m_propertyStates) {
            if (!in.integer(state))
                return false;
        }
        return in.small(d.m_parameterBaseLocation);
    }

    bool valueSet(std::int32_t& flags, double& minimum, double& maximum, double& increment,
                  std::uint16_t& declaredCount, std::vector<double>& values) const {
        std::int32_t count = 0;
        std::vector<double> decoded;
        if (!in.integer(flags) || !in.number(minimum) || !in.number(maximum)
            || !in.number(increment) || !in.small(count)
            || !isValidAssocCount(count, kMaxAssocValueParams)
            || !countFitsObjectBody(in.body, in.version, in.bodyEnd, count, 2u)
            || !DRW::reserve(decoded, count))
            return false;
        for (std::int32_t i = 0; i < count; ++i) {
            double value = 0;
            if (!in.number(value))
                return false;
            decoded.push_back(value);
        }
        declaredCount = static_cast<std::uint16_t>(count);
        values = std::move(decoded);
        return true;
    }

    bool constraint() {
        const bool angular = d.m_kind == Kind::AngularConstraintParameter;
        if (angular && (!in.point(d.m_angularCenterPoint) || !in.point(d.m_angularEndPoint)))
            return false;
        if (!in.text(d.m_constraintExpressionName) || !in.text(d.m_constraintExpressionDescription)
            || !in.number(d.m_constraintValue) || (angular && !in.bit(d.m_angularOrientationOnBothGrips))
            || !valueSet(d.m_constraintValueSetFlags, d.m_constraintMinimum, d.m_constraintMaximum,
                         d.m_constraintIncrement, d.m_constraintDeclaredValueCount, d.m_constraintValues))
            return false;
        // Legacy dependencies are inline. R2007+ uses the handle stream.
        const bool deferred = in.version > DRW::AC1018 && objectSize != 0;
        return readObjectHandleRefTransactional(deferred ? &handles : in.body,
            d.m_constraintDependencyHandle, deferred ? handleEnd : in.bodyEnd);
    }

    bool twoPoint() {
        switch (d.m_kind) {
        case Kind::FlipParameter:
            return in.text(d.m_flipCaption) && in.text(d.m_flipDescription)
                && in.text(d.m_flipBaseStateName) && in.text(d.m_flipFlippedStateName)
                && in.point(d.m_flipCaptionLocation) && in.text(d.m_flipTooltip)
                && in.integer(d.m_flipValue96);
        case Kind::RotationParameter:
            return in.point(d.m_rotationBaseAnglePoint) && in.text(d.m_rotationAngleName)
                && in.text(d.m_rotationAngleDescription) && in.number(d.m_rotationAngle)
                && valueSet(d.m_rotationValueSetFlags, d.m_rotationMinimum, d.m_rotationMaximum,
                            d.m_rotationIncrement, d.m_rotationDeclaredValueCount, d.m_rotationValues);
        case Kind::LinearParameter:
            return in.text(d.m_linearDistanceName) && in.text(d.m_linearDistanceDescription)
                && in.number(d.m_linearDistance)
                && valueSet(d.m_linearValue96, d.m_linearValue141, d.m_linearValue142,
                            d.m_linearValue143, d.m_linearDeclaredValueCount, d.m_linearValues);
        case Kind::PolarParameter:
            return in.text(d.m_polarAngleName) && in.text(d.m_polarAngleDescription)
                && in.text(d.m_polarDistanceName) && in.text(d.m_polarDistanceDescription)
                && in.number(d.m_polarOffset)
                && valueSet(d.m_polarAngleValueSetFlags, d.m_polarAngleMinimum,
                            d.m_polarAngleMaximum, d.m_polarAngleIncrement,
                            d.m_polarAngleDeclaredValueCount, d.m_polarAngleValues)
                && valueSet(d.m_polarDistanceValueSetFlags, d.m_polarDistanceMinimum,
                            d.m_polarDistanceMaximum, d.m_polarDistanceIncrement,
                            d.m_polarDistanceDeclaredValueCount, d.m_polarDistanceValues);
        case Kind::XYParameter:
            return in.text(d.m_xyXLabel) && in.text(d.m_xyXDescription)
                && in.text(d.m_xyYLabel) && in.text(d.m_xyYDescription)
                && in.number(d.m_xyXValue) && in.number(d.m_xyYValue)
                && valueSet(d.m_xyXValueSetFlags, d.m_xyXMinimum, d.m_xyXMaximum,
                            d.m_xyXIncrement, d.m_xyXDeclaredValueCount, d.m_xyXValues)
                && valueSet(d.m_xyYValueSetFlags, d.m_xyYMinimum, d.m_xyYMaximum,
                            d.m_xyYIncrement, d.m_xyYDeclaredValueCount, d.m_xyYValues);
        case Kind::AlignmentParameter:
            return in.bit(d.m_alignPerpendicular);
        default:
            return false;
        }
    }

    bool parameter() {
        if (!in.bit(d.m_showProperties) || !in.bit(d.m_chainActions))
            return false;
        switch (d.m_kind) {
        case Kind::PointParameter:
        case Kind::BasePointParameter:
        case Kind::LookupParameter:
        case Kind::VisibilityParameter:
            if (!onePoint())
                return false;
            break;
        case Kind::AlignedConstraintParameter:
        case Kind::HorizontalConstraintParameter:
        case Kind::VerticalConstraintParameter:
        case Kind::AngularConstraintParameter:
        case Kind::DiametricConstraintParameter:
        case Kind::RadialConstraintParameter:
            if (!twoPointPrefix() || !constraint())
                return false;
            d.m_bodyFullyDecoded = in.valid() && handles.isGood();
            return true;
        case Kind::FlipParameter:
        case Kind::RotationParameter:
        case Kind::LinearParameter:
        case Kind::PolarParameter:
        case Kind::AlignmentParameter:
        case Kind::XYParameter:
            if (!twoPointPrefix() || !twoPoint())
                return false;
            break;
        default:
            return true; // Prefix only.
        }
        d.m_bodyFullyDecoded = in.valid();
        return true;
    }
};
} // namespace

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
bool DRW_DynamicBlockObject::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs) {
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
        dwgBuffer text = *buf;
        dwgBuffer *strings = version > DRW::AC1018 ? &text : buf;
        const bool parsed = DRW_TableEntry::parseDwg(version, buf, strings, bs);
        DRW_DBG("\n***************************** parsing DynamicBlock shell ****************\n");
        DynamicFields fields{version, buf, strings, 0, 0};
        if (!parsed || !drw_detail::resolveR2007StreamBounds(
                version, *strings, objSize, fields.bodyEnd, fields.stringEnd)
            || fields.bodyEnd == 0 || !fields.fits())
            return fail();

        // Partial body reads never advance the data cursor to the handles.
        // Seek the copy to objSize for both inline and detached text layouts.
        dwgBuffer handles = *buf;
        std::uint64_t handleEnd = 0;
        if (!objectHandleStreamEndBit(*buf, version, objSize, bs, handleEnd)
            || !handles.setPosition(objSize >> 3))
            return fail();
        handles.setBitPos(objSize & 7);
        std::uint32_t parent = 0, dictionary = 0;
        std::vector<std::uint32_t> reactors;
        if (!readObjectCommonHandles(&handles, version, handle, numReactors, xDictFlag,
                                     &parent, &reactors, &dictionary, handleEnd))
            return fail();
        parentHandle = parent;
        reactorHandles = std::move(reactors);
        xDictHandle = dictionary;

        DynamicBlockReader reader{*this, fields, handles, handleEnd, objSize};
        if (m_kind == Kind::Bare)
            return true;
        if (m_kind == Kind::PurgePreventer)
            return reader.purgePreventer() || fail();
        if (m_kind == Kind::ParameterDependencyBody)
            return reader.dependencyBody() || fail();
        if (!reader.evalExpr())
            return fail();
        if (m_kind == Kind::EvalExprOnly) {
            reader.proxyNode();
            return true;
        }
        if (m_kind == Kind::GripLocationComponent)
            return reader.gripLocation() || fail();
        if (!reader.element())
            return fail();

        switch (m_kind) {
        case Kind::Grip:
            if (!reader.grip())
                return fail();
            return m_bodyFullyDecoded;
        case Kind::Action:
            return true; // No verified subclass layout.
        case Kind::MoveAction:
        case Kind::ScaleAction:
        case Kind::StretchAction:
        case Kind::FlipAction:
        case Kind::RotateAction:
        case Kind::ArrayAction:
        case Kind::LookupAction:
        case Kind::PolarStretchAction:
            return reader.action() || fail();
        default:
            return reader.parameter() || fail();
        }
    } catch (...) {
        return fail();
    }
}
