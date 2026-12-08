bool DwgBlockRecordXrefWireTestAccess::checkR2007LwPolylineFooter() {
        DRW_Header header; dwgWriter21 writer(nullptr, &header);
        if (!writer.prepareDwgClassManifest() || !writer.writeFileHeaderStub()
            || !writer.writeDwgHeader() || !writer.writeDwgClasses()
            || !writer.writeDwgObjects()) return false;
        struct Probe : DRW_LWPolyline {
            bool common(dwgBuffer& b) { return DRW_Entity::parseDwgCommon(DRW::AC1021, &b, 0u); }
            using DRW_LWPolyline::parseDwg;
        } probe;
        DRW_LWPolyline p;
        auto a = p.addVertex(); a->x=0.; a->y=0.; a->stawidth=.2; a->endwidth=.4;
        auto b = p.addVertex(); b->x=5.; b->y=0.; b->stawidth=.4; b->endwidth=.1;
        auto c = p.addVertex(); c->x=5.; c->y=3.;
        if (!writer.encodeEntity(&p)) return false;
        DRW::DwgObjectFrameReceipt receipt;
        if (!writer.getLastDwgObjectFrame(receipt) || !receipt.valid
            || receipt.objectHandle != p.handle) return false;
        CapturedObjectFrame captured;
        if (!captureObjectFrame(writer, p.handle, captured)) return false;
        dwgBuffer frame(captured.bytes.data(), captured.bytes.size());
        const auto length=frame.getModularShort(); const auto offset=frame.getPosition();
        if (!frame.isGood() || length<=0 || offset+length+2u!=captured.bytes.size()) return false;
        std::vector<std::uint8_t> body(captured.bytes.begin()+static_cast<std::ptrdiff_t>(offset),
            captured.bytes.begin()+static_cast<std::ptrdiff_t>(offset+length));
        dwgBuffer raw(body.data(),body.size());
        if (raw.getObjType(DRW::AC1021)!=dwgType::LWPOLYLINE) return false;
        const auto boundary=raw.getRawLong32();
        dwgBuffer scalar(body.data(),body.size());
        if (!probe.common(scalar) || scalar.getBitShort()!=0x20u
            || scalar.getBitLong()!=3 || scalar.getBitLong()!=3) return false;
        double x=scalar.getRawDouble(), y=scalar.getRawDouble();
        if (x!=0. || y!=0.) return false;
        x=scalar.getDefaultDouble(x); y=scalar.getDefaultDouble(y);
        if (x!=5. || y!=0.) return false;
        x=scalar.getDefaultDouble(x); y=scalar.getDefaultDouble(y);
        if (x!=5. || y!=3.) return false;
        for (double expected : {.2,.4,.4,.1,0.,0.})
            if (scalar.getBitDouble()!=expected) return false;
        const auto end=scalar.getPosition()*8u+scalar.getBitPos();
        if (!scalar.isGood() || (end&7u)!=0u || boundary!=end+8u) return false;
        for (auto bit=end; bit<boundary; ++bit)
            if ((body[bit/8u]>>(7u-bit%8u))&1u) return false;
        const auto parse=[&probe](std::vector<std::uint8_t>& bytes) {
            dwgBuffer in(bytes.data(),bytes.size());
            return probe.parseDwg(DRW::AC1021,&in,0u) && in.isGood()
                && probe.vertlist.size()==3u && probe.vertlist[0]->stawidth==.2
                && probe.vertlist[0]->endwidth==.4 && probe.vertlist[1]->stawidth==.4
                && probe.vertlist[1]->endwidth==.1;
        };
        if (!parse(body)) return false;
        auto truncated=body; truncated.pop_back();
        if (parse(truncated) || !parse(body)) return false;
        auto legacy=body;
        legacy.erase(legacy.begin()+static_cast<std::ptrdiff_t>(end/8u));
        const auto oldSize=static_cast<std::uint32_t>(end);
        for (std::size_t i=0; i<32u; ++i) {
            const std::size_t pos=10u+i;
            const auto mask=static_cast<std::uint8_t>(1u<<(7u-pos%8u));
            const auto source=static_cast<unsigned>((i/8u)*8u+7u-i%8u);
            if ((oldSize>>source)&1u) legacy[pos/8u]|=mask;
            else legacy[pos/8u]&=static_cast<std::uint8_t>(~mask);
        }
        if (!parse(legacy) || !parse(body)) return false;
        DRW_Line line; line.basePoint={1.,2.,3.}; line.secPoint={4.,5.,6.};
        if (!writer.encodeEntity(&line)) return false;
        CapturedObjectFrame nextFrame;
        if (!captureObjectFrame(writer,line.handle,nextFrame)) return false;
        dwgBuffer prefix(nextFrame.bytes.data(),nextFrame.bytes.size());
        const auto nextLength=prefix.getModularShort(); const auto nextOffset=prefix.getPosition();
        if (!prefix.isGood() || nextLength<=0 || nextOffset+nextLength+2u!=nextFrame.bytes.size()) return false;
        struct LineProbe : DRW_Line { using DRW_Line::parseDwg; } next;
        dwgBuffer nextBody(nextFrame.bytes.data()+nextOffset,static_cast<std::size_t>(nextLength));
        if (!next.parseDwg(DRW::AC1021,&nextBody,0u) || !nextBody.isGood()
            || next.basePoint.x!=1. || next.basePoint.y!=2. || next.basePoint.z!=3.
            || next.secPoint.x!=4. || next.secPoint.y!=5. || next.secPoint.z!=6.) return false;
        DRW_LWPolyline invalid=p; invalid.handle=0u;
        invalid.extData.push_back(std::make_shared<DRW_Variant>(1000,"missing appid"));
        const auto before=writer.buffer();
        if (writer.encodeEntity(&invalid) || writer.buffer()!=before) return false;
        invalid.extData.clear();
        return writer.encodeEntity(&invalid);
    }

bool DwgBlockRecordXrefWireTestAccess::checkR2007LayerStringBoundaries() {
        DRW_Header header; dwgWriter21 writer(nullptr, &header);
        DRW_TextCodec codec; codec.setVersion(DRW::AC1021, false);
        const std::vector<std::pair<std::string, std::size_t>> names{
            {"0", 1u}, {"Defpoints", 9u}, {"\xED\x95\x9C\xEA\xB8\x80", 2u},
            {std::string(2100u, 'A'), 2100u}};
        for (std::size_t n = 0; n < names.size(); ++n) {
            DRW_Layer original; original.name = names[n].first;
            original.setDwgCommonObjectState(0, 1, false);
            original.xrefBlockHandle.code = DRW::DwgHardPointer;
            original.plotStyleHandle.ref = 0x31u;
            original.materialHandle.ref = 0x35u;
            const std::uint32_t handle = 0x40u + static_cast<std::uint32_t>(n);
            if (!writer.emitLayerRecord(handle, original) || original.name != names[n].first
                || original.plotStyleHandle.ref != 0x31u || original.materialHandle.ref != 0x35u)
                return false;
            DRW::DwgObjectFrameReceipt receipt;
            if (!writer.getLastDwgObjectFrame(receipt) || !receipt.valid
                || receipt.objectHandle != handle || receipt.handleBitSize != 0u) return false;
            CapturedObjectFrame frame;
            if (!captureObjectFrame(writer, handle, frame)) return false;
            dwgBuffer prefix(frame.bytes.data(), frame.bytes.size());
            const auto bodySize = prefix.getModularShort();
            const auto bodyOffset = prefix.getPosition();
            if (!prefix.isGood() || bodySize <= 0 || bodyOffset + bodySize + 2u != frame.bytes.size()) return false;
            std::vector<std::uint8_t> body(frame.bytes.begin() + static_cast<std::ptrdiff_t>(bodyOffset),
                frame.bytes.begin() + static_cast<std::ptrdiff_t>(bodyOffset + bodySize));
            dwgBuffer decoded(body.data(), body.size(), &codec);
            if (decoded.getObjType(DRW::AC1021) != DRW::DwgLayerObjectType) return false;
            const auto boundary = decoded.getRawLong32();
            std::uint64_t stringStart = 0u, stringEnd = 0u;
            if (!decoded.getR2007StringStreamBounds(boundary, stringStart, stringEnd)) return false;
            const std::size_t units = names[n].second + 1u; // retained writer TU terminator
            const auto stringBits = (units < 256u ? 10u : 18u) + 16u * units;
            if (stringEnd - stringStart != stringBits
                || boundary != stringEnd + (stringBits <= 0x7fffu ? 17u : 33u)) return false;
            std::vector<DRW::DwgHandleWriteOccurrence> tokens;
            for (const auto& occurrence : receipt.occurrences)
                if (occurrence.stream == DRW::DwgObjectHandleStream::Handles) {
                    if (occurrence.serializedSegment != DRW::DwgObjectSerializedSegment::Data) return false;
                    tokens.push_back(occurrence.token);
                }
            if (tokens.size() != 5u || tokens.front().startBit != boundary
                || tokens[0].code != DRW::DwgSoftPointer || tokens[0].reference != DRW::DwgLayerControlHandle
                || tokens[1].code != DRW::DwgHardPointer || tokens[1].reference != 0u
                || tokens[2].code != DRW::DwgHardPointer || tokens[2].reference != 0x31u
                || tokens[3].code != DRW::DwgHardPointer || tokens[3].reference != 0x35u
                || tokens[4].code != DRW::DwgHardPointer || tokens[4].reference != DRW::DwgLtypeContinuousHandle)
                return false;
            for (std::size_t i = 1; i < tokens.size(); ++i)
                if (tokens[i - 1u].endBit != tokens[i].startBit) return false;
            struct ReadableLayer : DRW_Layer { using DRW_Layer::parseDwg; } parsed;
            const auto parse = [&parsed, &codec](std::vector<std::uint8_t>& bytes) {
                dwgBuffer input(bytes.data(), bytes.size(), &codec);
                return parsed.parseDwg(DRW::AC1021, &input, 0u) && input.isGood();
            };
            if (!parse(body) || parsed.name != original.name || parsed.handle != handle
                || parsed.parentHandle != DRW::DwgLayerControlHandle
                || parsed.plotStyleHandle.ref != 0x31u || parsed.materialHandle.ref != 0x35u
                || parsed.lTypeH.ref != DRW::DwgLtypeContinuousHandle) return false;
            // Rebuild the earlier writer's byte-rounded strings and aligned
            // detached handles using this same exact payload and token tail.
            dwgBufferW old;
            const auto bitAt = [&body](std::uint64_t bit) {
                return static_cast<std::uint8_t>((body[bit / 8u] >> (7u - bit % 8u)) & 1u);
            };
            for (std::uint64_t bit = 0u; bit < stringEnd; ++bit) old.putBit(bitAt(bit));
            const auto stringBytePadding = (8u - (stringBits & 7u)) & 7u;
            const auto trailerPadding = (7u - (stringStart & 7u)) & 7u;
            for (std::uint64_t i = 0; i < stringBytePadding + trailerPadding; ++i) old.putBit(0u);
            const auto oldStringBits = stringBits + stringBytePadding + trailerPadding;
            if (oldStringBits <= 0x7fffu) old.putRawShort16(static_cast<std::uint16_t>(oldStringBits));
            else {
                old.putRawShort16(static_cast<std::uint16_t>(oldStringBits >> 15));
                old.putRawShort16(static_cast<std::uint16_t>(0x8000u | (oldStringBits & 0x7fffu)));
            }
            old.putBit(1u); old.alignToByte();
            const auto oldBoundary = old.bitCount();
            for (std::uint64_t bit = boundary; bit < tokens.back().endBit; ++bit) old.putBit(bitAt(bit));
            old.alignToByte(); old.patchRawLong32AtBit(10u, static_cast<std::uint32_t>(oldBoundary));
            auto legacy = old.data();
            if (!parse(legacy) || parsed.name != original.name || parsed.materialHandle.ref != 0x35u) return false;
            auto truncated = body; truncated.pop_back();
            if (parse(truncated) || !parse(body) || parsed.name != original.name) return false;
        }
        return true;
    }

bool DwgBlockRecordXrefWireTestAccess::checkTableEntryAppDataGuards() {
        DRW_Header header;
        dwgWriter21 writer(nullptr, &header);
        DRW_Layer layer;
        layer.name = "APPDATA_GUARD";
        layer.appData.push_back({
            {102, std::string("{CUSTOM_APP")},
            {1, std::string("opaque payload")},
            {102, std::string("}")}});
        const auto initial = writer.buffer();
        if (writer.emitLayerRecord(0xA610u, layer)
            || writer.buffer() != initial)
            return false;

        layer.appData.clear();
        layer.pendingAppIdResolutions.push_back(
            DRW_TableEntry::PendingHandleRef{0u, 0xA611u, 0u, false});
        const auto beforePending = writer.buffer();
        if (writer.emitLayerRecord(0xA610u, layer)
            || writer.buffer() != beforePending)
            return false;

        layer.pendingAppIdResolutions.clear();
        layer.pendingLayerRefResolutions.push_back(
            DRW_TableEntry::PendingHandleRef{0u, 0xA611u, 0u, false});
        const auto beforeLayerPending = writer.buffer();
        if (writer.emitLayerRecord(0xA610u, layer)
            || writer.buffer() != beforeLayerPending)
            return false;

        layer.pendingLayerRefResolutions.clear();
        layer.reactorHandles.push_back(0xA612u);
        layer.appData.push_back({
            {102, std::string("ACAD_REACTORS")},
            {330, std::string("A612")},
            {102, std::string("}")}});
        if (!writer.emitLayerRecord(0xA610u, layer))
            return false;

        DRW_Header mismatchHeader;
        dwgWriter21 mismatchWriter(nullptr, &mismatchHeader);
        DRW_Layer mismatch;
        mismatch.name = "APPDATA_MISMATCH";
        mismatch.reactorHandles.push_back(0xA612u);
        mismatch.appData.push_back({
            {102, std::string("ACAD_REACTORS")},
            {330, std::string("A613")},
            {102, std::string("}")}});
        const auto beforeMismatch = mismatchWriter.buffer();
        if (mismatchWriter.emitLayerRecord(0xA610u, mismatch)
            || mismatchWriter.buffer() != beforeMismatch)
            return false;

        DRW_Header xDictionaryHeader;
        dwgWriter21 xDictionaryWriter(nullptr, &xDictionaryHeader);
        DRW_Layer xDictionary;
        xDictionary.name = "XDIRECTORY_GUARD";
        xDictionary.setDwgCommonObjectState(0, 1u, false);
        xDictionary.xDictHandle = 0xA614u;
        xDictionary.appData.push_back({
            {102, std::string("ACAD_XDICTIONARY")},
            {360, std::string("A614")},
            {102, std::string("}")}});
        return xDictionaryWriter.emitLayerRecord(0xA610u, xDictionary);
    }

bool DwgBlockRecordXrefWireTestAccess::checkR2007GenericControlBoundaries(dwgWriter21& writer) {
        if (!writer.prepareDwgClassManifest() || !writer.writeFileHeaderStub()
            || !writer.writeDwgHeader() || !writer.writeDwgClasses()
            || !writer.writeDwgObjects()) return false;
        struct Profile { std::uint32_t handle; std::int16_t type; std::uint32_t child;
                         bool shortCount; bool dimStyle; };
        const std::array<Profile, 7> profiles{{
            {DRW::DwgLayerControlHandle, DRW::DwgLayerControlObjectType, DRW::DwgLayer0Handle, false, false},
            {DRW::DwgStyleControlHandle, DRW::DwgStyleControlObjectType, DRW::DwgStandardTextStyleHandle, false, false},
            {DRW::DwgViewControlHandle, DRW::DwgViewControlObjectType, 0u, false, false},
            {DRW::DwgUcsControlHandle, DRW::DwgUcsControlObjectType, 0u, true, false},
            {DRW::DwgVportControlHandle, DRW::DwgVPortControlObjectType, DRW::DwgActiveVportHandle, true, false},
            {DRW::DwgAppIdControlHandle, DRW::DwgAppIdControlObjectType, DRW::DwgAcadAppIdHandle, true, false},
            {DRW::DwgDimstyleControlHandle, DRW::DwgDimStyleControlObjectType, DRW::DwgStandardDimstyleHandle, true, true}
        }};
        for (const auto& p : profiles) {
            CapturedObjectFrame captured;
            if (!captureObjectFrame(writer, p.handle, captured)) return false;
            dwgBuffer frame(captured.bytes.data(), captured.bytes.size());
            const auto length = frame.getModularShort();
            const auto offset = frame.getPosition();
            if (!frame.isGood() || length <= 0 || offset + length + 2u != captured.bytes.size()) return false;
            std::vector<std::uint8_t> body(captured.bytes.begin() + static_cast<std::ptrdiff_t>(offset),
                captured.bytes.begin() + static_cast<std::ptrdiff_t>(offset + length));
            dwgBuffer input(body.data(), body.size());
            if (input.getObjType(DRW::AC1021) != p.type) return false;
            const auto boundary = input.getRawLong32();
            const auto own = input.getHandle();
            if (own.ref != p.handle || input.getBitShort() != 0u || input.getBitLong() != 0
                || input.getBit() != 0u) return false;
            const auto count = p.shortCount ? input.getBitShort() : input.getBitLong();
            if (count != (p.child ? 1 : 0) || (p.dimStyle && input.getRawChar8() != 0u)
                || input.getBit() != 0u || !input.isGood()
                || boundary != input.getPosition() * 8u + input.getBitPos()
                || boundary != (p.dimStyle ? 82u : p.child ? 74u : 66u)) return false;
            const auto owner = input.getHandle();
            const auto xdict = input.getHandle();
            if (owner.code != DRW::DwgSoftPointer || owner.ref != 0u
                || xdict.code != DRW::DwgHardOwnership || xdict.ref != 0u) return false;
            if (p.child) {
                const auto child = input.getHandle();
                if (child.code != DRW::DwgSoftOwnership || child.ref != p.child) return false;
            }
            if (!input.isGood()) return false;
            DRW_ObjControl control;
            const auto parse = [&control](std::vector<std::uint8_t>& bytes) {
                dwgBuffer buffer(bytes.data(), bytes.size());
                return control.parseDwg(DRW::AC1021, &buffer, 0u) && buffer.isGood();
            };
            const std::vector<std::uint32_t> expected = p.child
                ? std::vector<std::uint32_t>{p.child} : std::vector<std::uint32_t>{};
            if (!parse(body) || control.orderedHandleSlots != expected) return false;
            // The previous local writer used the same inline handle bits but
            // patched RL to the padded frame end. Preserve that read profile.
            auto legacy = body;
            const std::uint32_t oldSize = static_cast<std::uint32_t>(legacy.size() * 8u);
            for (std::size_t i = 0; i < 32u; ++i) {
                const std::size_t pos = 10u + i;
                const auto mask = static_cast<std::uint8_t>(1u << (7u - pos % 8u));
                const unsigned source = static_cast<unsigned>((i / 8u) * 8u + 7u - i % 8u);
                if ((oldSize >> source) & 1u) legacy[pos / 8u] |= mask;
                else legacy[pos / 8u] &= static_cast<std::uint8_t>(~mask);
            }
            if (!parse(legacy) || control.orderedHandleSlots != expected) return false;
            auto truncated = body;
            truncated.pop_back();
            if (parse(truncated) || !control.orderedHandleSlots.empty()
                || !parse(body) || control.orderedHandleSlots != expected) return false;
            const auto next = std::find_if(writer.m_objectMap.cbegin(), writer.m_objectMap.cend(),
                [&](const auto& entry) { return entry.second == captured.endOffset; });
            CapturedObjectFrame following;
            if (next == writer.m_objectMap.cend() || !captureObjectFrame(writer, next->first, following)) return false;
        }
        // Match the producer's two-entry LAYER_CONTROL shape and verify that
        // the immutable write receipt locates the unaligned merged tokens.
        DRW_Header secondHeader;
        dwgWriter21 second(nullptr, &secondHeader);
        if (!second.emitControlObject(DRW::DwgLayerControlObjectType,
                DRW::DwgLayerControlHandle, 2u, {DRW::DwgLayer0Handle, 0x30u})) return false;
        DRW::DwgObjectFrameReceipt receipt;
        if (!second.getLastDwgObjectFrame(receipt) || !receipt.valid
            || receipt.objectHandle != DRW::DwgLayerControlHandle || receipt.handleBitSize != 0u)
            return false;
        std::vector<DRW::DwgHandleWriteOccurrence> tokens;
        for (const auto& occurrence : receipt.occurrences)
            if (occurrence.stream == DRW::DwgObjectHandleStream::Handles) {
                if (occurrence.serializedSegment != DRW::DwgObjectSerializedSegment::Data) return false;
                tokens.push_back(occurrence.token);
            }
        if (tokens.size() != 4u || tokens.front().startBit != 74u
            || tokens[0].code != DRW::DwgSoftPointer || tokens[0].reference != 0u
            || tokens[1].code != DRW::DwgHardOwnership || tokens[1].reference != 0u
            || tokens[2].code != DRW::DwgSoftOwnership || tokens[2].reference != DRW::DwgLayer0Handle
            || tokens[3].code != DRW::DwgSoftOwnership || tokens[3].reference != 0x30u)
            return false;
        for (std::size_t i = 1; i < tokens.size(); ++i)
            if (tokens[i - 1u].endBit != tokens[i].startBit) return false;
        CapturedObjectFrame secondFrame;
        if (!captureObjectFrame(second, DRW::DwgLayerControlHandle, secondFrame)) return false;
        dwgBuffer secondBuffer(secondFrame.bytes.data(), secondFrame.bytes.size());
        const auto secondLength = secondBuffer.getModularShort();
        const auto secondOffset = secondBuffer.getPosition();
        if (!secondBuffer.isGood() || secondLength <= 0) return false;
        dwgBuffer secondBody(secondFrame.bytes.data() + secondOffset, static_cast<std::size_t>(secondLength));
        DRW_ObjControl secondControl;
        if (!secondControl.parseDwg(DRW::AC1021, &secondBody, 0u)
            || secondControl.orderedHandleSlots != std::vector<std::uint32_t>{DRW::DwgLayer0Handle, 0x30u})
            return false;
        return true;
    }

bool DwgBlockRecordXrefWireTestAccess::checkBlockControlBoundary(dwgWriter15& writer, bool withUser) {
        const DRW::Version version = writer.m_version;
        if (withUser && version != DRW::AC1021) return false;
        if (!writer.prepareDwgClassManifest() || !writer.writeFileHeaderStub()
            || !writer.writeDwgHeader() || !writer.writeDwgClasses()
            || !writer.writeDwgObjects())
            return false;
        const std::uint32_t user = withUser
            ? writer.defineBlock("CONTROL_USER", DRW_Coord(0, 0, 0)) : 0u;
        if (withUser && user == 0u) return false;
        DRW_Line line;
        line.basePoint = DRW_Coord(1, 2, 3);
        line.secPoint = DRW_Coord(4, 5, 6);
        if (!writer.encodeEntity(&line) || !writer.emitDeferredBlockControl())
            return false;
        const auto before = writer.buffer();
        if (!writer.emitDeferredBlockControl() || writer.buffer() != before)
            return false;
        CapturedObjectFrame captured;
        if (!captureObjectFrame(writer, DRW::DwgBlockControlHandle, captured))
            return false;
        dwgBuffer frame(captured.bytes.data(), captured.bytes.size());
        const std::int32_t bodyLength = frame.getModularShort();
        const std::uint64_t handleBits = version >= DRW::AC1024
            ? frame.getUModularChar() : 0u;
        const std::size_t bodyOffset = frame.getPosition();
        if (!frame.isGood() || bodyLength <= 0
            || bodyOffset + static_cast<std::size_t>(bodyLength) + 2u != captured.bytes.size()
            || handleBits > static_cast<std::uint64_t>(bodyLength) * 8u)
            return false;
        dwgBuffer body(captured.bytes.data() + bodyOffset,
                       static_cast<std::size_t>(bodyLength));
        if (body.getObjType(version) != DRW::DwgBlockControlObjectType)
            return false;
        const std::uint64_t start = version < DRW::AC1024
            ? body.getRawLong32() : static_cast<std::uint64_t>(bodyLength) * 8u - handleBits;
        if (version == DRW::AC1027
            && (bodyLength != 11 || handleBits != 53u || start != 35u))
            return false;
        const dwgHandle own = body.getHandle();
        if (own.ref != DRW::DwgBlockControlHandle || body.getBitShort() != 0u
            || body.getBitLong() != 0)
            return false;
        if (version >= DRW::AC1018 && body.getBit() != 0u)
            return false;
        if (version > DRW::AC1024 && body.getBit() != 0u)
            return false;
        if (body.getBitLong() != (withUser ? 1 : 0))
            return false;
        if (version > DRW::AC1018 && body.getBit() != 0u)
            return false;
        const std::uint64_t afterBody = body.getPosition() * 8u + body.getBitPos();
        if (!body.isGood() || start > static_cast<std::uint64_t>(bodyLength) * 8u
            || (version < DRW::AC1021 && start != afterBody)
            || (version >= DRW::AC1021 && start < afterBody)
            || !body.setPosition(start / 8u))
            return false;
        body.setBitPos(start & 7u);
        const auto owner = body.getHandle();
        const auto xdict = body.getHandle();
        const auto userHandle = withUser ? body.getHandle() : dwgHandle{};
        const auto model = body.getHandle();
        const auto paper = body.getHandle();
        const bool handlesValid = body.isGood()
            && owner.code == DRW::DwgSoftPointer && owner.ref == 0u
            && xdict.code == DRW::DwgHardOwnership && xdict.ref == 0u
            && (!withUser || (userHandle.code == DRW::DwgSoftOwnership
                               && userHandle.ref == user))
            && model.code == DRW::DwgHardOwnership
            && model.ref == DRW::DwgModelSpaceBlockRecordHandle
            && paper.code == DRW::DwgHardOwnership
            && paper.ref == DRW::DwgPaperSpaceBlockRecordHandle;
        if (!handlesValid || version != DRW::AC1021)
            return handlesValid;

        // The typed reader must use RL, reject corrupt boundaries, and be
        // reusable after refusal. The generated frame excludes CRC here.
        std::vector<std::uint8_t> valid(
            captured.bytes.begin() + static_cast<std::ptrdiff_t>(bodyOffset),
            captured.bytes.begin() + static_cast<std::ptrdiff_t>(bodyOffset + bodyLength));
        DRW_ObjControl control;
        const auto parse = [&control](std::vector<std::uint8_t>& bytes) {
            dwgBuffer input(bytes.data(), bytes.size());
            return control.parseDwg(DRW::AC1021, &input, 0u) && input.isGood();
        };
        const auto expectedSlots = [withUser, user] (const DRW_ObjControl& value) {
            std::vector<std::uint32_t> expected;
            if (withUser) expected.push_back(user);
            expected.push_back(DRW::DwgModelSpaceBlockRecordHandle);
            expected.push_back(DRW::DwgPaperSpaceBlockRecordHandle);
            return value.orderedHandleSlots == expected;
        };
        if (!parse(valid) || !expectedSlots(control)) return false;
        const auto patchSize = [](std::vector<std::uint8_t>& bytes,
                                  std::uint32_t value) {
            constexpr std::size_t sizeBit = 10u; // BS type 48 uses 10 bits.
            for (std::size_t i = 0; i < 32u; ++i) {
                const std::size_t pos = sizeBit + i;
                const auto mask = static_cast<std::uint8_t>(1u << (7u - pos % 8u));
                const unsigned source = static_cast<unsigned>((i / 8u) * 8u
                                                               + 7u - i % 8u);
                if ((value >> source) & 1u) bytes[pos / 8u] |= mask;
                else bytes[pos / 8u] &= static_cast<std::uint8_t>(~mask);
            }
        };
        auto corrupt = valid;
        patchSize(corrupt, static_cast<std::uint32_t>(afterBody - 1u));
        if (parse(corrupt) || !control.orderedHandleSlots.empty()
            || !parse(valid) || !expectedSlots(control)) return false;
        corrupt = valid;
        patchSize(corrupt, static_cast<std::uint32_t>(valid.size() * 8u - 8u));
        if (parse(corrupt) || !control.orderedHandleSlots.empty()
            || !parse(valid) || !expectedSlots(control)) return false;
        corrupt = valid;
        patchSize(corrupt, static_cast<std::uint32_t>(valid.size() * 8u));
        if (parse(corrupt) || !control.orderedHandleSlots.empty()
            || !parse(valid) || !expectedSlots(control)) return false;
        corrupt = valid;
        corrupt[(start - 1u) / 8u] |=
            static_cast<std::uint8_t>(1u << (7u - (start - 1u) % 8u));
        if (parse(corrupt) || !control.orderedHandleSlots.empty()
            || !parse(valid) || !expectedSlots(control)) return false;

        if (withUser) return true;

        // Hand-encode the historical local writer's exact inline signature:
        // full-frame RL, null roles, fixed model/paper handles and zero padding.
        dwgBufferW legacy;
        legacy.putObjType(DRW::AC1021, DRW::DwgBlockControlObjectType);
        legacy.putRawLong32(0u);
        const auto put = [&legacy](std::uint8_t role, std::uint32_t reference) {
            dwgHandle token; token.code = role; token.ref = reference;
            legacy.putHandle(token);
        };
        put(0u, DRW::DwgBlockControlHandle);
        legacy.putBitShort(0); legacy.putBitLong(0); legacy.putBit(0);
        legacy.putBitLong(0); legacy.putBit(0);
        const std::uint64_t oldOwnerBit = legacy.bitCount();
        put(DRW::DwgSoftPointer, 0); put(DRW::DwgHardOwnership, 0);
        put(DRW::DwgHardOwnership, DRW::DwgModelSpaceBlockRecordHandle);
        put(DRW::DwgHardOwnership, DRW::DwgPaperSpaceBlockRecordHandle);
        legacy.alignToByte();
        legacy.patchRawLong32AtBit(10u, static_cast<std::uint32_t>(legacy.size() * 8u));
        std::vector<std::uint8_t> old = legacy.data();
        if (!parse(old) || !expectedSlots(control)) return false;
        // A truncated last handle and nonzero padding cannot masquerade as the
        // old profile, and a valid parse still works after each failed attempt.
        auto badOld = old;
        badOld.pop_back();
        patchSize(badOld, static_cast<std::uint32_t>(badOld.size() * 8u));
        if (parse(badOld) || !control.orderedHandleSlots.empty()
            || !parse(old) || !expectedSlots(control)) return false;
        badOld = old;
        badOld.back() |= 1u;
        if (parse(badOld) || !control.orderedHandleSlots.empty()
            || !parse(old) || !expectedSlots(control)) return false;
        badOld = old;
        badOld[oldOwnerBit / 8u] ^= static_cast<std::uint8_t>(
            1u << (7u - oldOwnerBit % 8u));
        if (parse(badOld) || !control.orderedHandleSlots.empty()
            || !parse(old) || !expectedSlots(control)) return false;
        return true;
    }

bool DwgBlockRecordXrefWireTestAccess::emitLayoutDictionaryFrameProbe(dwgWriter15& writer, const DRW_Dictionary& dictionary, LayoutDictionaryFrameProbe& probe) {
        const auto fail = [](const char* stage) {
            std::cerr << "PAR-144 layout dictionary-frame probe failed at "
                      << stage << '\n';
            return false;
        };
        probe = {};
        if (dictionary.handle == 0u
            || dictionary.handle == DRW::DwgNamedObjectsDictionaryHandle
            || dictionary.parentHandle
                   != DRW::DwgNamedObjectsDictionaryHandle
            || !writer.registerDwgNamedObjectDictionaryEntry(
                "ACAD_LAYOUT", dictionary.handle)
            || !writer.writeDictionary(dictionary)
            || !writer.getLastDwgObjectFrame(probe.receipt)
            || !probe.receipt.valid
            || probe.receipt.objectHandle != dictionary.handle
            || probe.receipt.version != writer.m_version
            || !captureObjectFrame(writer, dictionary.handle, probe.frame))
            return fail("emit/capture ACAD_LAYOUT dictionary");
        probe.followingEntityHandle = dictionary.handle + 1u;
        DRW_Line following;
        following.handle = probe.followingEntityHandle;
        following.basePoint = DRW_Coord(500.0, 600.0, 0.0);
        following.secPoint = DRW_Coord(501.0, 601.0, 0.0);
        if (!writer.encodeEntity(&following)
            || !writer.getLastDwgObjectFrame(
                probe.followingEntityReceipt)
            || !probe.followingEntityReceipt.valid
            || probe.followingEntityReceipt.objectHandle
                   != probe.followingEntityHandle
            || probe.followingEntityReceipt.version != writer.m_version
            || !captureObjectFrame(
                writer, probe.followingEntityHandle,
                probe.followingEntityFrame))
            return fail("emit/capture following sentinel");
        try {
            probe.dictionaryHandle = dictionary.handle;
            probe.entries.reserve(dictionary.m_entries.size());
            for (const DRW_Dictionary::Entry& entry : dictionary.m_entries)
                probe.entries.push_back({entry.m_name, entry.m_handle});
            probe.objectMap = writer.m_objectMap;
        } catch (...) {
            return fail("capture dictionary membership inputs");
        }
        return true;
    }

bool DwgBlockRecordXrefWireTestAccess::emitOwnedBlockFrameProbe(dwgWriter15& writer, OwnedBlockFrameProbe& probe) {
        const auto fail = [](const char* stage) {
            std::cerr << "PAR-144 owned-frame probe failed at " << stage
                      << '\n';
            return false;
        };
        probe = {};
        constexpr const char* blockName = "PAR144_OWNER_LIST";
        probe.entityHandles = {{0xA730u, 0xA731u}};
        probe.followingEntityHandle = 0xA732u;
        probe.blockRecordHandle = writer.defineBlock(
            blockName, DRW_Coord(), 0);
        if (probe.blockRecordHandle == 0u
            || !writer.beginBlockContent(probe.blockRecordHandle))
            return fail("begin block content");

        for (std::size_t index = 0; index < probe.entityHandles.size(); ++index) {
            DRW_Line line;
            line.handle = probe.entityHandles[index];
            const double ordinal = static_cast<double>(index);
            line.basePoint = DRW_Coord(10.0 + ordinal, 20.0, 0.0);
            line.secPoint = DRW_Coord(30.0 + ordinal, 40.0, 0.0);
            if (!writer.encodeEntity(&line)
                || !writer.getLastDwgObjectFrame(probe.entityReceipts[index])
                || !probe.entityReceipts[index].valid
                || probe.entityReceipts[index].objectHandle != line.handle
                || probe.entityReceipts[index].version != writer.m_version)
                return fail("encode member entity");
        }
        if (!writer.endBlockContent())
            return fail("end block content");

        dwgWriter15::PendingUserBlock* const block =
            writer.findUserBlock(probe.blockRecordHandle);
        if (block == nullptr || block->name != blockName
            || block->entityHandles.size() != probe.entityHandles.size()
            || !std::equal(block->entityHandles.cbegin(),
                           block->entityHandles.cend(),
                           probe.entityHandles.cbegin())
            || !writer.emitBlockRecord(
                block->blockRecordHandle, block->name, block->basePoint,
                block->blockHandle, block->endBlockHandle,
                block->entityHandles, block->insertHandles, block->insUnits,
                block->hasWriteMetadata ? &block->writeMetadata : nullptr,
                block->layoutHandle)
            || !writer.getLastDwgObjectFrame(probe.blockRecordReceipt)
            || !probe.blockRecordReceipt.valid
            || probe.blockRecordReceipt.objectHandle
                   != probe.blockRecordHandle
            || probe.blockRecordReceipt.version != writer.m_version)
            return fail("emit BLOCK_RECORD");

        DRW_Line following;
        following.handle = probe.followingEntityHandle;
        following.basePoint = DRW_Coord(50.0, 60.0, 0.0);
        following.secPoint = DRW_Coord(70.0, 80.0, 0.0);
        if (!writer.encodeEntity(&following)
            || !writer.getLastDwgObjectFrame(
                probe.followingEntityReceipt)
            || !probe.followingEntityReceipt.valid
            || probe.followingEntityReceipt.objectHandle
                   != probe.followingEntityHandle
            || probe.followingEntityReceipt.version != writer.m_version)
            return fail("emit following sentinel");

        probe.objectMap = writer.m_objectMap;
        for (std::size_t index = 0; index < probe.entityHandles.size(); ++index) {
            if (!captureObjectFrame(writer, probe.entityHandles[index],
                                    probe.entityFrames[index]))
                return fail("capture member frame");
        }
        if (!captureObjectFrame(writer, probe.blockRecordHandle,
                                probe.blockRecordFrame))
            return fail("capture BLOCK_RECORD frame");
        if (!captureObjectFrame(writer, probe.followingEntityHandle,
                                probe.followingEntityFrame))
            return fail("capture sentinel frame");
        return true;
    }

bool DwgBlockRecordXrefWireTestAccess::emitLayoutViewportFrameProbe(dwgWriter15& writer, DRW_Layout& layout, LayoutViewportFrameProbe& probe) {
        const auto fail = [](const char* stage) {
            std::cerr << "PAR-144 layout viewport-frame probe failed at "
                      << stage << '\n';
            return false;
        };
        probe = {};
        probe.viewportHandles = {{layout.handle + 8u, layout.handle + 9u}};
        probe.followingEntityHandle = layout.handle + 10u;

        DRW_Block_Record paperSpace;
        paperSpace.name = "*Paper_Space" + std::to_string(layout.handle);
        paperSpace.layoutHandle = layout.handle;
        probe.blockRecordHandle = writer.defineBlock(paperSpace);
        if (probe.blockRecordHandle == 0u
            || !writer.beginBlockContent(probe.blockRecordHandle))
            return fail("begin paper-space block");

        for (std::size_t index = 0; index < probe.viewportHandles.size();
             ++index) {
            DRW_Viewport viewport;
            viewport.handle = probe.viewportHandles[index];
            viewport.space = DRW::PaperSpace;
            viewport.basePoint = DRW_Coord(
                100.0 + static_cast<double>(index), 200.0, 0.0);
            if (!writer.encodeEntity(&viewport)
                || !writer.getLastDwgObjectFrame(
                    probe.viewportReceipts[index])
                || !probe.viewportReceipts[index].valid
                || probe.viewportReceipts[index].objectHandle
                       != viewport.handle
                || probe.viewportReceipts[index].version != writer.m_version)
                return fail("encode paper-space viewport");
        }
        if (!writer.endBlockContent())
            return fail("end paper-space block");

        dwgWriter15::PendingUserBlock* const block =
            writer.findUserBlock(probe.blockRecordHandle);
        if (block == nullptr || block->layoutHandle != layout.handle
            || block->entityHandles.size() != probe.viewportHandles.size()
            || !std::equal(block->entityHandles.cbegin(),
                           block->entityHandles.cend(),
                           probe.viewportHandles.cbegin())
            || !writer.emitBlockRecord(
                block->blockRecordHandle, block->name, block->basePoint,
                block->blockHandle, block->endBlockHandle,
                block->entityHandles, block->insertHandles, block->insUnits,
                block->hasWriteMetadata ? &block->writeMetadata : nullptr,
                block->layoutHandle)
            || !writer.getLastDwgObjectFrame(probe.blockRecordReceipt)
            || !probe.blockRecordReceipt.valid
            || probe.blockRecordReceipt.objectHandle
                   != probe.blockRecordHandle
            || probe.blockRecordReceipt.version != writer.m_version)
            return fail("emit paper-space BLOCK_RECORD");

        layout.paperSpaceBlockRecordHandle.ref = probe.blockRecordHandle;
        layout.lastActiveViewportHandle.ref = probe.viewportHandles.back();
        if (writer.m_version >= DRW::AC1018) {
            layout.viewportCount = static_cast<std::int32_t>(
                probe.viewportHandles.size());
            layout.viewportHandles.assign(probe.viewportHandles.cbegin(),
                                           probe.viewportHandles.cend());
        } else {
            layout.viewportCount = 0;
            layout.viewportHandles.clear();
        }
        if (!writer.writeLayout(layout)
            || !writer.getLastDwgObjectFrame(probe.layoutReceipt)
            || !probe.layoutReceipt.valid
            || probe.layoutReceipt.objectHandle != layout.handle
            || probe.layoutReceipt.version != writer.m_version
            || !captureObjectFrame(writer, layout.handle, probe.layoutFrame))
            return fail("emit/capture LAYOUT");

        DRW_Line following;
        following.handle = probe.followingEntityHandle;
        following.basePoint = DRW_Coord(300.0, 400.0, 0.0);
        following.secPoint = DRW_Coord(301.0, 401.0, 0.0);
        if (!writer.encodeEntity(&following)
            || !writer.getLastDwgObjectFrame(
                probe.followingEntityReceipt)
            || !probe.followingEntityReceipt.valid
            || probe.followingEntityReceipt.objectHandle
                   != probe.followingEntityHandle
            || probe.followingEntityReceipt.version != writer.m_version
            || !captureObjectFrame(
                writer, probe.followingEntityHandle,
                probe.followingEntityFrame))
            return fail("emit/capture following sentinel");

        probe.objectMap = writer.m_objectMap;
        for (std::size_t index = 0; index < probe.viewportHandles.size();
             ++index) {
            if (!captureObjectFrame(writer, probe.viewportHandles[index],
                                    probe.viewportFrames[index]))
                return fail("capture viewport frame");
        }
        if (!captureObjectFrame(writer, probe.blockRecordHandle,
                                probe.blockRecordFrame))
            return fail("capture paper-space BLOCK_RECORD frame");
        return true;
    }

bool DwgBlockRecordXrefWireTestAccess::entityFrameCheckpointIsCompact() {
        class CountingWriter final : public dwgWriter15 {
        public:
            using dwgWriter15::dwgWriter15;

            dwgWriter::CompoundWriteCheckpoint
            checkpointCompoundWrite() const override {
                ++fullCheckpointCalls;
                return dwgWriter15::checkpointCompoundWrite();
            }

            mutable std::size_t fullCheckpointCalls {0};
        };

        DRW_Header header;
        CountingWriter writer(nullptr, &header);
        DRW_Line line;
        line.basePoint = DRW_Coord(1.0, 2.0, 0.0);
        line.secPoint = DRW_Coord(3.0, 4.0, 0.0);
        if (!writer.encodeEntity(&line)) {
            std::cerr << "entity checkpoint test: line encode failed\n";
            return false;
        }
        if (writer.fullCheckpointCalls != 0
            || writer.m_objectMap.size() != 1u
            || !writer.hasEmittedDwgObjectHandle(line.handle)) {
            std::cerr << "entity checkpoint test: unexpected full checkpoint or map state\n";
            return false;
        }

        // Exercise bounded rollback after publication and both ownership
        // registrations, the only global membership state an entity appends.
        DRW_Insert insert;
        insert.handle = line.handle + 1u;
        insert.parentHandle = DRW::NoHandle;
        insert.blockRecH.ref = DRW::DwgModelSpaceBlockRecordHandle;
        dwgWriter15::EntityFrameCheckpoint checkpoint =
            writer.checkpointEntityFrame();
        writer.m_buf.putRawChar8(0x7F);
        if (!writer.publishDwgObjectMapEntry(
                insert.handle,
                static_cast<std::uint32_t>(checkpoint.bufferSize))
            || !writer.recordBlockOwnedEntity(
                insert, &checkpoint.blockOwnerHandle)
            || !writer.recordBlockInsertReference(insert))
            return false;
        checkpoint.entityHandle = insert.handle;
        checkpoint.blockOwnedEntityRecorded = true;
        checkpoint.insertOwnerHandle = insert.blockRecH.ref;
        checkpoint.blockInsertReferenceRecorded = true;
        writer.rollbackEntityFrame(checkpoint, true);
        return writer.m_objectMap.size() == 1u
            && writer.m_modelSpaceEntityHandles.size() == 1u
            && writer.m_modelSpaceInsertHandles.empty()
            && !writer.hasEmittedDwgObjectHandle(insert.handle)
            && writer.m_buf.size() == checkpoint.bufferSize;
    }

bool DwgBlockRecordXrefWireTestAccess::blockControlUsesEmittedHandleIndex() {
        DRW_Header header;
        dwgWriter15 writer(nullptr, &header);
        constexpr std::uint32_t laterHandle = 0x302u;
        constexpr std::uint32_t earlierHandle = 0x301u;
        if (!writer.publishDwgObjectMapEntry(laterHandle, 0u)
            || !writer.publishDwgObjectMapEntry(earlierHandle, 1u))
            return false;
        writer.m_modelSpaceEntityHandles = {laterHandle, earlierHandle};
        writer.m_blockOwnedEntityHandles.insert(
            {DRW::DwgModelSpaceBlockRecordHandle, laterHandle});
        writer.m_blockOwnedEntityHandles.insert(
            {DRW::DwgModelSpaceBlockRecordHandle, earlierHandle});

        // The legacy owner list is sorted for its contiguous-chain check,
        // while the object map must remain in append order until structural
        // frames are emitted and the HANDLES section performs its final sort.
        return writer.emitDeferredBlockControl()
            && writer.m_objectMap.size() > 2u
            && writer.m_objectMap[0].first == laterHandle
            && writer.m_objectMap[1].first == earlierHandle;
    }

bool DwgBlockRecordXrefWireTestAccess::blockDefinitionCheckpointIsCompact() {
        class CountingWriter final : public dwgWriter15 {
        public:
            using dwgWriter15::dwgWriter15;

            dwgWriter::CompoundWriteCheckpoint
            checkpointCompoundWrite() const override {
                ++fullCheckpointCalls;
                return dwgWriter15::checkpointCompoundWrite();
            }

            mutable std::size_t fullCheckpointCalls {0};
        };

        DRW_Header header;
        CountingWriter writer(nullptr, &header);
        const std::size_t initialBufferSize = writer.m_buf.size();
        writer.setWriteFailurePointForTest(
            dwgWriter15::kBeforeEndBlockFrame);
        if (writer.defineBlock("RETRY", DRW_Coord()) != 0
            || writer.fullCheckpointCalls != 0
            || writer.m_buf.size() != initialBufferSize
            || !writer.m_objectMap.empty()
            || !writer.m_userBlocks.empty()
            || !writer.m_userBlockHandles.empty())
            return false;

        if (writer.defineBlock("RETRY", DRW_Coord()) == 0)
            return false;
        for (unsigned index = 0; index < 32; ++index) {
            const std::string name = "BLOCK_" + std::to_string(index);
            if (writer.defineBlock(name, DRW_Coord()) == 0)
                return false;
        }
        return writer.fullCheckpointCalls == 0
            && writer.m_userBlocks.size() == 33u
            && writer.m_userBlockHandles.size() == 33u
            && writer.m_objectMap.size() == 66u;
    }

bool DwgBlockRecordXrefWireTestAccess::facadeEntityRollbackIsBounded() {
        class CountingWriter15 final : public dwgWriter15 {
        public:
            using dwgWriter15::dwgWriter15;

            dwgWriter::CompoundWriteCheckpoint
            checkpointCompoundWrite() const override {
                ++fullCheckpointCalls;
                return dwgWriter15::checkpointCompoundWrite();
            }

            mutable std::size_t fullCheckpointCalls {0};
        };
        class CountingWriter24 final : public dwgWriter24 {
        public:
            using dwgWriter24::dwgWriter24;

            dwgWriter::CompoundWriteCheckpoint
            checkpointCompoundWrite() const override {
                ++fullCheckpointCalls;
                return dwgWriter24::checkpointCompoundWrite();
            }

            mutable std::size_t fullCheckpointCalls {0};
        };

        const auto verifyFacadePath = [](dwgRW& facade, dwgWriter15& writer,
                                         std::size_t& fullCheckpointCalls) {
            DRW_Line line;
            line.basePoint = DRW_Coord(1.0, 2.0, 0.0);
            line.secPoint = DRW_Coord(3.0, 4.0, 0.0);
            facade.m_failAfterFirstBlockOwnedEntityForTest = true;
            if (facade.writeLine(&line)
                || fullCheckpointCalls != 0
                || !writer.m_objectMap.empty()
                || !writer.m_modelSpaceEntityHandles.empty()
                || writer.m_buf.size() != 0u)
                return false;

            if (!facade.writeLine(&line)
                || fullCheckpointCalls != 0
                || writer.m_objectMap.size() != 1u
                || writer.m_modelSpaceEntityHandles.size() != 1u
                || !facade.rollbackLastDwgObjectWrite()
                || fullCheckpointCalls != 0)
                return false;
            return writer.m_objectMap.empty()
                && writer.m_modelSpaceEntityHandles.empty()
                && writer.m_buf.size() == 0u;
        };

        DRW_Header header15;
        dwgRW facade15(nullptr);
        auto writer15 = std::make_unique<CountingWriter15>(nullptr, &header15);
        CountingWriter15* const observed15 = writer15.get();
        facade15.writer = std::move(writer15);
        facade15.version = DRW::AC1015;
        if (!verifyFacadePath(facade15, *observed15,
                              observed15->fullCheckpointCalls))
            return false;

        DRW_Header header24;
        dwgRW facade24(nullptr);
        auto writer24 = std::make_unique<CountingWriter24>(nullptr, &header24);
        CountingWriter24* const observed24 = writer24.get();
        facade24.writer = std::move(writer24);
        facade24.version = DRW::AC1024;
        return verifyFacadePath(facade24, *observed24,
                                observed24->fullCheckpointCalls);
    }

bool DwgBlockRecordXrefWireTestAccess::fixedObjectFrameAvoidsFullCheckpoint() {
        class CountingWriter final : public dwgWriter15 {
        public:
            using dwgWriter15::dwgWriter15;

            dwgWriter::CompoundWriteCheckpoint
            checkpointCompoundWrite() const override {
                ++fullCheckpointCalls;
                return dwgWriter15::checkpointCompoundWrite();
            }

            bool getLastDwgObjectFrame(
                DRW::DwgObjectFrameReceipt& frame) const override {
                const bool available = dwgWriter15::getLastDwgObjectFrame(frame);
                if (failNextFrameReceipt) {
                    failNextFrameReceipt = false;
                    return false;
                }
                return available;
            }

            mutable std::size_t fullCheckpointCalls {0};
            mutable bool failNextFrameReceipt {false};
        };
        class CountingWriter24 final : public dwgWriter24 {
        public:
            using dwgWriter24::dwgWriter24;

            dwgWriter::CompoundWriteCheckpoint
            checkpointCompoundWrite() const override {
                ++fullCheckpointCalls;
                return dwgWriter24::checkpointCompoundWrite();
            }

            bool getLastDwgObjectFrame(
                DRW::DwgObjectFrameReceipt& frame) const override {
                const bool available = dwgWriter24::getLastDwgObjectFrame(frame);
                if (failNextFrameReceipt) {
                    failNextFrameReceipt = false;
                    return false;
                }
                return available;
            }

            mutable std::size_t fullCheckpointCalls {0};
            mutable bool failNextFrameReceipt {false};
        };

        DRW_Header header;
        dwgRW facade(nullptr);
        auto writer = std::make_unique<CountingWriter>(nullptr, &header);
        CountingWriter* const observed = writer.get();
        facade.writer = std::move(writer);
        facade.version = DRW::AC1015;
        DRW_AcDbPlaceholder placeholder;
        if (!facade.writeAcDbPlaceholder(&placeholder)
            || observed->m_objectMap.size() != 1u
            || !observed->hasEmittedDwgObjectHandle(
                observed->m_objectMap.back().first)) {
            std::cerr << "fixed-object frame: PLACEHOLDER write failed\n";
            return false;
        }

        DRW_VbaProject vbaProject;
        vbaProject.m_data = {0x11u, 0x22u, 0x33u};
        vbaProject.m_dataSize = static_cast<std::uint32_t>(vbaProject.m_data.size());
        if (!facade.writeVbaProject(&vbaProject)
            || observed->m_objectMap.size() != 2u
            || !observed->hasEmittedDwgObjectHandle(
                observed->m_objectMap.back().first)) {
            std::cerr << "fixed-object frame: VBAPROJECT write failed\n";
            return false;
        }

        DRW_ImageDef imageDef;
        imageDef.name = "LOCAL_IMAGE_FRAME";
        if (!facade.writeImageDef(&imageDef)
            || imageDef.handle == 0
            || observed->m_objectMap.size() != 3u
            || !observed->hasEmittedDwgObjectHandle(imageDef.handle)) {
            std::cerr << "fixed-object frame: IMAGEDEF write failed\n";
            return false;
        }

        DRW_Layout layout;
        layout.name = "LOCAL_LAYOUT_FRAME";
        layout.paperSpaceBlockRecordHandle.ref = DRW::DwgPaperSpaceBlockRecordHandle;
        if (!facade.writeLayout(&layout)
            || observed->m_objectMap.size() != 4u
            || !observed->hasEmittedDwgObjectHandle(
                observed->m_objectMap.back().first)) {
            std::cerr << "fixed-object frame: LAYOUT write failed\n";
            return false;
        }

        DRW_Dictionary dictionary;
        dictionary.name = "LOCAL_FIXED_DICTIONARY_FRAME";
        dictionary.m_entries.push_back(
            DRW_Dictionary::Entry{"LOCAL_NULL_ENTRY", 0u});
        if (!facade.writeDictionary(&dictionary)
            || observed->m_objectMap.size() != 5u
            || !observed->hasEmittedDwgObjectHandle(
                observed->m_objectMap.back().first)) {
            std::cerr << "fixed-object frame: DICTIONARY write failed\n";
            return false;
        }

        DRW_XRecord xrecord;
        xrecord.m_values.emplace_back(1, UTF8STRING("LOCAL_FIXED_XRECORD"));
        if (!facade.writeXRecord(&xrecord)
            || observed->m_objectMap.size() != 6u
            || !observed->hasEmittedDwgObjectHandle(
                observed->m_objectMap.back().first)) {
            std::cerr << "fixed-object frame: XRECORD write failed\n";
            return false;
        }

        DRW_BlockRepresentationData blockRepresentation;
        blockRepresentation.m_flag = 1u;
        blockRepresentation.m_blockHandle = 0xA200u;
        if (!facade.writeBlockRepresentationData(&blockRepresentation)
            || observed->m_objectMap.size() != 7u
            || !observed->hasEmittedDwgObjectHandle(
                observed->m_objectMap.back().first)) {
            std::cerr << "fixed-object frame: BLOCKREPRESENTATIONDATA write failed\n";
            return false;
        }

        // Registered custom-class instances use the compact frame checkpoint
        // plus one-handle ledger snapshot. The injected missing receipt occurs
        // after finishObject() has consumed the pending registration.
        DRW_Header colorHeader;
        dwgRW colorFacade(nullptr);
        auto colorWriter =
            std::make_unique<CountingWriter24>(nullptr, &colorHeader);
        CountingWriter24* const observedColor = colorWriter.get();
        colorFacade.writer = std::move(colorWriter);
        colorFacade.version = DRW::AC1024;
        DRW_DbColor dbColor;
        dbColor.handle = 0xFA60u;
        dbColor.rgb = 0x123456;
        dbColor.colorMethod = dwgColor::RGB;
        dbColor.name = "LOCAL_COLOR_FRAME";
        if (!colorFacade.registerDbColorObjectClass(&dbColor))
            return false;
        const auto colorOwnersBefore =
            observedColor->m_dwgClassInstanceHandleOwners;
        const auto colorPendingBefore = observedColor->m_rawClassInstanceHandles;
        const auto colorEmittedBefore =
            observedColor->m_dwgClassInstanceEmittedHandles;
        const auto colorCountsBefore =
            observedColor->m_dwgClassInstanceEmissionCounts;
        const auto colorCountBefore = colorCountsBefore.find(
            DRW_DbColor::kDwgClassNum);
        const std::uint32_t colorEmittedCountBefore =
            colorCountBefore == colorCountsBefore.end()
                ? 0u : colorCountBefore->second;
        const std::size_t colorBufferBefore = observedColor->m_buf.size();
        observedColor->failNextFrameReceipt = true;
        if (colorFacade.writeDbColor(&dbColor)
            || observedColor->fullCheckpointCalls != 0u
            || observedColor->m_buf.size() != colorBufferBefore
            || !observedColor->m_objectMap.empty()
            || !observedColor->m_emittedDwgObjectHandles.empty()
            || observedColor->m_dwgClassInstanceHandleOwners != colorOwnersBefore
            || observedColor->m_rawClassInstanceHandles != colorPendingBefore
            || observedColor->m_dwgClassInstanceEmittedHandles != colorEmittedBefore
            || observedColor->m_dwgClassInstanceEmissionCounts != colorCountsBefore
            || dbColor.handle != 0xFA60u) {
            std::cerr << "fixed-object frame: DBCOLOR class-ledger rollback failed; checkpoints="
                      << observedColor->fullCheckpointCalls
                      << " buffer=" << observedColor->m_buf.size()
                      << "/" << colorBufferBefore
                      << " map=" << observedColor->m_objectMap.size()
                      << " emitted-objects="
                      << observedColor->m_emittedDwgObjectHandles.size()
                      << " owners="
                      << (observedColor->m_dwgClassInstanceHandleOwners
                          == colorOwnersBefore)
                      << " pending="
                      << (observedColor->m_rawClassInstanceHandles
                          == colorPendingBefore)
                      << " emitted-classes="
                      << (observedColor->m_dwgClassInstanceEmittedHandles
                          == colorEmittedBefore)
                      << " counts="
                      << (observedColor->m_dwgClassInstanceEmissionCounts
                          == colorCountsBefore)
                      << " handle=" << dbColor.handle << '\n';
            return false;
        }
        const bool colorRetrySucceeded = colorFacade.writeDbColor(&dbColor);
        const auto colorCountAfter =
            observedColor->m_dwgClassInstanceEmissionCounts.find(
                DRW_DbColor::kDwgClassNum);
        if (!colorRetrySucceeded
            || observedColor->fullCheckpointCalls != 0u
            || observedColor->m_objectMap.size() != 1u
            || observedColor->m_rawClassInstanceHandles.count(
                   {DRW_DbColor::kDwgClassNum, dbColor.handle}) != 0u
            || observedColor->m_dwgClassInstanceEmittedHandles.count(
                   dbColor.handle) != 1u
            || colorCountAfter
                   == observedColor->m_dwgClassInstanceEmissionCounts.end()
            || colorCountAfter->second
                   != colorEmittedCountBefore + 1u) {
            const auto colorOwnerAfter =
                observedColor->m_dwgClassInstanceHandleOwners.find(
                    dbColor.handle);
            std::cerr << "fixed-object frame: DBCOLOR class-ledger retry failed; wrote="
                      << colorRetrySucceeded
                      << " checkpoints=" << observedColor->fullCheckpointCalls
                      << " objects=" << observedColor->m_objectMap.size()
                      << " pending=" << observedColor->m_rawClassInstanceHandles.size()
                      << " emitted="
                      << observedColor->m_dwgClassInstanceEmittedHandles.count(
                             dbColor.handle)
                      << " owner-class="
                      << (colorOwnerAfter
                          == observedColor->m_dwgClassInstanceHandleOwners.end()
                              ? 0u : colorOwnerAfter->second)
                      << " expected-class=" << DRW_DbColor::kDwgClassNum
                      << " count-present="
                      << (colorCountAfter
                          != observedColor->m_dwgClassInstanceEmissionCounts.end())
                      << " expected-count=" << colorEmittedCountBefore + 1u
                      << " actual-count="
                      << (colorCountAfter
                          == observedColor->m_dwgClassInstanceEmissionCounts.end()
                              ? 0u : colorCountAfter->second)
                      << '\n';
            return false;
        }

        DRW_PlotSettings plotSettings;
        plotSettings.handle = 0xFA70u;
        plotSettings.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        plotSettings.pageSetupName = "LOCAL_PLOT_SETTINGS_FRAME";
        if (!colorFacade.registerPlotSettingsObjectClass(plotSettings.handle))
            return false;
        const auto plotOwnerRegistered =
            observedColor->m_dwgClassInstanceHandleOwners.find(
                plotSettings.handle);
        if (plotOwnerRegistered
            == observedColor->m_dwgClassInstanceHandleOwners.end())
            return false;
        const std::uint16_t plotSettingsClass = plotOwnerRegistered->second;
        const auto plotOwnersBefore =
            observedColor->m_dwgClassInstanceHandleOwners;
        const auto plotPendingBefore =
            observedColor->m_rawClassInstanceHandles;
        const auto plotEmittedBefore =
            observedColor->m_dwgClassInstanceEmittedHandles;
        const auto plotCountsBefore =
            observedColor->m_dwgClassInstanceEmissionCounts;
        const std::size_t plotCheckpointsBefore =
            observedColor->fullCheckpointCalls;
        const std::size_t plotDictionaryEntriesBefore =
            observedColor->m_deferredPlotSettingsEntries.size();
        const std::size_t plotBufferBefore = observedColor->m_buf.size();
        const std::size_t plotObjectMapBefore = observedColor->m_objectMap.size();
        observedColor->failNextFrameReceipt = true;
        if (colorFacade.writePlotSettings(&plotSettings)
            || observedColor->fullCheckpointCalls != plotCheckpointsBefore
            || observedColor->m_buf.size() != plotBufferBefore
            || observedColor->m_objectMap.size() != plotObjectMapBefore
            || observedColor->m_deferredPlotSettingsEntries.size()
                != plotDictionaryEntriesBefore
            || observedColor->m_dwgClassInstanceHandleOwners != plotOwnersBefore
            || observedColor->m_rawClassInstanceHandles != plotPendingBefore
            || observedColor->m_dwgClassInstanceEmittedHandles != plotEmittedBefore
            || observedColor->m_dwgClassInstanceEmissionCounts != plotCountsBefore) {
            std::cerr << "fixed-object frame: PLOTSETTINGS class-ledger rollback failed\n";
            return false;
        }
        const bool plotRetrySucceeded =
            colorFacade.writePlotSettings(&plotSettings);
        const auto plotCountAfter =
            observedColor->m_dwgClassInstanceEmissionCounts.find(
                plotSettingsClass);
        const auto plotOwnerAfter =
            observedColor->m_dwgClassInstanceHandleOwners.find(
                plotSettings.handle);
        const auto plotCountBeforeIt = plotCountsBefore.find(plotSettingsClass);
        const std::uint32_t plotCountBefore =
            plotCountBeforeIt == plotCountsBefore.end()
                ? 0u : plotCountBeforeIt->second;
        if (!plotRetrySucceeded
            || observedColor->fullCheckpointCalls != plotCheckpointsBefore
            || observedColor->m_objectMap.size() != plotObjectMapBefore + 1u
            || observedColor->m_deferredPlotSettingsEntries.size()
                != plotDictionaryEntriesBefore + 1u
            || observedColor->m_deferredPlotSettingsEntries.back().m_name
                != "LOCAL_PLOT_SETTINGS_FRAME"
            || observedColor->m_deferredPlotSettingsEntries.back().m_handle
                != plotSettings.handle
            || observedColor->m_rawClassInstanceHandles.count(
                   {plotSettingsClass, plotSettings.handle}) != 0u
            || observedColor->m_dwgClassInstanceEmittedHandles.count(
                   plotSettings.handle) != 1u
            || plotOwnerAfter
                   == observedColor->m_dwgClassInstanceHandleOwners.end()
            || plotOwnerAfter->second != plotSettingsClass
            || plotCountAfter
                   == observedColor->m_dwgClassInstanceEmissionCounts.end()
            || plotCountAfter->second != plotCountBefore + 1u) {
            std::cerr << "fixed-object frame: PLOTSETTINGS class-ledger retry failed\n";
            return false;
        }

        // Handle-less PlotSettings registration updates a class-wide count
        // after the frame, so the facade deliberately retains the full
        // transaction for this route.
        if (!colorFacade.registerPlotSettingsObjectClass(0u))
            return false;
        DRW_PlotSettings handlelessPlotSettings;
        handlelessPlotSettings.pageSetupName = "LOCAL_HANDLELESS_PLOT";
        const auto handlelessClassDefinition = std::find_if(
            observedColor->m_dwgClassDefinitions.begin(),
            observedColor->m_dwgClassDefinitions.end(),
            [plotSettingsClass](const DwgClassDefinition& definition) {
                return definition.m_classNum == plotSettingsClass;
            });
        if (handlelessClassDefinition
            == observedColor->m_dwgClassDefinitions.end())
            return false;
        const std::int32_t handlelessDeclaredCountBefore =
            handlelessClassDefinition->m_instanceCount;
        const auto handlelessClassCounts =
            observedColor->m_dwgClassInstanceEmissionCounts;
        const std::size_t handlelessBufferBefore = observedColor->m_buf.size();
        const std::size_t handlelessObjectMapBefore =
            observedColor->m_objectMap.size();
        const std::size_t handlelessDictionaryEntriesBefore =
            observedColor->m_deferredPlotSettingsEntries.size();
        const std::size_t handlelessCheckpointsBefore =
            observedColor->fullCheckpointCalls;
        observedColor->failNextFrameReceipt = true;
        const bool handlelessReceiptFailureRejected =
            !colorFacade.writePlotSettings(&handlelessPlotSettings);
        const auto handlelessClassDefinitionAfterFailure = std::find_if(
            observedColor->m_dwgClassDefinitions.begin(),
            observedColor->m_dwgClassDefinitions.end(),
            [plotSettingsClass](const DwgClassDefinition& definition) {
                return definition.m_classNum == plotSettingsClass;
            });
        if (!handlelessReceiptFailureRejected
            || observedColor->fullCheckpointCalls
                   != handlelessCheckpointsBefore + 1u
            || observedColor->m_buf.size() != handlelessBufferBefore
            || observedColor->m_objectMap.size() != handlelessObjectMapBefore
            || observedColor->m_deferredPlotSettingsEntries.size()
                   != handlelessDictionaryEntriesBefore
            || handlelessClassDefinitionAfterFailure
                   == observedColor->m_dwgClassDefinitions.end()
            || handlelessClassDefinitionAfterFailure->m_instanceCount
                   != handlelessDeclaredCountBefore
            || observedColor->m_dwgClassInstanceEmissionCounts
                   != handlelessClassCounts
            || handlelessPlotSettings.handle != 0u) {
            std::cerr << "fixed-object frame: handleless PLOTSETTINGS fallback rollback failed\n";
            return false;
        }
        if (!colorFacade.writePlotSettings(&handlelessPlotSettings)
            || observedColor->fullCheckpointCalls
                   != handlelessCheckpointsBefore + 2u
            || observedColor->m_objectMap.size()
                   != handlelessObjectMapBefore + 1u
            || observedColor->m_deferredPlotSettingsEntries.size()
                   != handlelessDictionaryEntriesBefore + 1u
            || observedColor->m_deferredPlotSettingsEntries.back().m_name
                   != "LOCAL_HANDLELESS_PLOT"
            || observedColor->m_deferredPlotSettingsEntries.back().m_handle
                   != observedColor->m_objectMap.back().first
            || handlelessPlotSettings.handle != 0u) {
            std::cerr << "fixed-object frame: handleless PLOTSETTINGS retry failed\n";
            return false;
        }

        DRW_Header insertHeader;
        dwgRW insertFacade(nullptr);
        auto insertWriter = std::make_unique<CountingWriter>(nullptr, &insertHeader);
        CountingWriter* const observedInsert = insertWriter.get();
        insertFacade.writer = std::move(insertWriter);
        insertFacade.version = DRW::AC1015;
        DRW_Insert insert;
        insert.handle = 0xFA50u;
        insert.name = "LOCAL_SINGLE_FRAME_INSERT";
        insert.parentHandle = DRW::NoHandle;
        insert.blockRecH.ref = DRW::DwgModelSpaceBlockRecordHandle;
        insert.seqendH.code = 1u;
        insert.seqendH.size = 1u;
        insert.seqendH.ref = DRW::NoHandle;
        const bool wroteSingleFrameInsert = insertFacade.writeInsert(&insert);
        if (!wroteSingleFrameInsert) {
            std::cerr << "fixed-object frame: INSERT facade write rejected; error="
                      << insertFacade.getError() << " object-map="
                      << observedInsert->m_objectMap.size() << " entity-owners="
                      << observedInsert->m_modelSpaceEntityHandles.size()
                      << " insert-refs="
                      << observedInsert->m_modelSpaceInsertHandles.size() << '\n';
            return false;
        }
        if (insert.handle == 0
            || insert.seqendH.size != 0u
            || observedInsert->m_objectMap.size() != 1u
            || observedInsert->m_modelSpaceEntityHandles.size() != 1u
            || observedInsert->m_modelSpaceInsertHandles.size() != 1u
            || observedInsert->fullCheckpointCalls != 0
            || !observedInsert->hasEmittedDwgObjectHandle(insert.handle)) {
            std::cerr << "fixed-object frame: single-frame INSERT postconditions failed; handle="
                      << insert.handle << " seqend-size="
                      << static_cast<unsigned>(insert.seqendH.size)
                      << " map=" << observedInsert->m_objectMap.size()
                      << " owner=" << observedInsert->m_modelSpaceEntityHandles.size()
                      << " insert-ref=" << observedInsert->m_modelSpaceInsertHandles.size()
                      << " full-checkpoints=" << observedInsert->fullCheckpointCalls
                      << '\n';
            return false;
        }

        DRW_Insert outerInsert;
        outerInsert.name = "LOCAL_OUTER_TRANSACTION_INSERT";
        outerInsert.parentHandle = DRW::NoHandle;
        outerInsert.blockRecH.ref = DRW::DwgModelSpaceBlockRecordHandle;
        outerInsert.seqendH.code = 2u;
        outerInsert.seqendH.size = 2u;
        outerInsert.seqendH.ref = DRW::NoHandle;
        const std::size_t outerMapBefore = observedInsert->m_objectMap.size();
        const std::size_t outerOwnersBefore =
            observedInsert->m_modelSpaceEntityHandles.size();
        const std::size_t outerInsertRefsBefore =
            observedInsert->m_modelSpaceInsertHandles.size();
        const std::size_t outerBufferBefore = observedInsert->m_buf.size();
        const std::size_t outerCheckpointsBefore =
            observedInsert->fullCheckpointCalls;
        const std::uint64_t outerToken =
            insertFacade.beginDwgWriteTransaction(false, true, false);
        const std::size_t outerCheckpointsAfterBegin =
            observedInsert->fullCheckpointCalls;
        const bool outerWriteSucceeded = outerToken != 0
            && insertFacade.writeInsert(&outerInsert);
        const bool outerHandleAssigned = outerInsert.handle != 0u;
        const std::size_t outerCheckpointsAfterWrite =
            observedInsert->fullCheckpointCalls;
        const auto outerInsertClassOwner =
            observedInsert->m_dwgClassInstanceHandleOwners.find(
                outerInsert.handle);
        const bool outerInsertClassAssociated = outerInsert.handle != 0
            && outerInsertClassOwner
                   != observedInsert->m_dwgClassInstanceHandleOwners.end();
        const std::uint16_t outerInsertClass = outerInsertClassAssociated
            ? outerInsertClassOwner->second : 0u;
        const bool outerRollbackSucceeded = outerToken != 0
            && insertFacade.rollbackDwgWriteTransaction(outerToken);
        const std::size_t expectedOuterCheckpoints = outerCheckpointsBefore
            + 1u + (outerInsertClassAssociated ? 1u : 0u);
        if (!outerWriteSucceeded || !outerHandleAssigned
            || observedInsert->fullCheckpointCalls != expectedOuterCheckpoints
            || !outerRollbackSucceeded || outerInsert.handle != 0u
            || outerInsert.seqendH.code != 2u
            || outerInsert.seqendH.size != 2u
            || observedInsert->m_objectMap.size() != outerMapBefore
            || observedInsert->m_buf.size() != outerBufferBefore
            || observedInsert->m_emittedDwgObjectHandles.size() != outerMapBefore
            || observedInsert->m_modelSpaceEntityHandles.size()
                   != outerOwnersBefore
            || observedInsert->m_modelSpaceInsertHandles.size()
                   != outerInsertRefsBefore) {
            std::cerr << "fixed-object frame: outer INSERT transaction rollback failed; token="
                      << outerToken << " wrote=" << outerWriteSucceeded
                      << " rolled-back=" << outerRollbackSucceeded
                      << " handle=" << outerInsert.handle
                      << " seqend-code="
                      << static_cast<unsigned>(outerInsert.seqendH.code)
                      << " seqend-size="
                      << static_cast<unsigned>(outerInsert.seqendH.size)
                      << " checkpoints=" << observedInsert->fullCheckpointCalls
                      << " before=" << outerCheckpointsBefore
                      << " after-begin=" << outerCheckpointsAfterBegin
                      << " after-write=" << outerCheckpointsAfterWrite
                      << " expected-checkpoints=" << expectedOuterCheckpoints
                      << " class-associated=" << outerInsertClassAssociated
                      << " class=" << outerInsertClass
                      << " map=" << observedInsert->m_objectMap.size()
                      << " bytes=" << observedInsert->m_buf.size()
                      << " owners=" << observedInsert->m_modelSpaceEntityHandles.size()
                      << " insert-refs=" << observedInsert->m_modelSpaceInsertHandles.size()
                      << '\n';
            return false;
        }

        DRW_ImageDef rejectedImageDef;
        rejectedImageDef.handle = 0xFA10u;
        rejectedImageDef.parentHandle = 0xA100u;
        const std::size_t bufferBeforeFailure = observed->m_buf.size();
        const std::size_t mapBeforeFailure = observed->m_objectMap.size();
        observed->failNextFrameReceipt = true;
        if (facade.writeImageDef(&rejectedImageDef)
            || rejectedImageDef.handle != 0xFA10u
            || rejectedImageDef.parentHandle != 0xA100u
            || observed->m_buf.size() != bufferBeforeFailure
            || observed->m_objectMap.size() != mapBeforeFailure
            || observed->m_emittedDwgObjectHandles.size() != mapBeforeFailure
            || observed->hasEmittedDwgObjectHandle(0xFA10u))
            return false;

        DRW_Dictionary rejectedDictionary;
        rejectedDictionary.handle = 0xFA20u;
        rejectedDictionary.name = "LOCAL_REJECTED_DICTIONARY_FRAME";
        const std::size_t dictionaryBufferBeforeFailure = observed->m_buf.size();
        const std::size_t dictionaryMapBeforeFailure = observed->m_objectMap.size();
        observed->failNextFrameReceipt = true;
        if (facade.writeDictionary(&rejectedDictionary)
            || observed->m_buf.size() != dictionaryBufferBeforeFailure
            || observed->m_objectMap.size() != dictionaryMapBeforeFailure
            || observed->m_emittedDwgObjectHandles.size()
                   != dictionaryMapBeforeFailure
            || observed->hasEmittedDwgObjectHandle(0xFA20u)) {
            std::cerr << "fixed-object frame: DICTIONARY rollback failed\n";
            return false;
        }

        DRW_BlockRepresentationData rejectedBlockRepresentation;
        rejectedBlockRepresentation.handle = 0xFA30u;
        rejectedBlockRepresentation.m_blockHandle = 0xA200u;
        const std::size_t blockDataBufferBeforeFailure = observed->m_buf.size();
        const std::size_t blockDataMapBeforeFailure = observed->m_objectMap.size();
        observed->failNextFrameReceipt = true;
        if (facade.writeBlockRepresentationData(&rejectedBlockRepresentation)
            || observed->m_buf.size() != blockDataBufferBeforeFailure
            || observed->m_objectMap.size() != blockDataMapBeforeFailure
            || observed->m_emittedDwgObjectHandles.size()
                   != blockDataMapBeforeFailure
            || observed->hasEmittedDwgObjectHandle(0xFA30u)) {
            std::cerr << "fixed-object frame: BLOCKREPRESENTATIONDATA rollback failed\n";
            return false;
        }

        DRW_Insert rejectedInsert;
        rejectedInsert.handle = 0xFA40u;
        rejectedInsert.name = "LOCAL_REJECTED_SINGLE_FRAME_INSERT";
        rejectedInsert.parentHandle = DRW::NoHandle;
        rejectedInsert.blockRecH.ref = DRW::DwgModelSpaceBlockRecordHandle;
        rejectedInsert.seqendH.code = 1u;
        rejectedInsert.seqendH.size = 1u;
        rejectedInsert.seqendH.ref = DRW::NoHandle;
        const std::size_t insertBufferBeforeFailure = observedInsert->m_buf.size();
        const std::size_t insertMapBeforeFailure = observedInsert->m_objectMap.size();
        const std::size_t ownedEntityCountBeforeFailure =
            observedInsert->m_modelSpaceEntityHandles.size();
        const std::size_t insertReferenceCountBeforeFailure =
            observedInsert->m_modelSpaceInsertHandles.size();
        const std::size_t ownerIndexCountBeforeFailure =
            observedInsert->m_blockOwnedEntityHandles.size();
        const std::size_t insertIndexCountBeforeFailure =
            observedInsert->m_blockInsertReferenceHandles.size();
        const std::size_t fullCheckpointsBeforeInsertFailure =
            observedInsert->fullCheckpointCalls;
        observedInsert->failNextFrameReceipt = true;
        if (insertFacade.writeInsert(&rejectedInsert)
            || rejectedInsert.handle != 0xFA40u
            || rejectedInsert.seqendH.code != 1u
            || rejectedInsert.seqendH.size != 1u
            || observedInsert->m_buf.size() != insertBufferBeforeFailure
            || observedInsert->m_objectMap.size() != insertMapBeforeFailure
            || observedInsert->m_emittedDwgObjectHandles.size()
                   != insertMapBeforeFailure
            || observedInsert->m_modelSpaceEntityHandles.size()
                   != ownedEntityCountBeforeFailure
            || observedInsert->m_modelSpaceInsertHandles.size()
                   != insertReferenceCountBeforeFailure
            || observedInsert->m_blockOwnedEntityHandles.size()
                   != ownerIndexCountBeforeFailure
            || observedInsert->m_blockInsertReferenceHandles.size()
                   != insertIndexCountBeforeFailure
            || observedInsert->fullCheckpointCalls
                   != fullCheckpointsBeforeInsertFailure) {
            std::cerr << "fixed-object frame: single-frame INSERT rollback failed\n";
            return false;
        }

        const std::size_t xrecordBufferBeforeFailure = observed->m_buf.size();
        const std::size_t xrecordMapBeforeFailure = observed->m_objectMap.size();
        observed->failNextFrameReceipt = true;
        if (facade.writeXRecord(&xrecord)
            || observed->m_buf.size() != xrecordBufferBeforeFailure
            || observed->m_objectMap.size() != xrecordMapBeforeFailure
            || observed->m_emittedDwgObjectHandles.size()
                   != xrecordMapBeforeFailure
            || observed->fullCheckpointCalls != 0) {
            std::cerr << "fixed-object frame: XRECORD rollback failed\n";
            return false;
        }

        // A reused explicit handle associated with a custom class still
        // rejects reserved dictionary handles, without a document-wide
        // checkpoint or disturbing the pre-existing class association.
        const std::uint32_t associatedHandle =
            DRW::DwgNamedObjectsDictionaryHandle;
        observed->m_dwgClassInstanceHandleOwners.emplace(associatedHandle, 500u);
        DRW_Dictionary associatedDictionary;
        associatedDictionary.handle = associatedHandle;
        const std::size_t fallbackBufferSize = observed->m_buf.size();
        const std::size_t fallbackObjectMapSize = observed->m_objectMap.size();
        if (facade.writeDictionary(&associatedDictionary)
            || observed->fullCheckpointCalls != 0u
            || observed->m_buf.size() != fallbackBufferSize
            || observed->m_objectMap.size() != fallbackObjectMapSize
            || observed->m_emittedDwgObjectHandles.size()
                   != fallbackObjectMapSize
            || observed->m_dwgClassInstanceHandleOwners.at(associatedHandle)
                   != 500u) {
            std::cerr << "fixed-object frame: compact custom-class rejection failed\n";
            return false;
        }
        observed->m_dwgClassInstanceHandleOwners.erase(associatedHandle);
        return true;
    }

bool DwgBlockRecordXrefWireTestAccess::objectTransactionRejectsStaleFrameReceipt() {
        class ReceiptWriter final : public dwgWriter15 {
        public:
            using dwgWriter15::dwgWriter15;

            void appendNonFrameByteForTest() {
                m_buf.putRawChar8(0xA5u);
            }
        };

        DRW_Header header;
        dwgRW facade(nullptr);
        auto writer = std::make_unique<ReceiptWriter>(nullptr, &header);
        ReceiptWriter* const observed = writer.get();
        facade.writer = std::move(writer);
        facade.version = DRW::AC1015;

        DRW_MLineStyle style;
        style.handle = 0xA810u;
        style.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        style.name = "LOCAL_IDEMPOTENT_MLINESTYLE";
        DRW_MLineElement element;
        element.offset = 0.5;
        element.color = 256;
        style.elements.push_back(element);
        if (!facade.writeMLineStyle(&style)) {
            std::cerr << "object transaction receipt: initial MLINESTYLE write failed\n";
            return false;
        }

        DRW::DwgObjectFrameReceipt firstFrame;
        if (!observed->getLastDwgObjectFrame(firstFrame) || !firstFrame.valid)
            return false;
        const std::size_t bytesAfterFirstWrite = observed->buffer().size();
        const std::size_t objectsAfterFirstWrite = observed->m_objectMap.size();
        if (!facade.writeMLineStyle(&style)
            || observed->buffer().size() != bytesAfterFirstWrite
            || observed->m_objectMap.size() != objectsAfterFirstWrite) {
            std::cerr << "object transaction receipt: idempotent MLINESTYLE no-op failed\n";
            return false;
        }

        DRW::DwgObjectFrameReceipt duplicateFrame;
        if (!observed->getLastDwgObjectFrame(duplicateFrame)
            || duplicateFrame.generation != firstFrame.generation) {
            std::cerr << "object transaction receipt: no-op replaced the last frame receipt\n";
            return false;
        }

        const bool acceptedStaleReceipt = facade.writeObjectTransaction(
            dwgRW::WriteSkipKind::Object, [observed] {
                observed->appendNonFrameByteForTest();
                return true;
            });
        DRW::DwgObjectFrameReceipt afterRejectedNoFrame;
        if (acceptedStaleReceipt
            || observed->buffer().size() != bytesAfterFirstWrite
            || observed->m_objectMap.size() != objectsAfterFirstWrite
            || observed->getLastDwgObjectFrame(afterRejectedNoFrame)) {
            std::cerr << "object transaction receipt: stale frame certified new non-frame bytes\n";
            return false;
        }

        DRW_AcDbPlaceholder placeholder;
        if (!facade.writeAcDbPlaceholder(&placeholder))
            return false;
        const std::size_t bytesAfterPlaceholder = observed->buffer().size();
        const std::size_t objectsAfterPlaceholder = observed->m_objectMap.size();
        const bool acceptedStaleFixedFrame =
            facade.writeFixedObjectFrameTransaction(
                dwgRW::WriteSkipKind::Object, observed, &placeholder, nullptr,
                [observed] {
                    observed->appendNonFrameByteForTest();
                    return true;
                });
        DRW::DwgObjectFrameReceipt afterRejectedFixedNoFrame;
        if (acceptedStaleFixedFrame
            || observed->buffer().size() != bytesAfterPlaceholder
            || observed->m_objectMap.size() != objectsAfterPlaceholder
            || observed->getLastDwgObjectFrame(afterRejectedFixedNoFrame)) {
            std::cerr << "fixed object transaction receipt: stale frame certified new non-frame bytes\n";
            return false;
        }
        return true;
    }

bool DwgBlockRecordXrefWireTestAccess::imageCompoundWriteVerifiesReactorReceipt() {
        class CountingWriter final : public dwgWriter24 {
        public:
            using dwgWriter24::dwgWriter24;

            dwgWriter::CompoundWriteCheckpoint
            checkpointCompoundWrite() const override {
                ++fullCheckpointCalls;
                return dwgWriter24::checkpointCompoundWrite();
            }

            bool getLastDwgObjectFrame(
                DRW::DwgObjectFrameReceipt& frame) const override {
                const bool available = dwgWriter24::getLastDwgObjectFrame(frame);
                ++objectFrameReceiptCalls;
                if (available && objectFrameReceiptCalls <= frames.size())
                    frames[objectFrameReceiptCalls - 1u] = frame;
                if (objectFrameReceiptCalls == corruptFrameReceiptCall) {
                    if (receiptFault == 1u) frame.valid = false;
                    if (receiptFault == 2u) ++frame.objectHandle;
                    if (receiptFault == 3u) frame.generation = 0u;
                    if (receiptFault == 4u)
                        throw std::runtime_error("injected IMAGE receipt failure");
                    if (receiptFault == 5u) frame.version = DRW::UNKNOWNV;
                }
                return available && objectFrameReceiptCalls
                    != failObjectFrameReceiptCall;
            }

            mutable std::size_t fullCheckpointCalls {0};
            mutable std::size_t objectFrameReceiptCalls {0};
            mutable std::size_t failObjectFrameReceiptCall {0};
            mutable std::size_t corruptFrameReceiptCall {0};
            unsigned receiptFault {0};
            mutable std::array<DRW::DwgObjectFrameReceipt, 3> frames;
        };

        DRW_Header header;
        dwgRW facade(nullptr);
        auto writer = std::make_unique<CountingWriter>(nullptr, &header);
        CountingWriter* const observed = writer.get();
        facade.writer = std::move(writer);
        facade.version = DRW::AC1024;

        DRW_Image image;
        image.basePoint = DRW_Coord(10.0, 20.0, 0.0);
        image.secPoint = DRW_Coord(74.0, 20.0, 0.0);
        image.vVector = DRW_Coord(0.0, 1.0, 0.0);
        image.sizeu = 64.0;
        image.sizev = 48.0;
        image.ref = 0xA001u;
        image.m_imageDefReactorHandle = 0xA002u;
        const DRW_Image originalImage = image;
        const std::string imagePath = "LOCAL_IMAGE.png";

        const auto ownerMapBefore = observed->m_dwgClassInstanceHandleOwners;
        const auto rawClassInstancesBefore = observed->m_rawClassInstanceHandles;
        const auto emittedClassInstancesBefore =
            observed->m_dwgClassInstanceEmittedHandles;
        const auto classEmissionCountsBefore =
            observed->m_dwgClassInstanceEmissionCounts;
        const auto transactionStateRestored = [&]() {
            return observed->m_objectMap.empty()
                && observed->m_emittedDwgObjectHandles.empty()
                && observed->m_dwgClassInstanceHandleOwners == ownerMapBefore
                && observed->m_rawClassInstanceHandles == rawClassInstancesBefore
                && observed->m_dwgClassInstanceEmittedHandles
                       == emittedClassInstancesBefore
                && observed->m_dwgClassInstanceEmissionCounts
                       == classEmissionCountsBefore
                && observed->m_buf.size() == 0u
                && image.handle == originalImage.handle
                && image.ref == originalImage.ref
                && image.m_imageDefReactorHandle
                       == originalImage.m_imageDefReactorHandle
                && image.m_clipBoundaryType == originalImage.m_clipBoundaryType
                && image.clipPath.empty();
        };

        DRW_ImageDef unsupportedDefinition;
        unsupportedDefinition.setDwgCommonObjectState(0, 0, true);
        if (facade.writeImage(&image, &imagePath, &unsupportedDefinition)
            || observed->fullCheckpointCalls != 0u
            || observed->objectFrameReceiptCalls != 0u
            || !transactionStateRestored()) {
            std::cerr << "IMAGE transaction: definition preflight took a snapshot\n";
            return false;
        }
        DRW_ImageDefinitionReactor unsupportedReactor;
        unsupportedReactor.setDwgCommonObjectState(0, 0, true);
        if (facade.writeImage(&image, &imagePath, nullptr, &unsupportedReactor)
            || observed->fullCheckpointCalls != 0u
            || observed->objectFrameReceiptCalls != 0u
            || !transactionStateRestored()) {
            std::cerr << "IMAGE transaction: reactor preflight took a snapshot\n";
            return false;
        }

        // Receipt 1 is IMAGEDEF. A missing receipt must roll back its emitted
        // frame and preserve the caller before the operation can continue.
        observed->failObjectFrameReceiptCall = 1u;
        if (facade.writeImage(&image, &imagePath)
            || observed->fullCheckpointCalls != 1u
            || observed->objectFrameReceiptCalls != 1u
            || !transactionStateRestored()) {
            std::cerr << "IMAGE transaction: definition receipt rollback failed; checkpoints="
                      << observed->fullCheckpointCalls << " receipts="
                      << observed->objectFrameReceiptCalls << " objects="
                      << observed->m_objectMap.size() << '\n';
            return false;
        }

        // Receipt 2 is IMAGEDEF_REACTOR. Failing after the custom class
        // registration must also roll back the earlier definition.
        observed->objectFrameReceiptCalls = 0u;
        observed->failObjectFrameReceiptCall = 2u;
        if (facade.writeImage(&image, &imagePath)
            || observed->fullCheckpointCalls != 2u
            || observed->objectFrameReceiptCalls != 2u
            || !transactionStateRestored()) {
            std::cerr << "IMAGE transaction: reactor receipt rollback failed; checkpoints="
                      << observed->fullCheckpointCalls << " receipts="
                      << observed->objectFrameReceiptCalls << " objects="
                      << observed->m_objectMap.size() << " class-owners="
                      << observed->m_dwgClassInstanceHandleOwners.size()
                      << '\n';
            return false;
        }

        // Receipt 3 is the IMAGE entity itself. Rejecting it happens after
        // all three frames were written, so the same outer snapshot must
        // remove both objects, the class association, and the entity bytes.
        observed->objectFrameReceiptCalls = 0u;
        observed->failObjectFrameReceiptCall = 3u;
        if (facade.writeImage(&image, &imagePath)
            || observed->fullCheckpointCalls != 3u
            || observed->objectFrameReceiptCalls != 3u
            || !transactionStateRestored()) {
            std::cerr << "IMAGE transaction: final entity receipt rollback failed; checkpoints="
                      << observed->fullCheckpointCalls << " receipts="
                      << observed->objectFrameReceiptCalls << " objects="
                      << observed->m_objectMap.size() << " class-owners="
                      << observed->m_dwgClassInstanceHandleOwners.size()
                      << '\n';
            return false;
        }

        observed->objectFrameReceiptCalls = 0u;
        observed->failObjectFrameReceiptCall = 0u;
        if (!facade.writeImage(&image, &imagePath)
            || observed->fullCheckpointCalls != 4u
            || observed->objectFrameReceiptCalls != 3u
            || observed->m_objectMap.size() != 3u
            || observed->m_objectMap.back().first != image.handle
            || image.ref == 0u
            || image.m_imageDefReactorHandle == 0u
            || observed->m_dwgClassInstanceHandleOwners.find(
                   image.m_imageDefReactorHandle)
                   == observed->m_dwgClassInstanceHandleOwners.end())
        {
            std::cerr << "IMAGE transaction: retry write failed; checkpoints="
                      << observed->fullCheckpointCalls << " receipts="
                      << observed->objectFrameReceiptCalls << " objects="
                      << observed->m_objectMap.size() << " image=" << image.handle
                      << " ref=" << image.ref << " reactor="
                      << image.m_imageDefReactorHandle << " class-owners="
                      << observed->m_dwgClassInstanceHandleOwners.size()
                      << '\n';
            return false;
        }

        const auto links = [](const DRW::DwgObjectFrameReceipt& frame,
                              std::uint8_t role, std::uint32_t reference) {
            return std::count_if(frame.occurrences.begin(), frame.occurrences.end(),
                [=](const DRW::DwgObjectHandleOccurrence& occurrence) {
                    return occurrence.token.code == role && occurrence.token.reference == reference;
                });
        };
        if (observed->frames[0].objectHandle != image.ref
            || observed->frames[1].objectHandle != image.m_imageDefReactorHandle
            || observed->frames[2].objectHandle != image.handle
            || links(observed->frames[0], DRW::DwgSoftPointer, image.m_imageDefReactorHandle) != 1
            || links(observed->frames[1], DRW::DwgSoftPointer, image.handle) != 1
            || links(observed->frames[2], DRW::DwgHardPointer, image.ref) != 1
            || links(observed->frames[2], DRW::DwgHardOwnership, image.m_imageDefReactorHandle) != 1) {
            std::cerr << "IMAGE transaction: committed frames do not close the three-way source graph\n";
            return false;
        }

        if (!facade.rollbackLastDwgObjectWrite()
            || observed->fullCheckpointCalls != 4u
            || !transactionStateRestored()) {
            std::cerr << "IMAGE transaction: explicit rollback failed; checkpoints="
                      << observed->fullCheckpointCalls << " objects="
                      << observed->m_objectMap.size() << " image=" << image.handle
                      << " ref=" << image.ref << " reactor="
                      << image.m_imageDefReactorHandle << " class-owners="
                      << observed->m_dwgClassInstanceHandleOwners.size()
                      << '\n';
            return false;
        }
        DRW_ImageDef existingDefinition;
        existingDefinition.handle = 0xB001u; existingDefinition.name = imagePath;
        existingDefinition.reactorHandles = {0xB002u};
        DRW_ImageDefinitionReactor existingReactor;
        existingReactor.handle = 0xB002u; existingReactor.parentHandle = 0xB003u;
        existingReactor.m_classVersion = 2;
        if (!facade.writeImageDef(&existingDefinition)
            || !facade.writeImageDefinitionReactor(&existingReactor)) return false;
        const auto companionBytes = observed->m_buf.size();
        const auto companionObjects = observed->m_objectMap.size();
        const auto checkpoints = observed->fullCheckpointCalls;
        DRW_Image referenced = originalImage;
        referenced.handle = 0xB003u; referenced.ref = existingDefinition.handle;
        referenced.m_imageDefReactorHandle = existingReactor.handle;
        if (!facade.writeImage(&referenced) || observed->fullCheckpointCalls != checkpoints
            || observed->m_objectMap.size() != companionObjects + 1u
            || !facade.rollbackLastDwgObjectWrite()
            || observed->m_buf.size() != companionBytes || observed->m_objectMap.size() != companionObjects
            || referenced.handle != 0xB003u || referenced.ref != existingDefinition.handle
            || referenced.m_imageDefReactorHandle != existingReactor.handle
            || !referenced.clipPath.empty()) {
            std::cerr << "IMAGE transaction: existing-reference mode failed or lost frame rollback\n";
            return false;
        }

        // Repeat every receipt fault on a nonempty writer. Neither caller
        // templates nor the previously committed objects may change, and a
        // corrected call on the same facade must succeed without reset.
        DRW_ImageDef sourceDefinition;
        sourceDefinition.handle = 0xB004u;
        sourceDefinition.parentHandle = 0xB005u;
        sourceDefinition.xDictHandle = 0xB006u;
        sourceDefinition.reactorHandles = {0xB008u, 0xB007u};
        DRW_ImageDefinitionReactor sourceReactor;
        sourceReactor.handle = 0xB009u;
        sourceReactor.parentHandle = 0xB00Au;
        sourceReactor.xDictHandle = 0xB00Bu;
        sourceReactor.m_classVersion = 2;
        sourceReactor.reactorHandles = {0xB00Cu};
        const auto prefixBytes = observed->buffer();
        const auto prefixMap = observed->m_objectMap;
        const auto prefixObjects = observed->m_emittedDwgObjectHandles;
        const auto prefixClassOwners = observed->m_dwgClassInstanceHandleOwners;
        const auto prefixPending = observed->m_rawClassInstanceHandles;
        const auto prefixEmitted = observed->m_dwgClassInstanceEmittedHandles;
        const auto prefixCounts = observed->m_dwgClassInstanceEmissionCounts;
        const auto prefixEntityWrites = facade.m_successfulEntityWrites;
        const auto restoredPrefixAndInputs = [&]() {
            return observed->buffer() == prefixBytes
                && observed->m_objectMap == prefixMap
                && observed->m_emittedDwgObjectHandles == prefixObjects
                && observed->m_dwgClassInstanceHandleOwners == prefixClassOwners
                && observed->m_rawClassInstanceHandles == prefixPending
                && observed->m_dwgClassInstanceEmittedHandles == prefixEmitted
                && observed->m_dwgClassInstanceEmissionCounts == prefixCounts
                && facade.m_successfulEntityWrites == prefixEntityWrites
                && sourceDefinition.handle == 0xB004u
                && sourceDefinition.parentHandle == 0xB005u
                && sourceDefinition.xDictHandle == 0xB006u
                && sourceDefinition.reactorHandles == std::vector<duint32>{0xB008u, 0xB007u}
                && sourceReactor.handle == 0xB009u
                && sourceReactor.parentHandle == 0xB00Au
                && sourceReactor.xDictHandle == 0xB00Bu
                && sourceReactor.reactorHandles == std::vector<duint32>{0xB00Cu}
                && image.handle == originalImage.handle
                && image.ref == originalImage.ref
                && image.m_imageDefReactorHandle == originalImage.m_imageDefReactorHandle
                && image.m_clipBoundaryType == originalImage.m_clipBoundaryType
                && image.clipPath.empty();
        };
        for (unsigned fault = 0; fault != 6; ++fault) {
            for (std::size_t call = 1; call != 4; ++call) {
                observed->objectFrameReceiptCalls = 0u;
                observed->failObjectFrameReceiptCall = fault == 0 ? call : 0u;
                observed->corruptFrameReceiptCall = fault == 0 ? 0u : call;
                observed->receiptFault = fault;
                if (facade.writeImage(&image, &imagePath, &sourceDefinition, &sourceReactor)
                    || !restoredPrefixAndInputs()) {
                    std::cerr << "IMAGE transaction: seeded fault rollback failed; fault="
                              << fault << " receipt=" << call << '\n';
                    return false;
                }
                observed->objectFrameReceiptCalls = 0u;
                observed->failObjectFrameReceiptCall = 0u;
                observed->corruptFrameReceiptCall = 0u;
                if (!facade.writeImage(&image, &imagePath, &sourceDefinition, &sourceReactor)
                    || image.ref <= 0xB00Cu || image.m_imageDefReactorHandle <= 0xB00Cu
                    || links(observed->frames[0], DRW::DwgSoftPointer, 0xB008u) != 1
                    || links(observed->frames[0], DRW::DwgSoftPointer, 0xB007u) != 1
                    || links(observed->frames[0], DRW::DwgSoftPointer, image.m_imageDefReactorHandle) != 1
                    || !facade.rollbackLastDwgObjectWrite()
                    || !restoredPrefixAndInputs()) {
                    std::cerr << "IMAGE transaction: seeded corrected retry failed; fault="
                              << fault << " receipt=" << call << '\n';
                    return false;
                }
            }
        }

        for (unsigned fault = 0; fault != 6; ++fault) {
            observed->objectFrameReceiptCalls = 0u;
            observed->failObjectFrameReceiptCall = fault == 0 ? 1u : 0u;
            observed->corruptFrameReceiptCall = fault == 0 ? 0u : 1u;
            observed->receiptFault = fault;
            if (facade.writeImage(&referenced) || !restoredPrefixAndInputs()
                || referenced.handle != 0xB003u || !referenced.clipPath.empty()) {
                std::cerr << "IMAGE transaction: existing-reference fault rollback failed; fault="
                          << fault << '\n';
                return false;
            }
            observed->objectFrameReceiptCalls = 0u;
            observed->failObjectFrameReceiptCall = 0u;
            observed->corruptFrameReceiptCall = 0u;
            if (!facade.writeImage(&referenced)
                || !facade.rollbackLastDwgObjectWrite() || !restoredPrefixAndInputs()
                || !referenced.clipPath.empty()) {
                std::cerr << "IMAGE transaction: existing-reference corrected retry failed; fault="
                          << fault << '\n';
                return false;
            }
        }

        // Encoding failures at each compound stage and bounded preflight
        // refusals must leave the same committed prefix retryable too.
        const auto sourceReactors = sourceDefinition.reactorHandles;
        for (unsigned fault = 0; fault != 8; ++fault) {
            if (fault == 0) sourceDefinition.loaded = 2;
            if (fault == 1) sourceReactor.m_classVersion = -1;
            if (fault == 2) image.brightness = 256;
            if (fault == 3) sourceDefinition.reactorHandles = {0u};
            if (fault == 4) sourceDefinition.reactorHandles = {0xB008u, 0xB008u};
            if (fault == 5)
                sourceDefinition.reactorHandles.assign(dwgSafety::MaxReactorCount, 0xB008u);
            if (fault == 6)
                sourceReactor.reactorHandles.assign(dwgSafety::MaxReactorCount + 1u, 0xB00Cu);
            if (fault == 7)
                sourceDefinition.xDictHandle = (std::numeric_limits<std::uint32_t>::max)();
            const bool refused = !facade.writeImage(&image, &imagePath, &sourceDefinition, &sourceReactor);
            sourceDefinition.loaded = 0;
            sourceReactor.m_classVersion = 2;
            image.brightness = originalImage.brightness;
            sourceDefinition.reactorHandles = sourceReactors;
            sourceReactor.reactorHandles = {0xB00Cu};
            sourceDefinition.xDictHandle = 0xB006u;
            if (!refused || !restoredPrefixAndInputs()
                || !facade.writeImage(&image, &imagePath, &sourceDefinition, &sourceReactor)
                || !facade.rollbackLastDwgObjectWrite() || !restoredPrefixAndInputs()) {
                std::cerr << "IMAGE transaction: encoding/preflight refusal retry failed; fault="
                          << fault << '\n';
                return false;
            }
        }
        std::cout << "IMAGE compound controls: 3 empty-prefix receipt refusals; "
                     "18 seeded receipt faults/retries; 6 existing-reference faults/retries; "
                     "8 encoding/preflight faults/retries\n";
        return true;
    }

bool DwgBlockRecordXrefWireTestAccess::polylineFrameBatchRollbackIsBounded() {
        class CountingWriter final : public dwgWriter15 {
        public:
            using dwgWriter15::dwgWriter15;

            dwgWriter::CompoundWriteCheckpoint
            checkpointCompoundWrite() const override {
                ++fullCheckpointCalls;
                return dwgWriter15::checkpointCompoundWrite();
            }

            bool getLastDwgObjectFrame(
                DRW::DwgObjectFrameReceipt& frame) const override {
                const bool available = dwgWriter15::getLastDwgObjectFrame(frame);
                if (receiptCallsBeforeFailure == 0) {
                    receiptCallsBeforeFailure = -1;
                    return false;
                }
                if (receiptCallsBeforeFailure > 0)
                    --receiptCallsBeforeFailure;
                return available;
            }

            mutable std::size_t fullCheckpointCalls {0};
            mutable int receiptCallsBeforeFailure {-1};
        };

        const auto makePolyline = []() {
            DRW_Polyline polyline;
            DRW_Vertex first;
            first.basePoint = DRW_Coord(1.0, 2.0, 0.0);
            DRW_Vertex second;
            second.basePoint = DRW_Coord(3.0, 4.0, 0.0);
            polyline.addVertex(first);
            polyline.addVertex(second);
            return polyline;
        };

        DRW_Header header;
        dwgRW facade(nullptr);
        auto writer = std::make_unique<CountingWriter>(nullptr, &header);
        CountingWriter* const observed = writer.get();
        facade.writer = std::move(writer);
        facade.version = DRW::AC1015;

        DRW_Line baseline;
        baseline.basePoint = DRW_Coord(0.0, 0.0, 0.0);
        baseline.secPoint = DRW_Coord(1.0, 0.0, 0.0);
        if (!facade.writeLine(&baseline)
            || observed->m_objectMap.size() != 1u
            || observed->m_modelSpaceEntityHandles.size() != 1u)
            return false;
        const std::size_t baselineBufferSize = observed->m_buf.size();

        DRW_Polyline polyline = makePolyline();
        const auto originalVertexParent = polyline.vertlist[0]->parentHandle;
        if (!facade.writePolyline(&polyline)
            || observed->fullCheckpointCalls != 0u
            || observed->m_objectMap.size() != 5u
            || observed->m_modelSpaceEntityHandles.size() != 5u
            || observed->m_blockOwnedEntityHandles.size() != 5u)
            return false;
        DRW::DwgCompoundEntityWriteReceipt receipt;
        if (!facade.getLastDwgCompoundEntityWriteReceipt(receipt)
            || !receipt.valid || receipt.frames.size() != 4u
            || receipt.frames.front().role
                   != DRW::DwgCompoundEntityFrameRole::Parent
            || receipt.frames.back().role
                   != DRW::DwgCompoundEntityFrameRole::SeqEnd)
            return false;
        for (std::size_t index = 1; index + 1 < receipt.frames.size(); ++index) {
            if (receipt.frames[index].role
                != DRW::DwgCompoundEntityFrameRole::Vertex)
                return false;
        }
        if (!facade.rollbackLastDwgObjectWrite()
            || observed->fullCheckpointCalls != 0u
            || observed->m_objectMap.size() != 1u
            || observed->m_modelSpaceEntityHandles.size() != 1u
            || observed->m_blockOwnedEntityHandles.size() != 1u
            || observed->m_buf.size() != baselineBufferSize
            || polyline.handle != 0u
            || polyline.vertlist[0]->handle != 0u
            || polyline.vertlist[0]->parentHandle != originalVertexParent)
            return false;

        DRW_Polyline receiptFailure = makePolyline();
        observed->receiptCallsBeforeFailure = 1;
        if (facade.writePolyline(&receiptFailure)
            || observed->fullCheckpointCalls != 0u
            || observed->m_objectMap.size() != 1u
            || observed->m_modelSpaceEntityHandles.size() != 1u
            || observed->m_blockOwnedEntityHandles.size() != 1u
            || receiptFailure.handle != 0u
            || receiptFailure.vertlist[0]->handle != 0u
            || receiptFailure.vertlist[1]->handle != 0u)
            return false;

        DRW_Polyline seqEndFailure = makePolyline();
        facade.m_failNextCompoundSeqEndForTest = true;
        if (facade.writePolyline(&seqEndFailure)
            || observed->fullCheckpointCalls != 0u
            || observed->m_objectMap.size() != 1u
            || observed->m_modelSpaceEntityHandles.size() != 1u
            || observed->m_blockOwnedEntityHandles.size() != 1u
            || seqEndFailure.handle != 0u
            || seqEndFailure.vertlist[0]->handle != 0u
            || seqEndFailure.vertlist[1]->handle != 0u)
            return false;

        DRW_Polyline outerTransactionPolyline = makePolyline();
        const std::uint64_t token =
            facade.beginDwgWriteTransaction(false, true, false);
        const bool wroteInsideOuterTransaction = token != 0
            && facade.writePolyline(&outerTransactionPolyline);
        const bool rolledBackOuterTransaction = token != 0
            && facade.rollbackDwgWriteTransaction(token);
        return wroteInsideOuterTransaction && rolledBackOuterTransaction
            && observed->fullCheckpointCalls == 1u
            && observed->m_objectMap.size() == 1u
            && observed->m_modelSpaceEntityHandles.size() == 1u
            && observed->m_blockOwnedEntityHandles.size() == 1u
            && outerTransactionPolyline.handle == 0u
            && outerTransactionPolyline.vertlist[0]->handle == 0u
            && outerTransactionPolyline.vertlist[1]->handle == 0u;
    }
