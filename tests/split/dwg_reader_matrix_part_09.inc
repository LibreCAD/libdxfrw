#line 16271 "tests/dwg_reader_matrix_tests.cpp"
namespace {
bool testAssocConstraintGroupGeneratedBaseAndInline(TestContext& t) {
    using namespace associative_constraint_group_test;
    constexpr std::uint16_t classNumber = 602u;
    constexpr std::uint32_t sourceHandle = 0xA100u;
    constexpr std::uint32_t sentinelHandle = 0xA101u;
    Options source;
    source.classNumber = classNumber;
    source.handle = sourceHandle;
    Options sentinel;
    sentinel.classNumber = classNumber;
    sentinel.handle = sentinelHandle;
    sentinel.actions.clear();
    sentinel.nodes.clear();

    Frame sourceObject;
    Frame sentinelObject;
    std::vector<std::uint8_t> sourceFrame;
    std::vector<std::uint8_t> sentinelFrame;
    const bool built = makeFrame(source, sourceObject)
        && wrapFrame(sourceObject, sourceFrame)
        && makeFrame(sentinel, sentinelObject)
        && wrapFrame(sentinelObject, sentinelFrame);
    t.expect(built,
             "AC1024 constraint-group input and sentinel are generated from scratch");
    if (!built)
        return false;

    const auto sentinelOffset =
        static_cast<std::uint32_t>(sourceFrame.size());
    std::vector<std::uint8_t> bytes = sourceFrame;
    bytes.insert(bytes.end(), sentinelFrame.begin(), sentinelFrame.end());
    AssociativeConstraintGroupDispatchReader reader(bytes, classNumber);
    PersistentManagerDispatchSink sink;
    const bool read = reader.readObjects(bytes,
        {{sourceHandle, 0u, 0u},
         {sentinelHandle, sentinelOffset, 1u}}, sink);
    const auto parsed = std::find_if(
        sink.typed.begin(), sink.typed.end(),
        [sourceHandle](const DRW_AssociativeObject& value) {
            return value.handle == sourceHandle;
        });
    const auto parsedSentinel = std::find_if(
        sink.typed.begin(), sink.typed.end(),
        [sentinelHandle](const DRW_AssociativeObject& value) {
            return value.handle == sentinelHandle;
        });
    const bool groupMatches = parsed != sink.typed.end()
        && parsed->m_recordName == "ACDBASSOC2DCONSTRAINTGROUP"
        && parsed->m_classVersion == 1u
        && parsed->m_constraintGroupBodyParsed
        && parsed->m_constraintGroupVersion == source.groupVersion
        && parsed->m_constraintGroupFlag == source.groupFlag
        && parsed->m_constraintWorkplane[0].x == 0.0
        && parsed->m_constraintWorkplane[1].x == 1.0
        && parsed->m_constraintWorkplane[2].y == 1.0
        && parsed->m_constraintGroupReference == source.groupReference
        && parsed->m_constraintActionsParsed
        && parsed->m_constraintActions == source.actions
        && parsed->m_constraintNextNodeIdRead
        && parsed->m_constraintNextNodeId == source.nextNodeId
        && parsed->m_constraintNodeCount == 0
        && parsed->m_constraintNodesParsed
        && parsed->m_constraintNodes.empty()
        && parsed->m_prefixStatuses.size() == 2u
        && parsed->m_prefixStatuses.back().m_kind
               == DRW_AssociativePrefixStatus::Kind::AcDbAssoc2dConstraintGroup
        && parsed->m_prefixStatuses.back().m_status
               == DRW_AssociativePrefixStatus::ParseStatus::Complete
        && parsed->m_prefixStatuses.back().m_decodedHandleCount == 2u
        && parsed->m_prefixStatuses.back().m_decodedCountValue == 0
        && parsedSentinel != sink.typed.end()
        && parsedSentinel->m_constraintGroupBodyParsed
        && parsedSentinel->m_constraintActions.empty()
        && sink.raw.size() == 2u && reader.objectFailures() == 0u;
    t.expect(read && groupMatches,
             "AC1024 version-2 constraint-group fixed fields, action roles, node-ID seed and empty-node boundary decode exactly");
    if (!groupMatches)
        std::cerr << "AC1024 associative constraint-group generated profile failed: read="
                  << read << " typed=" << sink.typed.size()
                  << " raw=" << sink.raw.size()
                  << " failures=" << reader.objectFailures()
                  << " sourceFound=" << (parsed != sink.typed.end());
    if (!groupMatches && parsed != sink.typed.end()) {
        std::cerr << " bodyParsed=" << parsed->m_constraintGroupBodyParsed
                  << " version=" << parsed->m_constraintGroupVersion
                  << " actions=" << parsed->m_constraintActions.size()
                  << " nodeCount=" << parsed->m_constraintNodeCount
                  << " statuses=" << parsed->m_prefixStatuses.size();
        if (!parsed->m_prefixStatuses.empty())
            std::cerr << " lastStatus=" << static_cast<int>(
                parsed->m_prefixStatuses.back().m_status)
                      << " decodedHandles=" << parsed->m_prefixStatuses.back()
                          .m_decodedHandleCount
                      << " decodedCount=" << parsed->m_prefixStatuses.back()
                          .m_decodedCountValue;
        std::cerr << '\n';
    } else if (!groupMatches) {
        std::cerr << '\n';
    }

    Options inlineVersion2;
    inlineVersion2.classNumber = classNumber;
    inlineVersion2.handle = sourceHandle;
    inlineVersion2.groupVersion = 2;
    inlineVersion2.nextNodeId = 25;
    inlineVersion2.actions.clear();
    Node constrainedLine;
    constrainedLine.id = 1;
    constrainedLine.status = 3u;
    constrainedLine.connections = {4};
    constrainedLine.className = "AcConstrainedBoundedLine";
    constrainedLine.geometryDependencyHandle = 0xA500u;
    constrainedLine.geometryNodeId = 0;
    constrainedLine.point = DRW_Coord(0.0, 0.0, 0.0);
    constrainedLine.direction = DRW_Coord(1.0, 0.0, 0.0);
    constrainedLine.hasBoundedLineBody = true;
    constrainedLine.startPoint = DRW_Coord(0.0, 0.0, 0.0);
    constrainedLine.endPoint = DRW_Coord(1.0, 0.0, 0.0);
    Node fixedConstraint;
    fixedConstraint.id = 4;
    fixedConstraint.status = 7u;
    fixedConstraint.connections = {1};
    fixedConstraint.className = "AcFixedConstraint";
    fixedConstraint.ownerId = 1;
    fixedConstraint.hasGeometricalBody = true;
    fixedConstraint.hasActiveFlag = true;
    fixedConstraint.isActive = true;
    Node distanceConstraint;
    distanceConstraint.id = 9;
    distanceConstraint.status = 11u;
    distanceConstraint.className = "AcDistanceConstraint";
    distanceConstraint.ownerId = 4;
    distanceConstraint.hasDistanceBody = true;
    distanceConstraint.hasActiveFlag = true;
    distanceConstraint.isActive = true;
    distanceConstraint.directionType = 0u;
    distanceConstraint.valueDependencyHandle = 0xA501u;
    distanceConstraint.dimensionDependencyHandle = 0xA502u;
    Node radiusConstraint;
    radiusConstraint.id = 12;
    radiusConstraint.status = 12u;
    radiusConstraint.className = "AcRadiusDiameterConstraint";
    radiusConstraint.ownerId = 4;
    radiusConstraint.hasRadiusDiameterBody = true;
    radiusConstraint.hasActiveFlag = true;
    radiusConstraint.isActive = false;
    radiusConstraint.radiusDiameterMode = 1u;
    radiusConstraint.valueDependencyHandle = 0xA503u;
    radiusConstraint.dimensionDependencyHandle = 0xA504u;
    Node verticalConstraint;
    verticalConstraint.id = 15;
    verticalConstraint.status = 15u;
    verticalConstraint.className = "AcVerticalConstraint";
    verticalConstraint.ownerId = 4;
    verticalConstraint.hasVerticalBody = true;
    verticalConstraint.hasDatumLineIndex = true;
    verticalConstraint.datumLineIndex = 2;
    verticalConstraint.hasActiveFlag = true;
    verticalConstraint.isActive = true;
    Node horizontalConstraint;
    horizontalConstraint.id = 18;
    horizontalConstraint.status = 18u;
    horizontalConstraint.className = "AcHorizontalConstraint";
    horizontalConstraint.ownerId = 4;
    horizontalConstraint.hasHorizontalBody = true;
    horizontalConstraint.hasDatumLineIndex = true;
    horizontalConstraint.datumLineIndex = 3;
    horizontalConstraint.hasActiveFlag = true;
    horizontalConstraint.isActive = false;
    inlineVersion2.nodes = {constrainedLine, fixedConstraint,
                            distanceConstraint, radiusConstraint,
                            verticalConstraint, horizontalConstraint};
    Frame inlineObject;
    Frame inlineSentinelObject;
    std::vector<std::uint8_t> inlineFrame;
    std::vector<std::uint8_t> inlineSentinelFrame;
    const bool inlineBuilt = makeFrame(inlineVersion2, inlineObject)
        && wrapFrame(inlineObject, inlineFrame)
        && makeFrame(sentinel, inlineSentinelObject)
        && wrapFrame(inlineSentinelObject, inlineSentinelFrame);
    t.expect(inlineBuilt,
             "AC1024 version-2 inline nodes and following object are generated from scratch");
    if (inlineBuilt) {
        const auto inlineSentinelOffset =
            static_cast<std::uint32_t>(inlineFrame.size());
        std::vector<std::uint8_t> inlineBytes = inlineFrame;
        inlineBytes.insert(inlineBytes.end(), inlineSentinelFrame.begin(),
                           inlineSentinelFrame.end());
        AssociativeConstraintGroupDispatchReader inlineReader(
            inlineBytes, classNumber);
        PersistentManagerDispatchSink inlineSink;
        const bool inlineRead = inlineReader.readObjects(inlineBytes,
            {{sourceHandle, 0u, 0u},
             {sentinelHandle, inlineSentinelOffset, 1u}}, inlineSink);
        const auto inlineParsed = std::find_if(
            inlineSink.typed.begin(), inlineSink.typed.end(),
            [sourceHandle](const DRW_AssociativeObject& value) {
                return value.handle == sourceHandle;
            });
        const auto inlineNext = std::find_if(
            inlineSink.typed.begin(), inlineSink.typed.end(),
            [sentinelHandle](const DRW_AssociativeObject& value) {
                return value.handle == sentinelHandle;
            });
        const DRW_AssociativeObject inlineCopy =
            inlineParsed == inlineSink.typed.end()
                ? DRW_AssociativeObject()
                : *inlineParsed;
        const bool inlineMatches = inlineRead
            && inlineReader.objectFailures() == 0u
            && inlineParsed != inlineSink.typed.end()
            && inlineParsed->m_constraintGroupBodyParsed
            && inlineParsed->m_constraintGroupVersion == 2
            && inlineParsed->m_constraintNextNodeId == 25
            && inlineParsed->m_constraintNodeCount == 6
            && inlineParsed->m_constraintNodesParsed
            && inlineParsed->m_constraintNodes.size() == 6u
            && inlineParsed->m_constraintNodes[0].m_hasStatus
            && inlineParsed->m_constraintNodes[0].m_status == 3u
            && inlineParsed->m_constraintNodes[0].m_nodeId == 1
            && inlineParsed->m_constraintNodes[0].m_connections
                   == std::vector<std::int32_t>{4}
            && inlineParsed->m_constraintNodes[0].m_dataKind
                   == DRW_AssociativeConstraintNode::DataKind::BoundedLine
            && inlineParsed->m_constraintNodes[0].m_geometryDependencyHandle
                   == 0xA500u
            && inlineParsed->m_constraintNodes[1].m_hasStatus
            && inlineParsed->m_constraintNodes[1].m_status == 7u
            && inlineParsed->m_constraintNodes[1].m_nodeId == 4
            && inlineParsed->m_constraintNodes[1].m_connections
                   == std::vector<std::int32_t>{1}
            && inlineParsed->m_constraintNodes[1].m_dataKind
                   == DRW_AssociativeConstraintNode::DataKind::Geometrical
            && inlineParsed->m_constraintNodes[1].m_ownerId == 1
            && inlineParsed->m_constraintNodes[1].m_hasActiveFlag
            && inlineParsed->m_constraintNodes[1].m_isActive
            && inlineParsed->m_constraintNodes[2].m_hasStatus
            && inlineParsed->m_constraintNodes[2].m_status == 11u
            && inlineParsed->m_constraintNodes[2].m_dataKind
                   == DRW_AssociativeConstraintNode::DataKind::Distance
            && inlineParsed->m_constraintNodes[2].m_hasActiveFlag
            && inlineParsed->m_constraintNodes[2].m_isActive
            && inlineParsed->m_constraintNodes[2].m_hasValueDependencyHandle
            && inlineParsed->m_constraintNodes[2].m_valueDependencyHandle
                   == 0xA501u
            && inlineParsed->m_constraintNodes[2].m_valueDependencyCode
                   == DRW::DwgHardPointer
            && inlineParsed->m_constraintNodes[2].m_hasDimensionDependencyHandle
            && inlineParsed->m_constraintNodes[2].m_dimensionDependencyHandle
                   == 0xA502u
            && inlineParsed->m_constraintNodes[2].m_dimensionDependencyCode
                   == DRW::DwgHardPointer
            && inlineParsed->m_constraintNodes[2].m_directionType == 0u
            && !inlineParsed->m_constraintNodes[2].m_hasDistance
            && inlineParsed->m_constraintNodes[3].m_hasStatus
            && inlineParsed->m_constraintNodes[3].m_status == 12u
            && inlineParsed->m_constraintNodes[3].m_dataKind
                   == DRW_AssociativeConstraintNode::DataKind::RadiusDiameter
            && inlineParsed->m_constraintNodes[3].m_hasActiveFlag
            && !inlineParsed->m_constraintNodes[3].m_isActive
            && inlineParsed->m_constraintNodes[3].m_hasValueDependencyHandle
            && inlineParsed->m_constraintNodes[3].m_valueDependencyHandle
                   == 0xA503u
            && inlineParsed->m_constraintNodes[3].m_valueDependencyCode
                   == DRW::DwgHardPointer
            && inlineParsed->m_constraintNodes[3].m_dimensionDependencyHandle
                   == 0xA504u
            && inlineParsed->m_constraintNodes[3].m_dimensionDependencyCode
                   == DRW::DwgHardPointer
            && inlineParsed->m_constraintNodes[3].m_radiusDiameterMode == 1u
            && inlineParsed->m_constraintNodes[4].m_hasStatus
            && inlineParsed->m_constraintNodes[4].m_status == 15u
            && inlineParsed->m_constraintNodes[4].m_dataKind
                   == DRW_AssociativeConstraintNode::DataKind::Vertical
            && inlineParsed->m_constraintNodes[4].m_hasActiveFlag
            && inlineParsed->m_constraintNodes[4].m_isActive
            && inlineParsed->m_constraintNodes[4].m_datumLineIndex == 2
            && inlineParsed->m_constraintNodes[5].m_hasStatus
            && inlineParsed->m_constraintNodes[5].m_status == 18u
            && inlineParsed->m_constraintNodes[5].m_dataKind
                   == DRW_AssociativeConstraintNode::DataKind::Horizontal
            && inlineParsed->m_constraintNodes[5].m_hasActiveFlag
            && !inlineParsed->m_constraintNodes[5].m_isActive
            && inlineParsed->m_constraintNodes[5].m_datumLineIndex == 3
            && inlineCopy.m_constraintNodes.size() == 6u
            && inlineCopy.m_constraintNodes[0].m_status == 3u
            && inlineCopy.m_constraintNodes[1].m_isActive
            && inlineCopy.m_constraintNodes[2].m_isActive
            && !inlineCopy.m_constraintNodes[3].m_isActive
            && inlineCopy.m_constraintNodes[4].m_isActive
            && !inlineCopy.m_constraintNodes[5].m_isActive
            && inlineNext != inlineSink.typed.end()
            && inlineSink.raw.size() == 2u;
        t.expect(inlineMatches,
                 "AC1024 version-2 inline status and active fields decode across geometric, distance, radius, vertical, and horizontal bodies with exact following-frame recovery");

        Options truncatedInline = inlineVersion2;
        truncatedInline.nodes[1].hasActiveFlag = false;
        Frame truncatedObject;
        std::vector<std::uint8_t> truncatedFrame;
        const bool truncatedBuilt = makeFrame(truncatedInline,
                                              truncatedObject)
            && wrapFrame(truncatedObject, truncatedFrame);
        t.expect(truncatedBuilt,
                 "AC1024 version-2 missing-active-bit control is generated from scratch");
        if (truncatedBuilt) {
            const auto nextOffset =
                static_cast<std::uint32_t>(truncatedFrame.size());
            std::vector<std::uint8_t> truncatedBytes = truncatedFrame;
            truncatedBytes.insert(truncatedBytes.end(), inlineSentinelFrame.begin(),
                                  inlineSentinelFrame.end());
            AssociativeConstraintGroupDispatchReader truncatedReader(
                truncatedBytes, classNumber);
            PersistentManagerDispatchSink truncatedSink;
            const bool truncatedRead = truncatedReader.readObjects(
                truncatedBytes,
                {{sourceHandle, 0u, 0u}, {sentinelHandle, nextOffset, 1u}},
                truncatedSink);
            const auto rejected = std::find_if(
                truncatedSink.typed.begin(), truncatedSink.typed.end(),
                [sourceHandle](const DRW_AssociativeObject& value) {
                    return value.handle == sourceHandle;
                });
            const auto recovered = std::find_if(
                truncatedSink.typed.begin(), truncatedSink.typed.end(),
                [sentinelHandle](const DRW_AssociativeObject& value) {
                    return value.handle == sentinelHandle;
                });
            t.expect(truncatedRead && truncatedReader.objectFailures() == 0u
                         && rejected != truncatedSink.typed.end()
                         && !rejected->m_constraintGroupBodyParsed
                         && recovered != truncatedSink.typed.end()
                         && truncatedSink.raw.size() == 2u,
                     "AC1024 version-2 missing active bit stays raw-only and does not consume the following object");
        }
    }

    return true;
}

void testAssocConstraintGroupGeneratedProfile00(TestContext& t) {
    using namespace associative_constraint_group_test;
    constexpr std::uint16_t classNumber = 602u;
    constexpr std::uint32_t sourceHandle = 0xA100u;
    constexpr std::uint32_t sentinelHandle = 0xA101u;
    Options sentinel;
    sentinel.classNumber = classNumber;
    sentinel.handle = sentinelHandle;
    sentinel.actions.clear();
    sentinel.nodes.clear();
    for (int profileMode = 0; profileMode < 8; ++profileMode) {
        Options profile;
        profile.classNumber = classNumber;
        profile.handle = sourceHandle;
        profile.actions.clear();
        profile.nodes.clear();
        if (profileMode == 0)
            profile.declaredActionCount = 100001;
        else if (profileMode == 1) {
            profile.groupVersion = 0;
            profile.nextNodeId = 523;
            profile.nodes = {{456, 0u, -1, {427, 433},
                              "AcEqualLengthConstraint", 0, true, true}};
        } else if (profileMode == 2 || profileMode == 3) {
            profile.groupVersion = 0;
            profile.nextNodeId = 523;
            if (profileMode == 3)
                profile.declaredNodeCount = 100001;
        } else if (profileMode == 4) {
            profile.nextNodeId = 523;
        } else if (profileMode == 5) {
            profile.groupVersion = 0;
            profile.nextNodeId = -1;
        } else if (profileMode == 6) {
            profile.groupVersion = 0;
            profile.nextNodeId = 523;
            profile.nodes = {{457, 0u, -1, {456},
                              "AcUnknownConstraint", 0, false, false}};
        } else {
            profile.groupVersion = 0;
            profile.nextNodeId = 523;
            profile.nodes = {{458, 0u, -1, {456},
                              std::string(257u, 'X'), 0, false, false}};
        }
        Frame profileObject;
        Frame nextObject;
        std::vector<std::uint8_t> profileFrame;
        std::vector<std::uint8_t> nextFrame;
        const bool profileBuilt = makeFrame(profile, profileObject)
            && wrapFrame(profileObject, profileFrame)
            && makeFrame(sentinel, nextObject)
            && wrapFrame(nextObject, nextFrame);
        t.expect(profileBuilt,
                 "AC1024 constraint-group profiles are generated from scratch");
        if (!profileBuilt)
            continue;
        const auto nextOffset = static_cast<std::uint32_t>(profileFrame.size());
        std::vector<std::uint8_t> profileBytes = profileFrame;
        profileBytes.insert(profileBytes.end(), nextFrame.begin(),
                            nextFrame.end());
        AssociativeConstraintGroupDispatchReader profileReader(
            profileBytes, classNumber);
        PersistentManagerDispatchSink profileSink;
        const bool profileRead = profileReader.readObjects(profileBytes,
            {{sourceHandle, 0u, 0u}, {sentinelHandle, nextOffset, 1u}},
            profileSink);
        const auto partialSource = std::find_if(
            profileSink.typed.begin(), profileSink.typed.end(),
            [sourceHandle](const DRW_AssociativeObject& value) {
                return value.handle == sourceHandle;
            });
        const auto partialRaw = std::find_if(
            profileSink.raw.begin(), profileSink.raw.end(),
            [sourceHandle](const DRW_UnsupportedObject& value) {
                return value.m_handle == sourceHandle;
            });
        const bool completeProfile = profileMode == 1 || profileMode == 2;
        const auto expectedStatus = profileMode == 0 || profileMode == 3
            ? DRW_AssociativePrefixStatus::ParseStatus::BoundedCountOverflow
            : completeProfile
                ? DRW_AssociativePrefixStatus::ParseStatus::Complete
                : DRW_AssociativePrefixStatus::ParseStatus::Partial;
        const bool recovered = profileRead
            && profileReader.objectFailures() == 0u
            && profileSink.typed.size() == 2u
            && partialSource != profileSink.typed.end()
            && partialSource->m_constraintGroupBodyParsed == completeProfile
            && partialSource->m_constraintActionsParsed
                   == (profileMode != 0)
            && partialSource->m_constraintNodesParsed == completeProfile
            && partialSource->m_prefixStatuses.size() == 2u
            && partialSource->m_prefixStatuses.back().m_status
                   == expectedStatus
            && (profileMode != 0
                || partialSource->m_constraintActionCount == 100001)
            && ((profileMode != 1 && profileMode != 6)
                || partialSource->m_constraintNodeCount == 1)
            && (profileMode == 0
                || (partialSource->m_constraintNextNodeIdRead
                    && partialSource->m_constraintNextNodeId
                           == profile.nextNodeId))
            && (profileMode != 2
                || (partialSource->m_constraintGroupVersion == 0
                    && partialSource->m_constraintNodeCount == 0
                    && partialSource->m_prefixStatuses.back().m_decodedCountValue
                           == 0))
            && (profileMode != 1
                || (partialSource->m_constraintNodes.size() == 1u
                    && partialSource->m_constraintNodes.front().m_className
                           == "AcEqualLengthConstraint"
                    && partialSource->m_constraintNodes.front().m_nodeId == 456
                    && partialSource->m_constraintNodes.front().m_connections
                           == std::vector<std::int32_t>{427, 433}
                    && partialSource->m_constraintNodes.front().m_dataKind
                           == DRW_AssociativeConstraintNode::DataKind::Geometrical
                    && partialSource->m_constraintNodes.front().m_ownerId == 0
                    && partialSource->m_constraintNodes.front().m_isImplied
                    && !partialSource->m_constraintNodes.front().m_hasActiveFlag
                    && partialSource->m_constraintNodes.front().m_classDataParsed))
            && (profileMode != 3
                || (partialSource->m_constraintNodeCount == 100001
                    && partialSource->m_prefixStatuses.back().m_decodedCountValue
                           == 100001))
            && (profileMode != 4
                || (partialSource->m_constraintGroupVersion == 2
                    && partialSource->m_constraintNextNodeIdRead
                    && partialSource->m_constraintNextNodeId == 523
                    && partialSource->m_prefixStatuses.back().m_decodedCountValue
                           == -1))
            && (profileMode != 5
                || (partialSource->m_constraintGroupVersion == 0
                    && partialSource->m_constraintNextNodeIdRead
                    && partialSource->m_constraintNextNodeId == -1
                    && partialSource->m_prefixStatuses.back().m_decodedCountValue
                           == -1))
            && (profileMode != 6
                || (partialSource->m_constraintNodes.size() == 1u
                    && partialSource->m_constraintNodes.front().m_className
                           == "AcUnknownConstraint"
                    && partialSource->m_constraintNodes.front().m_nodeId == 457
                    && partialSource->m_constraintNodes.front().m_connections
                           == std::vector<std::int32_t>{456}
                    && !partialSource->m_constraintNodes.front().m_classDataParsed
                    && partialSource->m_prefixStatuses.back().m_decodedValueCount
                           == 1u))
            && (profileMode != 7
                || (partialSource->m_constraintNodes.empty()
                    && partialSource->m_prefixStatuses.back().m_decodedValueCount
                           == 0u
                    && partialSource->m_prefixStatuses.back().m_decodedCountValue
                           == 1))
            && partialRaw != profileSink.raw.end()
            && (completeProfile || !partialRaw->m_typedPayloadValidated)
            && std::any_of(profileSink.typed.begin(), profileSink.typed.end(),
                [sentinelHandle](const DRW_AssociativeObject& value) {
                    return value.handle == sentinelHandle
                        && value.m_constraintGroupBodyParsed;
                })
            && profileSink.raw.size() == 2u
            && profileReader.objectFailures() == 0u;
        t.expect(recovered,
                 profileMode == 0
                     ? "over-bound constraint action counts publish a partial raw carrier and preserve the following OBJECT"
                     : profileMode == 1
                         ? "version-0 geometrical nodes decode names, IDs, connections and absent active-flag semantics"
                         : profileMode == 2
                             ? "empty version-0 constraint groups decode their next-node-ID seed and inline zero count exactly"
                             : profileMode == 3
                                 ? "over-bound inline node counts preserve their raw carrier and following OBJECT"
                                 : profileMode == 4
                                     ? "version-2 nonzero seeds preserve possible registry layouts without consuming a count"
                                     : profileMode == 5
                                         ? "negative next-node-ID seeds preserve their raw carrier without consuming a node count"
                                         : profileMode == 6
                                             ? "unknown node class retains its bounded envelope and leaves the remaining group raw"
                                             : "overlong node class names stop before allocating or consuming the node body");
    }
}

void testAssocConstraintGroupGeneratedProfile01(TestContext& t) {
    using namespace associative_constraint_group_test;
    constexpr std::uint16_t classNumber = 602u;
    constexpr std::uint32_t sourceHandle = 0xA100u;
    constexpr std::uint32_t sentinelHandle = 0xA101u;
    Options sentinel;
    sentinel.classNumber = classNumber;
    sentinel.handle = sentinelHandle;
    sentinel.actions.clear();
    sentinel.nodes.clear();
    {
        Options profile;
        profile.classNumber = classNumber;
        profile.handle = sourceHandle;
        profile.groupVersion = 0;
        profile.nextNodeId = 523;
        profile.actions.clear();

        Node parallel;
        parallel.id = 408;
        parallel.connections = {360, 295};
        parallel.className = "AcParallelConstraint";
        parallel.ownerId = 0;
        parallel.isImplied = false;
        parallel.hasGeometricalBody = true;
        profile.nodes.push_back(parallel);

        Node point;
        point.id = 409;
        point.connections = {408};
        point.className = "AcConstrainedImplicitPoint";
        point.hasImplicitPointBody = true;
        point.geometryDependencyCode = DRW::DwgSoftPointer;
        point.geometryDependencyHandle = 0xA007u;
        point.geometryNodeId = 0;
        point.hasPoint = true;
        point.point = DRW_Coord(5.0, 6.0, 7.0);
        point.pointType = 1u;
        point.pointIndex = 2;
        point.curveNodeId = 360;
        profile.nodes.push_back(point);

        Frame profileObject;
        Frame nextObject;
        std::vector<std::uint8_t> profileFrame;
        std::vector<std::uint8_t> nextFrame;
        const bool profileBuilt = makeFrame(profile, profileObject)
            && wrapFrame(profileObject, profileFrame)
            && makeFrame(sentinel, nextObject)
            && wrapFrame(nextObject, nextFrame);
        t.expect(profileBuilt,
                 "AC1024 parallel-node profile is generated from scratch");
        if (profileBuilt) {
            const auto nextOffset =
                static_cast<std::uint32_t>(profileFrame.size());
            std::vector<std::uint8_t> profileBytes = profileFrame;
            profileBytes.insert(profileBytes.end(), nextFrame.begin(),
                                nextFrame.end());
            AssociativeConstraintGroupDispatchReader profileReader(
                profileBytes, classNumber);
            PersistentManagerDispatchSink profileSink;
            const bool profileRead = profileReader.readObjects(profileBytes,
                {{sourceHandle, 0u, 0u}, {sentinelHandle, nextOffset, 1u}},
                profileSink);
            const auto partialSource = std::find_if(
                profileSink.typed.begin(), profileSink.typed.end(),
                [sourceHandle](const DRW_AssociativeObject& value) {
                    return value.handle == sourceHandle;
                });
            bool nodesMatch = partialSource != profileSink.typed.end()
                && partialSource->m_constraintNodes.size() == 2u;
            if (nodesMatch) {
                const auto& parsedParallel =
                    partialSource->m_constraintNodes[0];
                const auto& parsedPoint = partialSource->m_constraintNodes[1];
                nodesMatch = parsedParallel.m_className
                        == "AcParallelConstraint"
                    && parsedParallel.m_nodeId == 408
                    && parsedParallel.m_connections
                           == std::vector<std::int32_t>{360, 295}
                    && parsedParallel.m_dataKind
                           == DRW_AssociativeConstraintNode::DataKind::Geometrical
                    && parsedParallel.m_ownerId == 0
                    && !parsedParallel.m_isImplied
                    && !parsedParallel.m_hasActiveFlag
                    && parsedParallel.m_classDataParsed
                    && parsedPoint.m_className
                           == "AcConstrainedImplicitPoint"
                    && parsedPoint.m_nodeId == 409
                    && parsedPoint.m_dataKind
                           == DRW_AssociativeConstraintNode::DataKind::ImplicitPoint
                    && parsedPoint.m_hasGeometryDependency
                    && parsedPoint.m_geometryDependencyCode
                           == DRW::DwgSoftPointer
                    && parsedPoint.m_geometryDependencyHandle == 0xA007u
                    && parsedPoint.m_hasPoint
                    && parsedPoint.m_point.x == 5.0
                    && parsedPoint.m_point.y == 6.0
                    && parsedPoint.m_point.z == 7.0
                    && parsedPoint.m_pointType == 1u
                    && parsedPoint.m_pointIndex == 2
                    && parsedPoint.m_curveNodeId == 360
                    && parsedPoint.m_classDataParsed;
            }
            const bool profileMatches = profileRead
                && profileReader.objectFailures() == 0u
                && partialSource != profileSink.typed.end()
                && partialSource->m_constraintGroupBodyParsed
                && partialSource->m_constraintNodesParsed
                && partialSource->m_constraintNodeCount == 2
                && nodesMatch
                && partialSource->m_prefixStatuses.back().m_status
                       == DRW_AssociativePrefixStatus::ParseStatus::Complete
                && partialSource->m_prefixStatuses.back().m_decodedHandleCount
                       == 1u
                && std::any_of(profileSink.typed.begin(), profileSink.typed.end(),
                    [sentinelHandle](const DRW_AssociativeObject& value) {
                        return value.handle == sentinelHandle
                            && value.m_constraintGroupBodyParsed;
                    });
            t.expect(profileMatches,
                     "parallel node decodes owner/implied with active absent and consumes no handle before the following dependency node");
        }
    }
}

void testAssocConstraintGroupGeneratedProfile02(TestContext& t) {
    using namespace associative_constraint_group_test;
    constexpr std::uint16_t classNumber = 602u;
    constexpr std::uint32_t sourceHandle = 0xA100u;
    constexpr std::uint32_t sentinelHandle = 0xA101u;
    Options sentinel;
    sentinel.classNumber = classNumber;
    sentinel.handle = sentinelHandle;
    sentinel.actions.clear();
    sentinel.nodes.clear();
    for (int distanceMode = 0; distanceMode < 4; ++distanceMode) {
        Options profile;
        profile.classNumber = classNumber;
        profile.handle = sourceHandle;
        profile.groupVersion = 0;
        profile.nextNodeId = 523;
        profile.actions.clear();
        Node distance;
        distance.id = 77;
        distance.connections = {70, 75};
        distance.className = "AcDistanceConstraint";
        distance.ownerId = 0;
        distance.isImplied = false;
        distance.hasDistanceBody = true;
        distance.valueDependencyCode = distanceMode == 1
            ? DRW::DwgSoftPointer : DRW::DwgHardPointer;
        distance.valueDependencyHandle = 1210u;
        distance.dimensionDependencyCode = distanceMode == 2
            ? DRW::DwgSoftPointer : DRW::DwgHardPointer;
        distance.dimensionDependencyHandle = 1211u;
        distance.directionType = distanceMode == 3 ? 0u : 1u;
        distance.distance = DRW_Coord(1.0, 0.0, 0.0);
        profile.nodes.push_back(distance);

        Frame profileObject;
        Frame nextObject;
        std::vector<std::uint8_t> profileFrame;
        std::vector<std::uint8_t> nextFrame;
        const bool profileBuilt = makeFrame(profile, profileObject)
            && wrapFrame(profileObject, profileFrame)
            && makeFrame(sentinel, nextObject)
            && wrapFrame(nextObject, nextFrame);
        t.expect(profileBuilt,
                 "AC1024 distance-constraint profiles are generated from scratch");
        if (!profileBuilt)
            continue;

        const auto nextOffset = static_cast<std::uint32_t>(profileFrame.size());
        std::vector<std::uint8_t> profileBytes = profileFrame;
        profileBytes.insert(profileBytes.end(), nextFrame.begin(),
                            nextFrame.end());
        AssociativeConstraintGroupDispatchReader profileReader(
            profileBytes, classNumber);
        PersistentManagerDispatchSink profileSink;
        const bool profileRead = profileReader.readObjects(profileBytes,
            {{sourceHandle, 0u, 0u}, {sentinelHandle, nextOffset, 1u}},
            profileSink);
        const auto partialSource = std::find_if(
            profileSink.typed.begin(), profileSink.typed.end(),
            [sourceHandle](const DRW_AssociativeObject& value) {
                return value.handle == sourceHandle;
            });
        const auto partialRaw = std::find_if(
            profileSink.raw.begin(), profileSink.raw.end(),
            [sourceHandle](const DRW_UnsupportedObject& value) {
                return value.m_handle == sourceHandle;
            });
        const bool expectedComplete = distanceMode == 0 || distanceMode == 3;
        bool nodeMatches = partialSource != profileSink.typed.end()
            && partialSource->m_constraintNodes.size() == 1u;
        if (nodeMatches) {
            const auto& node = partialSource->m_constraintNodes.front();
            nodeMatches = node.m_className == "AcDistanceConstraint"
                && node.m_nodeId == 77
                && node.m_connections
                       == std::vector<std::int32_t>{70, 75}
                && node.m_classDataParsed == expectedComplete;
            if (expectedComplete) {
                nodeMatches = nodeMatches
                    && node.m_dataKind
                           == DRW_AssociativeConstraintNode::DataKind::Distance
                    && node.m_ownerId == 0
                    && !node.m_isImplied
                    && !node.m_hasActiveFlag
                    && node.m_hasValueDependencyHandle
                    && node.m_valueDependencyCode == DRW::DwgHardPointer
                    && node.m_valueDependencyHandle == 1210u
                    && node.m_hasDimensionDependencyHandle
                    && node.m_dimensionDependencyCode == DRW::DwgHardPointer
                    && node.m_dimensionDependencyHandle == 1211u
                    && node.m_directionType
                           == (distanceMode == 3 ? 0u : 1u)
                    && node.m_hasDistance == (distanceMode != 3)
                    && (distanceMode == 3
                        || (node.m_distance.x == 1.0
                            && node.m_distance.y == 0.0
                            && node.m_distance.z == 0.0));
            }
        }
        const bool profileMatches = profileRead
            && profileReader.objectFailures() == 0u
            && partialSource != profileSink.typed.end()
            && partialSource->m_constraintGroupBodyParsed == expectedComplete
            && partialSource->m_constraintNodeCount == 1
            && partialSource->m_constraintNodesParsed == expectedComplete
            && !partialSource->m_prefixStatuses.empty()
            && partialSource->m_prefixStatuses.back().m_decodedHandleCount
                   == (expectedComplete ? 2u : 0u)
            && nodeMatches
            && partialRaw != profileSink.raw.end()
            && (expectedComplete || !partialRaw->m_typedPayloadValidated)
            && std::any_of(profileSink.typed.begin(), profileSink.typed.end(),
                [sentinelHandle](const DRW_AssociativeObject& value) {
                    return value.handle == sentinelHandle
                        && value.m_constraintGroupBodyParsed;
                });
        t.expect(profileMatches,
                 distanceMode == 0
                     ? "distance node matches both code-5 dependencies and its conditional 3BD payload"
                     : distanceMode == 1
                         ? "distance value-dependency role mismatch preserves raw data and following-object recovery"
                         : distanceMode == 2
                             ? "distance dimension-dependency role mismatch preserves raw data and following-object recovery"
                             : "zero direction type preserves the absent distance separately from zero-valued geometry");
    }
}

void testAssocConstraintGroupGeneratedProfile03(TestContext& t) {
    using namespace associative_constraint_group_test;
    constexpr std::uint16_t classNumber = 602u;
    constexpr std::uint32_t sourceHandle = 0xA100u;
    constexpr std::uint32_t sentinelHandle = 0xA101u;
    Options sentinel;
    sentinel.classNumber = classNumber;
    sentinel.handle = sentinelHandle;
    sentinel.actions.clear();
    sentinel.nodes.clear();
    for (int implicitPointMode = 0; implicitPointMode < 3;
         ++implicitPointMode) {
        Options profile;
        profile.classNumber = classNumber;
        profile.handle = sourceHandle;
        profile.groupVersion = 0;
        profile.nextNodeId = 523;
        profile.actions.clear();
        Node implicitPoint;
        implicitPoint.id = 387;
        implicitPoint.connections = {388};
        implicitPoint.className = "AcConstrainedImplicitPoint";
        implicitPoint.hasImplicitPointBody = true;
        implicitPoint.geometryDependencyCode = implicitPointMode == 2
            ? DRW::DwgHardPointer : DRW::DwgSoftPointer;
        implicitPoint.geometryDependencyHandle = implicitPointMode == 1
            ? 0xA005u : implicitPointMode == 2 ? 0xA006u : 0u;
        implicitPoint.geometryNodeId = 0;
        implicitPoint.hasPoint = implicitPointMode == 1;
        implicitPoint.point = DRW_Coord(0.5, 1.5, 2.5);
        implicitPoint.pointType = 1u;
        implicitPoint.pointIndex = -1;
        implicitPoint.curveNodeId = 384;
        profile.nodes.push_back(implicitPoint);

        Frame profileObject;
        Frame nextObject;
        std::vector<std::uint8_t> profileFrame;
        std::vector<std::uint8_t> nextFrame;
        const bool profileBuilt = makeFrame(profile, profileObject)
            && wrapFrame(profileObject, profileFrame)
            && makeFrame(sentinel, nextObject)
            && wrapFrame(nextObject, nextFrame);
        t.expect(profileBuilt,
                 "AC1024 implicit-point node profiles are generated from scratch");
        if (!profileBuilt)
            continue;

        const auto nextOffset = static_cast<std::uint32_t>(profileFrame.size());
        std::vector<std::uint8_t> profileBytes = profileFrame;
        profileBytes.insert(profileBytes.end(), nextFrame.begin(),
                            nextFrame.end());
        AssociativeConstraintGroupDispatchReader profileReader(
            profileBytes, classNumber);
        PersistentManagerDispatchSink profileSink;
        const bool profileRead = profileReader.readObjects(profileBytes,
            {{sourceHandle, 0u, 0u}, {sentinelHandle, nextOffset, 1u}},
            profileSink);
        const auto partialSource = std::find_if(
            profileSink.typed.begin(), profileSink.typed.end(),
            [sourceHandle](const DRW_AssociativeObject& value) {
                return value.handle == sourceHandle;
            });
        const auto partialRaw = std::find_if(
            profileSink.raw.begin(), profileSink.raw.end(),
            [sourceHandle](const DRW_UnsupportedObject& value) {
                return value.m_handle == sourceHandle;
            });
        const bool expectedComplete = implicitPointMode != 2;
        bool nodeMatches = partialSource != profileSink.typed.end()
            && partialSource->m_constraintNodes.size() == 1u;
        if (nodeMatches) {
            const auto& node = partialSource->m_constraintNodes.front();
            nodeMatches = node.m_className == "AcConstrainedImplicitPoint"
                && node.m_nodeId == 387
                && node.m_connections == std::vector<std::int32_t>{388}
                && node.m_classDataParsed == expectedComplete;
            if (expectedComplete) {
                nodeMatches = nodeMatches
                    && node.m_dataKind
                           == DRW_AssociativeConstraintNode::DataKind::ImplicitPoint
                    && node.m_hasGeometryDependency
                    && node.m_geometryDependencyCode == DRW::DwgSoftPointer
                    && node.m_geometryDependencyHandle
                           == (implicitPointMode == 1 ? 0xA005u : 0u)
                    && node.m_geometryNodeId == 0
                    && node.m_hasPoint == (implicitPointMode == 1)
                    && (!node.m_hasPoint
                        || (node.m_point.x == 0.5
                            && node.m_point.y == 1.5
                            && node.m_point.z == 2.5))
                    && node.m_pointType == 1u
                    && node.m_pointIndex == -1
                    && node.m_curveNodeId == 384;
            }
        }
        const bool profileMatches = profileRead
            && profileReader.objectFailures() == 0u
            && partialSource != profileSink.typed.end()
            && partialSource->m_constraintGroupBodyParsed == expectedComplete
            && partialSource->m_constraintNodeCount == 1
            && partialSource->m_constraintNodesParsed == expectedComplete
            && nodeMatches
            && partialRaw != profileSink.raw.end()
            && !partialRaw->m_typedPayloadValidated
            && std::any_of(profileSink.typed.begin(), profileSink.typed.end(),
                [sentinelHandle](const DRW_AssociativeObject& value) {
                    return value.handle == sentinelHandle
                        && value.m_constraintGroupBodyParsed;
                });
        t.expect(profileMatches,
                 implicitPointMode == 0
                     ? "implicit-point null soft pointer is retained with absent coordinates and exact scalar fields"
                     : implicitPointMode == 1
                         ? "implicit-point non-null soft pointer decodes its optional 3BD and exact scalar fields"
                         : "implicit-point handle-role mismatch preserves raw data and following-object recovery");
        if (!profileMatches) {
            std::cerr << "AC1024 implicit-point profile mode="
                      << implicitPointMode << " read=" << profileRead
                      << " failures=" << profileReader.objectFailures()
                      << " typed=" << profileSink.typed.size()
                      << " raw=" << profileSink.raw.size()
                      << " source="
                      << (partialSource != profileSink.typed.end())
                      << " nodes="
                      << (partialSource != profileSink.typed.end()
                              ? partialSource->m_constraintNodes.size() : 0u)
                      << " parsed="
                      << (partialSource != profileSink.typed.end()
                              ? partialSource->m_constraintNodesParsed : false)
                      << " complete="
                      << (partialSource != profileSink.typed.end()
                              ? partialSource->m_constraintGroupBodyParsed : false);
            if (partialSource != profileSink.typed.end()
                && !partialSource->m_constraintNodes.empty()) {
                const auto& node = partialSource->m_constraintNodes.front();
                std::cerr << " class=" << node.m_className
                          << " data=" << node.m_classDataParsed
                          << " kind=" << static_cast<int>(node.m_dataKind)
                          << " depPresent=" << node.m_hasGeometryDependency
                          << " depCode="
                          << static_cast<unsigned>(node.m_geometryDependencyCode)
                          << " dep=" << node.m_geometryDependencyHandle
                          << " geomNode=" << node.m_geometryNodeId
                          << " hasPoint=" << node.m_hasPoint
                          << " pointType="
                          << static_cast<unsigned>(node.m_pointType)
                          << " pointIndex=" << node.m_pointIndex
                          << " curve=" << node.m_curveNodeId;
            }
            std::cerr << '\n';
        }
    }
}

void testAssocConstraintGroupGeneratedProfile04(TestContext& t) {
    using namespace associative_constraint_group_test;
    constexpr std::uint16_t classNumber = 602u;
    constexpr std::uint32_t sourceHandle = 0xA100u;
    constexpr std::uint32_t sentinelHandle = 0xA101u;
    Options sentinel;
    sentinel.classNumber = classNumber;
    sentinel.handle = sentinelHandle;
    sentinel.actions.clear();
    sentinel.nodes.clear();
    for (int boundedLineMode = 0; boundedLineMode < 2; ++boundedLineMode) {
        Options profile;
        profile.classNumber = classNumber;
        profile.handle = sourceHandle;
        profile.groupVersion = 0;
        profile.nextNodeId = 523;
        profile.actions.clear();
        Node boundedLine;
        boundedLine.id = 295;
        boundedLine.connections = {297, 299, 408};
        boundedLine.className = "AcConstrainedBoundedLine";
        boundedLine.hasBoundedLineBody = true;
        boundedLine.geometryDependencyCode = boundedLineMode == 0
            ? DRW::DwgSoftPointer : DRW::DwgHardPointer;
        boundedLine.geometryDependencyHandle = 1518u;
        boundedLine.geometryNodeId = 0;
        boundedLine.point = DRW_Coord(89.85816226224345,
                                      26.072948833487143, 0.0);
        boundedLine.direction = DRW_Coord(0.0, 1.0, 0.0);
        boundedLine.isRay = false;
        boundedLine.startPoint = boundedLine.point;
        boundedLine.endPoint = DRW_Coord(89.85816226224344,
                                         49.072948833487146, 0.0);
        profile.nodes.push_back(boundedLine);

        Frame profileObject;
        Frame nextObject;
        std::vector<std::uint8_t> profileFrame;
        std::vector<std::uint8_t> nextFrame;
        const bool profileBuilt = makeFrame(profile, profileObject)
            && wrapFrame(profileObject, profileFrame)
            && makeFrame(sentinel, nextObject)
            && wrapFrame(nextObject, nextFrame);
        t.expect(profileBuilt,
                 "AC1024 bounded-line profiles are generated from scratch");
        if (!profileBuilt)
            continue;

        const auto nextOffset = static_cast<std::uint32_t>(profileFrame.size());
        std::vector<std::uint8_t> profileBytes = profileFrame;
        profileBytes.insert(profileBytes.end(), nextFrame.begin(),
                            nextFrame.end());
        AssociativeConstraintGroupDispatchReader profileReader(
            profileBytes, classNumber);
        PersistentManagerDispatchSink profileSink;
        const bool profileRead = profileReader.readObjects(profileBytes,
            {{sourceHandle, 0u, 0u}, {sentinelHandle, nextOffset, 1u}},
            profileSink);
        const auto partialSource = std::find_if(
            profileSink.typed.begin(), profileSink.typed.end(),
            [sourceHandle](const DRW_AssociativeObject& value) {
                return value.handle == sourceHandle;
            });
        const auto partialRaw = std::find_if(
            profileSink.raw.begin(), profileSink.raw.end(),
            [sourceHandle](const DRW_UnsupportedObject& value) {
                return value.m_handle == sourceHandle;
            });
        const bool expectedComplete = boundedLineMode == 0;
        bool nodeMatches = partialSource != profileSink.typed.end()
            && partialSource->m_constraintNodes.size() == 1u;
        if (nodeMatches) {
            const auto& node = partialSource->m_constraintNodes.front();
            nodeMatches = node.m_className == "AcConstrainedBoundedLine"
                && node.m_nodeId == 295
                && node.m_connections
                       == std::vector<std::int32_t>{297, 299, 408}
                && node.m_classDataParsed == expectedComplete;
            if (expectedComplete) {
                nodeMatches = nodeMatches
                    && node.m_dataKind
                           == DRW_AssociativeConstraintNode::DataKind::BoundedLine
                    && node.m_hasGeometryDependency
                    && node.m_geometryDependencyCode == DRW::DwgSoftPointer
                    && node.m_geometryDependencyHandle == 1518u
                    && node.m_geometryNodeId == 0
                    && node.m_hasPoint
                    && node.m_point.x == boundedLine.point.x
                    && node.m_point.y == boundedLine.point.y
                    && node.m_point.z == boundedLine.point.z
                    && node.m_direction.x == 0.0
                    && node.m_direction.y == 1.0
                    && node.m_direction.z == 0.0
                    && !node.m_isRay
                    && node.m_startPoint.x == boundedLine.startPoint.x
                    && node.m_startPoint.y == boundedLine.startPoint.y
                    && node.m_startPoint.z == boundedLine.startPoint.z
                    && node.m_endPoint.x == boundedLine.endPoint.x
                    && node.m_endPoint.y == boundedLine.endPoint.y
                    && node.m_endPoint.z == boundedLine.endPoint.z;
            }
        }
        const bool profileMatches = profileRead
            && profileReader.objectFailures() == 0u
            && partialSource != profileSink.typed.end()
            && partialSource->m_constraintGroupBodyParsed == expectedComplete
            && partialSource->m_constraintNodeCount == 1
            && partialSource->m_constraintNodesParsed == expectedComplete
            && nodeMatches
            && partialRaw != profileSink.raw.end()
            && !partialRaw->m_typedPayloadValidated
            && std::any_of(profileSink.typed.begin(), profileSink.typed.end(),
                [sentinelHandle](const DRW_AssociativeObject& value) {
                    return value.handle == sentinelHandle
                        && value.m_constraintGroupBodyParsed;
                });
        t.expect(profileMatches,
                 boundedLineMode == 0
                     ? "bounded-line code-4 dependency and all witnessed vectors and flags decode exactly"
                     : "bounded-line wrong handle role preserves raw data and following-object recovery");
    }
}

void testAssocConstraintGroupGeneratedProfile05(TestContext& t) {
    using namespace associative_constraint_group_test;
    constexpr std::uint16_t classNumber = 602u;
    constexpr std::uint32_t sourceHandle = 0xA100u;
    constexpr std::uint32_t sentinelHandle = 0xA101u;
    Options sentinel;
    sentinel.classNumber = classNumber;
    sentinel.handle = sentinelHandle;
    sentinel.actions.clear();
    sentinel.nodes.clear();
    for (int arcMode = 0; arcMode < 2; ++arcMode) {
        Options profile;
        profile.classNumber = classNumber;
        profile.handle = sourceHandle;
        profile.groupVersion = 0;
        profile.nextNodeId = 523;
        profile.actions.clear();
        Node arc;
        arc.id = 163;
        arc.connections = {165, 167, 169, 170};
        arc.className = "AcConstrainedArc";
        arc.hasArcBody = true;
        arc.geometryDependencyCode = arcMode == 0
            ? DRW::DwgSoftPointer : DRW::DwgHardPointer;
        arc.geometryDependencyHandle = 1404u;
        arc.geometryNodeId = 0;
        arc.center = DRW_Coord(63.11370687434459,
                               37.572948833487146, 0.0);
        arc.normal = DRW_Coord(0.0, 0.0, 1.0);
        arc.direction = DRW_Coord(1.0, 0.0, 0.0);
        arc.radius = 11.5;
        arc.startParameter = 0.0;
        arc.endParameter = 6.283185307179586;
        arc.startPoint = DRW_Coord(64.11370687434459,
                                   26.116509596097544, 0.0);
        arc.endPoint = DRW_Coord(64.11370687434459,
                                 49.02938807087675, 0.0);
        profile.nodes.push_back(arc);

        Frame profileObject;
        Frame nextObject;
        std::vector<std::uint8_t> profileFrame;
        std::vector<std::uint8_t> nextFrame;
        const bool profileBuilt = makeFrame(profile, profileObject)
            && wrapFrame(profileObject, profileFrame)
            && makeFrame(sentinel, nextObject)
            && wrapFrame(nextObject, nextFrame);
        t.expect(profileBuilt,
                 "AC1024 arc profiles are generated from scratch");
        if (!profileBuilt)
            continue;

        const auto nextOffset = static_cast<std::uint32_t>(profileFrame.size());
        std::vector<std::uint8_t> profileBytes = profileFrame;
        profileBytes.insert(profileBytes.end(), nextFrame.begin(),
                            nextFrame.end());
        AssociativeConstraintGroupDispatchReader profileReader(
            profileBytes, classNumber);
        PersistentManagerDispatchSink profileSink;
        const bool profileRead = profileReader.readObjects(profileBytes,
            {{sourceHandle, 0u, 0u}, {sentinelHandle, nextOffset, 1u}},
            profileSink);
        const auto partialSource = std::find_if(
            profileSink.typed.begin(), profileSink.typed.end(),
            [sourceHandle](const DRW_AssociativeObject& value) {
                return value.handle == sourceHandle;
            });
        const auto partialRaw = std::find_if(
            profileSink.raw.begin(), profileSink.raw.end(),
            [sourceHandle](const DRW_UnsupportedObject& value) {
                return value.m_handle == sourceHandle;
            });
        const bool expectedComplete = arcMode == 0;
        bool nodeMatches = partialSource != profileSink.typed.end()
            && partialSource->m_constraintNodes.size() == 1u;
        if (nodeMatches) {
            const auto& node = partialSource->m_constraintNodes.front();
            nodeMatches = node.m_className == "AcConstrainedArc"
                && node.m_nodeId == 163
                && node.m_connections
                       == std::vector<std::int32_t>{165, 167, 169, 170}
                && node.m_classDataParsed == expectedComplete;
            if (expectedComplete) {
                nodeMatches = nodeMatches
                    && node.m_dataKind
                           == DRW_AssociativeConstraintNode::DataKind::Arc
                    && node.m_hasGeometryDependency
                    && node.m_geometryDependencyCode == DRW::DwgSoftPointer
                    && node.m_geometryDependencyHandle == 1404u
                    && node.m_geometryNodeId == 0
                    && node.m_center.x == arc.center.x
                    && node.m_center.y == arc.center.y
                    && node.m_center.z == arc.center.z
                    && node.m_normal.x == 0.0
                    && node.m_normal.y == 0.0
                    && node.m_normal.z == 1.0
                    && node.m_direction.x == 1.0
                    && node.m_direction.y == 0.0
                    && node.m_direction.z == 0.0
                    && node.m_radius == arc.radius
                    && node.m_startParameter == arc.startParameter
                    && node.m_endParameter == arc.endParameter
                    && !node.m_hasReserved
                    && node.m_reserved == 0.0
                    && node.m_startPoint.x == arc.startPoint.x
                    && node.m_startPoint.y == arc.startPoint.y
                    && node.m_startPoint.z == arc.startPoint.z
                    && node.m_endPoint.x == arc.endPoint.x
                    && node.m_endPoint.y == arc.endPoint.y
                    && node.m_endPoint.z == arc.endPoint.z;
            }
        }
        const bool profileMatches = profileRead
            && profileReader.objectFailures() == 0u
            && partialSource != profileSink.typed.end()
            && partialSource->m_constraintGroupBodyParsed == expectedComplete
            && partialSource->m_constraintNodeCount == 1
            && partialSource->m_constraintNodesParsed == expectedComplete
            && nodeMatches
            && partialRaw != profileSink.raw.end()
            && !partialRaw->m_typedPayloadValidated
            && std::any_of(profileSink.typed.begin(), profileSink.typed.end(),
                [sentinelHandle](const DRW_AssociativeObject& value) {
                    return value.handle == sentinelHandle
                        && value.m_constraintGroupBodyParsed;
                });
        t.expect(profileMatches,
                 arcMode == 0
                     ? "R2010 arc body decodes all observed fields with the reserved double absent"
                     : "arc wrong dependency handle role preserves raw data and following-object recovery");
    }
}

void testAssocConstraintGroupGeneratedProfile06(TestContext& t) {
    using namespace associative_constraint_group_test;
    constexpr std::uint16_t classNumber = 602u;
    constexpr std::uint32_t sourceHandle = 0xA100u;
    constexpr std::uint32_t sentinelHandle = 0xA101u;
    Options sentinel;
    sentinel.classNumber = classNumber;
    sentinel.handle = sentinelHandle;
    sentinel.actions.clear();
    sentinel.nodes.clear();
    for (int circleMode = 0; circleMode < 2; ++circleMode) {
        Options profile;
        profile.classNumber = classNumber;
        profile.handle = sourceHandle;
        profile.groupVersion = 0;
        profile.nextNodeId = 523;
        profile.actions.clear();
        Node circle;
        circle.id = 17;
        circle.connections = {19, 158, 162, 170, 178, 186, 194};
        circle.className = "AcConstrainedCircle";
        circle.hasCircleBody = true;
        circle.geometryDependencyCode = circleMode == 0
            ? DRW::DwgSoftPointer : DRW::DwgHardPointer;
        circle.geometryDependencyHandle = 1165u;
        circle.geometryNodeId = 0;
        circle.center = DRW_Coord(63.11370687434459,
                                  37.572948833487146, 0.0);
        circle.normal = DRW_Coord(0.0, 0.0, 1.0);
        circle.direction = DRW_Coord(1.0, 0.0, 0.0);
        circle.radius = 3.0;
        circle.startParameter = 0.0;
        circle.endParameter = 6.283185307179586;
        profile.nodes.push_back(circle);

        Frame profileObject;
        Frame nextObject;
        std::vector<std::uint8_t> profileFrame;
        std::vector<std::uint8_t> nextFrame;
        const bool profileBuilt = makeFrame(profile, profileObject)
            && wrapFrame(profileObject, profileFrame)
            && makeFrame(sentinel, nextObject)
            && wrapFrame(nextObject, nextFrame);
        t.expect(profileBuilt,
                 "AC1024 circle profiles are generated from scratch");
        if (!profileBuilt)
            continue;

        const auto nextOffset = static_cast<std::uint32_t>(profileFrame.size());
        std::vector<std::uint8_t> profileBytes = profileFrame;
        profileBytes.insert(profileBytes.end(), nextFrame.begin(),
                            nextFrame.end());
        AssociativeConstraintGroupDispatchReader profileReader(
            profileBytes, classNumber);
        PersistentManagerDispatchSink profileSink;
        const bool profileRead = profileReader.readObjects(profileBytes,
            {{sourceHandle, 0u, 0u}, {sentinelHandle, nextOffset, 1u}},
            profileSink);
        const auto partialSource = std::find_if(
            profileSink.typed.begin(), profileSink.typed.end(),
            [sourceHandle](const DRW_AssociativeObject& value) {
                return value.handle == sourceHandle;
            });
        const auto partialRaw = std::find_if(
            profileSink.raw.begin(), profileSink.raw.end(),
            [sourceHandle](const DRW_UnsupportedObject& value) {
                return value.m_handle == sourceHandle;
            });
        const bool expectedComplete = circleMode == 0;
        bool nodeMatches = partialSource != profileSink.typed.end()
            && partialSource->m_constraintNodes.size() == 1u;
        if (nodeMatches) {
            const auto& node = partialSource->m_constraintNodes.front();
            nodeMatches = node.m_className == "AcConstrainedCircle"
                && node.m_nodeId == 17
                && node.m_connections
                       == std::vector<std::int32_t>{19, 158, 162, 170,
                                                    178, 186, 194}
                && node.m_classDataParsed == expectedComplete;
            if (expectedComplete) {
                nodeMatches = nodeMatches
                    && node.m_dataKind
                           == DRW_AssociativeConstraintNode::DataKind::Circle
                    && node.m_hasGeometryDependency
                    && node.m_geometryDependencyCode == DRW::DwgSoftPointer
                    && node.m_geometryDependencyHandle == 1165u
                    && node.m_geometryNodeId == 0
                    && node.m_center.x == circle.center.x
                    && node.m_center.y == circle.center.y
                    && node.m_center.z == circle.center.z
                    && node.m_normal.x == 0.0
                    && node.m_normal.y == 0.0
                    && node.m_normal.z == 1.0
                    && node.m_direction.x == 1.0
                    && node.m_direction.y == 0.0
                    && node.m_direction.z == 0.0
                    && node.m_radius == circle.radius
                    && node.m_startParameter == circle.startParameter
                    && node.m_endParameter == circle.endParameter
                    && !node.m_hasReserved
                    && node.m_reserved == 0.0;
            }
        }
        const bool profileMatches = profileRead
            && profileReader.objectFailures() == 0u
            && partialSource != profileSink.typed.end()
            && partialSource->m_constraintGroupBodyParsed == expectedComplete
            && partialSource->m_constraintNodeCount == 1
            && partialSource->m_constraintNodesParsed == expectedComplete
            && nodeMatches
            && partialRaw != profileSink.raw.end()
            && !partialRaw->m_typedPayloadValidated
            && std::any_of(profileSink.typed.begin(), profileSink.typed.end(),
                [sentinelHandle](const DRW_AssociativeObject& value) {
                    return value.handle == sentinelHandle
                        && value.m_constraintGroupBodyParsed;
                });
        t.expect(profileMatches,
                 circleMode == 0
                     ? "R2010 circle body decodes all observed fields with the reserved double absent"
                     : "circle wrong dependency handle role preserves raw data and following-object recovery");
    }
}

void testAssocConstraintGroupGeneratedProfile07(TestContext& t) {
    using namespace associative_constraint_group_test;
    constexpr std::uint16_t classNumber = 602u;
    constexpr std::uint32_t sourceHandle = 0xA100u;
    constexpr std::uint32_t sentinelHandle = 0xA101u;
    Options sentinel;
    sentinel.classNumber = classNumber;
    sentinel.handle = sentinelHandle;
    sentinel.actions.clear();
    sentinel.nodes.clear();
    for (int horizontalMode = 0; horizontalMode < 2; ++horizontalMode) {
        Options profile;
        profile.classNumber = classNumber;
        profile.handle = sourceHandle;
        profile.groupVersion = 0;
        profile.nextNodeId = 523;
        profile.actions.clear();

        Node horizontal;
        horizontal.id = 414;
        horizontal.connections = {379};
        horizontal.className = "AcHorizontalConstraint";
        horizontal.hasHorizontalBody = true;
        horizontal.ownerId = 0;
        horizontal.isImplied = false;
        horizontal.datumLineIndex = 412;
        horizontal.hasDatumLineIndex = horizontalMode == 0;
        profile.nodes.push_back(horizontal);

        Node implicitPoint;
        if (horizontalMode == 0) {
            implicitPoint.id = 415;
            implicitPoint.connections = {414};
            implicitPoint.className = "AcConstrainedImplicitPoint";
            implicitPoint.hasImplicitPointBody = true;
            implicitPoint.geometryDependencyCode = DRW::DwgSoftPointer;
            implicitPoint.geometryDependencyHandle = 0xA007u;
            implicitPoint.geometryNodeId = 0;
            implicitPoint.hasPoint = true;
            implicitPoint.point = DRW_Coord(5.0, 6.0, 7.0);
            implicitPoint.pointType = 1u;
            implicitPoint.pointIndex = 2;
            implicitPoint.curveNodeId = 379;
            profile.nodes.push_back(implicitPoint);
        }

        Frame profileObject;
        Frame nextObject;
        std::vector<std::uint8_t> profileFrame;
        std::vector<std::uint8_t> nextFrame;
        const bool profileBuilt = makeFrame(profile, profileObject)
            && wrapFrame(profileObject, profileFrame)
            && makeFrame(sentinel, nextObject)
            && wrapFrame(nextObject, nextFrame);
        t.expect(profileBuilt,
                 "AC1024 Horizontal profiles are generated from scratch");
        if (!profileBuilt)
            continue;

        const auto nextOffset = static_cast<std::uint32_t>(profileFrame.size());
        std::vector<std::uint8_t> profileBytes = profileFrame;
        profileBytes.insert(profileBytes.end(), nextFrame.begin(),
                            nextFrame.end());
        AssociativeConstraintGroupDispatchReader profileReader(
            profileBytes, classNumber);
        PersistentManagerDispatchSink profileSink;
        const bool profileRead = profileReader.readObjects(profileBytes,
            {{sourceHandle, 0u, 0u}, {sentinelHandle, nextOffset, 1u}},
            profileSink);
        const auto partialSource = std::find_if(
            profileSink.typed.begin(), profileSink.typed.end(),
            [sourceHandle](const DRW_AssociativeObject& value) {
                return value.handle == sourceHandle;
            });
        const auto partialRaw = std::find_if(
            profileSink.raw.begin(), profileSink.raw.end(),
            [sourceHandle](const DRW_UnsupportedObject& value) {
                return value.m_handle == sourceHandle;
            });
        const bool expectedComplete = horizontalMode == 0;
        bool nodesMatch = partialSource != profileSink.typed.end()
            && partialSource->m_constraintNodes.size()
                   == (expectedComplete ? 2u : 1u);
        if (nodesMatch) {
            const auto& parsedHorizontal =
                partialSource->m_constraintNodes.front();
            nodesMatch = parsedHorizontal.m_className
                    == "AcHorizontalConstraint"
                && parsedHorizontal.m_nodeId == 414
                && parsedHorizontal.m_connections
                       == std::vector<std::int32_t>{379}
                && parsedHorizontal.m_ownerId == 0
                && !parsedHorizontal.m_isImplied
                && !parsedHorizontal.m_hasActiveFlag
                && parsedHorizontal.m_classDataParsed == expectedComplete;
            if (expectedComplete) {
                nodesMatch = nodesMatch
                    && parsedHorizontal.m_dataKind
                           == DRW_AssociativeConstraintNode::DataKind::Horizontal
                    && parsedHorizontal.m_hasDatumLineIndex
                    && parsedHorizontal.m_datumLineIndex == 412;
                if (nodesMatch) {
                    const auto& parsedPoint =
                        partialSource->m_constraintNodes[1];
                    nodesMatch = parsedPoint.m_className
                            == "AcConstrainedImplicitPoint"
                        && parsedPoint.m_nodeId == 415
                        && parsedPoint.m_dataKind
                               == DRW_AssociativeConstraintNode::DataKind::ImplicitPoint
                        && parsedPoint.m_hasGeometryDependency
                        && parsedPoint.m_geometryDependencyCode
                               == DRW::DwgSoftPointer
                        && parsedPoint.m_geometryDependencyHandle == 0xA007u
                        && parsedPoint.m_hasPoint
                        && parsedPoint.m_point.x == 5.0
                        && parsedPoint.m_point.y == 6.0
                        && parsedPoint.m_point.z == 7.0
                        && parsedPoint.m_pointType == 1u
                        && parsedPoint.m_pointIndex == 2
                        && parsedPoint.m_curveNodeId == 379;
                }
            } else {
                nodesMatch = nodesMatch
                    && parsedHorizontal.m_dataKind
                           == DRW_AssociativeConstraintNode::DataKind::Unsupported
                    && !parsedHorizontal.m_hasDatumLineIndex;
            }
        }
        const bool profileMatches = profileRead
            && profileReader.objectFailures() == 0u
            && partialSource != profileSink.typed.end()
            && partialSource->m_constraintGroupBodyParsed == expectedComplete
            && partialSource->m_constraintNodeCount
                   == (expectedComplete ? 2 : 1)
            && partialSource->m_constraintNodesParsed == expectedComplete
            && partialSource->m_prefixStatuses.size() == 2u
            && partialSource->m_prefixStatuses.back().m_status
                   == (expectedComplete
                       ? DRW_AssociativePrefixStatus::ParseStatus::Complete
                       : DRW_AssociativePrefixStatus::ParseStatus::Partial)
            && nodesMatch
            && partialRaw != profileSink.raw.end()
            && !partialRaw->m_typedPayloadValidated
            && std::any_of(profileSink.typed.begin(), profileSink.typed.end(),
                [sentinelHandle](const DRW_AssociativeObject& value) {
                    return value.handle == sentinelHandle
                        && value.m_constraintGroupBodyParsed;
                });
        t.expect(profileMatches,
                 horizontalMode == 0
                     ? "Horizontal datum index decodes without a handle and preserves the following implicit-point fields and handle"
                     : "missing Horizontal datum index stays raw and preserves following-OBJECT recovery");
    }
}

void testAssocConstraintGroupGeneratedProfile08(TestContext& t) {
    using namespace associative_constraint_group_test;
    constexpr std::uint16_t classNumber = 602u;
    constexpr std::uint32_t sourceHandle = 0xA100u;
    constexpr std::uint32_t sentinelHandle = 0xA101u;
    Options sentinel;
    sentinel.classNumber = classNumber;
    sentinel.handle = sentinelHandle;
    sentinel.actions.clear();
    sentinel.nodes.clear();
    for (int verticalMode = 0; verticalMode < 2; ++verticalMode) {
        Options profile;
        profile.classNumber = classNumber;
        profile.handle = sourceHandle;
        profile.groupVersion = 0;
        profile.nextNodeId = 523;
        profile.actions.clear();

        Node datumLine;
        datumLine.id = 69;
        datumLine.className = "AcConstrainedDatumLine";
        datumLine.hasDatumLineBody = true;
        datumLine.geometryDependencyCode = DRW::DwgSoftPointer;
        datumLine.geometryDependencyHandle = 0u;
        datumLine.direction = DRW_Coord(1.0, 0.0, 0.0);
        profile.nodes.push_back(datumLine);

        Node vertical;
        vertical.id = 122;
        vertical.connections = {69};
        vertical.className = "AcVerticalConstraint";
        vertical.hasVerticalBody = true;
        vertical.ownerId = 0;
        vertical.isImplied = false;
        vertical.datumLineIndex = 69;
        vertical.hasDatumLineIndex = verticalMode == 0;
        profile.nodes.push_back(vertical);

        Node implicitPoint;
        if (verticalMode == 0) {
            implicitPoint.id = 123;
            implicitPoint.connections = {122};
            implicitPoint.className = "AcConstrainedImplicitPoint";
            implicitPoint.hasImplicitPointBody = true;
            implicitPoint.geometryDependencyCode = DRW::DwgSoftPointer;
            implicitPoint.geometryDependencyHandle = 0xA007u;
            implicitPoint.geometryNodeId = 0;
            implicitPoint.hasPoint = true;
            implicitPoint.point = DRW_Coord(5.0, 6.0, 7.0);
            implicitPoint.pointType = 1u;
            implicitPoint.pointIndex = 2;
            implicitPoint.curveNodeId = 69;
            profile.nodes.push_back(implicitPoint);
        }

        Frame profileObject;
        Frame nextObject;
        std::vector<std::uint8_t> profileFrame;
        std::vector<std::uint8_t> nextFrame;
        const bool profileBuilt = makeFrame(profile, profileObject)
            && wrapFrame(profileObject, profileFrame)
            && makeFrame(sentinel, nextObject)
            && wrapFrame(nextObject, nextFrame);
        t.expect(profileBuilt,
                 "AC1024 Vertical profiles are generated from scratch");
        if (!profileBuilt)
            continue;

        const auto nextOffset = static_cast<std::uint32_t>(profileFrame.size());
        std::vector<std::uint8_t> profileBytes = profileFrame;
        profileBytes.insert(profileBytes.end(), nextFrame.begin(),
                            nextFrame.end());
        AssociativeConstraintGroupDispatchReader profileReader(
            profileBytes, classNumber);
        PersistentManagerDispatchSink profileSink;
        const bool profileRead = profileReader.readObjects(profileBytes,
            {{sourceHandle, 0u, 0u}, {sentinelHandle, nextOffset, 1u}},
            profileSink);
        const auto parsedSource = std::find_if(
            profileSink.typed.begin(), profileSink.typed.end(),
            [sourceHandle](const DRW_AssociativeObject& value) {
                return value.handle == sourceHandle;
            });
        const auto rawSource = std::find_if(
            profileSink.raw.begin(), profileSink.raw.end(),
            [sourceHandle](const DRW_UnsupportedObject& value) {
                return value.m_handle == sourceHandle;
            });
        const bool expectedComplete = verticalMode == 0;
        const std::size_t expectedNodeCount = expectedComplete ? 3u : 2u;
        bool nodesMatch = parsedSource != profileSink.typed.end()
            && parsedSource->m_constraintNodes.size() == expectedNodeCount;
        if (nodesMatch) {
            const auto& parsedDatumLine =
                parsedSource->m_constraintNodes[0];
            const auto& parsedVertical =
                parsedSource->m_constraintNodes[1];
            nodesMatch = parsedDatumLine.m_className
                    == "AcConstrainedDatumLine"
                && parsedDatumLine.m_nodeId == 69
                && parsedDatumLine.m_classDataParsed
                && parsedDatumLine.m_dataKind
                       == DRW_AssociativeConstraintNode::DataKind::Line
                && parsedVertical.m_className == "AcVerticalConstraint"
                && parsedVertical.m_nodeId == 122
                && parsedVertical.m_connections
                       == std::vector<std::int32_t>{69}
                && parsedVertical.m_ownerId == 0
                && !parsedVertical.m_isImplied
                && !parsedVertical.m_hasActiveFlag
                && parsedVertical.m_classDataParsed == expectedComplete;
            if (expectedComplete) {
                nodesMatch = nodesMatch
                    && parsedVertical.m_dataKind
                           == DRW_AssociativeConstraintNode::DataKind::Vertical
                    && parsedVertical.m_hasDatumLineIndex
                    && parsedVertical.m_datumLineIndex == 69;
                if (nodesMatch) {
                    const auto& parsedPoint =
                        parsedSource->m_constraintNodes[2];
                    nodesMatch = parsedPoint.m_className
                            == "AcConstrainedImplicitPoint"
                        && parsedPoint.m_nodeId == 123
                        && parsedPoint.m_dataKind
                               == DRW_AssociativeConstraintNode::DataKind::ImplicitPoint
                        && parsedPoint.m_hasGeometryDependency
                        && parsedPoint.m_geometryDependencyCode
                               == DRW::DwgSoftPointer
                        && parsedPoint.m_geometryDependencyHandle == 0xA007u
                        && parsedPoint.m_hasPoint
                        && parsedPoint.m_point.x == 5.0
                        && parsedPoint.m_point.y == 6.0
                        && parsedPoint.m_point.z == 7.0
                        && parsedPoint.m_pointType == 1u
                        && parsedPoint.m_pointIndex == 2
                        && parsedPoint.m_curveNodeId == 69;
                }
            } else {
                nodesMatch = nodesMatch
                    && parsedVertical.m_dataKind
                           == DRW_AssociativeConstraintNode::DataKind::Unsupported
                    && !parsedVertical.m_hasDatumLineIndex;
            }
        }
        const bool profileMatches = profileRead
            && profileReader.objectFailures() == 0u
            && parsedSource != profileSink.typed.end()
            && parsedSource->m_constraintGroupBodyParsed == expectedComplete
            && parsedSource->m_constraintNodeCount
                   == static_cast<std::int32_t>(expectedNodeCount)
            && parsedSource->m_constraintNodesParsed == expectedComplete
            && nodesMatch
            && rawSource != profileSink.raw.end()
            && !rawSource->m_typedPayloadValidated
            && std::any_of(profileSink.typed.begin(), profileSink.typed.end(),
                [sentinelHandle](const DRW_AssociativeObject& value) {
                    return value.handle == sentinelHandle
                        && value.m_constraintGroupBodyParsed;
                });
        t.expect(profileMatches,
                 expectedComplete
                     ? "Vertical datum-line index decodes with no node handle and preserves following geometry fields and handle alignment"
                     : "missing Vertical datum-line index stays raw and preserves following-OBJECT recovery");
    }
}

void testAssocConstraintGroupGeneratedProfile09(TestContext& t) {
    using namespace associative_constraint_group_test;
    constexpr std::uint16_t classNumber = 602u;
    constexpr std::uint32_t sourceHandle = 0xA100u;
    constexpr std::uint32_t sentinelHandle = 0xA101u;
    Options sentinel;
    sentinel.classNumber = classNumber;
    sentinel.handle = sentinelHandle;
    sentinel.actions.clear();
    sentinel.nodes.clear();
    for (int rigidSetMode = 0; rigidSetMode < 5; ++rigidSetMode) {
        Options profile;
        profile.classNumber = classNumber;
        profile.handle = sourceHandle;
        profile.groupVersion = 0;
        profile.nextNodeId = 800;
        profile.actions.clear();

        Node rigidSet;
        rigidSet.id = 768;
        rigidSet.className = "AcConstrainedRigidSet";
        rigidSet.hasRigidSetBody = true;
        rigidSet.geometryDependencyCode = rigidSetMode == 1
            ? DRW::DwgHardPointer : DRW::DwgSoftPointer;
        rigidSet.geometryDependencyHandle = 0u;
        rigidSet.geometryNodeId = 0;
        rigidSet.rigidSetReservedFlag = false;
        rigidSet.rigidSetTransform = {{
            1.0, 0.0, 0.0, 384.02944432664754,
            0.0, 1.0, 0.0, 167.53646572387899,
            0.0, 0.0, 1.0, 0.0,
            0.0, 0.0, 0.0, 1.0
        }};
        rigidSet.rigidSetGeometryIds = {767, 769, 771};
        if (rigidSetMode == 2) {
            rigidSet.hasRigidSetTransform = false;
            rigidSet.hasRigidSetGeometryCount = false;
            rigidSet.hasRigidSetGeometryIds = false;
        } else if (rigidSetMode == 3) {
            rigidSet.declaredRigidSetGeometryCount = 3;
            rigidSet.rigidSetGeometryIds = {767, 769};
        } else if (rigidSetMode == 4) {
            rigidSet.declaredRigidSetGeometryCount = -1;
            rigidSet.rigidSetGeometryIds.clear();
        }
        profile.nodes.push_back(rigidSet);

        Node implicitPoint;
        if (rigidSetMode == 0) {
            implicitPoint.id = 772;
            implicitPoint.connections = {768};
            implicitPoint.className = "AcConstrainedImplicitPoint";
            implicitPoint.hasImplicitPointBody = true;
            implicitPoint.geometryDependencyCode = DRW::DwgSoftPointer;
            implicitPoint.geometryDependencyHandle = 0xA007u;
            implicitPoint.geometryNodeId = 0;
            implicitPoint.hasPoint = true;
            implicitPoint.point = DRW_Coord(5.0, 6.0, 7.0);
            implicitPoint.pointType = 1u;
            implicitPoint.pointIndex = 2;
            implicitPoint.curveNodeId = 767;
            profile.nodes.push_back(implicitPoint);
        }

        Frame profileObject;
        Frame nextObject;
        std::vector<std::uint8_t> profileFrame;
        std::vector<std::uint8_t> nextFrame;
        const bool profileBuilt = makeFrame(profile, profileObject)
            && wrapFrame(profileObject, profileFrame)
            && makeFrame(sentinel, nextObject)
            && wrapFrame(nextObject, nextFrame);
        t.expect(profileBuilt,
                 "AC1024 rigid-set profiles are generated from scratch");
        if (!profileBuilt)
            continue;

        const auto nextOffset = static_cast<std::uint32_t>(profileFrame.size());
        std::vector<std::uint8_t> profileBytes = profileFrame;
        profileBytes.insert(profileBytes.end(), nextFrame.begin(),
                            nextFrame.end());
        AssociativeConstraintGroupDispatchReader profileReader(
            profileBytes, classNumber);
        PersistentManagerDispatchSink profileSink;
        const bool profileRead = profileReader.readObjects(profileBytes,
            {{sourceHandle, 0u, 0u}, {sentinelHandle, nextOffset, 1u}},
            profileSink);
        const auto parsedSource = std::find_if(
            profileSink.typed.begin(), profileSink.typed.end(),
            [sourceHandle](const DRW_AssociativeObject& value) {
                return value.handle == sourceHandle;
            });
        const auto rawSource = std::find_if(
            profileSink.raw.begin(), profileSink.raw.end(),
            [sourceHandle](const DRW_UnsupportedObject& value) {
                return value.m_handle == sourceHandle;
            });
        const bool expectedComplete = rigidSetMode == 0;
        const std::size_t expectedNodeCount = expectedComplete ? 2u : 1u;
        bool nodesMatch = parsedSource != profileSink.typed.end()
            && parsedSource->m_constraintNodes.size() == expectedNodeCount;
        if (nodesMatch) {
            const auto& parsedRigidSet =
                parsedSource->m_constraintNodes.front();
            nodesMatch = parsedRigidSet.m_className
                    == "AcConstrainedRigidSet"
                && parsedRigidSet.m_nodeId == 768
                && parsedRigidSet.m_connections.empty()
                && parsedRigidSet.m_classDataParsed == expectedComplete;
            if (expectedComplete) {
                nodesMatch = nodesMatch
                    && parsedRigidSet.m_dataKind
                           == DRW_AssociativeConstraintNode::DataKind::RigidSet
                    && parsedRigidSet.m_hasGeometryDependency
                    && parsedRigidSet.m_geometryDependencyCode
                           == DRW::DwgSoftPointer
                    && parsedRigidSet.m_geometryDependencyHandle == 0u
                    && parsedRigidSet.m_geometryNodeId == 0
                    && parsedRigidSet.m_hasRigidSetReservedFlag
                    && !parsedRigidSet.m_rigidSetReservedFlag
                    && parsedRigidSet.m_hasRigidSetTransform
                    && parsedRigidSet.m_rigidSetTransform
                           == rigidSet.rigidSetTransform
                    && parsedRigidSet.m_rigidSetGeometryIds
                           == std::vector<std::int32_t>{767, 769, 771};
                if (nodesMatch) {
                    const auto& parsedPoint =
                        parsedSource->m_constraintNodes[1];
                    nodesMatch = parsedPoint.m_className
                            == "AcConstrainedImplicitPoint"
                        && parsedPoint.m_nodeId == 772
                        && parsedPoint.m_dataKind
                               == DRW_AssociativeConstraintNode::DataKind::ImplicitPoint
                        && parsedPoint.m_hasGeometryDependency
                        && parsedPoint.m_geometryDependencyCode
                               == DRW::DwgSoftPointer
                        && parsedPoint.m_geometryDependencyHandle == 0xA007u
                        && parsedPoint.m_hasPoint
                        && parsedPoint.m_point.x == 5.0
                        && parsedPoint.m_point.y == 6.0
                        && parsedPoint.m_point.z == 7.0
                        && parsedPoint.m_pointType == 1u
                        && parsedPoint.m_pointIndex == 2
                        && parsedPoint.m_curveNodeId == 767;
                }
            } else {
                nodesMatch = nodesMatch
                    && parsedRigidSet.m_dataKind
                           == DRW_AssociativeConstraintNode::DataKind::Unsupported
                    && !parsedRigidSet.m_hasGeometryDependency
                    && !parsedRigidSet.m_hasRigidSetTransform
                    && parsedRigidSet.m_rigidSetGeometryIds.empty();
            }
        }
        const bool profileMatches = profileRead
            && profileReader.objectFailures() == 0u
            && parsedSource != profileSink.typed.end()
            && parsedSource->m_constraintGroupBodyParsed == expectedComplete
            && parsedSource->m_constraintNodeCount
                   == static_cast<std::int32_t>(expectedNodeCount)
            && parsedSource->m_constraintNodesParsed == expectedComplete
            && nodesMatch
            && rawSource != profileSink.raw.end()
            && !rawSource->m_typedPayloadValidated
            && std::any_of(profileSink.typed.begin(), profileSink.typed.end(),
                [sentinelHandle](const DRW_AssociativeObject& value) {
                    return value.handle == sentinelHandle
                        && value.m_constraintGroupBodyParsed;
                });
        t.expect(profileMatches,
                 expectedComplete
                     ? "RigidSet null soft pointer, ordered transform, geometry IDs and following handle decode exactly"
                     : rigidSetMode == 1
                         ? "RigidSet wrong handle role stays raw and recovers the following object"
                         : rigidSetMode == 2
                             ? "truncated RigidSet transform stays raw and recovers the following object"
                         : rigidSetMode == 3
                             ? "truncated RigidSet geometry-ID list stays raw and recovers the following object"
                             : "negative RigidSet geometry count stays raw and recovers the following object");
    }
}

void testAssocConstraintGroupGeneratedProfile10(TestContext& t) {
    using namespace associative_constraint_group_test;
    constexpr std::uint16_t classNumber = 602u;
    constexpr std::uint32_t sourceHandle = 0xA100u;
    constexpr std::uint32_t sentinelHandle = 0xA101u;
    Options sentinel;
    sentinel.classNumber = classNumber;
    sentinel.handle = sentinelHandle;
    sentinel.actions.clear();
    sentinel.nodes.clear();
    for (std::uint8_t mode = 0u; mode <= 3u; ++mode) {
        Options profile;
        profile.classNumber = classNumber;
        profile.handle = sourceHandle;
        profile.groupVersion = 0;
        profile.nextNodeId = 523;
        profile.actions.clear();

        Node radiusDiameter;
        radiusDiameter.id = 135;
        radiusDiameter.connections = {17, 19};
        radiusDiameter.className = "AcRadiusDiameterConstraint";
        radiusDiameter.hasRadiusDiameterBody = true;
        radiusDiameter.ownerId = 0;
        radiusDiameter.isImplied = false;
        radiusDiameter.valueDependencyCode = DRW::DwgHardPointer;
        radiusDiameter.valueDependencyHandle = 0x553u;
        radiusDiameter.dimensionDependencyCode = DRW::DwgHardPointer;
        radiusDiameter.dimensionDependencyHandle = 0x554u;
        radiusDiameter.radiusDiameterMode = mode;
        profile.nodes.push_back(radiusDiameter);

        Node implicitPoint;
        implicitPoint.id = 136;
        implicitPoint.connections = {135};
        implicitPoint.className = "AcConstrainedImplicitPoint";
        implicitPoint.hasImplicitPointBody = true;
        implicitPoint.geometryDependencyCode = DRW::DwgSoftPointer;
        implicitPoint.geometryDependencyHandle = 0xA007u;
        implicitPoint.geometryNodeId = 0;
        implicitPoint.hasPoint = true;
        implicitPoint.point = DRW_Coord(5.0, 6.0, 7.0);
        implicitPoint.pointType = 1u;
        implicitPoint.pointIndex = 2;
        implicitPoint.curveNodeId = 19;
        profile.nodes.push_back(implicitPoint);

        Frame profileObject;
        Frame nextObject;
        std::vector<std::uint8_t> profileFrame;
        std::vector<std::uint8_t> nextFrame;
        const bool profileBuilt = makeFrame(profile, profileObject)
            && wrapFrame(profileObject, profileFrame)
            && makeFrame(sentinel, nextObject)
            && wrapFrame(nextObject, nextFrame);
        t.expect(profileBuilt,
                 "AC1024 Radius/Diameter enum profiles are generated from scratch");
        if (!profileBuilt)
            continue;

        const auto nextOffset = static_cast<std::uint32_t>(profileFrame.size());
        std::vector<std::uint8_t> profileBytes = profileFrame;
        profileBytes.insert(profileBytes.end(), nextFrame.begin(),
                            nextFrame.end());
        AssociativeConstraintGroupDispatchReader profileReader(
            profileBytes, classNumber);
        PersistentManagerDispatchSink profileSink;
        const bool profileRead = profileReader.readObjects(profileBytes,
            {{sourceHandle, 0u, 0u}, {sentinelHandle, nextOffset, 1u}},
            profileSink);
        const auto parsedSource = std::find_if(
            profileSink.typed.begin(), profileSink.typed.end(),
            [sourceHandle](const DRW_AssociativeObject& value) {
                return value.handle == sourceHandle;
            });
        const auto rawSource = std::find_if(
            profileSink.raw.begin(), profileSink.raw.end(),
            [sourceHandle](const DRW_UnsupportedObject& value) {
                return value.m_handle == sourceHandle;
            });
        bool nodesMatch = parsedSource != profileSink.typed.end()
            && parsedSource->m_constraintNodes.size() == 2u;
        if (nodesMatch) {
            const auto& parsedRadiusDiameter =
                parsedSource->m_constraintNodes[0];
            const auto& parsedPoint = parsedSource->m_constraintNodes[1];
            nodesMatch = parsedRadiusDiameter.m_className
                    == "AcRadiusDiameterConstraint"
                && parsedRadiusDiameter.m_nodeId == 135
                && parsedRadiusDiameter.m_connections
                       == std::vector<std::int32_t>{17, 19}
                && parsedRadiusDiameter.m_dataKind
                       == DRW_AssociativeConstraintNode::DataKind::RadiusDiameter
                && parsedRadiusDiameter.m_ownerId == 0
                && !parsedRadiusDiameter.m_isImplied
                && !parsedRadiusDiameter.m_hasActiveFlag
                && parsedRadiusDiameter.m_classDataParsed
                && parsedRadiusDiameter.m_hasValueDependencyHandle
                && parsedRadiusDiameter.m_valueDependencyCode
                       == DRW::DwgHardPointer
                && parsedRadiusDiameter.m_valueDependencyHandle == 0x553u
                && parsedRadiusDiameter.m_hasDimensionDependencyHandle
                && parsedRadiusDiameter.m_dimensionDependencyCode
                       == DRW::DwgHardPointer
                && parsedRadiusDiameter.m_dimensionDependencyHandle == 0x554u
                && parsedRadiusDiameter.m_radiusDiameterMode == mode
                && parsedPoint.m_className == "AcConstrainedImplicitPoint"
                && parsedPoint.m_nodeId == 136
                && parsedPoint.m_dataKind
                       == DRW_AssociativeConstraintNode::DataKind::ImplicitPoint
                && parsedPoint.m_hasGeometryDependency
                && parsedPoint.m_geometryDependencyCode == DRW::DwgSoftPointer
                && parsedPoint.m_geometryDependencyHandle == 0xA007u
                && parsedPoint.m_hasPoint
                && parsedPoint.m_point.x == 5.0
                && parsedPoint.m_point.y == 6.0
                && parsedPoint.m_point.z == 7.0
                && parsedPoint.m_pointType == 1u
                && parsedPoint.m_pointIndex == 2
                && parsedPoint.m_curveNodeId == 19;
        }
        const bool profileMatches = profileRead
            && profileReader.objectFailures() == 0u
            && parsedSource != profileSink.typed.end()
            && parsedSource->m_constraintGroupBodyParsed
            && parsedSource->m_constraintNodeCount == 2
            && parsedSource->m_constraintNodesParsed
            && nodesMatch
            && rawSource != profileSink.raw.end()
            && !rawSource->m_typedPayloadValidated
            && std::any_of(profileSink.typed.begin(), profileSink.typed.end(),
                [sentinelHandle](const DRW_AssociativeObject& value) {
                    return value.handle == sentinelHandle
                        && value.m_constraintGroupBodyParsed;
                });
        t.expect(profileMatches,
                 "Radius/Diameter mode, dependency roles and values preserve following implicit-point handle alignment");
    }
}

void testAssocConstraintGroupGeneratedProfile11(TestContext& t) {
    using namespace associative_constraint_group_test;
    constexpr std::uint16_t classNumber = 602u;
    constexpr std::uint32_t sourceHandle = 0xA100u;
    constexpr std::uint32_t sentinelHandle = 0xA101u;
    Options sentinel;
    sentinel.classNumber = classNumber;
    sentinel.handle = sentinelHandle;
    sentinel.actions.clear();
    sentinel.nodes.clear();
    for (int invalidMode = 0; invalidMode < 4; ++invalidMode) {
        Options profile;
        profile.classNumber = classNumber;
        profile.handle = sourceHandle;
        profile.groupVersion = 0;
        profile.nextNodeId = 523;
        profile.actions.clear();

        Node radiusDiameter;
        radiusDiameter.id = 135;
        radiusDiameter.connections = {17, 19};
        radiusDiameter.className = "AcRadiusDiameterConstraint";
        radiusDiameter.hasRadiusDiameterBody = true;
        radiusDiameter.ownerId = 0;
        radiusDiameter.isImplied = false;
        radiusDiameter.valueDependencyCode = invalidMode == 0
            ? DRW::DwgSoftPointer : DRW::DwgHardPointer;
        radiusDiameter.valueDependencyHandle = 0x553u;
        radiusDiameter.dimensionDependencyCode = invalidMode == 1
            ? DRW::DwgSoftPointer : DRW::DwgHardPointer;
        radiusDiameter.dimensionDependencyHandle = 0x554u;
        radiusDiameter.radiusDiameterMode = invalidMode == 2 ? 255u : 1u;
        radiusDiameter.hasRadiusDiameterMode = invalidMode != 3;
        profile.nodes.push_back(radiusDiameter);

        Frame profileObject;
        Frame nextObject;
        std::vector<std::uint8_t> profileFrame;
        std::vector<std::uint8_t> nextFrame;
        const bool profileBuilt = makeFrame(profile, profileObject)
            && wrapFrame(profileObject, profileFrame)
            && makeFrame(sentinel, nextObject)
            && wrapFrame(nextObject, nextFrame);
        t.expect(profileBuilt,
                 "AC1024 Radius/Diameter failure profiles are generated from scratch");
        if (!profileBuilt)
            continue;

        const auto nextOffset = static_cast<std::uint32_t>(profileFrame.size());
        std::vector<std::uint8_t> profileBytes = profileFrame;
        profileBytes.insert(profileBytes.end(), nextFrame.begin(),
                            nextFrame.end());
        AssociativeConstraintGroupDispatchReader profileReader(
            profileBytes, classNumber);
        PersistentManagerDispatchSink profileSink;
        const bool profileRead = profileReader.readObjects(profileBytes,
            {{sourceHandle, 0u, 0u}, {sentinelHandle, nextOffset, 1u}},
            profileSink);
        const auto parsedSource = std::find_if(
            profileSink.typed.begin(), profileSink.typed.end(),
            [sourceHandle](const DRW_AssociativeObject& value) {
                return value.handle == sourceHandle;
            });
        const auto rawSource = std::find_if(
            profileSink.raw.begin(), profileSink.raw.end(),
            [sourceHandle](const DRW_UnsupportedObject& value) {
                return value.m_handle == sourceHandle;
            });
        const bool untypedRadiusDiameter =
            parsedSource != profileSink.typed.end()
            && parsedSource->m_constraintNodes.size() == 1u
            && parsedSource->m_constraintNodes.front().m_className
                   == "AcRadiusDiameterConstraint"
            && !parsedSource->m_constraintNodes.front().m_classDataParsed
            && parsedSource->m_constraintNodes.front().m_dataKind
                   == DRW_AssociativeConstraintNode::DataKind::Unsupported
            && !parsedSource->m_constraintNodes.front()
                    .m_hasValueDependencyHandle
            && !parsedSource->m_constraintNodes.front()
                    .m_hasDimensionDependencyHandle;
        const bool profileMatches = profileRead
            && profileReader.objectFailures() == 0u
            && parsedSource != profileSink.typed.end()
            && !parsedSource->m_constraintGroupBodyParsed
            && parsedSource->m_constraintNodeCount == 1
            && !parsedSource->m_constraintNodesParsed
            && parsedSource->m_prefixStatuses.size() == 2u
            && parsedSource->m_prefixStatuses.back().m_status
                   == DRW_AssociativePrefixStatus::ParseStatus::Partial
            && untypedRadiusDiameter
            && rawSource != profileSink.raw.end()
            && !rawSource->m_typedPayloadValidated
            && std::any_of(profileSink.typed.begin(), profileSink.typed.end(),
                [sentinelHandle](const DRW_AssociativeObject& value) {
                    return value.handle == sentinelHandle
                        && value.m_constraintGroupBodyParsed;
                });
        t.expect(profileMatches,
                 invalidMode == 0
                     ? "wrong value-dependency handle role preserves Radius/Diameter raw data and following-OBJECT recovery"
                     : invalidMode == 1
                         ? "wrong dimension-dependency handle role preserves raw data and following-OBJECT recovery"
                         : invalidMode == 2
                             ? "undocumented Radius/Diameter mode remains raw with following-OBJECT recovery"
                             : "missing Radius/Diameter mode byte remains raw with following-OBJECT recovery");
    }
}

void testAssocConstraintGroupGeneratedProfile12(TestContext& t) {
    using namespace associative_constraint_group_test;
    constexpr std::uint16_t classNumber = 602u;
    constexpr std::uint32_t sourceHandle = 0xA100u;
    constexpr std::uint32_t sentinelHandle = 0xA101u;
    Options sentinel;
    sentinel.classNumber = classNumber;
    sentinel.handle = sentinelHandle;
    sentinel.actions.clear();
    sentinel.nodes.clear();
    {
        Options profile;
        profile.classNumber = classNumber;
        profile.handle = sourceHandle;
        profile.groupVersion = 0;
        profile.nextNodeId = 523;
        profile.actions.clear();

        Node datumLine;
        datumLine.id = 412;
        datumLine.connections = {406, 398};
        datumLine.className = "AcConstrainedDatumLine";
        datumLine.hasDatumLineBody = true;
        datumLine.geometryDependencyCode = DRW::DwgSoftPointer;
        datumLine.geometryDependencyHandle = 0u;
        datumLine.geometryNodeId = 0;
        datumLine.point = DRW_Coord(0.0, 0.0, 0.0);
        datumLine.direction = DRW_Coord(1.0, 0.0, 0.0);
        profile.nodes.push_back(datumLine);

        Node implicitPoint;
        implicitPoint.id = 413;
        implicitPoint.connections = {412};
        implicitPoint.className = "AcConstrainedImplicitPoint";
        implicitPoint.hasImplicitPointBody = true;
        implicitPoint.geometryDependencyCode = DRW::DwgSoftPointer;
        implicitPoint.geometryDependencyHandle = 0xA007u;
        implicitPoint.geometryNodeId = 0;
        implicitPoint.hasPoint = true;
        implicitPoint.point = DRW_Coord(5.0, 6.0, 7.0);
        implicitPoint.pointType = 1u;
        implicitPoint.pointIndex = 2;
        implicitPoint.curveNodeId = 19;
        profile.nodes.push_back(implicitPoint);

        Frame profileObject;
        Frame nextObject;
        std::vector<std::uint8_t> profileFrame;
        std::vector<std::uint8_t> nextFrame;
        const bool profileBuilt = makeFrame(profile, profileObject)
            && wrapFrame(profileObject, profileFrame)
            && makeFrame(sentinel, nextObject)
            && wrapFrame(nextObject, nextFrame);
        t.expect(profileBuilt,
                 "AC1024 datum-line profile is generated from scratch");
        if (profileBuilt) {
            const auto nextOffset =
                static_cast<std::uint32_t>(profileFrame.size());
            std::vector<std::uint8_t> profileBytes = profileFrame;
            profileBytes.insert(profileBytes.end(), nextFrame.begin(),
                                nextFrame.end());
            AssociativeConstraintGroupDispatchReader profileReader(
                profileBytes, classNumber);
            PersistentManagerDispatchSink profileSink;
            const bool profileRead = profileReader.readObjects(profileBytes,
                {{sourceHandle, 0u, 0u}, {sentinelHandle, nextOffset, 1u}},
                profileSink);
            const auto parsedSource = std::find_if(
                profileSink.typed.begin(), profileSink.typed.end(),
                [sourceHandle](const DRW_AssociativeObject& value) {
                    return value.handle == sourceHandle;
                });
            const auto rawSource = std::find_if(
                profileSink.raw.begin(), profileSink.raw.end(),
                [sourceHandle](const DRW_UnsupportedObject& value) {
                    return value.m_handle == sourceHandle;
                });
            bool nodesMatch = parsedSource != profileSink.typed.end()
                && parsedSource->m_constraintNodes.size() == 2u;
            if (nodesMatch) {
                const auto& parsedDatumLine =
                    parsedSource->m_constraintNodes[0];
                const auto& parsedPoint = parsedSource->m_constraintNodes[1];
                nodesMatch = parsedDatumLine.m_className
                        == "AcConstrainedDatumLine"
                    && parsedDatumLine.m_nodeId == 412
                    && parsedDatumLine.m_connections
                           == std::vector<std::int32_t>{406, 398}
                    && parsedDatumLine.m_dataKind
                           == DRW_AssociativeConstraintNode::DataKind::Line
                    && parsedDatumLine.m_classDataParsed
                    && parsedDatumLine.m_hasGeometryDependency
                    && parsedDatumLine.m_geometryDependencyCode
                           == DRW::DwgSoftPointer
                    && parsedDatumLine.m_geometryDependencyHandle == 0u
                    && parsedDatumLine.m_geometryNodeId == 0
                    && parsedDatumLine.m_hasPoint
                    && parsedDatumLine.m_point.x == 0.0
                    && parsedDatumLine.m_point.y == 0.0
                    && parsedDatumLine.m_point.z == 0.0
                    && parsedDatumLine.m_direction.x == 1.0
                    && parsedDatumLine.m_direction.y == 0.0
                    && parsedDatumLine.m_direction.z == 0.0
                    && !parsedDatumLine.m_isRay
                    && parsedPoint.m_className
                           == "AcConstrainedImplicitPoint"
                    && parsedPoint.m_nodeId == 413
                    && parsedPoint.m_dataKind
                           == DRW_AssociativeConstraintNode::DataKind::ImplicitPoint
                    && parsedPoint.m_hasGeometryDependency
                    && parsedPoint.m_geometryDependencyCode
                           == DRW::DwgSoftPointer
                    && parsedPoint.m_geometryDependencyHandle == 0xA007u
                    && parsedPoint.m_hasPoint
                    && parsedPoint.m_point.x == 5.0
                    && parsedPoint.m_point.y == 6.0
                    && parsedPoint.m_point.z == 7.0;
            }
            const bool profileMatches = profileRead
                && profileReader.objectFailures() == 0u
                && parsedSource != profileSink.typed.end()
                && parsedSource->m_constraintGroupBodyParsed
                && parsedSource->m_constraintNodeCount == 2
                && parsedSource->m_constraintNodesParsed
                && nodesMatch
                && rawSource != profileSink.raw.end()
                && !rawSource->m_typedPayloadValidated
                && std::any_of(profileSink.typed.begin(), profileSink.typed.end(),
                    [sentinelHandle](const DRW_AssociativeObject& value) {
                        return value.handle == sentinelHandle
                            && value.m_constraintGroupBodyParsed;
                    });
            t.expect(profileMatches,
                     "datum-line null soft pointer and point/direction decode while preserving the following implicit-point handle");
        }
    }
}

void testAssocConstraintGroupGeneratedProfile13(TestContext& t) {
    using namespace associative_constraint_group_test;
    constexpr std::uint16_t classNumber = 602u;
    constexpr std::uint32_t sourceHandle = 0xA100u;
    constexpr std::uint32_t sentinelHandle = 0xA101u;
    Options sentinel;
    sentinel.classNumber = classNumber;
    sentinel.handle = sentinelHandle;
    sentinel.actions.clear();
    sentinel.nodes.clear();
    for (int invalidMode = 0; invalidMode < 4; ++invalidMode) {
        Options profile;
        profile.classNumber = classNumber;
        profile.handle = sourceHandle;
        profile.groupVersion = 0;
        profile.nextNodeId = 523;
        profile.actions.clear();

        Node datumLine;
        datumLine.id = 412;
        datumLine.connections = {406, 398};
        datumLine.className = "AcConstrainedDatumLine";
        datumLine.hasDatumLineBody = true;
        datumLine.geometryDependencyCode = invalidMode == 0
            ? DRW::DwgHardPointer : DRW::DwgSoftPointer;
        datumLine.geometryDependencyHandle = invalidMode == 1
            ? 0xA008u : 0u;
        datumLine.geometryNodeId = 0;
        datumLine.point = DRW_Coord(0.0, 0.0, 0.0);
        datumLine.direction = invalidMode == 3
            ? DRW_Coord(0.0, 0.0, 0.0)
            : DRW_Coord(1.0, 0.0, 0.0);
        datumLine.hasDatumLineDirection = invalidMode != 2;
        profile.nodes.push_back(datumLine);

        Frame profileObject;
        Frame nextObject;
        std::vector<std::uint8_t> profileFrame;
        std::vector<std::uint8_t> nextFrame;
        const bool profileBuilt = makeFrame(profile, profileObject)
            && wrapFrame(profileObject, profileFrame)
            && makeFrame(sentinel, nextObject)
            && wrapFrame(nextObject, nextFrame);
        t.expect(profileBuilt,
                 "AC1024 datum-line failure profiles are generated from scratch");
        if (!profileBuilt)
            continue;

        const auto nextOffset = static_cast<std::uint32_t>(profileFrame.size());
        std::vector<std::uint8_t> profileBytes = profileFrame;
        profileBytes.insert(profileBytes.end(), nextFrame.begin(),
                            nextFrame.end());
        AssociativeConstraintGroupDispatchReader profileReader(
            profileBytes, classNumber);
        PersistentManagerDispatchSink profileSink;
        const bool profileRead = profileReader.readObjects(profileBytes,
            {{sourceHandle, 0u, 0u}, {sentinelHandle, nextOffset, 1u}},
            profileSink);
        const auto parsedSource = std::find_if(
            profileSink.typed.begin(), profileSink.typed.end(),
            [sourceHandle](const DRW_AssociativeObject& value) {
                return value.handle == sourceHandle;
            });
        const auto rawSource = std::find_if(
            profileSink.raw.begin(), profileSink.raw.end(),
            [sourceHandle](const DRW_UnsupportedObject& value) {
                return value.m_handle == sourceHandle;
            });
        const bool untypedDatumLine = parsedSource != profileSink.typed.end()
            && parsedSource->m_constraintNodes.size() == 1u
            && parsedSource->m_constraintNodes.front().m_className
                   == "AcConstrainedDatumLine"
            && !parsedSource->m_constraintNodes.front().m_classDataParsed
            && parsedSource->m_constraintNodes.front().m_dataKind
                   == DRW_AssociativeConstraintNode::DataKind::Unsupported
            && !parsedSource->m_constraintNodes.front()
                    .m_hasGeometryDependency;
        const bool profileMatches = profileRead
            && profileReader.objectFailures() == 0u
            && parsedSource != profileSink.typed.end()
            && !parsedSource->m_constraintGroupBodyParsed
            && parsedSource->m_constraintNodeCount == 1
            && !parsedSource->m_constraintNodesParsed
            && parsedSource->m_prefixStatuses.size() == 2u
            && parsedSource->m_prefixStatuses.back().m_status
                   == DRW_AssociativePrefixStatus::ParseStatus::Partial
            && untypedDatumLine
            && rawSource != profileSink.raw.end()
            && !rawSource->m_typedPayloadValidated
            && std::any_of(profileSink.typed.begin(), profileSink.typed.end(),
                [sentinelHandle](const DRW_AssociativeObject& value) {
                    return value.handle == sentinelHandle
                        && value.m_constraintGroupBodyParsed;
                });
        t.expect(profileMatches,
                 invalidMode == 0
                     ? "wrong datum-line dependency role preserves raw data and following-OBJECT recovery"
                     : invalidMode == 1
                         ? "non-null datum-line dependency remains raw and following-OBJECT recovers"
                         : invalidMode == 2
                             ? "truncated datum-line direction remains raw and following-OBJECT recovers"
                             : "zero datum-line direction remains raw and following-OBJECT recovers");
    }
}

void testAssociativeConstraintGroupGenerated(TestContext& t) {
    if (!testAssocConstraintGroupGeneratedBaseAndInline(t))
        return;
    testAssocConstraintGroupGeneratedProfile00(t);
    testAssocConstraintGroupGeneratedProfile01(t);
    testAssocConstraintGroupGeneratedProfile02(t);
    testAssocConstraintGroupGeneratedProfile03(t);
    testAssocConstraintGroupGeneratedProfile04(t);
    testAssocConstraintGroupGeneratedProfile05(t);
    testAssocConstraintGroupGeneratedProfile06(t);
    testAssocConstraintGroupGeneratedProfile07(t);
    testAssocConstraintGroupGeneratedProfile08(t);
    testAssocConstraintGroupGeneratedProfile09(t);
    testAssocConstraintGroupGeneratedProfile10(t);
    testAssocConstraintGroupGeneratedProfile11(t);
    testAssocConstraintGroupGeneratedProfile12(t);
    testAssocConstraintGroupGeneratedProfile13(t);
}
}
