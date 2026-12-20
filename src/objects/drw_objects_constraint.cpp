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
#include "drw_objects_constraint_detail.h"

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

namespace {

enum class ConstraintGroupResult { Continue, Complete, Failure };

template <typename ReadAction, typename ReadHandle>
ConstraintGroupResult readConstraintGroupBody(
        DRW_AssociativeObject& self, DRW::Version version, dwgBuffer* buf,
        dwgBuffer* sBuf, dwgBuffer& hBuff, drw_detail::AssocObjectFrame& frame,
        DRW_ConstraintGroupCandidate* candidate, bool* candidateParsed,
        ReadAction& readActionFields, ReadHandle& readHandleTransactionalWithCode) {
    const auto objectDataEnd = frame.objectDataEnd;
    const auto objectDataEndKnown = frame.bodyEndKnown;
    const auto stringDataEnd = frame.stringEnd;
    const auto handleEndBit = frame.handleEnd;
    const auto commonHandlesOk = frame.commonHandlesOk;
    const auto parsedParentHandle = frame.parent;
    const auto parsedXDictHandle = frame.xdict;
    auto& parsedReactors = frame.reactors;
    if (version == DRW::AC1024) {
        if (!readActionFields())
            return ConstraintGroupResult::Failure;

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
            drw_detail::decodeConstraintNodes({
                version, objectDataEnd, stringDataEnd, handleEndBit,
                groupVersion, nodeCount, bodyProbe, groupStringProbe, handleProbe,
                constraintNodes, decodedHandleCount, boundedCountOverflow,
                allocationFailure, constraintNodesParsed, complete});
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
            groupParseStatus, self.m_classVersion,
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
                self.m_prefixStatuses.push_back(groupStatus);
                return ConstraintGroupResult::Failure;
            }
            self.m_constraintGroupVersion = groupVersion;
            self.m_constraintGroupFlag = groupFlag;
            self.m_constraintWorkplane = workplane;
            self.m_constraintGroupReference = groupReference;
            self.m_constraintActionCount = actionCountRead ? actionCount : 0;
            self.m_constraintActionsParsed = actionCountRead
                && isValidAssocCount(actionCount)
                && actions.size() == static_cast<std::size_t>(actionCount);
            self.m_constraintActions = std::move(actions);
            self.m_constraintNextNodeIdRead = nextNodeIdRead;
            self.m_constraintNextNodeId = nextNodeIdRead ? nextNodeId : 0;
            self.m_constraintNodeCount = nodeCountRead ? nodeCount : 0;
            self.m_constraintNodesParsed = constraintNodesParsed;
            self.m_constraintNodes = std::move(constraintNodes);
            self.m_prefixStatuses.push_back(groupStatus);
            if (commonHandlesOk) {
                self.parentHandle = parsedParentHandle;
                self.reactorHandles = std::move(parsedReactors);
                self.xDictHandle = parsedXDictHandle;
            }
            DRW_DBG("ACDBASSOC2DCONSTRAINTGROUP handles parent/owningNetwork/actions=");
            DRW_DBG(self.parentHandle); DRW_DBG("/");
            DRW_DBG(self.m_owningNetworkHandle); DRW_DBG("/");
            DRW_DBG(self.m_constraintActions.size()); DRW_DBG(" first/last=");
            if (!self.m_constraintActions.empty()) {
                DRW_DBG(self.m_constraintActions.front()); DRW_DBG("/");
                DRW_DBG(self.m_constraintActions.back());
            }
            DRW_DBG("\n");
            return ConstraintGroupResult::Complete;
        }

        *buf = bodyProbe;
        hBuff = handleProbe;
        self.m_constraintGroupBodyParsed = true;
        self.m_constraintGroupVersion = groupVersion;
        self.m_constraintGroupFlag = groupFlag;
        self.m_constraintWorkplane = workplane;
        self.m_constraintGroupReference = groupReference;
        self.m_constraintActionCount = actionCount;
        self.m_constraintActionsParsed = true;
        self.m_constraintActions = std::move(actions);
        self.m_constraintNextNodeIdRead = true;
        self.m_constraintNextNodeId = nextNodeId;
        self.m_constraintNodeCount = nodeCount;
        self.m_constraintNodesParsed = constraintNodesParsed;
        self.m_constraintNodes = std::move(constraintNodes);
        *sBuf = groupStringProbe;
        self.m_prefixStatuses.push_back(groupStatus);
        DRW_DBG("ACDBASSOC2DCONSTRAINTGROUP version/actions/nodeCount=");
        DRW_DBG(self.m_constraintGroupVersion); DRW_DBG("/");
        DRW_DBG(self.m_constraintActions.size()); DRW_DBG("/");
        DRW_DBG(self.m_constraintNodeCount); DRW_DBG(" nodesDecoded=");
        DRW_DBG(self.m_constraintNodes.size()); DRW_DBG(" nodesParsed=");
        DRW_DBG(self.m_constraintNodesParsed); DRW_DBG("\n");
    } else {
        if (!readActionFields())
            return ConstraintGroupResult::Failure;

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
        bool prefixComplete = self.m_classVersion == 2u && objectDataEndKnown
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
                return ConstraintGroupResult::Failure;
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
            self.m_constraintGroupVersion = groupVersion;
            self.m_constraintGroupFlag = groupFlag;
            self.m_constraintWorkplane = workplane;
            self.m_constraintGroupReference = groupReference;
            self.m_constraintActionCount = actionCount;
            self.m_constraintActions = std::move(actions);
            self.m_constraintActionsParsed = true;
            DRW_DBG("AC1032 constraint-group candidate version/flag/actions=");
            DRW_DBG(groupVersion); DRW_DBG("/"); DRW_DBG(groupFlag);
            DRW_DBG("/"); DRW_DBG(actionCount); DRW_DBG(" handles=");
            DRW_DBG(self.m_constraintActions[0]); DRW_DBG("/");
            DRW_DBG(self.m_constraintActions[1]); DRW_DBG("\n");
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
            self.m_constraintNextNodeIdRead = true;
            self.m_constraintNextNodeId = nextNodeId;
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
            staged.m_sourceHandle = self.handle;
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
                    // self.m_classDataParsed stays false: this peer-derived body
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
            self.m_classVersion, prefixComplete ? 2u : 0u,
            registryComplete ? static_cast<size_t>(registeredCount) : 0u,
            prefixComplete ? actionCount : -1);
        status.m_sourceAssumption =
            "AC1032 class-version-2 two-action fixed-prefix and bounded "
            "peer-interpreted registry candidate; string slots and node "
            "bodies remain opaque and are not output-qualified";
        self.m_prefixStatuses.push_back(std::move(status));
    }
    return ConstraintGroupResult::Continue;
}

// Some prefixes have no handle fields. Copy and publish just the body and
// text streams in that case, keeping legacy inline text on the body cursor.
struct AssocTextProbe {
    dwgBuffer *bodySource, *stringSource;
    dwgBuffer body, strings;

    AssocTextProbe(dwgBuffer* b, dwgBuffer* s)
        : bodySource(b), stringSource(s), body(*b), strings(*s) {}
    dwgBuffer* text() { return bodySource == stringSource ? &body : &strings; }
    void commit() {
        *bodySource = body;
        if (bodySource != stringSource)
            *stringSource = strings;
    }
};

// Stage all three streams together; commit only after the field body validates.
struct AssocFieldProbe : AssocTextProbe {
    dwgBuffer& handleSource;
    dwgBuffer handles;

    AssocFieldProbe(dwgBuffer* b, dwgBuffer* s, dwgBuffer& h)
        : AssocTextProbe(b, s), handleSource(h), handles(h) {}
    void commit() {
        AssocTextProbe::commit();
        handleSource = handles;
    }
};

template <typename ReadHandle>
bool readAssocActionFields(DRW_AssociativeObject& self, DRW::Version version,
        dwgBuffer* buf, dwgBuffer* sBuf, dwgBuffer& hBuff,
        const drw_detail::AssocObjectFrame& frame, ReadHandle& readHandleTransactional) {
    const std::uint64_t startBit = currentObjectDwgBit(buf);
    AssocFieldProbe streams(buf, sBuf, hBuff);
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
        if (!readSBitShortWithinBody(&streams.body, version, frame.objectDataEnd,
                                     groupCode))
            return false;
        switch (associativeActionValueKind(groupCode)) {
        case Kind::Real: {
            double value = 0.0;
            return readBitDoubleWithinBody(
                &streams.body, version, frame.objectDataEnd, value);
        }
        case Kind::Int32: {
            std::int32_t value = 0;
            return readBitLongWithinBody(
                &streams.body, version, frame.objectDataEnd, value);
        }
        case Kind::Int16: {
            std::int32_t value = 0;
            return readBitShortWithinBody(
                &streams.body, version, frame.objectDataEnd, value);
        }
        case Kind::String: {
            UTF8STRING value;
            return readVariableTextWithinBounds(
                &streams.body, streams.text(), version, frame.bodyEnd,
                frame.stringEnd, value);
        }
        case Kind::Handle: {
            std::uint32_t value = 0;
            if (!readHandleTransactional(&streams.handles, value))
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
        if (!readBitLongWithinBody(&streams.body, version, frame.objectDataEnd,
                                   ignoredValue))
            return false;
        UTF8STRING ignoredName;
        if (!readVariableTextWithinBounds(
                &streams.body, streams.text(), version, frame.bodyEnd,
                frame.stringEnd, ignoredName)
            || !readBitLongWithinBody(&streams.body, version, frame.objectDataEnd,
                                       ignoredValue))
            return false;
        std::int32_t varCount = 0;
        if (!readBitLongWithinBody(&streams.body, version, frame.objectDataEnd,
                                   varCount)
            || !isValidAssocCount(varCount, kMaxAssocValueParams)
            || !countFitsObjectBody(&streams.body, version, frame.objectDataEnd,
                                    varCount, 2u))
            return false;
        const std::uint64_t minimumHandles =
            static_cast<std::uint64_t>(varCount) + 1u;
        if (minimumHandles > minimumHandleCountBudgetWithin(&streams.handles, frame.handleEnd))
            return false;
        for (std::int32_t i = 0; i < varCount; ++i) {
            if (!readValueVariant())
                return false;
            std::uint32_t ignoredHandle = 0;
            if (!readHandleTransactional(&streams.handles, ignoredHandle))
                return false;
            ++decodedHandleCount;
        }
        std::uint32_t ignoredHandle = 0;
        if (!readHandleTransactional(&streams.handles, ignoredHandle))
            return false;
        ++decodedHandleCount;
        return true;
    };

    bool complete =
        frame.bodyEndKnown
        && readBitShortWithinBody(&streams.body, version, frame.objectDataEnd,
                                  classVersion)
        && readBitLongWithinBody(&streams.body, version, frame.objectDataEnd,
                                 geometryStatus)
        && readHandleTransactional(&streams.handles, owningNetworkHandle)
        && readHandleTransactional(&streams.handles, actionBodyHandle)
        && readBitLongWithinBody(&streams.body, version, frame.objectDataEnd,
                                 actionIndex)
        && readBitLongWithinBody(&streams.body, version, frame.objectDataEnd,
                                 maxDependencyIndex)
        && readBitLongWithinBody(&streams.body, version, frame.objectDataEnd,
                                 dependencyCount)
        && isValidAssocCount(dependencyCount)
        && countFitsObjectBody(&streams.body, version, frame.objectDataEnd,
                               dependencyCount, 1u)
        && static_cast<std::uint64_t>(dependencyCount)
               <= minimumHandleCountBudgetWithin(&streams.handles, frame.handleEnd);
    if (complete) {
        decodedHandleCount = 2;
        if (!DRW::reserve(dependencies, dependencyCount))
            return false;
        for (std::int32_t i = 0; i < dependencyCount; ++i) {
            bool owned = false;
            std::uint32_t dependencyHandle = 0;
                if (!readBitWithinBody(&streams.body, version, frame.objectDataEnd,
                                       owned)
                    || !readHandleTransactional(&streams.handles,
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
            readBitShortWithinBody(&streams.body, version, frame.objectDataEnd,
                                   ignoredVersion)
            && readBitLongWithinBody(&streams.body, version, frame.objectDataEnd,
                                     ownedParamCount)
            && isValidAssocCount(ownedParamCount)
            && static_cast<std::uint64_t>(ownedParamCount)
                   <= minimumHandleCountBudgetWithin(&streams.handles, frame.handleEnd);
        if (complete) {
            if (!DRW::reserve(ownedParams, ownedParamCount))
                return false;
            for (std::int32_t i = 0; i < ownedParamCount; ++i) {
                std::uint32_t value = 0;
                if (!readHandleTransactional(&streams.handles, value)) {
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
                readBitShortWithinBody(&streams.body, version, frame.objectDataEnd,
                                       ignoredVersion)
                && readBitLongWithinBody(&streams.body, version,
                                         frame.objectDataEnd, valueCount)
                && isValidAssocCount(valueCount, kMaxAssocValueParams)
                && countFitsObjectBody(&streams.body, version,
                                       frame.objectDataEnd, valueCount, 8u);
        }
        if (complete) {
            for (std::int32_t i = 0; i < valueCount; ++i) {
                const std::uint64_t valueStartBit =
                    currentObjectDwgBit(&streams.body);
                const size_t valueStartHandleCount = decodedHandleCount;
                const bool parsed = readValueParam();
                if (parsed)
                    ++decodedValueCount;
                valueStatuses.push_back(makeAssocPrefixStatus(
                    DRW_AssociativePrefixStatus::Kind::AcDbAssocAction,
                    valueStartBit, currentObjectDwgBit(&streams.body),
                    parsed ? DRW_AssociativePrefixStatus::ParseStatus::Complete
                           : DRW_AssociativePrefixStatus::ParseStatus::Partial,
                    static_cast<std::uint16_t>(classVersion),
                    decodedHandleCount - valueStartHandleCount, 1, valueCount));
                if (!parsed) {
                    complete = false;
                    break;
                }
            }
        }
    }
    complete = complete && streams.body.isGood() && streams.text()->isGood()
        && streams.handles.isGood()
        && objectBodyFitsSize(currentObjectDwgBit(&streams.body),
                              frame.objectDataEnd)
        && objectBodyFitsSize(currentObjectDwgBit(streams.text()),
                              frame.stringEnd);
    const auto actionStatus = makeAssocPrefixStatus(
        DRW_AssociativePrefixStatus::Kind::AcDbAssocAction, startBit,
        currentObjectDwgBit(&streams.body), prefixStatusFromGood(complete),
        static_cast<std::uint16_t>(classVersion), decodedHandleCount,
        decodedValueCount, dependencyCount);
    if (!complete) {
        self.m_prefixStatuses.push_back(actionStatus);
        return false;
    }
    streams.commit();
    self.m_classVersion = static_cast<std::uint16_t>(classVersion);
    self.m_geometryStatus = geometryStatus;
    self.m_owningNetworkHandle = owningNetworkHandle;
    self.m_actionBodyHandle = actionBodyHandle;
    self.m_actionIndex = actionIndex;
    self.m_maxDependencyIndex = maxDependencyIndex;
    self.m_dependencies = std::move(dependencies);
    self.m_ownedParams = std::move(ownedParams);
    self.m_ownedParamPrefixCount = ownedParamPrefixCount;
    self.m_valueParamCount = static_cast<size_t>(valueCount);
    self.m_valueParamsParsed = classVersion > 1;
    self.m_prefixStatuses.insert(self.m_prefixStatuses.end(), valueStatuses.begin(),
                            valueStatuses.end());
    self.m_prefixStatuses.push_back(actionStatus);
    return true;
}

template <typename ReadHandle>
bool readAssocDependencyFields(DRW_AssociativeObject& self, DRW::Version version,
        dwgBuffer* buf, dwgBuffer* sBuf, dwgBuffer& hBuff,
        const drw_detail::AssocObjectFrame& frame, ReadHandle& readHandleTransactional) {
    const std::uint64_t startBit = currentObjectDwgBit(buf);
    AssocFieldProbe streams(buf, sBuf, hBuff);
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
        && self.m_recordName == "ACDBASSOCVALUEDEPENDENCY";
    bool dependencyHandleCodesMatch = true;
    std::size_t dependencyHandleFieldIndex = 0u;
    const auto readDependencyHandleWithRole =
        [&](std::uint32_t& value, std::uint8_t expectedCode) {
        if (!validateAc1024ValueDependencyHandleCodes)
            return readHandleTransactional(&streams.handles, value);
        static const char* const fieldNames[] = {
            "dep_on", "readdep", "node", "dep_body"};
        const std::size_t fieldIndex = dependencyHandleFieldIndex++;
        if (!streams.handles.isGood())
            return false;
        dwgBuffer probe = streams.handles.forkIndependent();
        dwgHandle parsed;
        if (!readBoundedObjectHandle(probe, 0u, false, parsed,
                                     frame.handleEnd))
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
        streams.handles = probe;
        return true;
    };
    const bool complete =
        frame.bodyEndKnown
        && readBitShortWithinBody(&streams.body, version, frame.objectDataEnd,
                               classVersion)
        && classVersion >= 0 && classVersion <= 3
        && readBitLongWithinBody(&streams.body, version, frame.objectDataEnd, status)
        && readBitWithinBody(&streams.body, version, frame.objectDataEnd,
                             isReadDependency)
        && readBitWithinBody(&streams.body, version, frame.objectDataEnd,
                             isWriteDependency)
        && readBitWithinBody(&streams.body, version, frame.objectDataEnd,
                             isAttachedToObject)
        && readBitWithinBody(&streams.body, version, frame.objectDataEnd,
                             isDelegatingToOwningAction)
        && readBitLongWithinBody(&streams.body, version, frame.objectDataEnd, order)
        && readDependencyHandleWithRole(dependencyHandle, 4u)
        && readBitWithinBody(&streams.body, version, frame.objectDataEnd, hasName)
        && (!hasName || readVariableTextWithinBounds(
            &streams.body, streams.text(), version, frame.bodyEnd,
            frame.stringEnd, dependencyName))
        && readDependencyHandleWithRole(readDependencyHandle, 4u)
        && readDependencyHandleWithRole(nodeHandle, 4u)
        && readDependencyHandleWithRole(dependencyBodyHandle, 3u)
        && readBitLongWithinBody(&streams.body, version, frame.objectDataEnd,
                                 dependencyBodyId)
        && streams.body.isGood() && streams.text()->isGood()
        && streams.handles.isGood()
        && objectBodyFitsSize(currentObjectDwgBit(&streams.body),
                              frame.objectDataEnd)
        && objectBodyFitsSize(currentObjectDwgBit(streams.text()),
                              frame.stringEnd);
    if (complete) {
        streams.commit();
        self.m_classVersion = static_cast<std::uint16_t>(classVersion);
        self.m_status = status;
        self.m_dependencyFieldsParsed = true;
        self.m_dependencyIsRead = isReadDependency;
        self.m_dependencyIsWrite = isWriteDependency;
        self.m_dependencyIsAttachedToObject = isAttachedToObject;
        self.m_dependencyIsDelegatingToOwningAction =
            isDelegatingToOwningAction;
        self.m_dependencyOrder = order;
        self.m_dependencyNamePresent = hasName;
        self.m_dependencyName = std::move(dependencyName);
        self.m_dependencyHandle = dependencyHandle;
        self.m_readDependencyHandle = readDependencyHandle;
        self.m_dependencyNodeHandle = nodeHandle;
        self.m_dependencyBodyHandle = dependencyBodyHandle;
        self.m_dependencyBodyId = dependencyBodyId;
        self.m_dependencyWireComplete = dependencyHandleCodesMatch;
        // Preserve the historical public alias while retaining the exact
        // node and dependency-body references in their dedicated fields.
        self.m_writeDependencyHandle = nodeHandle;
    }
    self.m_prefixStatuses.push_back(makeAssocPrefixStatus(
        DRW_AssociativePrefixStatus::Kind::AcDbAssocDependency, startBit,
        currentObjectDwgBit(buf), prefixStatusFromGood(complete),
        self.m_classVersion, 4, 0, 0));
    return complete;
}

template <typename BodyFits, typename AppendStatus>
bool readAssocPersSubentManager(DRW_AssociativeObject& self, DRW::Version version,
        dwgBuffer* buf, dwgBuffer* sBuf, std::uint32_t objectSize,
        const drw_detail::AssocObjectFrame& frame, BodyFits& bodyFits, AppendStatus& appendPrefixStatus) {
    // Match the bare manager by class metadata, not a global numeric
    // object type. ACDBASSOCPERSSUBENTMANAGER is a different class and
    // intentionally falls through to the opaque-shell path below.
    // The currently decoded longer prefix is:
    // class_version, unknown_0, unknown_2, numassocsteps,
    // numassocsubents, num_steps + steps[], num_subents + subents[].
    // The vectors are scalar BL values; only the following common handle
    // stream contains object references.
    const bool hasAbsentStringFooter = version > DRW::AC1018
        && objectSize != 0 && frame.bodyEnd == objectSize
        && currentObjectDwgBit(sBuf) == objectSize;
    // ODA section 20.1: only R2007+ has the string-presence footer bit.
    // Exclude that bit from modern body limits; legacy RL values already
    // identify the full pre-handles boundary.
    const std::uint32_t bodyEndBit = version > DRW::AC1018
        ? frame.bodyEnd - (hasAbsentStringFooter ? 1u : 0u)
        : frame.bodyEnd;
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
        if (version == DRW::AC1015 && objectSize != 0
            && frame.bodyEndKnown) {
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
                self.m_classVersion = static_cast<std::uint16_t>(classVersion);
                self.m_persistentUnknown0 =
                    static_cast<std::uint32_t>(unknown0);
                self.m_persistentUnknown2 =
                    static_cast<std::uint32_t>(unknown2);
                self.m_persistentAssocStepCount =
                    static_cast<std::uint32_t>(associationSteps);
                self.m_persistentAssocSubentityCount =
                    static_cast<std::uint32_t>(associationSubentities);
                self.m_persistentSteps = {3u, 4u};
                appendPrefixStatus(
                    DRW_AssociativePrefixStatus::Kind::AcDbAssocActionBody,
                    prefixStartBit,
                    DRW_AssociativePrefixStatus::ParseStatus::Partial,
                    self.m_classVersion, 0, self.m_persistentSteps.size(), -1);
                self.m_prefixStatuses.back().m_sourceAssumption =
                    "AC1015 class-version-2 source profile [2,0,2,4,0,2,3,4] reaches the RL pre-handles boundary; trailing count is not decoded";
                admittedLegacyAc1015Prefix = true;
            }
        }
        if (!admittedLegacyAc1015Prefix) {
            appendPrefixStatus(
                DRW_AssociativePrefixStatus::Kind::AcDbAssocActionBody,
                currentObjectDwgBit(buf),
                DRW_AssociativePrefixStatus::ParseStatus::Missing,
                self.m_classVersion);
        }
    } else if (objectSize == 0) {
        return false;
    } else {
        std::int32_t classVersion = 0;
        std::int32_t unknown0 = 0;
        std::int32_t unknown2 = 0;
        if (!readBodyBitLong(classVersion) || classVersion < 0
            || classVersion > 3 || !readBodyBitLong(unknown0)
            || unknown0 < 0 || !readBodyBitLong(unknown2)
            || unknown2 < 0
            || !readBodyCount(self.m_persistentAssocStepCount)
            || !readBodyCount(self.m_persistentAssocSubentityCount)) {
            appendPrefixStatus(
                DRW_AssociativePrefixStatus::Kind::AcDbAssocActionBody,
                currentObjectDwgBit(buf),
                DRW_AssociativePrefixStatus::ParseStatus::Partial,
                self.m_classVersion);
            return false;
        }
        self.m_classVersion = static_cast<std::uint16_t>(classVersion);
        self.m_persistentUnknown0 = static_cast<std::uint32_t>(unknown0);
        self.m_persistentUnknown2 = static_cast<std::uint32_t>(unknown2);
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
            && self.m_persistentAssocStepCount == 0u
            && self.m_persistentAssocSubentityCount == 0u
            && exactOpaqueZeroTail;
        if (abbreviatedAc1027OrAc1032Prefix) {
            appendPrefixStatus(
                DRW_AssociativePrefixStatus::Kind::AcDbAssocActionBody,
                prefixStartBit,
                DRW_AssociativePrefixStatus::ParseStatus::Partial,
                self.m_classVersion, 0, 0, -1);
            self.m_prefixStatuses.back().m_sourceAssumption =
                version == DRW::AC1027
                ? "AC1027 class-version-2 source prefix [2,0,2,0,0] has a bounded two-bit BL-zero tail; ACadRust 0.6.8 consumes the tail as a flat scalar run without establishing its role"
                : "AC1032 class-version-2 source prefix [2,0,2,0,0] has a bounded two-bit BL-zero tail; ACadRust 0.6.8 consumes the tail as a flat scalar run without establishing its role";
        } else if (!readBodyCount(stepCount)
                   || !readBodyVector(self.m_persistentSteps, stepCount)) {
            appendPrefixStatus(
                DRW_AssociativePrefixStatus::Kind::AcDbAssocActionBody,
                currentObjectDwgBit(buf),
                DRW_AssociativePrefixStatus::ParseStatus::Partial,
                self.m_classVersion);
            return false;
        }
        // These source-matched prefixes end at the independently bounded
        // pre-handles region. Keep them partial and leave the disputed
        // trailing count undecoded; a DXF projection does not establish
        // the meaning of any remaining DWG bits.
        const bool abbreviatedAc1021Prefix = version == DRW::AC1021
            && classVersion == 2 && unknown0 == 0 && unknown2 == 2
            && self.m_persistentAssocSubentityCount == 0u
            && hasAbsentStringFooter
            && currentObjectDwgBit(buf) == bodyEndBit;
        const bool abbreviatedAc1024Prefix = version == DRW::AC1024
            && classVersion == 2 && unknown0 == 0 && unknown2 == 2
            && self.m_persistentAssocSubentityCount == 0u
            && stepCount == 2u
            && self.m_persistentSteps.size() == 2u
            && ((self.m_persistentAssocStepCount == 2u
                 && self.m_persistentSteps[0] == 1u
                 && self.m_persistentSteps[1] == 2u)
                || (self.m_persistentAssocStepCount == 4u
                    && self.m_persistentSteps[0] == 3u
                    && self.m_persistentSteps[1] == 4u))
            && hasAbsentStringFooter
            && currentObjectDwgBit(buf) == bodyEndBit;
        const bool abbreviatedSourcePrefix = abbreviatedAc1021Prefix
            || abbreviatedAc1024Prefix;
        if (!abbreviatedAc1027OrAc1032Prefix
            && !abbreviatedSourcePrefix
            && (!readBodyCount(subentityCount)
                || !readBodyVector(self.m_persistentSubentityIds, subentityCount)))
            return false;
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
                self.m_classVersion, 0,
                self.m_persistentSteps.size()
                    + self.m_persistentSubentityIds.size(),
                abbreviatedSourcePrefix
                    ? -1 : static_cast<std::int32_t>(subentityCount));
        }
        if (abbreviatedSourcePrefix) {
            self.m_prefixStatuses.back().m_sourceAssumption = abbreviatedAc1024Prefix
                ? (self.m_persistentAssocStepCount == 4u
                    ? "AC1024 class-version-2 source prefix with association-step count 4 and steps [3,4] ends before the string-presence bit; final subentity count is not decoded"
                    : "AC1024 class-version-2 source prefix with steps [1,2] ends before the string-presence bit; final subentity count is not decoded")
                : "AC1021 class-version-2 source prefix ends before the string-presence bit; final subentity count is not decoded";
        }
    }
    // The manager's num_subents is a scalar-vector count, not the
    // repeated 330 handle count used by DXF. Do not consume hBuff here;
    // commonHandlesOk above owns that stream and publishes its owner,
    // reactors, and extension dictionary below.
    return true;
}

bool readAssocActionParameterPrefix(AssocFieldProbe& streams, DRW::Version version,
        const drw_detail::AssocObjectFrame& frame) {
    std::int32_t ignoredVersion = 0, ignoredAapVersion = 0;
    UTF8STRING ignoredName;
    return readBitShortWithinBody(&streams.body, version, frame.bodyEnd, ignoredVersion)
        && (version < DRW::AC1027
            || readBitLongWithinBody(&streams.body, version, frame.bodyEnd, ignoredAapVersion))
        && readVariableTextWithinBounds(&streams.body, streams.text(), version,
                                        frame.bodyEnd, frame.stringEnd, ignoredName);
}

template <typename ReadHandle>
bool readAssocActionParameters(DRW_AssociativeObject& self, DRW::Version version,
        dwgBuffer* buf, dwgBuffer* sBuf, dwgBuffer& hBuff,
        const drw_detail::AssocObjectFrame& frame, ReadHandle& readHandleTransactional) {
    if (self.m_recordName == "ACDBASSOCVERTEXACTIONPARAM") {
        const std::uint64_t prefixStartBit = currentObjectDwgBit(buf);
        AssocFieldProbe streams(buf, sBuf, hBuff);
        std::int32_t ignoredAapVersion = 0;
        std::int32_t dependencyClassVersion = 0;
        std::uint32_t dependencyHandle = 0;
        std::size_t decodedHandleCount = 0u;
        const auto readDependencyHandle = [&]() {
            if (!readHandleTransactional(&streams.handles, dependencyHandle))
                return false;
            ++decodedHandleCount;
            return true;
        };
        const bool prefixParsed = readAssocActionParameterPrefix(streams, version, frame);
        const std::uint64_t prefixEndBit = currentObjectDwgBit(&streams.body);
        const bool bodyParsed =
            prefixParsed
            && readBitLongWithinBody(&streams.body, version, frame.bodyEnd,
                                     ignoredAapVersion)
            && readDependencyHandle()
            && readBitLongWithinBody(&streams.body, version, frame.bodyEnd,
                                     dependencyClassVersion)
            && dependencyClassVersion >= 0
            && dependencyClassVersion
                   <= std::numeric_limits<std::uint16_t>::max()
            && read3BitDoubleWithinBody(&streams.body, version, frame.bodyEnd,
                                        self.m_point)
            && streams.body.isGood() && streams.text()->isGood()
            && streams.handles.isGood()
            && objectBodyFitsSize(currentObjectDwgBit(&streams.body),
                                  frame.bodyEnd)
            && objectBodyFitsSize(currentObjectDwgBit(streams.text()),
                                  frame.stringEnd);
        if (!bodyParsed)
            return false;

        streams.commit();
        self.m_actionParamPrefixParsed = true;
        self.m_singleDependencyActionParamParsed = true;
        self.m_dependencyHandle = dependencyHandle;
        self.m_classVersion = static_cast<std::uint16_t>(dependencyClassVersion);
        self.m_prefixStatuses.push_back(makeAssocPrefixStatus(
            DRW_AssociativePrefixStatus::Kind::AcDbAssocActionParam,
            prefixStartBit, prefixEndBit,
            DRW_AssociativePrefixStatus::ParseStatus::Complete,
            self.m_classVersion, decodedHandleCount, 0, 0));
    } else if (self.m_recordName == "ACDBASSOCOSNAPPOINTREFACTIONPARAM") {
        const std::uint64_t prefixStartBit = currentObjectDwgBit(buf);
        AssocFieldProbe streams(buf, sBuf, hBuff);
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
            if (!readHandleTransactional(&streams.handles, value))
                return false;
            ++decodedHandleCount;
            return true;
        };
        const bool prefixParsed = readAssocActionParameterPrefix(streams, version, frame)
            && readBitShortWithinBody(&streams.body, version, frame.bodyEnd,
                                      compoundClassVersion)
            && readBitShortWithinBody(&streams.body, version, frame.bodyEnd,
                                      compoundBs1)
            && readBitLongWithinBody(&streams.body, version, frame.bodyEnd,
                                     compoundParamCount)
            && isValidAssocCount(compoundParamCount)
            && static_cast<std::uint64_t>(compoundParamCount)
                   <= minimumHandleCountBudgetWithin(&streams.handles, frame.handleEnd);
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
            bodyParsed = readBitWithinBody(&streams.body, version, frame.bodyEnd,
                                           hasChildParam);
        if (bodyParsed && hasChildParam) {
            bodyParsed = readBitShortWithinBody(&streams.body, version,
                                                frame.bodyEnd,
                                                childStatus)
                && readBitLongWithinBody(&streams.body, version, frame.bodyEnd,
                                         childId);
            std::uint32_t ignoredHandle = 0;
            if (bodyParsed)
                bodyParsed = readDecodedHandle(ignoredHandle);
        }
        if (bodyParsed && childId != 0) {
            std::uint32_t ignoredHandle = 0;
            bodyParsed = readDecodedHandle(ignoredHandle)
                && readBitLongWithinBody(&streams.body, version, frame.bodyEnd,
                                         childTailValue)
                && readDecodedHandle(ignoredHandle);
        }
        bodyParsed = bodyParsed
            && readBitShortWithinBody(&streams.body, version, frame.bodyEnd,
                                      parsedStatus)
            && readRawCharWithinBody(&streams.body, version, frame.bodyEnd,
                                     parsedOsnapMode)
            && readBitDoubleWithinBody(&streams.body, version, frame.bodyEnd,
                                       parsedParameter)
            && streams.body.isGood() && streams.text()->isGood()
            && streams.handles.isGood()
            && objectBodyFitsSize(currentObjectDwgBit(&streams.body),
                                  frame.bodyEnd)
            && objectBodyFitsSize(currentObjectDwgBit(streams.text()),
                                  frame.stringEnd);
        if (!bodyParsed)
            return false;

        streams.commit();
        self.m_actionParamPrefixParsed = true;
        self.m_compoundActionParamParsed = true;
        self.m_status = parsedStatus;
        self.m_osnapMode = parsedOsnapMode;
        self.m_parameter = parsedParameter;
        self.m_prefixStatuses.push_back(makeAssocPrefixStatus(
            DRW_AssociativePrefixStatus::Kind::AcDbAssocActionParam,
            prefixStartBit, currentObjectDwgBit(&streams.body),
            DRW_AssociativePrefixStatus::ParseStatus::Complete,
            static_cast<std::uint16_t>(std::max(0, compoundClassVersion)),
            decodedHandleCount, 0, compoundParamCount));
        }
    return true;
}

struct AssocHandleReader {
    std::uint64_t end;
    bool operator()(dwgBuffer* input, std::uint32_t& ref) const {
        return readObjectHandleRefTransactional(input, ref, end);
    }
    bool operator()(dwgBuffer* input, std::uint32_t& ref,
                    std::uint8_t expectedCode, bool nullAllowed) const {
        if (input == nullptr || !input->isGood())
            return false;
        dwgBuffer probe = input->forkIndependent();
        dwgHandle parsed;
        if (!readBoundedObjectHandle(probe, 0u, false, parsed, end))
            return false;
        if (parsed.code != expectedCode && !(nullAllowed && parsed.ref == 0u)) {
            DRW_DBG("Associative handle role mismatch code/ref/expected=");
            DRW_DBG(static_cast<unsigned>(parsed.code)); DRW_DBG("/");
            DRW_DBG(parsed.ref); DRW_DBG("/");
            DRW_DBG(static_cast<unsigned>(expectedCode));
            DRW_DBG("\n");
            return false;
        }
        ref = parsed.ref;
        *input = probe;
        return true;
    }
};

struct AssocValue {
    using Variant = DRW_AssociativeObject::EvalVariantKind;
    std::int32_t code = 0;
    Variant kind = Variant::Unsupported;
    double real = 0;
    std::int32_t integer = 0;

    bool read(dwgBuffer& body, DRW::Version version, std::uint32_t end) {
        if (code == 40) {
            kind = Variant::Real;
            return readBitDoubleWithinBody(&body, version, end, real);
        }
        if (code == 90) {
            kind = Variant::Int32;
            return readBitLongWithinBody(&body, version, end, integer);
        }
        return false;
    }
};

struct AssocReader {
    using Prefix = DRW_AssociativePrefixStatus::Kind;
    using Status = DRW_AssociativePrefixStatus::ParseStatus;

    DRW_AssociativeObject& self;
    DRW::Version version;
    dwgBuffer *buf, *strings;
    dwgBuffer& handles;
    drw_detail::AssocObjectFrame& frame;
    std::uint32_t objectSize;
    AssocHandleReader readHandle;
    bool geomEdgeTailIncomplete = false;

    bool bodyFits(dwgBuffer* body, dwgBuffer* text, std::uint32_t end) const {
        return objectBodyFitsSize(currentObjectDwgBit(body), end)
            && objectBodyFitsSize(currentObjectDwgBit(text), frame.stringEnd);
    }
    bool valid(AssocTextProbe& probe, std::uint32_t end) const {
        return probe.body.isGood() && probe.text()->isGood()
            && bodyFits(&probe.body, probe.text(), end);
    }
    bool text(AssocTextProbe& probe, UTF8STRING& value) const {
        return readVariableTextWithinBounds(&probe.body, probe.text(), version,
                                            frame.bodyEnd, frame.stringEnd, value);
    }
    void status(Prefix kind, std::uint64_t start, Status result, std::uint16_t classVersion,
                size_t refs = 0, size_t values = 0, std::int32_t count = 0) {
        self.m_prefixStatuses.push_back(makeAssocPrefixStatus(
            kind, start, currentObjectDwgBit(buf), result, classVersion, refs, values, count));
    }

    template<class Refs>
    static bool reserveRefs(Refs& target, std::int32_t count) {
        const auto limit = static_cast<std::size_t>(std::numeric_limits<int>::max());
        if (!isValidAssocCount(count) || target.size() > limit
            || static_cast<std::size_t>(count) > limit - target.size())
            return false;
        return DRW::reserve(target, static_cast<int>(target.size() + static_cast<std::size_t>(count)));
    }

    // The legacy reader can retain a partial action list. Record overflow
    // and partial prefixes even when no subsequent fields can be decoded.
    bool legacyNetwork(std::uint64_t start) {
        std::int32_t ignored = 0, actions = 0, owned = 0;
        if (!readBitShortWithinBody(buf, version, frame.bodyEnd, ignored)
            || !readBitLongWithinBody(buf, version, frame.bodyEnd, self.m_actionIndex)
            || !readBitLongWithinBody(buf, version, frame.bodyEnd, actions))
            return false;
        const auto record = [&](Status result, size_t refs, std::int32_t count) {
            status(Prefix::AcDbAssocNetwork, start, result, self.m_classVersion, refs, 0, count);
            return true;
        };
        if (!isValidAssocCount(actions))
            return record(Status::BoundedCountOverflow, 0, actions);
        if (!reserveRefs(self.m_actions, actions))
            return record(Status::Partial, 0, actions);
        for (std::int32_t i = 0; i < actions; ++i) {
            DRW_AssociativeHandleRef ref;
            if (!readBitWithinBody(buf, version, frame.bodyEnd, ref.m_isOwned))
                return record(Status::Partial, 0, actions);
            ref.m_handle = readObjectHandleRef(&handles, frame.handleEnd);
            self.m_actions.push_back(ref);
        }
        if (!buf->isGood() || !handles.isGood())
            return record(Status::Partial, 0, actions);
        if (!readBitLongWithinBody(buf, version, frame.bodyEnd, owned))
            return false;
        if (!isValidAssocCount(owned))
            return record(Status::BoundedCountOverflow, self.m_actions.size(), owned);
        const bool reserved = reserveRefs(self.m_ownedActions, owned);
        if (reserved) {
            for (std::int32_t i = 0; i < owned; ++i)
                self.m_ownedActions.push_back(readObjectHandleRef(&handles, frame.handleEnd));
        }
        const bool complete = reserved && handles.isGood() && bodyFits(buf, strings, frame.bodyEnd);
        return record(prefixStatusFromGood(complete),
                      self.m_actions.size() + self.m_ownedActions.size(), actions);
    }

    bool network() {
        const auto start = currentObjectDwgBit(buf);
        if (version <= DRW::AC1018)
            return legacyNetwork(start);

        dwgBuffer body = *buf;
        dwgBuffer refs = handles;
        const auto end = frame.objectDataEnd;
        std::int32_t networkVersion = 0, index = 0, count = 0, ownedCount = 0;
        std::vector<DRW_AssociativeHandleRef> actions;
        std::vector<std::uint32_t> owned;
        const bool requireSoftPointer = version == DRW::AC1032 && self.m_classVersion == 2u;
        const bool requireRoles = requireSoftPointer
            || (version == DRW::AC1024 && self.m_classVersion == 1u);
        const auto fits = [&](std::int32_t n) {
            return static_cast<std::uint64_t>(n)
                <= minimumHandleCountBudgetWithin(&refs, frame.handleEnd);
        };
        bool complete = frame.bodyEndKnown
            && readBitShortWithinBody(&body, version, end, networkVersion)
            && readBitLongWithinBody(&body, version, end, index)
            && readBitLongWithinBody(&body, version, end, count)
            && isValidAssocCount(count) && countFitsObjectBody(&body, version, end, count, 1u)
            && fits(count) && DRW::reserve(actions, count);
        for (std::int32_t i = 0; complete && i < count; ++i) {
            DRW_AssociativeHandleRef ref;
            complete = readBitWithinBody(&body, version, end, ref.m_isOwned)
                && (requireRoles ? readHandle(&refs, ref.m_handle,
                        ref.m_isOwned ? DRW::DwgHardOwnership : DRW::DwgSoftPointer, true)
                    : readHandle(&refs, ref.m_handle));
            if (complete)
                actions.push_back(ref);
        }
        complete = complete && readBitLongWithinBody(&body, version, end, ownedCount)
            && isValidAssocCount(ownedCount) && fits(ownedCount) && DRW::reserve(owned, ownedCount);
        for (std::int32_t i = 0; complete && i < ownedCount; ++i) {
            std::uint32_t ref = 0;
            complete = requireSoftPointer ? readHandle(&refs, ref, DRW::DwgSoftPointer, true)
                                          : readHandle(&refs, ref);
            if (complete)
                owned.push_back(ref);
        }
        complete = complete && body.isGood() && refs.isGood()
            && objectBodyFitsSize(currentObjectDwgBit(&body), end);
        const auto result = makeAssocPrefixStatus(
            Prefix::AcDbAssocNetwork, start, currentObjectDwgBit(&body), prefixStatusFromGood(complete),
            self.m_classVersion, actions.size() + owned.size(), 0, count);
        if (complete) {
            *buf = body;
            handles = refs;
            // Only AC1024 qualifies for output. The observed AC1027 class 2
            // and AC1032 records also carry distinct network fields.
            if (version == DRW::AC1024 || version == DRW::AC1032
                || (version == DRW::AC1027 && self.m_classVersion == 2u)) {
                self.m_networkVersion = networkVersion;
                self.m_networkActionIndex = index;
                if (version == DRW::AC1024)
                    self.m_networkFieldsParsed = true;
            } else {
                self.m_actionIndex = index;
            }
            self.m_actions = std::move(actions);
            self.m_ownedActions = std::move(owned);
        }
        self.m_prefixStatuses.push_back(result);
        return complete;
    }

    bool geomDependency() {
        const auto start = currentObjectDwgBit(buf);
        AssocTextProbe probe(buf, strings);
        const auto end = frame.objectDataEnd;
        std::int32_t geomVersion = 0, classVersion = 0, index1 = 0, index2 = 0;
        bool enabled = false, compound = false, edgeTail = false;
        UTF8STRING name;
        if (!frame.bodyEndKnown || !readBitShortWithinBody(&probe.body, version, end, geomVersion)
            || !readBitWithinBody(&probe.body, version, end, enabled) || !text(probe, name))
            return false;
        // Only the observed AC1024 Edge class has the BS/BL/BL extension.
        // An incomplete extension retains the common prefix for diagnostics.
        if (version == DRW::AC1024 && name == "AcDbAssocEdgePersSubentId") {
            dwgBuffer edge = probe.body;
            edgeTail = readBitShortWithinBody(&edge, version, end, classVersion)
                && validVersion(classVersion)
                && readBitLongWithinBody(&edge, version, end, index1)
                && readBitLongWithinBody(&edge, version, end, index2)
                && readBitWithinBody(&edge, version, end, compound)
                && edge.isGood() && objectBodyFitsSize(currentObjectDwgBit(&edge), end);
            if (edgeTail)
                probe.body = edge;
            else
                geomEdgeTailIncomplete = true;
        }
        if ((!edgeTail && !readBitWithinBody(&probe.body, version, end, compound))
            || !valid(probe, end))
            return false;
        probe.commit();
        self.m_geomDependencyFieldsParsed = true;
        self.m_geomClassVersion = geomVersion;
        self.m_geomEnabled = enabled;
        self.m_geomPersistentSubentityClassName = std::move(name);
        if (edgeTail) {
            self.m_geomPersistentSubentityFieldsParsed = true;
            self.m_geomPersistentSubentityClassVersion = classVersion;
            self.m_geomPersistentSubentityIndex1 = index1;
            self.m_geomPersistentSubentityIndex2 = index2;
        }
        self.m_geomDependentOnCompoundObject = compound;
        status(Prefix::AcDbAssocGeomDependency, start, Status::Complete, self.m_geomClassVersion, 0, 4);
        return true;
    }

    static bool validVersion(std::int32_t value) {
        return value >= 0 && value <= std::numeric_limits<std::uint16_t>::max();
    }

    bool dimDependency() {
        const auto start = currentObjectDwgBit(buf);
        AssocTextProbe probe(buf, strings);
        const auto end = frame.bodyEndKnown ? frame.objectDataEnd : frame.bodyEnd;
        std::int32_t dependency = 0, base = 0, classVersion = 0;
        UTF8STRING name;
        const bool complete = (version <= DRW::AC1018 || frame.bodyEndKnown)
            && readBitShortWithinBody(&probe.body, version, end, dependency)
            && readBitShortWithinBody(&probe.body, version, end, base)
            && text(probe, name)
            && readBitShortWithinBody(&probe.body, version, end, classVersion)
            && validVersion(dependency) && validVersion(base) && validVersion(classVersion)
            && valid(probe, end);
        self.m_prefixStatuses.push_back(makeAssocPrefixStatus(
            Prefix::AcDbAssocDependencyBody, start, currentObjectDwgBit(complete ? &probe.body : buf),
            prefixStatusFromGood(complete), static_cast<std::uint16_t>(std::max(0, classVersion)),
            0, complete ? 4u : 0u, 0));
        if (!complete)
            return false;
        probe.commit();
        self.m_dependencyBodyVersion = static_cast<std::uint16_t>(dependency);
        self.m_dimBaseVersion = static_cast<std::uint16_t>(base);
        self.m_classVersion = static_cast<std::uint16_t>(classVersion);
        self.name = std::move(name);
        self.m_dimensionDependencyBodyParsed = true;
        DRW_DBG("ACDBASSOCDIMDEPENDENCYBODY span/handle/owner/versions/name=");
        DRW_DBG(start); DRW_DBG("/");
        DRW_DBG(currentObjectDwgBit(buf)); DRW_DBG("/");
        DRW_DBG(self.handle); DRW_DBG("/");
        DRW_DBG(frame.parent); DRW_DBG("/");
        DRW_DBG(self.m_dependencyBodyVersion); DRW_DBG("/");
        DRW_DBG(self.m_dimBaseVersion); DRW_DBG("/");
        DRW_DBG(self.m_classVersion); DRW_DBG("/");
        DRW_DBG(self.name.c_str()); DRW_DBG("\n");
        return true;
    }

    bool alignedDimension() {
        const auto start = currentObjectDwgBit(buf);
        dwgBuffer body = *buf, refs = handles;
        std::int32_t classVersion = 0, ignored = 0;
        std::uint32_t dependency = 0, rNode = 0, dNode = 0;
        const auto end = frame.bodyEndKnown ? frame.objectDataEnd : objectSize;
        const bool modern = version > DRW::AC1018;
        const bool complete = readBitShortWithinBody(&body, version, end, classVersion)
            && readHandle(&refs, dependency) && readBitLongWithinBody(&body, version, end, ignored)
            && readHandle(&refs, rNode) && readHandle(&refs, dNode) && body.isGood() && refs.isGood()
            && (!modern || (frame.bodyEndKnown && objectBodyFitsSize(currentObjectDwgBit(&body), end)));
        const auto result = makeAssocPrefixStatus(
            Prefix::AcDbAssocActionBody, start, currentObjectDwgBit(&body), prefixStatusFromGood(complete),
            static_cast<std::uint16_t>(std::max(0, classVersion)), 3, 0, 0);
        if (complete) {
            *buf = body;
            handles = refs;
            self.m_classVersion = static_cast<std::uint16_t>(classVersion);
            self.m_dependencyHandle = dependency;
            self.m_rNodeHandle = rNode;
            self.m_dNodeHandle = dNode;
        }
        self.m_prefixStatuses.push_back(result);
        return complete || !modern;
    }

    void valueDependency() {
        const auto start = currentObjectDwgBit(buf);
        AssocTextProbe probe(buf, strings);
        std::int32_t classVersion = 0;
        UTF8STRING name;
        AssocValue value;
        const auto end = frame.objectDataEnd;
        const bool complete = readBitShortWithinBody(&probe.body, version, end, classVersion)
            && classVersion == 0 && text(probe, name) && name.size() <= kMaxCadValueBytes
            && readBitShortWithinBody(&probe.body, version, end, value.code)
            && value.read(probe.body, version, end) && std::isfinite(value.real) && valid(probe, end);
        if (complete) {
            probe.commit();
            self.m_valueDependencyFieldsParsed = true;
            self.m_valueDependencyClassVersion = classVersion;
            self.m_valueDependencyName = std::move(name);
            self.m_valueDependencyValueCode = value.code;
            self.m_valueDependencyValueKind = value.kind;
            self.m_valueDependencyValueReal = value.real;
            self.m_valueDependencyValueInt32 = value.integer;
        }
        status(Prefix::AcDbAssocValueDependency, start, complete ? Status::Complete : Status::Missing,
               static_cast<std::uint16_t>(classVersion), 0, 3u, complete ? value.code : 0);
    }

    bool variableText(AssocTextProbe& probe, UTF8STRING& value) const {
        // Some AC1024 records omit the final empty t78 string.
        if (currentObjectDwgBit(probe.text()) == frame.stringEnd) {
            value.clear();
            return true;
        }
        dwgBuffer length = probe.text()->forkIndependent();
        std::int32_t units = 0;
        return readBitShortWithinBody(&length, version, frame.stringEnd, units)
            && units >= 0 && static_cast<std::uint64_t>(units) <= kMaxCadValueBytes / 2u
            && text(probe, value);
    }

    // The observed suffix is BS(0) or BS(1), BS(0) plus one hard-owned
    // child. Preserve an observed marker even if the rest is incomplete.
    struct VariableSuffix {
        std::int32_t count = 0, marker = 0;
        bool present = false;
        std::vector<DRW_AssociativeHandleRef> dependencies;
    };
    bool variableSuffix(AssocTextProbe& probe, VariableSuffix& suffix) {
        dwgBuffer body = probe.body, refs = handles;
        std::int32_t size = 0;
        if (!readBitShortWithinBody(&body, version, frame.objectDataEnd, size)
            || (size != 0 && size != 1))
            return false;
        if (size == 1) {
            suffix.present = true;
            if (!readBitShortWithinBody(&body, version, frame.objectDataEnd, suffix.marker)
                || suffix.marker != 0)
                return false;
        }
        if (currentObjectDwgBit(&body) != frame.objectDataEnd)
            return false;
        if (size == 1) {
            dwgHandle child;
            if (!readBoundedObjectHandle(refs, self.handle, false, child, frame.handleEnd)
                || child.code != DRW::DwgHardOwnership || !child.ref || child.ref == DRW::NoHandle)
                return false;
            suffix.dependencies.push_back({true, child.ref});
        }
        if (!consumeObjectHandleAlignmentPaddingWithinBounds(&refs, frame.handleEnd))
            return false;
        suffix.count = size;
        probe.body = body;
        handles = refs;
        return consumeZeroPaddingWithinBounds(&probe.body, frame.objectDataEnd, 7u)
            && consumeZeroPaddingWithinBounds(probe.text(), frame.stringEnd, 7u);
    }

    void variable() {
        const auto start = currentObjectDwgBit(buf);
        std::int32_t classVersion = 0;
        VariableSuffix suffix;
        bool fields = false, complete = false;
        if (version == DRW::AC1024 && frame.bodyEndKnown) {
            AssocTextProbe probe(buf, strings);
            UTF8STRING name, expression, evaluator, description, t78;
            AssocValue value;
            bool hasT78 = false, b290 = false;
            const auto end = frame.objectDataEnd;
            fields = readBitLongWithinBody(&probe.body, version, end, classVersion)
                && classVersion >= 0 && classVersion <= 2
                && variableText(probe, name) && variableText(probe, expression)
                && variableText(probe, evaluator) && variableText(probe, description)
                && readSBitShortWithinBody(&probe.body, version, end, value.code)
                && value.read(probe.body, version, end)
                && readBitWithinBody(&probe.body, version, end, hasT78)
                && variableText(probe, t78) && readBitWithinBody(&probe.body, version, end, b290)
                && valid(probe, end);
            if (fields) {
                complete = variableSuffix(probe, suffix);
                probe.commit();
                self.m_associativeVariableFieldsParsed = true;
                self.m_associativeVariableWireComplete = complete;
                self.m_variableOwnedDependenciesParsed = complete;
                self.m_variableOwnedDependencies = std::move(suffix.dependencies);
                self.m_variableSuffixMarkerPresent = suffix.present;
                self.m_variableSuffixMarker = suffix.marker;
                self.m_variableClassVersion = classVersion;
                self.m_variableName = std::move(name);
                self.m_variableExpression = std::move(expression);
                self.m_variableEvaluator = std::move(evaluator);
                self.m_variableDescription = std::move(description);
                self.m_variableValueParsed = true;
                self.m_variableValueCode = value.code;
                self.m_variableValueKind = value.kind;
                self.m_variableValueReal = value.real;
                self.m_variableValueInt32 = value.integer;
                self.m_variableHasT78 = hasT78;
                self.m_variableT78 = std::move(t78);
                self.m_variableB290 = b290;
            }
        }
        const auto result = complete ? Status::Complete : (fields ? Status::Partial : Status::Missing);
        status(Prefix::AcDbAssocVariable, start, result, static_cast<std::uint16_t>(classVersion),
               complete ? suffix.count : 0u, fields ? 10u : 0u, complete ? suffix.count : 0);
    }

    void finishDependency() {
        if (version != DRW::AC1024 || !self.m_dependencyFieldsParsed || !frame.bodyEndKnown)
            return;
        const bool value = self.m_recordName == "ACDBASSOCVALUEDEPENDENCY";
        const bool bodyComplete = (value ? self.m_valueDependencyFieldsParsed : !geomEdgeTailIncomplete)
            && consumeZeroPaddingWithinBounds(buf, frame.objectDataEnd, 7u);
        const bool textComplete = (!value || self.m_valueDependencyFieldsParsed)
            && consumeZeroPaddingWithinBounds(strings, frame.stringEnd, 7u);
        // ODA §20.1 includes final byte alignment in the R2010+ handle size.
        const bool refsComplete = consumeObjectHandleAlignmentPaddingWithinBounds(
            &handles, frame.handleEnd);
        self.m_dependencyWireComplete = self.m_dependencyWireComplete
            && bodyComplete && textComplete && refsComplete;
    }

    ConstraintGroupResult read(DRW_ConstraintGroupCandidate* candidate, bool* parsed) {
        using Result = ConstraintGroupResult;
        const auto action = [&]() {
            return readAssocActionFields(self, version, buf, strings, handles, frame, readHandle);
        };
        const auto dependency = [&]() {
            return readAssocDependencyFields(self, version, buf, strings, handles, frame, readHandle);
        };
        const auto fits = [&]() { return bodyFits(buf, strings, frame.bodyEnd); };
        const auto suffix = [&](const char* ending) {
            const std::string tail(ending);
            const auto& name = self.m_recordName;
            return name.size() >= tail.size()
                && name.compare(name.size() - tail.size(), tail.size(), tail) == 0;
        };

        // Prefer the verified exact class layouts. For other subclasses
        // retain the known common prefix and preserve the opaque remainder.
        const auto& name = self.m_recordName;
        if (name == "ACDBASSOCNETWORK") {
            if (!action() || !network())
                return Result::Failure;
        } else if (name == "ACDBASSOCGEOMDEPENDENCY") {
            if (!dependency() || !geomDependency())
                return Result::Failure;
        } else if (name == "ACDBASSOCDIMDEPENDENCYBODY" || name == "ASSOCDIMDEPENDENCYBODY") {
            if (!dimDependency())
                return Result::Failure;
        } else if (name == "ACDBASSOCALIGNEDDIMACTIONBODY") {
            if (!alignedDimension())
                return Result::Failure;
        } else if (name == "ACDBASSOCVERTEXACTIONPARAM" || name == "ACDBASSOCOSNAPPOINTREFACTIONPARAM") {
            if (!readAssocActionParameters(self, version, buf, strings, handles, frame, readHandle))
                return Result::Failure;
        } else if (name == "ACDBPERSSUBENTMANAGER") {
            const auto append = [&](auto... args) { status(args...); };
            if (!readAssocPersSubentManager(self, version, buf, strings, objectSize, frame, fits, append))
                return Result::Failure;
        } else if (name == "ACDBASSOC2DCONSTRAINTGROUP"
                   && (version == DRW::AC1024 || version == DRW::AC1032)) {
            return readConstraintGroupBody(self, version, buf, strings, handles, frame,
                                           candidate, parsed, action, readHandle);
        } else if (suffix("ACTIONPARAM")) {
            const auto start = currentObjectDwgBit(buf);
            self.m_actionParamPrefixParsed = skipAssocActionParamPrefix(
                version, buf, strings, frame.bodyEnd, objectSize);
            status(Prefix::AcDbAssocActionParam, start,
                   prefixStatusFromGood(self.m_actionParamPrefixParsed && fits()), self.m_classVersion);
        } else if (suffix("DEPENDENCY")) {
            if (!dependency())
                return Result::Failure;
            if (version == DRW::AC1024 && name == "ACDBASSOCVALUEDEPENDENCY" && frame.bodyEndKnown)
                valueDependency();
        } else if (name == "ACDBASSOCVARIABLE") {
            if (!action())
                return Result::Failure;
            variable();
        } else if (suffix("ACTION") || suffix("NETWORK") || suffix("VARIABLE")
                   || name.find("2DCONSTRAINTGROUP") != std::string::npos) {
            if (!action())
                return Result::Failure;
        } else {
            status(Prefix::AcDbAssocActionBody, currentObjectDwgBit(buf),
                   Status::Missing, self.m_classVersion);
        }
        return Result::Continue;
    }
};

} // namespace

bool DRW_AssociativeObject::parseDwgConstraintCandidate(
        DRW::Version version, dwgBuffer *buf, std::uint32_t bs,
        DRW_ConstraintGroupCandidate* candidate, bool* candidateParsed) {
    if (candidateParsed != nullptr)
        *candidateParsed = false;
    const auto fail = drw_detail::makeDwgObjectParseFailure(
        buf, [this]() { reset(); });
    if (buf == nullptr)
        return fail();
    try {
        reset();
        dwgBuffer sBuff = *buf;
        dwgBuffer *sBuf = version > DRW::AC1018 ? &sBuff : buf;
        const bool ret = DRW_TableEntry::parseDwg(version, buf, sBuf, bs);
        DRW_DBG("\n***************************** parsing ACDBASSOC shell *******************\n");
        if (!ret)
            return fail();

        dwgBuffer hBuff = *buf;
        drw_detail::AssocObjectFrame frame;
        if (!drw_detail::readAssocObjectFrame(frame, version, buf, sBuf, hBuff,
                                             objSize, bs, handle, numReactors, xDictFlag))
            return fail();
        AssocReader reader{*this, version, buf, sBuf, hBuff, frame, objSize, {frame.handleEnd}};
        const auto result = reader.read(candidate, candidateParsed);
        if (result == ConstraintGroupResult::Failure)
            return fail();
        if (result == ConstraintGroupResult::Complete)
            return true;
        reader.finishDependency();
        if (frame.commonHandlesOk) {
            parentHandle = frame.parent;
            reactorHandles = std::move(frame.reactors);
            xDictHandle = frame.xdict;
        }
        if (m_recordName == "ACDBASSOC2DCONSTRAINTGROUP") {
            DRW_DBG("ACDBASSOC2DCONSTRAINTGROUP handles parent/owningNetwork/actions=");
            DRW_DBG(parentHandle); DRW_DBG("/");
            DRW_DBG(m_owningNetworkHandle); DRW_DBG("/");
            DRW_DBG(m_constraintActions.size()); DRW_DBG("\n");
        } else if (m_recordName == "ACDBASSOCNETWORK") {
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
        return true;
    } catch (...) {
        return fail();
    }
}
