namespace {
void testLegacyDictionaryGroupCommonLinkEvidence(TestContext& t) {
    for (const DRW::Version version : {DRW::AC1012, DRW::AC1014}) {
        DRW_TextCodec codec;
        codec.setVersion(version, false);

        GroupEncodeProbe group;
        group.handle = 0xA650u;
        group.parentHandle = 0xA64Fu;
        group.reactorHandles = {0xA64Eu};
        group.xDictHandle = 0xA64Du;
        group.setDwgCommonObjectState(1, 0, false);
        group.m_description = "LEGACY_GROUP";
        group.m_entityHandles = {0xA500u};
        LegacyObjectLinkFrame groupFrame;
        const bool groupBuilt = makeLegacyObjectLinkFrame(
            version, DRW_Group::kDwgFixedType, group, groupFrame);
        t.expect(groupBuilt, "R13/R14 GROUP common-link control builds");
        if (groupBuilt) {
            dwgBuffer input(groupFrame.bytes.data(), groupFrame.bytes.size(),
                            &codec);
            GroupEncodeProbe parsed;
            const bool read = parsed.parseDwg(version, &input);
            t.expect(read && parsed.hasDwgCommonLinkTail()
                         && parsed.hasCompleteDwgEntityHandles()
                         && parsed.parentHandle == group.parentHandle
                         && parsed.reactorHandles == group.reactorHandles
                         && parsed.xDictHandle == group.xDictHandle
                         && parsed.m_entityHandles == group.m_entityHandles,
                     "R13/R14 GROUP proves bounded common links and ordered hard-pointer members");

            dwgBufferW wideMemberWriter;
            appendBitRange(wideMemberWriter, groupFrame.bytes, 0u,
                           groupFrame.lastPayloadHandleBit);
            wideMemberWriter.putFixedHandle(DRW::DwgHardPointer, 5u,
                                             UINT64_C(0x100000001));
            appendBitRange(wideMemberWriter, groupFrame.bytes,
                           groupFrame.lastPayloadHandleEndBit, groupFrame.endBit);
            wideMemberWriter.alignToByte();
            dwgBuffer wideInput(wideMemberWriter.data().data(), wideMemberWriter.size(), &codec);
            GroupEncodeProbe wide;
            const bool refused = wideMemberWriter.isGood() && !wide.parseDwg(version, &wideInput)
                && !wideInput.isGood() && !wide.hasDwgCommonLinkTail()
                && !wide.hasCompleteDwgEntityHandles() && wide.m_entityHandles.empty();
            dwgBuffer retryInput(groupFrame.bytes.data(), groupFrame.bytes.size(), &codec);
            const bool retried = wide.parseDwg(version, &retryInput);
            t.expect(refused && retried && retryInput.isGood()
                         && wide.hasDwgCommonLinkTail() && wide.hasCompleteDwgEntityHandles()
                         && wide.m_entityHandles == group.m_entityHandles,
                     "R13/R14 GROUP rejects an unrepresentable member and accepts corrected retry");

            dwgBufferW followed;
            appendBitRange(followed, groupFrame.bytes, 0u,
                           groupFrame.endBit);
            dwgBufferW followingHandle;
            dwgHandle sentinel;
            sentinel.code = DRW::DwgSoftPointer;
            sentinel.ref = 0xCAFEu;
            sentinel.ref64 = sentinel.ref;
            followingHandle.putHandle(sentinel);
            appendBits(followed, followingHandle);
            followed.alignToByte();
            dwgBuffer followedInput(followed.data().data(),
                                    followed.size(), &codec);
            GroupEncodeProbe followedGroup;
            const bool followedRead =
                followedGroup.parseDwg(version, &followedInput);
            const dwgHandle next = followedInput.getHandle();
            t.expect(followedRead && followedGroup.hasDwgCommonLinkTail()
                         && followedInput.isGood()
                         && next.code == DRW::DwgSoftPointer
                         && next.ref == 0xCAFEu,
                     "R13/R14 GROUP leaves a following handle untouched");

            auto wrongReactorCount = groupFrame.bytes;
            // The BL count 1 is encoded as the two-bit 01 selector and one
            // byte. Replace that payload with 2 without changing its width.
            replaceBitField(wrongReactorCount,
                            groupFrame.reactorCountBit, 10u, 0x102u);
            dwgBuffer wrongCountInput(wrongReactorCount.data(),
                                      wrongReactorCount.size(), &codec);
            GroupEncodeProbe wrongCount;
            t.expect(!wrongCount.parseDwg(version, &wrongCountInput)
                         && !wrongCountInput.isGood()
                         && !wrongCount.hasDwgCommonLinkTail()
                         && !wrongCount.hasCompleteDwgEntityHandles(),
                     "R13/R14 GROUP reactor-count mismatch withholds common-link evidence");

            auto wrongOwnerRole = groupFrame.bytes;
            replaceFourBits(wrongOwnerRole, groupFrame.commonOwnerBit,
                            DRW::DwgHardPointer);
            dwgBuffer wrongOwnerInput(wrongOwnerRole.data(),
                                      wrongOwnerRole.size(), &codec);
            GroupEncodeProbe wrongOwner;
            t.expect(!wrongOwner.parseDwg(version, &wrongOwnerInput)
                         && !wrongOwnerInput.isGood()
                         && !wrongOwner.hasDwgCommonLinkTail()
                         && !wrongOwner.hasCompleteDwgEntityHandles(),
                     "R13/R14 GROUP rejects a common-parent handle-role mismatch");

            auto wrongReactorRole = groupFrame.bytes;
            replaceFourBits(wrongReactorRole,
                            groupFrame.commonReactorBit,
                            DRW::DwgHardPointer);
            dwgBuffer wrongReactorInput(wrongReactorRole.data(),
                                        wrongReactorRole.size(), &codec);
            GroupEncodeProbe wrongReactor;
            t.expect(!wrongReactor.parseDwg(version, &wrongReactorInput)
                         && !wrongReactorInput.isGood()
                         && !wrongReactor.hasDwgCommonLinkTail(),
                     "R13/R14 GROUP rejects a reactor handle-role mismatch");

            auto wrongXDictRole = groupFrame.bytes;
            replaceFourBits(wrongXDictRole, groupFrame.commonXDictBit,
                            DRW::DwgSoftPointer);
            dwgBuffer wrongXDictInput(wrongXDictRole.data(),
                                      wrongXDictRole.size(), &codec);
            GroupEncodeProbe wrongXDict;
            t.expect(!wrongXDict.parseDwg(version, &wrongXDictInput)
                         && !wrongXDictInput.isGood()
                         && !wrongXDict.hasDwgCommonLinkTail(),
                     "R13/R14 GROUP rejects an extension-dictionary handle-role mismatch");

            auto wrongMemberRole = groupFrame.bytes;
            replaceFourBits(wrongMemberRole, groupFrame.lastPayloadHandleBit,
                            DRW::DwgSoftPointer);
            dwgBuffer wrongMemberInput(wrongMemberRole.data(),
                                      wrongMemberRole.size(), &codec);
            GroupEncodeProbe wrongMember;
            t.expect(!wrongMember.parseDwg(version, &wrongMemberInput)
                         && !wrongMemberInput.isGood()
                         && !wrongMember.hasDwgCommonLinkTail()
                         && !wrongMember.hasCompleteDwgEntityHandles(),
                     "R13/R14 GROUP rejects a member handle-role mismatch");

            auto truncated = groupFrame.bytes;
            truncated.pop_back();
            dwgBuffer truncatedInput(truncated.data(), truncated.size(),
                                     &codec);
            GroupEncodeProbe truncatedGroup;
            t.expect(!truncatedGroup.parseDwg(version, &truncatedInput)
                         && !truncatedInput.isGood()
                         && !truncatedGroup.hasDwgCommonLinkTail(),
                     "R13/R14 GROUP truncation withholds common-link evidence");
        }

        DictionaryEncodeProbe dictionary;
        dictionary.handle = 0xB650u;
        dictionary.parentHandle = 0xB64Fu;
        dictionary.reactorHandles = {0xB64Eu};
        dictionary.xDictHandle = 0xB64Du;
        dictionary.setDwgCommonObjectState(1, 0, false);
        dictionary.m_entries = {{"LEGACY_ENTRY", 0xB500u}};
        LegacyObjectLinkFrame dictionaryFrame;
        const bool dictionaryBuilt = makeLegacyObjectLinkFrame(
            version, DRW_Dictionary::kDwgFixedType, dictionary,
            dictionaryFrame);
        t.expect(dictionaryBuilt,
                 "R13/R14 DICTIONARY common-link control builds");
        if (dictionaryBuilt) {
            dwgBuffer input(dictionaryFrame.bytes.data(),
                            dictionaryFrame.bytes.size(), &codec);
            DictionaryEncodeProbe parsed;
            const bool read = parsed.parseDwg(version, &input);
            t.expect(read && parsed.hasDwgCommonLinkTail()
                         && parsed.hasCompleteDwgEntries()
                         && parsed.parentHandle == dictionary.parentHandle
                         && parsed.reactorHandles == dictionary.reactorHandles
                         && parsed.xDictHandle == dictionary.xDictHandle
                         && parsed.m_entries.size() == 1u
                         && parsed.m_entries.front().m_name == "LEGACY_ENTRY"
                         && parsed.m_entries.front().m_handle == 0xB500u,
                     "R13/R14 DICTIONARY proves bounded common links and soft-owner item");

            auto wrongOwnerRole = dictionaryFrame.bytes;
            replaceFourBits(wrongOwnerRole,
                            dictionaryFrame.commonOwnerBit,
                            DRW::DwgHardPointer);
            dwgBuffer wrongOwnerInput(wrongOwnerRole.data(),
                                      wrongOwnerRole.size(), &codec);
            DictionaryEncodeProbe wrongOwner;
            t.expect(!wrongOwner.parseDwg(version, &wrongOwnerInput)
                         && !wrongOwnerInput.isGood()
                         && !wrongOwner.hasDwgCommonLinkTail()
                         && !wrongOwner.hasCompleteDwgEntries(),
                     "R13/R14 DICTIONARY rejects a common-parent handle-role mismatch");
        }
    }
}

void testAc1018PlusLayerBodyHandleRoles(TestContext& t) {
    const auto versionName = [](DRW::Version version) -> const char* {
        switch (version) {
        case DRW::AC1018: return "AC1018";
        case DRW::AC1021: return "AC1021";
        case DRW::AC1024: return "AC1024";
        case DRW::AC1027: return "AC1027";
        case DRW::AC1032: return "AC1032";
        default: return "unexpected-version";
        }
    };
    const auto parse = [](DRW::Version version, LayerHandleRoleProbe& layer,
                          const std::vector<std::uint8_t>& bytes,
                          std::uint32_t handleBits) {
        DRW_TextCodec codec;
        codec.setVersion(version, false);
        dwgBuffer input(bytes.data(), bytes.size(), &codec);
        return layer.parseDwg(version, &input, handleBits);
    };

    for (const DRW::Version version : {DRW::AC1018, DRW::AC1021,
                                       DRW::AC1024, DRW::AC1027,
                                       DRW::AC1032}) {
        std::vector<std::string> roles{"xrefBlock", "plotStyle"};
        std::vector<std::uint32_t> targets{0x21u, 0x31u};
        if (version > DRW::AC1018) {
            roles.push_back("material");
            targets.push_back(0x41u);
        }
        roles.push_back("lineType");
        targets.push_back(0x51u);
        if (version >= DRW::AC1027) {
            roles.push_back("unknown");
            targets.push_back(0x61u);
        }

        LayerHandleFrame validFrame;
        const bool built = makeAc1018PlusLayerHandleFrame(version, validFrame);
        t.expect(built, std::string("generated LAYER body handle profile builds for ")
                     + versionName(version));
        if (!built)
            continue;

        dwgBuffer commonOracle(validFrame.bytes.data(), validFrame.bytes.size());
        const bool commonPositioned = commonOracle.setPosition(validFrame.handleStartBit / 8u);
        commonOracle.setBitPos(static_cast<std::uint8_t>(validFrame.handleStartBit % 8u));
        (void)commonOracle.getHandle();
        const auto xdictBit = commonOracle.getPosition() * 8u + commonOracle.getBitPos();
        const auto xdict = commonOracle.getHandle();
        const bool commonLocated = commonPositioned && commonOracle.isGood()
            && xdict.rawCode == 0u && xdict.size == 0u;
        t.expect(commonLocated, std::string("LAYER ") + versionName(version)
                     + " null xdictionary offset is independently located");
        if (commonLocated && version > DRW::AC1018) {
            auto wrongCommonRole = validFrame.bytes;
            replaceFourBits(wrongCommonRole, xdictBit, DRW::DwgSoftPointer);
            DRW_TextCodec shellCodec;
            shellCodec.setVersion(version, false);
            dwgBuffer badInput(wrongCommonRole.data(), wrongCommonRole.size(), &shellCodec);
            CommonHandleShellProbe badShell;
            const bool rejected = !badShell.parse(version, &badInput, validFrame.handleBits);
            t.expect(rejected,
                     std::string("LAYER ") + versionName(version)
                         + " common shell continues to reject soft-pointer null xdictionary");
            dwgBuffer goodInput(validFrame.bytes.data(), validFrame.bytes.size(), &shellCodec);
            CommonHandleShellProbe goodShell;
            t.expect(goodShell.parse(version, &goodInput, validFrame.handleBits),
                     std::string("LAYER ") + versionName(version)
                         + " common shell accepts the original null spelling");
        }

        const auto fieldFor = [](DRW_Layer& layer, const std::string& role)
            -> dwgHandle& {
            if (role == "xrefBlock") return layer.xrefBlockHandle;
            if (role == "plotStyle") return layer.plotStyleHandle;
            if (role == "material") return layer.materialHandle;
            if (role == "lineType") return layer.lTypeH;
            return layer.unknownHandle;
        };
        LayerHandleRoleProbe valid;
        const bool parsed = parse(version, valid, validFrame.bytes,
                                  validFrame.handleBits);
        t.expect(parsed && valid.handle == 0x100u && valid.name == "LAYER0",
                 std::string("LAYER parser reads generated ") + versionName(version)
                     + " handle-role profile");
        if (parsed) {
            const auto& spans = valid.dwgHandleFieldSpans();
            bool exactSpans = spans.size() == roles.size();
            std::uint64_t nextBit = validFrame.handleStartBit + 24u;
            for (std::size_t i = 0u; i < spans.size() && i < roles.size(); ++i) {
                const dwgHandle& field = fieldFor(valid, roles[i]);
                exactSpans = exactSpans && spans[i].m_name == roles[i]
                    && spans[i].m_version == version
                    && spans[i].m_parseComplete && spans[i].m_startBit == nextBit
                    && spans[i].m_bitSize == 16u
                    && field.rawCode == DRW::DwgHardPointer
                    && field.ref == targets[i];
                nextBit += spans[i].m_bitSize;
            }
            exactSpans = exactSpans
                && nextBit == validFrame.handleStartBit + validFrame.handleBits;
            t.expect(exactSpans, std::string("LAYER ") + versionName(version)
                         + " body spans match ordered hard pointers through exact stream end");
        }

        LayerHandleFrame unsignedFlagsFrame;
        const bool unsignedFlagsBuilt = makeAc1018PlusLayerHandleFrame(
            version, unsignedFlagsFrame, true, DRW_LW_Conv::width05);
        LayerHandleRoleProbe unsignedFlagsLayer;
        const bool unsignedFlagsRead = unsignedFlagsBuilt
            && parse(version, unsignedFlagsLayer, unsignedFlagsFrame.bytes,
                     unsignedFlagsFrame.handleBits);
        t.expect(unsignedFlagsRead
                     && unsignedFlagsLayer.lWeight == DRW_LW_Conv::width05
                     && unsignedFlagsLayer.validateDxf(),
                 std::string("LAYER ") + versionName(version)
                     + " reads the R2000+ flag BS as unsigned, preserving lineweight 5");

        LayerHandleFrame nullFrame;
        const bool nullBuilt = makeAc1018PlusLayerHandleFrame(
            version, nullFrame, false);
        LayerHandleRoleProbe nullLayer;
        const bool nullRead = nullBuilt
            && parse(version, nullLayer, nullFrame.bytes, nullFrame.handleBits);
        bool nullProfile = nullRead
            && nullLayer.dwgHandleFieldSpans().size() == roles.size();
        if (nullProfile) {
            std::uint64_t nextBit = nullFrame.handleStartBit + 24u;
            for (std::size_t i = 0u; i < roles.size(); ++i) {
                const auto& span = nullLayer.dwgHandleFieldSpans()[i];
                nullProfile = nullProfile && span.m_name == roles[i]
                    && span.m_startBit == nextBit && span.m_bitSize == 8u
                    && span.m_parseComplete
                    && fieldFor(nullLayer, roles[i]).rawCode
                        == DRW::DwgNullReference;
                nextBit += span.m_bitSize;
            }
            nullProfile = nullProfile
                && nextBit == nullFrame.handleStartBit + nullFrame.handleBits;
        }
        t.expect(nullProfile, std::string("LAYER ") + versionName(version)
                     + " accepts canonical null references with exact spans");

        if (version >= DRW::AC1027) {
            LayerHandleFrame typedNullFrame;
            LayerHandleRoleProbe typedNullLayer;
            const bool typedNullRead = makeAc1018PlusLayerHandleFrame(
                version, typedNullFrame, true, DRW_LW_Conv::widthDefault, true)
                && parse(version, typedNullLayer, typedNullFrame.bytes,
                         typedNullFrame.handleBits);
            t.expect(typedNullRead && typedNullLayer.unknownHandle.ref == 0u
                         && typedNullLayer.unknownHandle.rawCode == DRW::DwgHardPointer
                         && typedNullLayer.lTypeH.ref == 0x51u
                         && !typedNullLayer.dwgHandleFieldSpans().empty()
                         && typedNullLayer.dwgHandleFieldSpans().back().m_bitSize == 8u,
                     std::string(versionName(version))
                         + " LAYER preserves an explicitly typed trailing null");
            if (typedNullRead) {
                dwgBufferW body, strings, handles;
                body.putRawChar8(0x11u);
                strings.putRawChar8(0x22u);
                handles.putRawChar8(0x33u);
                const auto priorBody = body.data();
                const auto priorStrings = strings.data();
                const auto priorHandles = handles.data();
                const auto priorColor = typedNullLayer.color;
                typedNullLayer.color = 257;
                const bool rejected = !typedNullLayer.encodeDwg(
                    version, &body, &strings, &handles);
                t.expect(rejected && body.data() == priorBody
                             && strings.data() == priorStrings
                             && handles.data() == priorHandles
                             && typedNullLayer.unknownHandle.rawCode == DRW::DwgHardPointer,
                         std::string(versionName(version))
                             + " invalid LAYER rolls back typed-null output");
                typedNullLayer.color = priorColor;
                const bool reencoded = typedNullLayer.encodeDwg(
                    version, &body, &strings, &handles);
                t.expect(reencoded && handles.data().size() > priorHandles.size()
                             && handles.data().back() == 0x50u,
                         std::string("parsed ") + versionName(version)
                             + " LAYER retries with trailing hard-pointer null");
            }
        }

        for (std::size_t index = 0u; index < roles.size(); ++index) {
            std::vector<std::uint8_t> invalidBytes = validFrame.bytes;
            const std::uint64_t fieldStartBit = validFrame.handleStartBit
                + 24u + 16u * index;
            if ((fieldStartBit + 4u) > invalidBytes.size() * 8u) {
                t.expect(false, "generated role byte exists for " + roles[index]);
                continue;
            }
            replaceBitField(invalidBytes, fieldStartBit, 4u,
                            DRW::DwgSoftPointer);

            LayerHandleRoleProbe retryable;
            const bool legacyLayerLtype = version == DRW::AC1021
                && roles[index] == "lineType";
            const bool wrongRoleParsed = parse(
                version, retryable, invalidBytes, validFrame.handleBits);
            if (legacyLayerLtype) {
                const auto& spans = retryable.dwgHandleFieldSpans();
                t.expect(wrongRoleParsed && retryable.handle == 0x100u
                             && retryable.lTypeH.rawCode == DRW::DwgSoftPointer
                             && spans.size() == roles.size()
                             && spans[index].m_name == "lineType"
                             && spans[index].m_rawHandleCode == DRW::DwgSoftPointer,
                         "tracked LibreCAD AC1021 LAYER LTYPE soft pointer stays "
                         "readable and its role is retained");
            } else {
                t.expect(!wrongRoleParsed && retryable.handle == 0u
                             && retryable.name.empty()
                             && retryable.dwgHandleFieldSpans().empty(),
                         "wrong LAYER " + roles[index]
                             + " role rejects atomically in " + versionName(version));
            }
            t.expect(parse(version, retryable, validFrame.bytes,
                           validFrame.handleBits)
                         && retryable.handle == 0x100u
                         && retryable.dwgHandleFieldSpans().size() == roles.size(),
                     "corrected LAYER " + roles[index]
                         + " retries on same " + versionName(version)
                         + " parser");
        }

        std::vector<std::uint8_t> truncatedBytes = validFrame.bytes;
        truncatedBytes.pop_back();
        LayerHandleRoleProbe truncated;
        const bool truncatedRejected = !parse(
            version, truncated, truncatedBytes, validFrame.handleBits - 8u);
        t.expect(truncatedRejected && truncated.handle == 0u
                     && truncated.name.empty()
                     && truncated.dwgHandleFieldSpans().empty(),
                 std::string("truncated LAYER final handle field rejects atomically in ")
                     + versionName(version));
        t.expect(parse(version, truncated, validFrame.bytes,
                       validFrame.handleBits)
                     && truncated.handle == 0x100u
                     && truncated.dwgHandleFieldSpans().size() == roles.size(),
                 std::string("complete LAYER retries after final-handle truncation in ")
                     + versionName(version));
    }
}

void testAc1015PlusDimstyleBodyHandleRoles(TestContext& t) {
    const auto versionName = [](DRW::Version version) -> const char* {
        switch (version) {
        case DRW::AC1015: return "AC1015";
        case DRW::AC1018: return "AC1018";
        case DRW::AC1021: return "AC1021";
        case DRW::AC1024: return "AC1024";
        case DRW::AC1027: return "AC1027";
        case DRW::AC1032: return "AC1032";
        default: return "unexpected-version";
        }
    };
    const auto fieldsFor = [](DRW::Version version) {
        std::vector<std::pair<std::string, std::uint32_t>> fields{
            {"xrefBlock", 0xA701u}, {"dimtxsty", 0xA702u}};
        if (version >= DRW::AC1015) {
            fields.emplace_back("leaderBlock", 0xA703u);
            fields.emplace_back("dimblk", 0xA704u);
            fields.emplace_back("dimblk1", 0xA705u);
            fields.emplace_back("dimblk2", 0xA706u);
        }
        if (version >= DRW::AC1021) {
            fields.emplace_back("dimltype", 0xA707u);
            fields.emplace_back("dimltex1", 0xA708u);
            fields.emplace_back("dimltex2", 0xA709u);
        }
        return fields;
    };
    const auto fieldFor = [](DRW_Dimstyle& style, const std::string& name)
        -> dwgHandle& {
        if (name == "xrefBlock") return style.xrefBlockHandle;
        if (name == "dimtxsty") return style.dimtxstyH;
        if (name == "leaderBlock") return style.dimldrblkH;
        if (name == "dimblk") return style.dimblkH;
        if (name == "dimblk1") return style.dimblk1H;
        if (name == "dimblk2") return style.dimblk2H;
        if (name == "dimltype") return style.dimltypeH;
        if (name == "dimltex1") return style.dimltex1H;
        return style.dimltex2H;
    };
    const auto makeHandleData = [](
            const std::vector<std::pair<std::string, std::uint32_t>>& fields,
            int wrongRoleIndex, bool canonicalNulls,
            dwgBufferW& handles) {
        for (std::size_t index = 0u; index < fields.size(); ++index) {
            dwgHandle value;
            value.code = canonicalNulls ? DRW::DwgNullReference
                : (static_cast<int>(index) == wrongRoleIndex
                    ? DRW::DwgSoftPointer : DRW::DwgHardPointer);
            value.rawCode = value.code;
            value.ref = canonicalNulls ? 0u : fields[index].second;
            value.ref64 = value.ref;
            handles.putHandle(value);
        }
        return handles.isGood();
    };
    const auto makeFrame = [&makeHandleData](DRW::Version version,
                              DimstyleCodecProbe& source,
                              const std::vector<std::pair<std::string,
                                  std::uint32_t>>& fields,
                              int wrongRoleIndex, bool canonicalNulls,
                              DimstyleFrame& frame) {
        DRW_TextCodec codec;
        codec.setVersion(version, false);
        dwgBufferW body(&codec), strings(&codec), unusedHandles(&codec);
        if (!source.encodeDwg(version, &body, &strings, &unusedHandles))
            return false;
        dwgBufferW handles(&codec);
        if (!makeHandleData(fields, wrongRoleIndex, canonicalNulls, handles))
            return false;
        return makeDimstyleFrame(version, source, body, strings, handles,
                                 frame, false);
    };
    const auto parse = [](DRW::Version version, DimstyleCodecProbe& style,
                          const DimstyleFrame& frame) {
        DRW_TextCodec codec;
        codec.setVersion(version, false);
        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        return style.parseDwg(version, &input, frame.handleBits)
            && input.isGood();
    };

    for (const DRW::Version version : {DRW::AC1015, DRW::AC1018,
                                       DRW::AC1021,
                                       DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        const auto fields = fieldsFor(version);
        DimstyleCodecProbe source;
        source.handle = 0xA500u + static_cast<std::uint32_t>(version);
        source.parentHandle = 0xA600u;
        source.setDwgCommonObjectState(0, 0, false);
        source.name = "generated-standard";
        source.xrefBlockHandle.ref = fields[0].second;
        source.dimtxstyH.ref = fields[1].second;
        if (version >= DRW::AC1015) {
            source.dimldrblkH.ref = fields[2].second;
            source.dimblkH.ref = fields[3].second;
            source.dimblk1H.ref = fields[4].second;
            source.dimblk2H.ref = fields[5].second;
        }
        if (version >= DRW::AC1021) {
            source.dimltypeH.ref = fields[6].second;
            source.dimltex1H.ref = fields[7].second;
            source.dimltex2H.ref = fields[8].second;
        }
        const int savedDimlwd = source.dimlwd;
        const int savedDimlwe = source.dimlwe;
        for (const auto& widths : {std::pair<int, int>{140, 158}, {200, 211},
                                   {-1, -2}, {-3, 0}, {128, 255}}) {
            source.dimlwd = widths.first;
            source.dimlwe = widths.second;
            DimstyleFrame widthFrame;
            const bool widthBuilt = makeFrame(version, source, fields, -1, false,
                                              widthFrame);
            DimstyleCodecProbe widthParsed;
            const bool widthRead = widthBuilt && parse(version, widthParsed, widthFrame);
            const bool widthValid = widthRead
                && widthParsed.dimlwd == widths.first
                && widthParsed.dimlwe == widths.second
                && widthParsed.xrefBlockHandle.ref == fields[0].second
                && widthParsed.dimtxstyH.ref == fields[1].second
                && widthParsed.dwgHandleFieldSpans().size() == fields.size();
            t.expect(widthValid, std::string("DIMSTYLE ") + versionName(version)
                + " preserves signed lineweights and following handles "
                + std::to_string(widths.first) + "/" + std::to_string(widths.second));
            if (widthValid) {
                DimstyleFrame truncated = widthFrame;
                const auto finalStart = widthParsed.dwgHandleFieldSpans().back().m_startBit;
                truncated.bytes.resize(static_cast<std::size_t>((finalStart + 7u) / 8u));
                truncated.handleBits = static_cast<std::uint32_t>(
                    finalStart - widthFrame.handleStartBit);
                const bool refused = !parse(version, widthParsed, truncated);
                const bool retried = parse(version, widthParsed, widthFrame)
                    && widthParsed.dimlwd == widths.first
                    && widthParsed.dimlwe == widths.second
                    && widthParsed.dimtxstyH.ref == fields[1].second;
                t.expect(refused && retried, std::string("DIMSTYLE ")
                    + versionName(version) + " retries lineweights after truncated handle tail");
            }
        }
        source.dimlwd = savedDimlwd;
        source.dimlwe = savedDimlwe;
        DimstyleFrame frame;
        const bool built = makeFrame(version, source, fields, -1, false,
                                     frame);
        t.expect(built, std::string("generated DIMSTYLE handle profile builds for ")
                     + versionName(version));
        if (!built)
            continue;

        if (version >= DRW::AC1018) {
            dwgBuffer oracle(frame.bytes.data(), frame.bytes.size());
            const bool positioned = oracle.setPosition(frame.handleStartBit / 8u);
            oracle.setBitPos(static_cast<std::uint8_t>(frame.handleStartBit % 8u));
            const auto owner = oracle.getHandle();
            const auto xdictBit = oracle.getPosition() * 8u + oracle.getBitPos();
            const auto xdict = oracle.getHandle();
            const bool located = positioned && oracle.isGood() && xdictBit % 8u == 0u
                && owner.ref == source.parentHandle && xdict.rawCode == 0u
                && xdict.size == 0u && xdictBit / 8u < frame.bytes.size();
            t.expect(located, std::string("DIMSTYLE ") + versionName(version)
                         + " null xdictionary offset is independently located");
            if (located) {
                auto compatibility = frame;
                compatibility.bytes[static_cast<std::size_t>(xdictBit / 8u)] = 0x40u;
                DimstyleCodecProbe retryable;
                const bool accepted = parse(version, retryable, compatibility);
                t.expect(accepted && retryable.parentHandle == source.parentHandle
                             && retryable.xDictHandle == 0u
                             && retryable.xrefBlockHandle.ref == fields[0].second
                             && retryable.dimtxstyH.ref == fields[1].second
                             && retryable.dwgHandleFieldSpans().size() == fields.size(),
                         std::string("DIMSTYLE ") + versionName(version)
                             + " accepts only the zero-length soft-pointer null xdictionary");
                if (version > DRW::AC1018) {
                    DRW_TextCodec shellCodec;
                    shellCodec.setVersion(version, false);
                    dwgBuffer shellInput(compatibility.bytes.data(), compatibility.bytes.size(), &shellCodec);
                    CommonHandleShellProbe shell;
                    t.expect(shell.parse(version, &shellInput, compatibility.handleBits)
                                 && shell.parentHandle == source.parentHandle
                                 && shell.xDictHandle == 0u && shell.hasDwgCommonLinkTail(),
                             std::string("DIMSTYLE ") + versionName(version)
                                 + " common shell retains the qualified null spelling");
                }
                for (const std::uint8_t bad : {std::uint8_t{0x41u}, std::uint8_t{0x50u}}) {
                    auto corrupted = frame;
                    corrupted.bytes[static_cast<std::size_t>(xdictBit / 8u)] = bad;
                    const bool refused = !parse(version, retryable, corrupted);
                    t.expect(refused && retryable.handle == 0u && retryable.name.empty()
                                 && retryable.dwgHandleFieldSpans().empty(),
                             std::string("DIMSTYLE ") + versionName(version)
                                 + " rejects non-null-width or wrong-role xdictionary atomically");
                    t.expect(parse(version, retryable, compatibility)
                                 && retryable.xrefBlockHandle.ref == fields[0].second,
                             std::string("DIMSTYLE ") + versionName(version)
                                 + " retries the qualified null spelling after refusal");
                }
            }
        }

        DimstyleCodecProbe parsed;
        const bool parsedValid = parse(version, parsed, frame);
        t.expect(parsedValid && parsed.handle == source.handle
                     && parsed.xrefBlockHandle.ref == fields[0].second
                     && parsed.dimtxstyH.ref == fields[1].second,
                 std::string("DIMSTYLE parser reads generated ")
                     + versionName(version) + " hard-pointer fields");
        if (parsedValid) {
            const auto& spans = parsed.dwgHandleFieldSpans();
            bool exactSpans = spans.size() == fields.size();
            std::uint64_t nextBit = 0u;
            dwgBuffer handleOracle(frame.bytes.data(), frame.bytes.size());
            handleOracle.setPosition(frame.handleStartBit >> 3u);
            handleOracle.setBitPos(static_cast<std::uint8_t>(
                frame.handleStartBit & 7u));
            const dwgHandle parent = handleOracle.getHandle();
            const dwgHandle xdict = handleOracle.getHandle();
            nextBit = handleOracle.getPosition() * 8u
                + handleOracle.getBitPos();
            exactSpans = exactSpans && parent.ref == source.parentHandle
                && xdict.ref == 0u;
            for (std::size_t index = 0u;
                 index < fields.size() && index < spans.size(); ++index) {
                const std::uint64_t startBit = handleOracle.getPosition() * 8u
                    + handleOracle.getBitPos();
                const dwgHandle wire = handleOracle.getHandle();
                const std::uint64_t endBit = handleOracle.getPosition() * 8u
                    + handleOracle.getBitPos();
                exactSpans = exactSpans
                    && spans[index].m_name == fields[index].first
                    && spans[index].m_version == version
                    && spans[index].m_parseComplete
                    && spans[index].m_startBit == startBit
                    && spans[index].m_bitSize == endBit - startBit
                    && wire.rawCode == DRW::DwgHardPointer
                    && wire.ref == fields[index].second
                    && fieldFor(parsed, fields[index].first).ref
                        == fields[index].second;
                nextBit = endBit;
            }
            const std::uint64_t sentinelStartBit =
                handleOracle.getPosition() * 8u + handleOracle.getBitPos();
            const dwgHandle sentinel = handleOracle.getHandle();
            exactSpans = exactSpans && handleOracle.isGood()
                && nextBit == sentinelStartBit
                && sentinel.rawCode == DRW::DwgHardPointer
                && sentinel.ref == 0xCAFEu;
            t.expect(exactSpans, std::string("DIMSTYLE ") + versionName(version)
                         + " spans match independent handle walk and sentinel");

            DimstyleCodecProbe copied(parsed);
            DimstyleCodecProbe assigned;
            assigned = parsed;
            bool metadataCopied = copied.xrefBlockHandle.ref
                    == parsed.xrefBlockHandle.ref
                && assigned.xrefBlockHandle.ref == parsed.xrefBlockHandle.ref
                && copied.dwgHandleFieldSpans().size() == fields.size()
                && assigned.dwgHandleFieldSpans().size() == fields.size();
            if (metadataCopied) {
                for (std::size_t index = 0u; index < fields.size(); ++index) {
                    const auto& original = parsed.dwgHandleFieldSpans()[index];
                    const auto& copySpan = copied.dwgHandleFieldSpans()[index];
                    const auto& assignedSpan =
                        assigned.dwgHandleFieldSpans()[index];
                    metadataCopied = metadataCopied
                        && copySpan.m_name == original.m_name
                        && copySpan.m_startBit == original.m_startBit
                        && copySpan.m_bitSize == original.m_bitSize
                        && assignedSpan.m_name == original.m_name
                        && assignedSpan.m_startBit == original.m_startBit
                        && assignedSpan.m_bitSize == original.m_bitSize;
                }
            }
            assigned.reset();
            t.expect(metadataCopied
                         && assigned.xrefBlockHandle.ref == 0u
                         && assigned.dwgHandleFieldSpans().empty(),
                     std::string("DIMSTYLE ") + versionName(version)
                         + " copies, assigns, and resets xref/span metadata");
        }

        DRW_TextCodec encodeCodec;
        encodeCodec.setVersion(version, false);
        dwgBufferW encodedBody(&encodeCodec), encodedStrings(&encodeCodec),
            encodedHandleStream(&encodeCodec);
        const bool encoded = source.encodeDwg(
            version, &encodedBody, &encodedStrings, &encodedHandleStream);
        dwgBuffer encodedHandleOracle(encodedHandleStream.data().data(),
                                      encodedHandleStream.size(),
                                      &encodeCodec);
        const dwgHandle encodedParent = encodedHandleOracle.getHandle();
        const dwgHandle encodedXdict = encodedHandleOracle.getHandle();
        bool encodedFields = encoded && encodedParent.ref != 0u
            && encodedXdict.ref == 0u;
        for (const auto& field : fields) {
            const dwgHandle wire = encodedHandleOracle.getHandle();
            encodedFields = encodedFields
                && wire.rawCode == DRW::DwgHardPointer
                && wire.ref == field.second;
        }
        t.expect(encodedFields && encodedHandleOracle.isGood(),
                 std::string("DIMSTYLE ") + versionName(version)
                     + " encoder preserves ordered hard-pointer targets");

        DimstyleFrame nullFrame;
        DimstyleCodecProbe nullSource(source);
        const bool nullBuilt = makeFrame(version, nullSource, fields, -1, true,
                                         nullFrame);
        DimstyleCodecProbe nullParsed;
        const bool nullRead = nullBuilt && parse(version, nullParsed, nullFrame);
        bool nullProfile = nullRead
            && nullParsed.dwgHandleFieldSpans().size() == fields.size();
        if (nullProfile) {
            for (std::size_t index = 0u; index < fields.size(); ++index) {
                const auto& span = nullParsed.dwgHandleFieldSpans()[index];
                const dwgHandle& field = fieldFor(nullParsed,
                                                   fields[index].first);
                nullProfile = nullProfile
                    && span.m_name == fields[index].first
                    && span.m_parseComplete
                    && span.m_version == version
                    && field.rawCode == DRW::DwgNullReference
                    && field.ref == 0u;
            }
        }
        t.expect(nullProfile, std::string("DIMSTYLE ") + versionName(version)
                     + " accepts canonical null hard-pointer fields");

        for (std::size_t index = 0u; index < fields.size(); ++index) {
            DimstyleFrame badFrame;
            const bool badBuilt = makeFrame(
                version, source, fields, static_cast<int>(index), false,
                badFrame);
            DimstyleCodecProbe retryable;
            const bool rejected = badBuilt && !parse(version, retryable,
                                                      badFrame);
            t.expect(rejected && retryable.handle == DRW::NoHandle
                         && retryable.dwgHandleFieldSpans().empty(),
                     "wrong DIMSTYLE " + fields[index].first
                         + " role rejects atomically in " + versionName(version));
            t.expect(parse(version, retryable, frame)
                         && retryable.handle == source.handle
                         && retryable.dwgHandleFieldSpans().size()
                             == fields.size(),
                     "corrected DIMSTYLE " + fields[index].first
                         + " retries on same " + versionName(version)
                         + " parser");
        }

        DimstyleFrame truncatedFrame = frame;
        const std::uint64_t finalFieldStart = parsedValid
            ? parsed.dwgHandleFieldSpans().back().m_startBit
            : frame.handleStartBit + frame.handleBits;
        truncatedFrame.bytes.resize(static_cast<std::size_t>(
            (finalFieldStart + 7u) / 8u));
        truncatedFrame.handleBits = static_cast<std::uint32_t>(
            finalFieldStart - frame.handleStartBit);
        DimstyleCodecProbe truncated;
        const bool truncatedRejected = !parse(version, truncated,
                                                truncatedFrame);
        t.expect(truncatedRejected && truncated.handle == DRW::NoHandle
                     && truncated.dwgHandleFieldSpans().empty(),
                 std::string("truncated DIMSTYLE final reference rejects atomically in ")
                     + versionName(version));
        t.expect(parse(version, truncated, frame)
                     && truncated.handle == source.handle
                     && truncated.dwgHandleFieldSpans().size() == fields.size(),
                 std::string("complete DIMSTYLE retries after final-field truncation in ")
                     + versionName(version));
    }
}

void testAc1012PlusVportHandleRoles(TestContext& t) {
    const auto versionName = [](DRW::Version version) -> const char* {
        switch (version) {
        case DRW::AC1012: return "AC1012";
        case DRW::AC1014: return "AC1014";
        case DRW::AC1015: return "AC1015";
        case DRW::AC1018: return "AC1018";
        case DRW::AC1021: return "AC1021";
        case DRW::AC1024: return "AC1024";
        case DRW::AC1027: return "AC1027";
        default: return "unexpected-version";
        }
    };
    const auto targetFor = [](const VportCodecProbe& vport,
                              const std::string& name) -> std::uint32_t {
        if (name == "control") return vport.parentHandle;
        if (name == "reactor[0]") return vport.reactorHandles[0];
        if (name == "xdict") return vport.xDictHandle;
        if (name == "xrefBlock") return vport.xrefBlockHandle.ref;
        if (name == "background") return vport.backgroundHandle;
        if (name == "visualStyle") return vport.visualStyleHandle;
        if (name == "sun") return vport.m_sunHandle;
        if (name == "namedUcs") return vport.namedUcsHandle;
        return vport.baseUcsHandle;
    };
    const auto parse = [](DRW::Version version, VportCodecProbe& target,
                          const VportHandleFrame& frame,
                          std::uint32_t handleBits = 0u) {
        DRW_TextCodec codec;
        codec.setVersion(version, false);
        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        const std::uint32_t bits = handleBits == 0u
            ? frame.handleBits : handleBits;
        return target.parseDwg(version, &input, bits) && input.isGood();
    };

    for (const DRW::Version version : {DRW::AC1012, DRW::AC1014,
                                       DRW::AC1015, DRW::AC1018,
                                       DRW::AC1021, DRW::AC1024,
                                       DRW::AC1027}) {
        VportCodecProbe source;
        source.handle = 0x5000u + static_cast<std::uint32_t>(version);
        source.parentHandle = source.handle + 0x10u;
        source.reactorHandles = {source.handle + 0x11u};
        source.xDictHandle = source.handle + 0x12u;
        source.xrefBlockHandle.ref = source.handle + 0x13u;
        source.setDwgCommonObjectState(1, 0u, false);
        source.name = "generated-vport";
        if (version > DRW::AC1018) {
            // Exercise encoded zero values as well as the omitted legacy fields.
            source.useDefaultLighting = false;
            source.defaultLightingType = 0;
            source.backgroundHandle = source.handle + 0x14u;
            source.visualStyleHandle = source.handle + 0x15u;
            source.m_sunHandle = source.handle + 0x16u;
        }
        if (version > DRW::AC1014) {
            source.namedUcsHandle = source.handle + 0x17u;
            source.baseUcsHandle = source.handle + 0x18u;
        }
        const auto fields = vportHandleFieldsFor(version, source);
        VportHandleFrame validFrame;
        const bool built = makeVportHandleFrame(
            version, source, -1, false, validFrame);
        t.expect(built, std::string("generated VPORT profile builds for ")
                     + versionName(version));
        if (!built)
            continue;
        VportCodecProbe parsed;
        const bool parsedValid = parse(version, parsed, validFrame);
        t.expect(parsedValid && parsed.handle == source.handle
                     && parsed.visualStyleHandle == source.visualStyleHandle
                     && parsed.m_sunHandle == source.m_sunHandle,
                 std::string("VPORT reads versioned handle roles in ")
                     + versionName(version));
        t.expect(parsedValid
                     && parsed.useDefaultLighting == (version <= DRW::AC1018)
                     && parsed.defaultLightingType == (version <= DRW::AC1018 ? 1u : 0u),
                 std::string("VPORT preserves omitted legacy lighting defaults and encoded modern values in ")
                     + versionName(version));
        if (parsedValid) {
            const auto& spans = parsed.dwgHandleFieldSpans();
            bool exact = spans.size() == fields.size();
            dwgBuffer oracle(validFrame.bytes.data(), validFrame.bytes.size());
            oracle.setPosition(validFrame.handleStartBit >> 3u);
            oracle.setBitPos(static_cast<std::uint8_t>(
                validFrame.handleStartBit & 7u));
            std::uint64_t nextBit = validFrame.handleStartBit;
            for (std::size_t index = 0u;
                 index < fields.size() && index < spans.size(); ++index) {
                const std::uint64_t start = oracle.getPosition() * 8u
                    + oracle.getBitPos();
                const dwgHandle wire = oracle.getHandle();
                const std::uint64_t end = oracle.getPosition() * 8u
                    + oracle.getBitPos();
                exact = exact && spans[index].m_name == fields[index].name
                    && spans[index].m_startBit == start
                    && spans[index].m_bitSize == end - start
                    && spans[index].m_rawHandleCode == fields[index].role
                    && wire.rawCode == fields[index].role
                    && wire.ref == fields[index].target
                    && targetFor(parsed, fields[index].name)
                        == fields[index].target;
                nextBit = end;
            }
            const std::uint64_t sentinelStart = oracle.getPosition() * 8u
                + oracle.getBitPos();
            const dwgHandle sentinel = oracle.getHandle();
            exact = exact && oracle.isGood() && sentinel.ref == 0xCAFEu
                && sentinel.rawCode == DRW::DwgHardPointer
                && nextBit == sentinelStart;
            t.expect(exact, std::string("VPORT ") + versionName(version)
                         + " spans match independent handle walk and sentinel");
            VportCodecProbe copied(parsed);
            VportCodecProbe assigned;
            assigned = parsed;
            bool metadataCopied = copied.dwgHandleFieldSpans().size()
                    == fields.size()
                && assigned.dwgHandleFieldSpans().size() == fields.size();
            assigned.reset();
            t.expect(metadataCopied && assigned.dwgHandleFieldSpans().empty(),
                     std::string("VPORT ") + versionName(version)
                         + " copies, assigns, and resets handle spans");
        }

        VportHandleFrame nullFrame;
        VportCodecProbe nullSource(source);
        const bool nullBuilt = makeVportHandleFrame(
            version, nullSource, -1, true, nullFrame);
        VportCodecProbe nullParsed;
        const bool nullRead = nullBuilt && parse(version, nullParsed,
                                                 nullFrame);
        bool nullProfile = nullRead
            && nullParsed.dwgHandleFieldSpans().size() == fields.size();
        if (nullProfile) {
            for (const auto& field : fields) {
                const auto span = std::find_if(
                    nullParsed.dwgHandleFieldSpans().begin(),
                    nullParsed.dwgHandleFieldSpans().end(),
                    [&field](const DRW_DwgSubrecordRange& item) {
                        return item.m_name == field.name;
                    });
                nullProfile = nullProfile
                    && span != nullParsed.dwgHandleFieldSpans().end()
                    && span->m_rawHandleCode == DRW::DwgNullReference
                    && targetFor(nullParsed, field.name) == 0u;
            }
        }
        t.expect(nullProfile, std::string("VPORT ") + versionName(version)
                     + " accepts canonical null handle roles");

        for (std::size_t index = 0u; index < fields.size(); ++index) {
            VportHandleFrame badFrame;
            const bool badBuilt = makeVportHandleFrame(
                version, source, static_cast<int>(index), false, badFrame);
            VportCodecProbe retryable;
            const bool rejected = badBuilt
                && !parse(version, retryable, badFrame);
            t.expect(rejected && retryable.handle == DRW::NoHandle
                         && retryable.dwgHandleFieldSpans().empty(),
                     "wrong VPORT " + fields[index].name
                         + " role rejects atomically in " + versionName(version));
            t.expect(parse(version, retryable, validFrame)
                         && retryable.handle == source.handle
                         && retryable.dwgHandleFieldSpans().size()
                             == fields.size(),
                     "corrected VPORT " + fields[index].name
                         + " retries on same " + versionName(version)
                         + " parser");
        }

        VportHandleFrame truncatedFrame = validFrame;
        const std::uint64_t finalStart = parsedValid
            ? parsed.dwgHandleFieldSpans().back().m_startBit
            : validFrame.handleStartBit + validFrame.handleBits;
        truncatedFrame.bytes.resize(static_cast<std::size_t>(
            (finalStart + 7u) / 8u));
        truncatedFrame.handleBits = static_cast<std::uint32_t>(
            finalStart - validFrame.handleStartBit);
        VportCodecProbe truncated;
        const bool truncatedRejected = !parse(version, truncated,
                                               truncatedFrame);
        t.expect(truncatedRejected && truncated.handle == DRW::NoHandle
                     && truncated.dwgHandleFieldSpans().empty(),
                 std::string("truncated VPORT final handle rejects atomically in ")
                     + versionName(version));
        t.expect(parse(version, truncated, validFrame)
                     && truncated.handle == source.handle
                     && truncated.dwgHandleFieldSpans().size() == fields.size(),
                 std::string("VPORT retries after final-field truncation in ")
                     + versionName(version));
    }

    VportCodecProbe relativeSource;
    relativeSource.handle = 9u;
    relativeSource.parentHandle = 8u;
    relativeSource.reactorHandles = {10u};
    relativeSource.xDictHandle = 11u;
    relativeSource.xrefBlockHandle.ref = 12u;
    relativeSource.setDwgCommonObjectState(1, 0u, false);
    relativeSource.name = "generated-relative-vport-control";
    VportHandleFrame relativeFrame;
    const bool relativeBuilt = makeVportHandleFrame(
        DRW::AC1012, relativeSource, -1, false, relativeFrame, true);
    VportCodecProbe relativeParsed;
    const bool relativeRead = relativeBuilt
        && parse(DRW::AC1012, relativeParsed, relativeFrame);
    bool relativeControlRole = relativeRead
        && relativeParsed.handle == relativeSource.handle
        && relativeParsed.parentHandle == relativeSource.parentHandle
        && !relativeParsed.dwgHandleFieldSpans().empty()
        && relativeParsed.dwgHandleFieldSpans().front().m_name == "control"
        && relativeParsed.dwgHandleFieldSpans().front().m_rawHandleCode
            == 0x0Cu;
    if (relativeBuilt) {
        dwgBuffer wire(relativeFrame.bytes.data(), relativeFrame.bytes.size());
        relativeControlRole = relativeControlRole
            && setBitPosition(wire, relativeFrame.handleStartBit);
        const dwgHandle rawControl = wire.getHandle();
        relativeControlRole = relativeControlRole && wire.isGood()
            && rawControl.rawCode == 0x0Cu && rawControl.ref == 1u;
    }
    t.expect(relativeControlRole,
             "AC1012 VPORT control accepts code-12 relative soft pointer and resolves target");

    VportHandleFrame relativeUnderflow;
    const bool underflowBuilt = makeVportHandleFrame(
        DRW::AC1012, relativeSource, -1, false, relativeUnderflow, true,
        10u);
    VportCodecProbe relativeRetry;
    const bool relativeUnderflowRejected = underflowBuilt
        && !parse(DRW::AC1012, relativeRetry, relativeUnderflow);
    t.expect(relativeUnderflowRejected
                 && relativeRetry.handle == DRW::NoHandle
                 && relativeRetry.dwgHandleFieldSpans().empty(),
             "underflowing AC1012 relative VPORT control rejects atomically");
    t.expect(relativeBuilt && parse(DRW::AC1012, relativeRetry, relativeFrame)
                 && relativeRetry.parentHandle == relativeSource.parentHandle
                 && relativeRetry.dwgHandleFieldSpans().front().m_rawHandleCode
                     == 0x0Cu,
             "complete AC1012 relative VPORT control retries on the same parser");
}

void testAc1012PlusUcsHandleRoles(TestContext& t) {
    const auto versionName = [](DRW::Version version) {
        switch (version) {
        case DRW::AC1012: return "AC1012";
        case DRW::AC1014: return "AC1014";
        case DRW::AC1015: return "AC1015";
        case DRW::AC1018: return "AC1018";
        case DRW::AC1021: return "AC1021";
        case DRW::AC1024: return "AC1024";
        case DRW::AC1027: return "AC1027";
        default: return "unexpected-version";
        }
    };
    const auto targetFor = [](const UcsCodecProbe& ucs,
                              const std::string& name) -> std::uint32_t {
        if (name == "control") return ucs.parentHandle;
        if (name == "reactor[0]") return ucs.reactorHandles[0];
        if (name == "xdict") return ucs.xDictHandle;
        if (name == "xrefBlock") return ucs.xrefBlockHandle.ref;
        if (name == "baseUcs") return ucs.baseUcsHandle.ref;
        return ucs.namedUcsHandle.ref;
    };
    const auto parse = [](DRW::Version version, UcsCodecProbe& target,
                          const VportHandleFrame& frame,
                          std::uint32_t handleBits = 0u) {
        DRW_TextCodec codec;
        codec.setVersion(version, false);
        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        const std::uint32_t bits = handleBits == 0u
            ? frame.handleBits : handleBits;
        return target.parseDwg(version, &input, bits) && input.isGood();
    };

    for (const DRW::Version version : {DRW::AC1012, DRW::AC1014,
                                       DRW::AC1015, DRW::AC1018,
                                       DRW::AC1021, DRW::AC1024,
                                       DRW::AC1027}) {
        UcsCodecProbe source;
        source.handle = 0x6000u + static_cast<std::uint32_t>(version);
        source.parentHandle = source.handle + 0x10u;
        source.reactorHandles = {source.handle + 0x11u};
        source.xDictHandle = source.handle + 0x12u;
        source.xrefBlockHandle.ref = source.handle + 0x13u;
        source.setDwgCommonObjectState(1, 0u, false);
        source.name = "generated-ucs";
        if (version > DRW::AC1014) {
            source.baseUcsHandle.ref = source.handle + 0x14u;
            source.namedUcsHandle.ref = source.handle + 0x15u;
        }
        const auto fields = ucsHandleFieldsFor(version, source);
        VportHandleFrame validFrame;
        const bool built = makeUcsHandleFrame(
            version, source, -1, false, validFrame);
        t.expect(built, std::string("generated UCS profile builds for ")
                     + versionName(version));
        if (!built)
            continue;

        UcsCodecProbe parsed;
        const bool parsedValid = parse(version, parsed, validFrame);
        t.expect(parsedValid && parsed.handle == source.handle
                     && parsed.baseUcsHandle.ref == source.baseUcsHandle.ref
                     && parsed.namedUcsHandle.ref
                         == source.namedUcsHandle.ref,
                 std::string("UCS reads versioned handle roles in ")
                     + versionName(version));
        if (parsedValid) {
            const auto& spans = parsed.dwgHandleFieldSpans();
            bool exact = spans.size() == fields.size();
            dwgBuffer oracle(validFrame.bytes.data(), validFrame.bytes.size());
            oracle.setPosition(validFrame.handleStartBit >> 3u);
            oracle.setBitPos(static_cast<std::uint8_t>(
                validFrame.handleStartBit & 7u));
            std::uint64_t nextBit = validFrame.handleStartBit;
            for (std::size_t index = 0u;
                 index < fields.size() && index < spans.size(); ++index) {
                const std::uint64_t start = oracle.getPosition() * 8u
                    + oracle.getBitPos();
                const dwgHandle wire = oracle.getHandle();
                const std::uint64_t end = oracle.getPosition() * 8u
                    + oracle.getBitPos();
                exact = exact && spans[index].m_name == fields[index].name
                    && spans[index].m_startBit == start
                    && spans[index].m_bitSize == end - start
                    && spans[index].m_rawHandleCode == fields[index].role
                    && wire.rawCode == fields[index].role
                    && wire.ref == fields[index].target
                    && targetFor(parsed, fields[index].name)
                        == fields[index].target;
                nextBit = end;
            }
            const std::uint64_t sentinelStart = oracle.getPosition() * 8u
                + oracle.getBitPos();
            const dwgHandle sentinel = oracle.getHandle();
            exact = exact && oracle.isGood() && sentinel.ref == 0xCAFEu
                && sentinel.rawCode == DRW::DwgHardPointer
                && nextBit == sentinelStart;
            t.expect(exact, std::string("UCS ") + versionName(version)
                         + " spans match independent handle walk and sentinel");

            UcsCodecProbe copied(parsed);
            UcsCodecProbe assigned;
            assigned = parsed;
            const bool metadataCopied = copied.dwgHandleFieldSpans().size()
                    == fields.size()
                && assigned.dwgHandleFieldSpans().size() == fields.size();
            assigned.reset();
            t.expect(metadataCopied && assigned.dwgHandleFieldSpans().empty(),
                     std::string("UCS ") + versionName(version)
                         + " copies, assigns, and resets handle spans");
        }

        UcsCodecProbe nullSource(source);
        VportHandleFrame nullFrame;
        const bool nullBuilt = makeUcsHandleFrame(
            version, nullSource, -1, true, nullFrame);
        UcsCodecProbe nullParsed;
        const bool nullRead = nullBuilt && parse(version, nullParsed,
                                                 nullFrame);
        bool nullProfile = nullRead
            && nullParsed.dwgHandleFieldSpans().size() == fields.size();
        if (nullProfile) {
            for (const auto& field : fields) {
                const auto span = std::find_if(
                    nullParsed.dwgHandleFieldSpans().begin(),
                    nullParsed.dwgHandleFieldSpans().end(),
                    [&field](const DRW_DwgSubrecordRange& item) {
                        return item.m_name == field.name;
                    });
                nullProfile = nullProfile
                    && span != nullParsed.dwgHandleFieldSpans().end()
                    && span->m_rawHandleCode == DRW::DwgNullReference
                    && targetFor(nullParsed, field.name) == 0u;
            }
        }
        t.expect(nullProfile, std::string("UCS ") + versionName(version)
                     + " accepts canonical null handle roles");

        for (std::size_t index = 0u; index < fields.size(); ++index) {
            VportHandleFrame badFrame;
            const bool badBuilt = makeUcsHandleFrame(
                version, source, static_cast<int>(index), false, badFrame);
            UcsCodecProbe retryable;
            const bool rejected = badBuilt
                && !parse(version, retryable, badFrame);
            t.expect(rejected && retryable.handle == DRW::NoHandle
                         && retryable.dwgHandleFieldSpans().empty(),
                     "wrong UCS " + fields[index].name
                         + " role rejects atomically in " + versionName(version));
            t.expect(parse(version, retryable, validFrame)
                         && retryable.handle == source.handle
                         && retryable.dwgHandleFieldSpans().size()
                             == fields.size(),
                     "corrected UCS " + fields[index].name
                         + " retries on same " + versionName(version)
                         + " parser");
        }

        if (parsedValid) {
            VportHandleFrame truncatedFrame = validFrame;
            const std::uint64_t finalStart =
                parsed.dwgHandleFieldSpans().back().m_startBit;
            truncatedFrame.bytes.resize(static_cast<std::size_t>(
                (finalStart + 7u) / 8u));
            truncatedFrame.handleBits = static_cast<std::uint32_t>(
                finalStart - validFrame.handleStartBit);
            UcsCodecProbe truncated;
            const bool truncatedRejected = !parse(version, truncated,
                                                   truncatedFrame);
            t.expect(truncatedRejected && truncated.handle == DRW::NoHandle
                         && truncated.dwgHandleFieldSpans().empty(),
                     std::string("truncated UCS final handle rejects atomically in ")
                         + versionName(version));
            t.expect(parse(version, truncated, validFrame)
                         && truncated.handle == source.handle
                         && truncated.dwgHandleFieldSpans().size()
                             == fields.size(),
                     std::string("UCS retries after final-field truncation in ")
                         + versionName(version));
        }
    }
}

void testAc1012PlusViewHandleRoles(TestContext& t) {
    const auto versionName = [](DRW::Version version) {
        switch (version) {
        case DRW::AC1012: return "AC1012";
        case DRW::AC1014: return "AC1014";
        case DRW::AC1015: return "AC1015";
        case DRW::AC1018: return "AC1018";
        case DRW::AC1021: return "AC1021";
        case DRW::AC1024: return "AC1024";
        case DRW::AC1027: return "AC1027";
        case DRW::AC1032: return "AC1032";
        default: return "unexpected-version";
        }
    };
    const auto targetFor = [](const ViewCodecProbe& view,
                              const std::string& name) -> std::uint32_t {
        if (name == "control") return view.parentHandle;
        if (name == "reactor[0]") return view.reactorHandles[0];
        if (name == "xdict") return view.xDictHandle;
        if (name == "xrefBlock") return view.xrefBlockHandle.ref;
        if (name == "background") return view.m_backgroundHandle;
        if (name == "visualStyle") return view.m_visualStyleHandle;
        if (name == "sun") return view.m_sunHandle;
        if (name == "baseUcs") return view.baseUCS_ID;
        if (name == "namedUcs") return view.namedUCS_ID;
        return view.m_liveSectionHandle;
    };
    const auto parse = [](DRW::Version version, ViewCodecProbe& target,
                          const VportHandleFrame& frame) {
        DRW_TextCodec codec;
        codec.setVersion(version, false);
        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        return target.parseDwg(version, &input, frame.handleBits)
            && input.isGood();
    };

    for (const DRW::Version version : {DRW::AC1012, DRW::AC1014,
                                       DRW::AC1015, DRW::AC1018,
                                       DRW::AC1021, DRW::AC1024,
                                       DRW::AC1027, DRW::AC1032}) {
        const std::vector<bool> hasUcsCases = version > DRW::AC1014
            ? std::vector<bool>{false, true} : std::vector<bool>{false};
        for (const bool hasUcs : hasUcsCases) {
            ViewCodecProbe source;
            source.handle = 0x7100u + static_cast<std::uint32_t>(version);
            source.parentHandle = 6u; // ODA VIEW_CONTROL table record handle
            source.reactorHandles = {source.handle + 0x11u};
            source.xDictHandle = source.handle + 0x12u;
            source.xrefBlockHandle.ref = source.handle + 0x13u;
            source.setDwgCommonObjectState(1, 0u, false);
            source.name = "generated-view";
            source.hasUCS = hasUcs;
            if (hasUcs) {
                source.baseUCS_ID = source.handle + 0x14u;
                source.namedUCS_ID = source.handle + 0x15u;
            }
            if (version > DRW::AC1018) {
                source.m_backgroundHandle = source.handle + 0x16u;
                source.m_visualStyleHandle = source.handle + 0x17u;
                source.m_sunHandle = source.handle + 0x18u;
                source.m_liveSectionHandle = source.handle + 0x19u;
            }
            if (version > DRW::AC1014 && !hasUcs) {
                ViewCodecProbe invalid = source;
                DRW_TextCodec invalidCodec;
                invalidCodec.setVersion(version, false);
                dwgBufferW body(&invalidCodec), strings(&invalidCodec),
                    handles(&invalidCodec);
                body.putBit(1u);
                strings.putBit(1u);
                handles.putBit(1u);
                const auto bodyBefore = body.data();
                const auto stringsBefore = strings.data();
                const auto handlesBefore = handles.data();
                const auto bodyBitsBefore = body.bitCount();
                const auto stringsBitsBefore = strings.bitCount();
                const auto handlesBitsBefore = handles.bitCount();
                invalid.baseUCS_ID = source.handle + 0x20u;
                const bool refused = !invalid.encodeDwg(
                    version, &body, &strings, &handles);
                t.expect(refused && body.data() == bodyBefore
                             && strings.data() == stringsBefore
                             && handles.data() == handlesBefore
                             && body.bitCount() == bodyBitsBefore
                             && strings.bitCount() == stringsBitsBefore
                             && handles.bitCount() == handlesBitsBefore,
                         std::string("VIEW refuses non-null UCS refs when HasUCS=0 without mutation in ")
                             + versionName(version));
            }
            const auto fields = viewHandleFieldsFor(version, source);
            VportHandleFrame validFrame;
            const bool built = makeViewHandleFrame(
                version, source, -1, false, validFrame);
            t.expect(built, std::string("generated VIEW profile builds for ")
                         + versionName(version));
            if (!built)
                continue;

            // R2000+ UCS references are present only with the associated-UCS
            // body. Check the production writer's exact sequence independently
            // of the parser vector below.
            bool encoderSequence = false;
            if (version > DRW::AC1014) {
                DRW_TextCodec codec;
                codec.setVersion(version, false);
                dwgBufferW encodedBody(&codec), encodedStrings(&codec),
                    encodedHandles(&codec);
                const bool encoded = source.encodeDwg(
                    version, &encodedBody, &encodedStrings, &encodedHandles);
                dwgBuffer encodedHandleReader(encodedHandles.data().data(),
                                              encodedHandles.size(), &codec);
                encoderSequence = encoded;
                for (const auto& field : fields) {
                    const dwgHandle actual = encodedHandleReader.getHandle();
                    encoderSequence = encoderSequence
                        && encodedHandleReader.isGood()
                        && actual.rawCode == field.role
                        && actual.ref == field.target;
                }
                t.expect(encoderSequence,
                         std::string("VIEW encoder emits ordered R2000+ refs with HasUCS=")
                             + (hasUcs ? "1 in " : "0 in ") + versionName(version));
            }

            ViewCodecProbe parsed;
            const bool read = parse(version, parsed, validFrame);
            t.expect(read && parsed.handle == source.handle
                         && parsed.hasUCS == hasUcs
                         && (version <= DRW::AC1014 || !hasUcs
                             || (parsed.baseUCS_ID == source.baseUCS_ID
                                 && parsed.namedUCS_ID == source.namedUCS_ID))
                         && parsed.m_liveSectionHandle
                             == source.m_liveSectionHandle,
                     std::string("VIEW reads conditional UCS and following refs when HasUCS=")
                         + (hasUcs ? "1 in " : "0 in ") + versionName(version));
            if (!read)
                continue;

            const auto& spans = parsed.dwgHandleFieldSpans();
            bool exact = spans.size() == fields.size();
            dwgBuffer oracle(validFrame.bytes.data(), validFrame.bytes.size());
            oracle.setPosition(validFrame.handleStartBit >> 3u);
            oracle.setBitPos(static_cast<std::uint8_t>(
                validFrame.handleStartBit & 7u));
            for (std::size_t index = 0u;
                 index < fields.size() && index < spans.size(); ++index) {
                const std::uint64_t start = oracle.getPosition() * 8u
                    + oracle.getBitPos();
                const dwgHandle wire = oracle.getHandle();
                const std::uint64_t end = oracle.getPosition() * 8u
                    + oracle.getBitPos();
                exact = exact && spans[index].m_name == fields[index].name
                    && spans[index].m_startBit == start
                    && spans[index].m_bitSize == end - start
                    && spans[index].m_rawHandleCode == fields[index].role
                    && wire.rawCode == fields[index].role
                    && wire.ref == fields[index].target
                    && targetFor(parsed, fields[index].name)
                        == fields[index].target;
            }
            const dwgHandle sentinel = oracle.getHandle();
            exact = exact && oracle.isGood()
                && sentinel.rawCode == DRW::DwgHardPointer
                && sentinel.ref == 0xCAFEu;
            t.expect(exact, std::string("VIEW ") + versionName(version)
                         + " field spans match independent walk and sentinel");

            ViewCodecProbe copied(parsed);
            ViewCodecProbe assigned;
            assigned = parsed;
            const bool copiedSpans =
                copied.dwgHandleFieldSpans().size() == fields.size()
                && assigned.dwgHandleFieldSpans().size() == fields.size();
            assigned.reset();
            t.expect(copiedSpans && assigned.dwgHandleFieldSpans().empty(),
                     std::string("VIEW ") + versionName(version)
                         + " copies, assigns, and resets handle spans");

            ViewCodecProbe nullSource(source);
            VportHandleFrame nullFrame;
            const bool nullBuilt = makeViewHandleFrame(
                version, nullSource, -1, true, nullFrame);
            ViewCodecProbe nullParsed;
            const bool nullRead = nullBuilt
                && parse(version, nullParsed, nullFrame);
            bool nullProfile = nullRead
                && nullParsed.dwgHandleFieldSpans().size() == fields.size();
            if (nullProfile) {
                for (const auto& field : fields) {
                    const auto span = std::find_if(
                        nullParsed.dwgHandleFieldSpans().begin(),
                        nullParsed.dwgHandleFieldSpans().end(),
                        [&field](const DRW_DwgSubrecordRange& item) {
                            return item.m_name == field.name;
                        });
                    nullProfile = nullProfile
                        && span != nullParsed.dwgHandleFieldSpans().end()
                        && span->m_rawHandleCode == DRW::DwgNullReference
                        && targetFor(nullParsed, field.name) == 0u;
                }
            }
            t.expect(nullProfile, std::string("VIEW ") + versionName(version)
                         + " accepts canonical null field roles");

            if (version > DRW::AC1014 && hasUcs) {
                const auto baseUcs = std::find_if(
                    fields.begin(), fields.end(),
                    [](const VportHandleField& field) {
                        return field.name == "baseUcs";
                    });
                const int baseUcsIndex = baseUcs == fields.end() ? -1
                    : static_cast<int>(baseUcs - fields.begin());
                VportHandleFrame typedNullFrame;
                const bool typedNullBuilt = baseUcsIndex >= 0
                    && makeViewHandleFrame(
                        version, source, -1, false, typedNullFrame,
                        baseUcsIndex, DRW::DwgSoftPointer);
                ViewCodecProbe typedNullRetry;
                VportHandleFrame wrongBaseUcsFrame;
                const bool wrongRoleBuilt = baseUcsIndex >= 0
                    && makeViewHandleFrame(
                        version, source, baseUcsIndex, false,
                        wrongBaseUcsFrame);
                const bool wrongRoleRejected = wrongRoleBuilt
                    && !parse(version, typedNullRetry, wrongBaseUcsFrame);
                const bool typedNullRead = typedNullBuilt && wrongRoleRejected
                    && parse(version, typedNullRetry, typedNullFrame);
                const auto typedNullSpan = std::find_if(
                    typedNullRetry.dwgHandleFieldSpans().begin(),
                    typedNullRetry.dwgHandleFieldSpans().end(),
                    [](const DRW_DwgSubrecordRange& item) {
                        return item.m_name == "baseUcs";
                    });
                t.expect(typedNullRead
                             && typedNullRetry.baseUCS_ID == 0u
                             && typedNullSpan
                                 != typedNullRetry.dwgHandleFieldSpans().end()
                             && typedNullSpan->m_rawHandleCode
                                 == DRW::DwgSoftPointer,
                         std::string("VIEW ") + versionName(version)
                             + " accepts typed-null base UCS and retries after wrong role");
            }

            for (std::size_t index = 0u; index < fields.size(); ++index) {
                VportHandleFrame badFrame;
                const bool badBuilt = makeViewHandleFrame(
                    version, source, static_cast<int>(index), false, badFrame);
                ViewCodecProbe retryable;
                const bool rejected = badBuilt
                    && !parse(version, retryable, badFrame);
                t.expect(rejected && retryable.handle == DRW::NoHandle
                             && retryable.dwgHandleFieldSpans().empty(),
                         "wrong VIEW " + fields[index].name
                             + " role rejects atomically in "
                             + versionName(version));
                t.expect(parse(version, retryable, validFrame)
                             && retryable.handle == source.handle
                             && retryable.dwgHandleFieldSpans().size()
                                 == fields.size(),
                         "corrected VIEW " + fields[index].name
                             + " retries on same " + versionName(version)
                             + " parser");
            }

            VportHandleFrame truncatedFrame = validFrame;
            const std::uint64_t finalStart = spans.back().m_startBit;
            truncatedFrame.bytes.resize(static_cast<std::size_t>(
                (finalStart + 7u) / 8u));
            truncatedFrame.handleBits = static_cast<std::uint32_t>(
                finalStart - validFrame.handleStartBit);
            ViewCodecProbe truncated;
            const bool truncatedRejected = !parse(version, truncated,
                                                    truncatedFrame);
            t.expect(truncatedRejected
                         && truncated.dwgHandleFieldSpans().empty(),
                     std::string("truncated VIEW final handle rejects in ")
                         + versionName(version));
            t.expect(parse(version, truncated, validFrame)
                         && truncated.dwgHandleFieldSpans().size()
                             == fields.size(),
                     std::string("VIEW retries after final-field truncation in ")
                         + versionName(version));
        }
    }
}

void testAc1027ObjectCommonHandleRoles(TestContext& t) {
    struct Stream {
        std::vector<std::uint8_t> bytes;
    };
    const auto makeStream = [](std::uint8_t ownerCode,
                               std::uint8_t reactorCode,
                               std::uint8_t xDictCode,
                               std::uint32_t ownerReference = 0x49u) {
        dwgBufferW writer;
        const auto append = [&writer](std::uint8_t code,
                                      std::uint32_t reference) {
            dwgHandle value;
            value.code = code;
            value.ref = reference;
            value.ref64 = reference;
            writer.putHandle(value);
        };
        // ODA v5.4.1 §§2.13 and 20.1: parent/reactors are soft pointers,
        // xdictionary is a hard owner.
        append(ownerCode, ownerCode == 0u ? 0u : ownerReference);
        append(reactorCode, reactorCode == 0u ? 0u : 0x47u);
        append(reactorCode, reactorCode == 0u ? 0u : 0x48u);
        append(xDictCode, xDictCode == 0u ? 0u : 0x45u);
        append(DRW::DwgHardPointer, 0xCAFEu); // following-field sentinel
        return Stream{writer.data()};
    };
    const auto valid = makeStream(DRW::DwgSoftPointer,
                                  DRW::DwgSoftPointer,
                                  DRW::DwgHardOwnership);

    CommonObjectHandleProbe validProbe;
    validProbe.configure(2, 0u);
    dwgBuffer validBuffer(valid.bytes.data(), valid.bytes.size());
    std::uint32_t parent = 0u;
    std::vector<std::uint32_t> reactors;
    std::uint32_t xDict = 0u;
    const bool validRead = validProbe.parseCommonHandles(
        validBuffer, parent, reactors, xDict);
    const dwgHandle sentinel = validBuffer.getHandle();
    t.expect(validRead && parent == 0x49u
                 && reactors == std::vector<std::uint32_t>{0x47u, 0x48u}
                 && xDict == 0x45u
                 && sentinel.code == DRW::DwgHardPointer
                 && sentinel.ref == 0xCAFEu
                 && validBuffer.numRemainingBytes() == 0,
             "AC1027 OBJECTS common handles decode roles and preserve next field");

    struct RelativeOwner {
        std::uint8_t code;
        std::uint32_t encodedOffset;
        std::uint32_t expectedHandle;
    };
    const RelativeOwner relativeOwners[] = {
        {0x06u, 0u, 0x41u},
        {0x08u, 0u, 0x3Fu},
        {0x0Au, 9u, 0x49u},
        {0x0Cu, 1u, 0x3Fu}};
    for (const RelativeOwner& item : relativeOwners) {
        const Stream relative = makeStream(
            item.code, DRW::DwgSoftPointer, DRW::DwgHardOwnership,
            item.encodedOffset);
        CommonObjectHandleProbe relativeProbe;
        relativeProbe.configure(2, 0u);
        dwgBuffer relativeBuffer(relative.bytes.data(), relative.bytes.size());
        std::uint32_t relativeParent = 0u;
        std::vector<std::uint32_t> relativeReactors;
        std::uint32_t relativeXDict = 0u;
        const bool relativeRead = relativeProbe.parseCommonHandles(
            relativeBuffer, relativeParent, relativeReactors,
            relativeXDict);
        t.expect(relativeRead && relativeParent == item.expectedHandle
                     && relativeReactors
                            == std::vector<std::uint32_t>{0x47u, 0x48u}
                     && relativeXDict == 0x45u,
                 "AC1027 OBJECTS accepts ODA soft-pointer owner offset code "
                     + std::to_string(item.code));
    }

    const auto rejectAndRetry = [&](const Stream& malformed,
                                    const char* label) {
        CommonObjectHandleProbe probe;
        probe.configure(2, 0u);
        std::uint32_t stagedParent = 0xEEEEu;
        std::vector<std::uint32_t> stagedReactors{0xDDDDu};
        std::uint32_t stagedXDict = 0xCCCCu;
        dwgBuffer malformedBuffer(malformed.bytes.data(),
                                  malformed.bytes.size());
        const bool malformedRead = probe.parseCommonHandles(
            malformedBuffer, stagedParent, stagedReactors, stagedXDict);
        const bool positionUnchanged = malformedBuffer.getPosition() == 0u
            && malformedBuffer.getBitPos() == 0u;
        const bool outputUnchanged = stagedParent == 0xEEEEu
            && stagedReactors == std::vector<std::uint32_t>{0xDDDDu}
            && stagedXDict == 0xCCCCu;
        dwgBuffer correctedBuffer(valid.bytes.data(), valid.bytes.size());
        const bool correctedRead = probe.parseCommonHandles(
            correctedBuffer, stagedParent, stagedReactors, stagedXDict);
        t.expect(!malformedRead && positionUnchanged && outputUnchanged
                     && correctedRead && stagedParent == 0x49u
                     && stagedReactors
                            == std::vector<std::uint32_t>{0x47u, 0x48u}
                     && stagedXDict == 0x45u,
                 label);
    };

    rejectAndRetry(makeStream(DRW::DwgHardPointer, DRW::DwgSoftPointer,
                              DRW::DwgHardOwnership),
        "AC1027 OBJECTS rejects wrong parent role atomically and retries");
    rejectAndRetry(makeStream(DRW::DwgSoftPointer, DRW::DwgHardPointer,
                              DRW::DwgHardOwnership),
        "AC1027 OBJECTS rejects wrong reactor role atomically and retries");
    rejectAndRetry(makeStream(DRW::DwgSoftPointer, DRW::DwgSoftPointer,
                              DRW::DwgSoftPointer),
        "AC1027 OBJECTS rejects wrong xdictionary role atomically and retries");

    const auto nulls = makeStream(0u, 0u, 0u);
    CommonObjectHandleProbe nullProbe;
    nullProbe.configure(2, 0u);
    dwgBuffer nullBuffer(nulls.bytes.data(), nulls.bytes.size());
    std::uint32_t nullParent = 0xEEEEu;
    std::vector<std::uint32_t> nullReactors;
    std::uint32_t nullXDict = 0xCCCCu;
    const bool nullRead = nullProbe.parseCommonHandles(
        nullBuffer, nullParent, nullReactors, nullXDict);
    t.expect(nullRead && nullParent == 0u
                 && nullReactors == std::vector<std::uint32_t>{0u, 0u}
                 && nullXDict == 0u,
             "AC1027 OBJECTS common handle roles accept canonical nulls");
}

void testGroupVectors(TestContext& t) {
    // Literal complete frames, not the bool-valued encoder: noncanonical BS
    // flags must not collapse to true and then look like a faithful reparse.
    for (const auto version : kVersions) {
      for (const auto flags : std::vector<std::pair<std::uint16_t, std::uint16_t>>{
              {0, 0}, {0, 1}, {1, 0}, {1, 1}, {2, 1}, {1, 2}, {65535, 1}, {1, 65535}}) {
        dwgBufferW frame, handles, strings;
        frame.putObjType(version, 72);
        const auto sizeOffset = frame.bitCount();
        if (version < DRW::AC1024) frame.putRawLong32(0);
        frame.putHandle(handle(0xA650u));
        frame.putBitShort(0); // no EED
        frame.putBitLong(0);  // no reactors
        if (version >= DRW::AC1018) frame.putBit(1);
        if (version > DRW::AC1024) frame.putBit(0);
        if (version <= DRW::AC1018) frame.putBitShort(0); // empty description
        frame.putBitShort(flags.first);
        frame.putBitShort(flags.second);
        frame.putBitLong(1);
        dwgHandle owner = handle(0xCu); owner.code = 4;
        handles.putHandle(owner);
        if (version == DRW::AC1015) {
            dwgHandle xdict; xdict.code = 3;
            handles.putHandle(xdict);
        }
        const auto memberStart = handles.bitCount();
        dwgHandle member = handle(0x500u); member.code = 5;
        handles.putHandle(member);
        if (version > DRW::AC1018) {
            strings.putBitShort(0); // empty TV still has a string stream
            strings.alignToByte();
            const auto padding = (7u - (frame.bitCount() & 7u)) & 7u;
            frame.putBytes(strings.data().data(), strings.size());
            for (std::uint64_t bit = 0; bit < padding; ++bit) frame.putBit(0);
            frame.putRawShort16(static_cast<std::uint16_t>(strings.bitCount() + padding));
            frame.putBit(1);
        }
        const auto handleStart = frame.bitCount();
        if (version < DRW::AC1024)
            frame.patchRawLong32AtBit(sizeOffset, static_cast<std::uint32_t>(handleStart));
        appendBits(frame, handles);
        frame.alignToByte();
        const auto handleBits = static_cast<std::uint32_t>(frame.bitCount() - handleStart);
        DRW_TextCodec codec; codec.setVersion(version, false);
        dwgBuffer body(frame.data().data(), frame.size(), &codec);
        GroupEncodeProbe parsed;
        const bool read = parsed.parseDwg(version, &body, handleBits);
        const bool valid = flags.first <= 1 && flags.second <= 1;
        t.expect(read == valid
                     && (!valid || (parsed.m_isUnnamed == (flags.first == 1)
                         && parsed.m_selectable == (flags.second == 1)
                         && parsed.m_entityHandles == std::vector<std::uint32_t>{0x500u}))
                     && (valid || (!body.isGood() && parsed.m_entityHandles.empty()
                         && !parsed.hasCompleteDwgEntityHandles())),
                 "Literal GROUP flags retain 0/1 and atomically refuse noncanonical BS values");
        if (valid && flags.first == 0 && flags.second == 1) {
            for (const std::uint8_t role : {2u, 3u, 4u}) {
                auto wrong = frame.data();
                replaceFourBits(wrong, handleStart + memberStart, role);
                dwgBuffer wrongInput(wrong.data(), wrong.size(), &codec);
                const bool rawOnly = parsed.parseDwg(version, &wrongInput, handleBits)
                    && wrongInput.isGood() && !parsed.hasCompleteDwgEntityHandles()
                    && !parsed.hasDwgCommonLinkTail() && parsed.m_entityHandles.empty();
                dwgBuffer retry(frame.data().data(), frame.size(), &codec);
                const bool recovered = parsed.parseDwg(version, &retry, handleBits)
                    && retry.isGood() && parsed.hasCompleteDwgEntityHandles()
                    && parsed.m_entityHandles == std::vector<std::uint32_t>{0x500u};
                t.expect(rawOnly && recovered,
                         "GROUP wrong member role remains raw-only and corrected retry succeeds");
            }
        }
      }
    }
    for (DRW::Version version : kVersions) {
        GroupEncodeProbe object;
        object.name = "GROUP_VECTOR";
        object.m_description = "DXF description remains distinct";
        object.m_isUnnamed = false;
        object.m_selectable = true;
        object.m_entityHandles = {0x100u, 0x101u};
        setCommonLinks(object, 0x20u, 0x30u, 0x31u);

        dwgBufferW body;
        dwgBufferW strings;
        dwgBufferW handles;
        const bool encoded =
            object.encodeDwg(version, &body, &strings, &handles);
        expectBuffers(t, encoded, body, strings, handles, version,
                      "GROUP vector encodes valid members");
        DRW_TextCodec codec;
        codec.setVersion(version, false);
        const auto& textBytes = version > DRW::AC1018 ? strings.data() : body.data();
        dwgBuffer text(textBytes.data(), textBytes.size(), &codec);
        t.expect(encoded && text.getVariableText(version, false) == object.m_description
                     && text.isGood(),
                 "GROUP body TV is the description, not the owning dictionary key");
        if (version > DRW::AC1018) {
            object.m_description = "Description R\xC3\xA9sum\xC3\xA9 \xE8\xA1\xA8 \xF0\x9F\x98\x80";
            dwgBufferW unicodeBody, unicodeStrings, unicodeHandles;
            const bool unicodeEncoded = object.encodeDwg(version, &unicodeBody,
                                                         &unicodeStrings, &unicodeHandles);
            dwgBuffer unicodeText(unicodeStrings.data().data(), unicodeStrings.size(), &codec);
            t.expect(unicodeEncoded && unicodeText.getVariableText(version, false) == object.m_description,
                     "Modern GROUP description preserves BMP and surrogate-pair text independently of key");
        }
        for (const auto& invalidText : std::vector<std::string>{
                 std::string("a\0b", 3), "\xC0\xAF", "\xED\xA0\x80"}) {
            object.m_description = invalidText;
            dwgBufferW badBody, badStrings, badHandles;
            t.expect(!object.encodeDwg(version, &badBody, &badStrings, &badHandles)
                         && badBody.data().empty() && badStrings.data().empty()
                         && badHandles.data().empty(),
                     "Malformed GROUP description is refused before payload bytes are emitted");
        }
    }

    GroupEncodeProbe invalid;
    invalid.name = "INVALID_GROUP";
    invalid.m_entityHandles = {DRW::NoHandle};
    dwgBufferW body;
    dwgBufferW strings;
    dwgBufferW handles;
    t.expect(!invalid.encodeDwg(DRW::AC1024, &body, &strings, &handles),
             "GROUP rejects null entity handle");
    t.expect(body.data().empty() && strings.data().empty() &&
                 handles.data().empty(),
             "GROUP rejection emits no partial bytes");
}

void testDictionaryVectors(TestContext& t) {
    for (DRW::Version version : kVersions) {
        DictionaryEncodeProbe object;
        object.cloning = 3;
        object.hardOwner = 1;
        object.m_entries = {{"VECTOR_ENTRY", 0x120u}};
        setCommonLinks(object, 0x21u, 0x32u, 0x33u);

        dwgBufferW body;
        dwgBufferW strings;
        dwgBufferW handles;
        const bool encoded =
            object.encodeDwg(version, &body, &strings, &handles);
        expectBuffers(t, encoded, body, strings, handles, version,
                      "DICTIONARY vector encodes valid entry");
    }

    DictionaryEncodeProbe invalid;
    invalid.m_entries = {{"", 0x120u}};
    dwgBufferW body;
    dwgBufferW strings;
    dwgBufferW handles;
    t.expect(!invalid.encodeDwg(DRW::AC1024, &body, &strings, &handles),
             "DICTIONARY rejects an empty entry name");
    invalid.m_entries = {{"VECTOR_ENTRY", DRW::NoHandle}};
    t.expect(invalid.encodeDwg(DRW::AC1024, &body, &strings, &handles),
             "DICTIONARY preserves a valid null DWG child reference");
}

struct DictionaryItemWireFrame {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits = 0u;
    std::uint8_t itemWireCode = 0u;
};

bool makeDictionaryItemWireFrame(std::uint8_t hardOwner,
                                 bool encodeHardOwnerItem,
                                 DictionaryItemWireFrame& frame) {
    constexpr DRW::Version version = DRW::AC1024;
    constexpr std::uint32_t dictionaryHandle = 0x35Fu;
    constexpr std::uint32_t parentHandle = 0x35Eu;
    constexpr std::uint32_t childHandle = 0x360u;
    DRW_TextCodec codec;
    codec.setVersion(version, false);

    DictionaryEncodeProbe source;
    source.handle = dictionaryHandle;
    source.parentHandle = parentHandle;
    source.hardOwner = hardOwner;
    source.cloning = 1;
    source.m_entries = {{"360", childHandle}};
    source.setDwgCommonObjectState(0, 1, false);

    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    if (!source.encodeDwg(version, &body, &strings, &handles)
        || handles.handleOccurrences().size() != 2u)
        return false;
    frame.itemWireCode = handles.handleOccurrences()[1].code;
    if (encodeHardOwnerItem) {
        const auto occurrence = handles.handleOccurrences()[1];
        const std::size_t headerOffset = static_cast<std::size_t>(
            occurrence.startBit / 8u);
        if (headerOffset >= handles.data().size())
            return false;
        const std::uint8_t encodedSize = static_cast<std::uint8_t>(
            handles.data()[headerOffset] & 0x0Fu);
        const std::uint8_t wrongCode = DRW::DwgHardOwnership;
        handles.data()[headerOffset] = static_cast<std::uint8_t>(
            (wrongCode << 4u) | encodedSize);
    }
    dwgHandle sentinel;
    sentinel.code = DRW::DwgSoftPointer;
    sentinel.ref = 0xCAFEu;
    sentinel.ref64 = sentinel.ref;
    handles.putHandle(sentinel);
    handles.alignToByte();

    dwgBufferW object(&codec);
    object.putObjType(version, DRW_Dictionary::kDwgFixedType);
    dwgHandle ownHandle;
    ownHandle.ref = dictionaryHandle;
    ownHandle.ref64 = dictionaryHandle;
    object.putHandle(ownHandle);
    object.putBitShort(0u); // no EED
    object.putBitLong(0); // no reactors
    object.putBit(1u); // no extension-dictionary handle follows
    appendBits(object, body);
    object.alignToByte();

    strings.alignToByte();
    if (!strings.data().empty()) {
        object.putBytes(strings.data().data(), strings.size());
        for (int bit = 0; bit < 7; ++bit)
            object.putBit(0u);
        const std::uint64_t stringBits = strings.size() * 8u + 7u;
        if (stringBits > std::numeric_limits<std::uint16_t>::max())
            return false;
        object.putRawShort16(static_cast<std::uint16_t>(stringBits));
        object.putBit(1u); // bounded R2007+ string stream
    } else {
        for (int bit = 0; bit < 7; ++bit)
            object.putBit(0u);
        object.putRawShort16(0u);
        object.putBit(0u);
    }
    object.alignToByte();
    handles.alignToByte();
    if (!object.isGood() || !handles.isGood()
        || handles.bitCount() > std::numeric_limits<std::uint32_t>::max())
        return false;
    frame.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    object.putBytes(handles.data().data(), handles.size());
    if (!object.isGood())
        return false;
    frame.bytes = object.data();
    return true;
}

void testDictionaryItemWireRole(TestContext& t) {
    // ODA 5.4.1 §20.4.44 specifies a soft-pointer parent. Independent
    // AC1018/1024/1027/1032 producer controls show the root's null parent as
    // the typed one-byte 0x40 handle. Check the bytes, not the writer ledger.
    for (const DRW::Version version : kVersions) {
        DictionaryEncodeProbe root;
        root.parentHandle = 0u;
        root.setDwgCommonObjectState(0, 1, false);
        root.m_entries = {{"CHILD", 0x7fu}};
        dwgBufferW body, strings, handles;
        const bool encoded = root.encodeDwg(version, &body, &strings, &handles);
        const std::vector<std::uint8_t> expected{
            static_cast<std::uint8_t>(version >= DRW::AC1018 ? 0x40u : 0x00u),
            0x21u, 0x7fu};
        t.expect(encoded && handles.data() == expected,
                 "DICTIONARY null parent and following entry use expected wire roles for version "
                     + std::to_string(version));
        root.parentHandle = 0x23u;
        dwgBufferW secondBody, secondStrings, secondHandles;
        t.expect(root.encodeDwg(version, &secondBody, &secondStrings, &secondHandles)
                     && secondHandles.data() == std::vector<std::uint8_t>({0x41u, 0x23u, 0x21u, 0x7fu}),
                 "DICTIONARY non-null parent and following entry retain wire roles for version "
                     + std::to_string(version));
    }

    for (const DRW::Version version : kVersions) {
        for (int hardOwnerValue = 0; hardOwnerValue <= 1; ++hardOwnerValue) {
            DictionaryEncodeProbe encoded;
            encoded.hardOwner = static_cast<std::uint8_t>(hardOwnerValue);
            encoded.cloning = 1;
            encoded.handle = 0x35Fu;
            encoded.parentHandle = 0x35Eu;
            encoded.m_entries = {{"WIRE_ROLE", 0x360u}};
            encoded.setDwgCommonObjectState(0, 1, false);
            dwgBufferW body;
            dwgBufferW strings;
            dwgBufferW handles;
            const bool wrote = encoded.encodeDwg(
                version, &body, &strings, &handles);
            t.expect(wrote && handles.handleOccurrences().size() == 2u
                         && handles.handleOccurrences()[1].code
                             == DRW::DwgSoftOwnership,
                     "DICTIONARY writer uses DWG soft-owner item code for version "
                         + std::to_string(version) + " with hardOwner="
                         + std::to_string(hardOwnerValue));
        }
    }

    DictionaryItemWireFrame validFrame;
    const bool validBuilt = makeDictionaryItemWireFrame(
        0u, false, validFrame);
    t.expect(validBuilt && validFrame.itemWireCode == DRW::DwgSoftOwnership,
             "DICTIONARY hardOwner=0 control emits the soft-owner wire code");
    if (validBuilt) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        dwgBuffer input(validFrame.bytes.data(), validFrame.bytes.size(), &codec);
        DictionaryEncodeProbe parsed;
        const bool read = parsed.parseDwg(
            DRW::AC1024, &input, validFrame.handleBits);
        const dwgHandle sentinel = input.getHandle();
        t.expect(read && input.isGood() && parsed.hasCompleteDwgEntries()
                     && parsed.handle == 0x35Fu
                     && parsed.parentHandle == 0x35Eu
                     && parsed.hardOwner == 0
                     && parsed.m_entries.size() == 1u
                     && parsed.m_entries.front().m_name == "360"
                     && parsed.m_entries.front().m_handle == 0x360u
                     && sentinel.code == DRW::DwgSoftPointer
                     && sentinel.ref == 0xCAFEu,
                 "DICTIONARY accepts soft-owned items and preserves following-handle alignment");
    }

    DictionaryItemWireFrame code3Frame;
    const bool code3Built =
        makeDictionaryItemWireFrame(0u, true, code3Frame);
    t.expect(code3Built,
             "DICTIONARY hard-owner-wire-code rejection frame builds");
    if (code3Built) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        dwgBuffer input(code3Frame.bytes.data(),
                        code3Frame.bytes.size(), &codec);
        DictionaryEncodeProbe parsed;
        parsed.m_entries = {{"stale", 0xDEADu}};
        const bool read = parsed.parseDwg(
            DRW::AC1024, &input, code3Frame.handleBits);
        t.expect(!read && !input.isGood() && parsed.m_entries.empty()
                     && !parsed.hasCompleteDwgEntries(),
                 "DICTIONARY rejects a hard-owner item wire code and resets typed state");
        if (validBuilt) {
            dwgBuffer corrected(validFrame.bytes.data(),validFrame.bytes.size(),&codec);
            const bool retried=parsed.parseDwg(DRW::AC1024,&corrected,validFrame.handleBits);
            const dwgHandle sentinel=corrected.getHandle();
            t.expect(retried && corrected.isGood() && parsed.hasCompleteDwgEntries()
                         && parsed.m_entries.size()==1u
                         && parsed.m_entries.front().m_handle==0x360u
                         && sentinel.code==DRW::DwgSoftPointer && sentinel.ref==0xCAFEu,
                     "DICTIONARY corrected same-instance item-role retry preserves boundary");
        }
    }

    DictionaryItemWireFrame hardOwnerFrame;
    const bool hardOwnerBuilt = makeDictionaryItemWireFrame(
        1u, false, hardOwnerFrame);
    t.expect(hardOwnerBuilt && hardOwnerFrame.itemWireCode
                 == DRW::DwgSoftOwnership,
             "DICTIONARY hardOwner=1 control still emits the soft-owner wire code");
    if (hardOwnerBuilt) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        dwgBuffer input(hardOwnerFrame.bytes.data(), hardOwnerFrame.bytes.size(),
                        &codec);
        DictionaryEncodeProbe parsed;
        const bool read = parsed.parseDwg(
            DRW::AC1024, &input, hardOwnerFrame.handleBits);
        const dwgHandle sentinel = input.getHandle();
        t.expect(read && input.isGood() && parsed.hardOwner == 1
                     && parsed.m_entries.size() == 1u
                     && parsed.m_entries.front().m_handle == 0x360u
                     && sentinel.code == DRW::DwgSoftPointer
                     && sentinel.ref == 0xCAFEu,
                 "DICTIONARY accepts code-2 items under hardOwner and preserves following-handle alignment");
    }

    DictionaryItemWireFrame wrongHardOwnerFrame;
    const bool wrongHardOwnerBuilt = makeDictionaryItemWireFrame(
        1u, true, wrongHardOwnerFrame);
    t.expect(wrongHardOwnerBuilt,
             "DICTIONARY hard-owner mismatch control frame builds");
    if (wrongHardOwnerBuilt) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        dwgBuffer input(wrongHardOwnerFrame.bytes.data(),
                        wrongHardOwnerFrame.bytes.size(), &codec);
        DictionaryEncodeProbe parsed;
        parsed.m_entries = {{"stale", 0xDEADu}};
        const bool read = parsed.parseDwg(
            DRW::AC1024, &input, wrongHardOwnerFrame.handleBits);
        t.expect(!read && !input.isGood() && parsed.m_entries.empty()
                     && !parsed.hasCompleteDwgEntries(),
                 "DICTIONARY rejects code-3 items under hardOwner and resets typed state");
    }
}

void testXRecordVectors(TestContext& t) {
    for (DRW::Version version : kVersions) {
        XRecordEncodeProbe object;
        object.m_cloning = 2;
        object.m_values.reserve(3);
        object.m_values.emplace_back(40, 1.25);
        object.m_values.emplace_back(1, UTF8STRING("VECTOR_TEXT"));
        object.m_values.emplace_back(310, std::vector<std::uint8_t>{0x01, 0x02,
                                                                      0x03});
        object.m_handleValues.emplace_back(0, 0x230u);
        setCommonLinks(object, 0x22u, 0x34u, 0x35u);

        dwgBufferW body;
        dwgBufferW strings;
        dwgBufferW handles;
        const bool encoded =
            object.encodeDwg(version, &body, &strings, &handles);
        expectBuffers(t, encoded, body, strings, handles, version,
                      "XRECORD vector encodes typed and handle data", false);
    }

    XRecordEncodeProbe invalid;
    invalid.m_values.emplace_back(40,
                                  std::numeric_limits<double>::quiet_NaN());
    dwgBufferW body;
    dwgBufferW strings;
    dwgBufferW handles;
    t.expect(!invalid.encodeDwg(DRW::AC1024, &body, &strings, &handles),
             "XRECORD rejects a non-finite numeric value");
    t.expect(body.data().empty() && strings.data().empty() &&
                 handles.data().empty(),
             "XRECORD rejection emits no partial bytes");

    XRecordEncodeProbe unknownGroup;
    unknownGroup.m_values.emplace_back(
        1009, static_cast<std::int64_t>(0x1234u));
    dwgBufferW unknownBody;
    dwgBufferW unknownStrings;
    dwgBufferW unknownHandles;
    t.expect(!unknownGroup.encodeDwg(
                 DRW::AC1024, &unknownBody, &unknownStrings, &unknownHandles)
                 && unknownBody.data().empty()
                 && unknownStrings.data().empty()
                 && unknownHandles.data().empty(),
             "XRECORD refuses unassigned code 1009 instead of treating it as a handle");

    XRecordEncodeProbe unknownPointGroup;
    unknownPointGroup.m_values.emplace_back(
        240, DRW_Coord(1.0, 2.0, 3.0));
    dwgBufferW unknownPointBody;
    dwgBufferW unknownPointStrings;
    dwgBufferW unknownPointHandles;
    t.expect(!unknownPointGroup.encodeDwg(
                 DRW::AC1024, &unknownPointBody, &unknownPointStrings,
                 &unknownPointHandles)
                 && unknownPointBody.data().empty()
                 && unknownPointStrings.data().empty()
                 && unknownPointHandles.data().empty(),
             "XRECORD refuses unassigned code 240 instead of assuming a 3D point");

    XRecordEncodeProbe entityHandle;
    entityHandle.m_values.emplace_back(
        1005, static_cast<std::int64_t>(0x1234u));
    dwgBufferW handleBody;
    dwgBufferW handleStrings;
    dwgBufferW handleStream;
    t.expect(entityHandle.encodeDwg(
                 DRW::AC1024, &handleBody, &handleStrings, &handleStream)
                 && !handleBody.data().empty(),
             "XRECORD accepts the specified code-1005 entity-handle type");
}

void testXRecordCompatibilityHandleCodes(TestContext& t) {
    for (const DRW::Version version : {DRW::AC1014, DRW::AC1024}) {
        for (const int validCode : {5, 105, 320, 369, 390, 399, 480, 481, 1005}) {
            XRecordEncodeProbe record;
            record.m_handleValues.emplace_back(validCode, 0x1234u);
            dwgBufferW body;
            dwgBufferW handles;
            const bool encoded = record.encodeDwg(version, &body, nullptr, &handles);
            DRW_TextCodec codec;
            codec.setVersion(version, false);
            dwgBuffer wire(body.data().data(), body.data().size(), &codec);
            const auto size = wire.getBitLong();
            const auto code = wire.getRawShort16();
            const auto value = wire.getRawLong64();
            t.expect(encoded && wire.isGood() && size == 10 && code == validCode
                         && value == 0x1234u,
                     "XRECORD compatibility handle code keeps its exact data-pair wire value");
        }
        for (const int invalidCode : {-1, 40, 310, 1009, 65536}) {
            XRecordEncodeProbe record;
            record.m_values.emplace_back(1, UTF8STRING("before"));
            record.m_handleValues.emplace_back(invalidCode, 0x1234u);
            dwgBufferW body;
            dwgBufferW handles;
            body.putRawChar8(0xa5u);
            handles.putRawChar8(0x5au);
            const auto oldBody = body.data();
            const auto oldHandles = handles.data();
            const auto oldBodyBits = body.bitCount();
            const auto oldHandleBits = handles.bitCount();
            const bool rejected = !record.encodeDwg(version, &body, nullptr, &handles);
            t.expect(rejected && body.data() == oldBody && handles.data() == oldHandles
                         && body.bitCount() == oldBodyBits && handles.bitCount() == oldHandleBits,
                     "XRECORD compatibility handle rejects non-handle codes atomically");
            record.m_handleValues.front().first = 330;
            dwgBufferW cleanBody;
            dwgBufferW cleanHandles;
            cleanBody.putRawChar8(0xa5u);
            cleanHandles.putRawChar8(0x5au);
            const bool retry = record.encodeDwg(version, &body, nullptr, &handles);
            const bool clean = record.encodeDwg(version, &cleanBody, nullptr, &cleanHandles);
            t.expect(retry && clean && body.data() == cleanBody.data()
                         && handles.data() == cleanHandles.data()
                         && body.bitCount() == cleanBody.bitCount()
                         && handles.bitCount() == cleanHandles.bitCount(),
                     "XRECORD compatibility handle corrected retry matches clean encode");
        }
    }
}
}
