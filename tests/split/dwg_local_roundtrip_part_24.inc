bool DwgBlockRecordXrefWireTestAccess::insertFrameBatchRollbackIsBounded() {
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

        const auto makeInsert = [](std::uint32_t blockRecordHandle) {
            DRW_Insert insert;
            insert.name = "INSERT_BATCH_TARGET";
            insert.basePoint = DRW_Coord(10.0, 20.0, 0.0);
            insert.blockRecH.ref = blockRecordHandle;
            insert.parentHandle = DRW::NoHandle;
            insert.seqendH.code = 1u;
            insert.seqendH.size = 1u;
            for (unsigned index = 0; index < 2; ++index) {
                auto attribute = std::make_shared<DRW_Attrib>();
                attribute->tag = index == 0 ? "TAG_A" : "TAG_B";
                attribute->text = index == 0 ? "VALUE_A" : "VALUE_B";
                attribute->basePoint = DRW_Coord(
                    10.0 + index, 21.0 + index, 0.0);
                attribute->height = 2.5;
                attribute->parentHandle = DRW::NoHandle;
                attribute->space = DRW::PaperSpace;
                insert.attlist.push_back(std::move(attribute));
            }
            return insert;
        };
        const auto makeLegacyEmptySequenceInsert = [](
                std::uint32_t blockRecordHandle) {
            DRW_Insert insert;
            insert.name = "INSERT_BATCH_TARGET";
            insert.basePoint = DRW_Coord(30.0, 40.0, 0.0);
            insert.blockRecH.ref = blockRecordHandle;
            insert.parentHandle = DRW::NoHandle;
            insert.attribHandles.resize(2u);
            for (dwgHandle& handle : insert.attribHandles) {
                handle.code = 5u;
                handle.ref = DRW::NoHandle;
            }
            insert.seqendH.code = 1u;
            insert.seqendH.size = 1u;
            insert.seqendH.ref = 0xEE00u;
            return insert;
        };

        DRW_Header header;
        dwgRW facade(nullptr);
        auto writer = std::make_unique<CountingWriter>(nullptr, &header);
        CountingWriter* const observed = writer.get();
        facade.writer = std::move(writer);
        facade.version = DRW::AC1015;

        const std::uint32_t targetBlockHandle =
            observed->defineBlock("INSERT_BATCH_TARGET", DRW_Coord());
        if (targetBlockHandle == 0 || observed->m_userBlocks.size() != 1u
            || observed->m_userBlocks.back().blockRecordHandle
                   != targetBlockHandle)
            return false;
        observed->fullCheckpointCalls = 0;

        DRW_Line baseline;
        baseline.basePoint = DRW_Coord(0.0, 0.0, 0.0);
        baseline.secPoint = DRW_Coord(1.0, 0.0, 0.0);
        if (!facade.writeLine(&baseline)
            || observed->fullCheckpointCalls != 0u)
            return false;

        const std::size_t baselineBufferSize = observed->m_buf.size();
        const auto baselineObjectMap = observed->m_objectMap;
        const auto baselineEmittedHandles = observed->m_emittedDwgObjectHandles;
        const auto baselineOwnerEntities = observed->m_modelSpaceEntityHandles;
        const auto baselineModelSpaceInsertHandles =
            observed->m_modelSpaceInsertHandles;
        const auto baselineOwnedEntityIndex = observed->m_blockOwnedEntityHandles;
        const auto baselineInsertReferenceIndex =
            observed->m_blockInsertReferenceHandles;
        const auto baselineTargetInsertHandles =
            observed->m_userBlocks.back().insertHandles;

        const auto writerStateRestored = [&]() {
            return observed->m_buf.size() == baselineBufferSize
                && observed->m_objectMap == baselineObjectMap
                && observed->m_emittedDwgObjectHandles == baselineEmittedHandles
                && observed->m_modelSpaceEntityHandles == baselineOwnerEntities
                && observed->m_modelSpaceInsertHandles
                       == baselineModelSpaceInsertHandles
                && observed->m_blockOwnedEntityHandles
                       == baselineOwnedEntityIndex
                && observed->m_blockInsertReferenceHandles
                       == baselineInsertReferenceIndex
                && observed->m_userBlocks.back().insertHandles
                       == baselineTargetInsertHandles;
        };
        const auto callerStateRestored = [](
                const DRW_Insert& insert, std::uint32_t expectedHandle) {
            if (insert.handle != expectedHandle
                || insert.parentHandle != DRW::NoHandle
                || insert.seqendH.code != 1u || insert.seqendH.size != 1u
                || insert.seqendH.ref != DRW::NoHandle
                || !insert.attribHandles.empty() || insert.attlist.size() != 2u)
                return false;
            for (std::size_t index = 0; index < insert.attlist.size(); ++index) {
                const DRW_Attrib& attribute = *insert.attlist[index];
                if (attribute.handle != 0
                    || attribute.parentHandle != DRW::NoHandle
                    || attribute.space != DRW::PaperSpace
                    || attribute.tag != (index == 0 ? "TAG_A" : "TAG_B")
                    || attribute.text != (index == 0 ? "VALUE_A" : "VALUE_B"))
                    return false;
            }
            return true;
        };
        const auto legacyCallerStateRestored = [](const DRW_Insert& insert) {
            return insert.handle == 0
                && insert.parentHandle == DRW::NoHandle
                && insert.attribHandles.size() == 2u
                && insert.attribHandles[0].ref == DRW::NoHandle
                && insert.attribHandles[1].ref == DRW::NoHandle
                && insert.seqendH.code == 1u && insert.seqendH.size == 1u
                && insert.seqendH.ref == 0xEE00u;
        };

        // A count that would truncate to 2 must not publish a parent or its
        // ATTRIB children. Correcting it must work on the same facade.
        DRW_Insert countFailure = makeInsert(targetBlockHandle);
        countFailure.colcount = 65538;
        if (facade.writeInsert(&countFailure)
            || !writerStateRestored() || !callerStateRestored(countFailure, 0u)
            || countFailure.colcount != 65538)
            return false;
        countFailure.colcount = 2;
        if (!facade.writeInsert(&countFailure)
            || !facade.rollbackLastDwgObjectWrite()
            || !writerStateRestored() || !callerStateRestored(countFailure, 0u))
            return false;

        DRW_Insert insert = makeInsert(targetBlockHandle);
        const std::size_t checkpointCallsBeforeInsert =
            observed->fullCheckpointCalls;
        if (!facade.writeInsert(&insert)
            || observed->fullCheckpointCalls != checkpointCallsBeforeInsert
            || observed->m_objectMap.size() != baselineObjectMap.size() + 4u
            || observed->m_modelSpaceEntityHandles.size()
                   != baselineOwnerEntities.size() + 4u
            || observed->m_blockOwnedEntityHandles.size()
                   != baselineOwnedEntityIndex.size() + 4u
            || observed->m_userBlocks.back().insertHandles.size()
                   != baselineTargetInsertHandles.size() + 1u
            || observed->m_userBlocks.back().insertHandles.back() != insert.handle
            || observed->m_blockInsertReferenceHandles.size()
                   != baselineInsertReferenceIndex.size() + 1u)
            return false;

        DRW::DwgCompoundEntityWriteReceipt receipt;
        if (!facade.getLastDwgCompoundEntityWriteReceipt(receipt)
            || !receipt.valid || receipt.parentHandle != insert.handle
            || receipt.frames.size() != 4u
            || receipt.frames[0].role
                   != DRW::DwgCompoundEntityFrameRole::Parent
            || receipt.frames[1].role
                   != DRW::DwgCompoundEntityFrameRole::Attribute
            || receipt.frames[2].role
                   != DRW::DwgCompoundEntityFrameRole::Attribute
            || receipt.frames[3].role
                   != DRW::DwgCompoundEntityFrameRole::SeqEnd
            || receipt.frames[0].frame.objectHandle != insert.handle
            || receipt.frames[1].frame.objectHandle != insert.attlist[0]->handle
            || receipt.frames[2].frame.objectHandle != insert.attlist[1]->handle
            || receipt.frames[3].frame.objectHandle != insert.seqendH.ref)
            return false;

        if (!facade.rollbackLastDwgObjectWrite()
            || observed->fullCheckpointCalls != checkpointCallsBeforeInsert
            || !writerStateRestored() || !callerStateRestored(insert, 0u))
            return false;

        // The parent INSERT and first ATTRIB publish successfully; a missing
        // second frame receipt must remove that prefix and its reverse edge.
        DRW_Insert receiptFailure = makeInsert(targetBlockHandle);
        observed->receiptCallsBeforeFailure = 1;
        if (facade.writeInsert(&receiptFailure)
            || observed->fullCheckpointCalls != checkpointCallsBeforeInsert
            || !writerStateRestored()
            || !callerStateRestored(receiptFailure, 0u))
            return false;

        // Fail after both ATTRIB frames but before SEQEND publication.
        DRW_Insert seqEndFailure = makeInsert(targetBlockHandle);
        facade.m_failNextCompoundSeqEndForTest = true;
        if (facade.writeInsert(&seqEndFailure)
            || observed->fullCheckpointCalls != checkpointCallsBeforeInsert
            || !writerStateRestored()
            || !callerStateRestored(seqEndFailure, 0u))
            return false;

        // Legacy empty ATTRIB chains contain a parent INSERT and explicit
        // SEQEND but no caller ATTRIB frames. They use the same bounded batch
        // contract while retaining the caller's original sentinel handles.
        DRW_Insert legacyInsert =
            makeLegacyEmptySequenceInsert(targetBlockHandle);
        if (!facade.writeInsert(&legacyInsert)
            || observed->fullCheckpointCalls != checkpointCallsBeforeInsert
            || observed->m_objectMap.size() != baselineObjectMap.size() + 2u
            || observed->m_userBlocks.back().insertHandles.size()
                   != baselineTargetInsertHandles.size() + 1u
            || observed->m_blockInsertReferenceHandles.size()
                   != baselineInsertReferenceIndex.size() + 1u)
            return false;
        if (!facade.getLastDwgCompoundEntityWriteReceipt(receipt)
            || !receipt.valid || receipt.frames.size() != 2u
            || receipt.frames[0].role
                   != DRW::DwgCompoundEntityFrameRole::Parent
            || receipt.frames[1].role
                   != DRW::DwgCompoundEntityFrameRole::SeqEnd
            || receipt.frames[0].frame.objectHandle != legacyInsert.handle
            || receipt.frames[1].frame.objectHandle != legacyInsert.seqendH.ref
            || !facade.rollbackLastDwgObjectWrite()
            || observed->fullCheckpointCalls != checkpointCallsBeforeInsert
            || !writerStateRestored()
            || !legacyCallerStateRestored(legacyInsert))
            return false;

        DRW_Insert legacySeqEndFailure =
            makeLegacyEmptySequenceInsert(targetBlockHandle);
        facade.m_failNextCompoundSeqEndForTest = true;
        if (facade.writeInsert(&legacySeqEndFailure)
            || observed->fullCheckpointCalls != checkpointCallsBeforeInsert
            || !writerStateRestored()
            || !legacyCallerStateRestored(legacySeqEndFailure))
            return false;

        // A parent INSERT whose handle is already associated with a custom
        // class must use the comprehensive transaction fallback. Fail after
        // the parent and first ATTRIB have been encoded: finishObject() has
        // already moved the parent from the pending class-instance ledger to
        // the emitted ledger, and both owner/reference indexes have changed.
        // The fallback must restore every one of those ledgers before retry.
        constexpr std::uint32_t classAssociatedHandle = 0xF100u;
        constexpr std::uint16_t classAssociatedNumber = 500u;
        observed->m_dwgClassInstanceHandleOwners.emplace(
            classAssociatedHandle, classAssociatedNumber);
        observed->m_rawClassInstanceHandles.emplace(
            classAssociatedNumber, classAssociatedHandle);
        observed->m_dwgClassInstanceEmissionCounts.emplace(
            classAssociatedNumber, 3u);
        const auto classOwnersBefore =
            observed->m_dwgClassInstanceHandleOwners;
        const auto rawClassInstancesBefore =
            observed->m_rawClassInstanceHandles;
        const auto emittedClassInstancesBefore =
            observed->m_dwgClassInstanceEmittedHandles;
        const auto classEmissionCountsBefore =
            observed->m_dwgClassInstanceEmissionCounts;
        DRW_Insert classAssociatedInsert = makeInsert(targetBlockHandle);
        classAssociatedInsert.handle = classAssociatedHandle;
        const std::size_t checkpointsBeforeClassFailure =
            observed->fullCheckpointCalls;
        observed->receiptCallsBeforeFailure = 1;
        if (facade.writeInsert(&classAssociatedInsert)
            || observed->fullCheckpointCalls
                   != checkpointsBeforeClassFailure + 2u
            || !writerStateRestored()
            || !callerStateRestored(
                   classAssociatedInsert, classAssociatedHandle)
            || observed->m_dwgClassInstanceHandleOwners != classOwnersBefore
            || observed->m_rawClassInstanceHandles != rawClassInstancesBefore
            || observed->m_dwgClassInstanceEmittedHandles
                   != emittedClassInstancesBefore
            || observed->m_dwgClassInstanceEmissionCounts
                   != classEmissionCountsBefore) {
            std::cerr << "insert batch: class-associated rollback failed; checkpoints="
                      << observed->fullCheckpointCalls
                      << " before=" << checkpointsBeforeClassFailure
                      << " class-owners="
                      << observed->m_dwgClassInstanceHandleOwners.size()
                      << " pending=" << observed->m_rawClassInstanceHandles.size()
                      << " emitted="
                      << observed->m_dwgClassInstanceEmittedHandles.size()
                      << " owner-refs="
                      << observed->m_blockOwnedEntityHandles.size()
                      << " insert-refs="
                      << observed->m_blockInsertReferenceHandles.size()
                      << '\n';
            return false;
        }

        const std::size_t checkpointsBeforeClassRetry =
            observed->fullCheckpointCalls;
        if (!facade.writeInsert(&classAssociatedInsert)
            || observed->fullCheckpointCalls
                   != checkpointsBeforeClassRetry + 2u
            || observed->m_rawClassInstanceHandles.count(
                   {classAssociatedNumber, classAssociatedHandle}) != 0u
            || observed->m_dwgClassInstanceEmittedHandles.count(
                   classAssociatedHandle) != 1u
            || observed->m_dwgClassInstanceEmissionCounts.at(
                   classAssociatedNumber) != 4u
            || observed->m_userBlocks.back().insertHandles.size()
                   != baselineTargetInsertHandles.size() + 1u
            || observed->m_blockInsertReferenceHandles.size()
                   != baselineInsertReferenceIndex.size() + 1u
            || !facade.rollbackLastDwgObjectWrite()
            || !writerStateRestored()
            || !callerStateRestored(
                   classAssociatedInsert, classAssociatedHandle)
            || observed->m_dwgClassInstanceHandleOwners != classOwnersBefore
            || observed->m_rawClassInstanceHandles != rawClassInstancesBefore
            || observed->m_dwgClassInstanceEmittedHandles
                   != emittedClassInstancesBefore
            || observed->m_dwgClassInstanceEmissionCounts
                   != classEmissionCountsBefore) {
            std::cerr << "insert batch: class-associated retry rollback failed\n";
            return false;
        }
        observed->m_dwgClassInstanceHandleOwners.erase(classAssociatedHandle);
        observed->m_rawClassInstanceHandles.erase(
            {classAssociatedNumber, classAssociatedHandle});
        observed->m_dwgClassInstanceEmissionCounts.erase(
            classAssociatedNumber);

        // The enclosing public transaction owns the only comprehensive
        // snapshot; INSERT adds none and rolls back every frame/index/caller
        // mutation through that transaction.
        DRW_Insert outerInsert = makeInsert(targetBlockHandle);
        const std::size_t checkpointsBeforeOuterTransaction =
            observed->fullCheckpointCalls;
        const std::uint64_t token =
            facade.beginDwgWriteTransaction(false, true, false);
        const bool wroteInsideOuterTransaction = token != 0
            && facade.writeInsert(&outerInsert)
            && observed->fullCheckpointCalls
                   == checkpointsBeforeOuterTransaction + 1u;
        const bool rolledBackOuterTransaction = token != 0
            && facade.rollbackDwgWriteTransaction(token);
        return wroteInsideOuterTransaction && rolledBackOuterTransaction
            && observed->fullCheckpointCalls
                   == checkpointsBeforeOuterTransaction + 1u
            && writerStateRestored() && callerStateRestored(outerInsert, 0u);
    }

bool DwgBlockRecordXrefWireTestAccess::insertGridWholeFileRetry() {
        class Source final : public dx_iface {
        public:
            explicit Source(dwgRW& writer) : writer_(writer) {}
            int columns = 65538;
            bool wrote = false;
            void writeHeader(DRW_Header& header) override { header.vars.clear(); }
            void writeDwgClasses() override {}
            void collectDwgAppIds() override {}
            void writeBlocks() override {
                block_ = writer_.defineBlock("COUNT_BLOCK", DRW_Coord(), 0);
                if (block_ == 0 || !writer_.beginBlockContent(block_)) return;
                DRW_Line line;
                line.secPoint = DRW_Coord(1.0, 0.0, 0.0);
                if (!writer_.writeLine(&line) || !writer_.endBlockContent())
                    block_ = 0;
            }
            void writeBlockRecords() override {}
            void writeEntities() override {
                DRW_Insert insert;
                insert.name = "COUNT_BLOCK";
                insert.blockRecH.ref = block_;
                insert.colcount = columns;
                insert.rowcount = 2;
                insert.colspace = 4.5;
                insert.rowspace = 5.5;
                wrote = writer_.writeInsert(&insert);
            }
            void writeObjects() override {}
            void writeLTypes() override {}
            void writeLayers() override {}
            void writeTextstyles() override {}
            void writeVports() override {}
            void writeDimstyles() override {}
            void writeViews() override {}
            void writeUCSs() override {}
            void writeAppId() override {}
            bool finalizeDwgWrite() override { return wrote; }
            bool finalizeDwgWriteStructure() override { return true; }
        private:
            dwgRW& writer_;
            std::uint32_t block_ = 0;
        };
        class Capture final : public dx_iface {
        public:
            Capture() { cData = &data_; currentBlock = data_.mBlock; }
            void addInsert(const DRW_Insert& insert) override {
                matched = insert.colcount == 32767 && insert.rowcount == 2
                    && insert.colspace == 4.5 && insert.rowspace == 5.5;
            }
            bool matched = false;
        private:
            dx_data data_;
        };

        std::error_code error;
        const auto scratch = libdxfrw_test::reserveTestScratch(
            std::filesystem::temp_directory_path(), "libdxfrw-insert-grid", error);
        if (error || scratch.empty()) return false;
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() { std::error_code ec; std::filesystem::remove_all(path, ec); }
        } cleanup{scratch};
        const auto path = scratch / "drawing.dwg";
        { std::ofstream out(path, std::ios::binary); out << "sentinel"; }
        dwgRW writer(path.string().c_str());
        Source source(writer);
        const bool rejected = !writer.write(&source, DRW::AC1024, true);
        std::ifstream input(path, std::ios::binary);
        const std::string preserved((std::istreambuf_iterator<char>(input)), {});
        input.close();
        source.columns = 32767;
        source.wrote = false;
        if (!rejected || preserved != "sentinel"
            || !writer.write(&source, DRW::AC1024, true) || !source.wrote)
            return false;
        Capture capture;
        dwgRW reader(path.string().c_str());
        return reader.read(&capture, false) && capture.matched;
    }

bool DwgBlockRecordXrefWireTestAccess::insertReferenceMembershipIndex() {
        DRW_Header header;
        dwgWriter15 writer(nullptr, &header);
        dwgWriter15::PendingUserBlock firstBlock;
        firstBlock.blockRecordHandle = 0x110u;
        dwgWriter15::PendingUserBlock secondBlock;
        secondBlock.blockRecordHandle = 0x120u;
        writer.m_userBlocks.push_back(firstBlock);
        writer.m_userBlocks.push_back(secondBlock);

        DRW_Insert firstInsert;
        firstInsert.handle = 0x300u;
        firstInsert.blockRecH.ref = firstBlock.blockRecordHandle;
        if (!writer.recordBlockInsertReference(firstInsert)
            || writer.recordBlockInsertReference(firstInsert))
            return false;

        const dwgWriter::CompoundWriteCheckpoint checkpoint =
            writer.checkpointCompoundWrite();
        DRW_Insert rolledBackInsert;
        rolledBackInsert.handle = 0x301u;
        rolledBackInsert.blockRecH.ref = firstBlock.blockRecordHandle;
        if (!writer.recordBlockInsertReference(rolledBackInsert))
            return false;
        writer.rollbackCompoundWrite(checkpoint);
        if (writer.m_userBlocks[0].insertHandles.size() != 1u
            || !writer.recordBlockInsertReference(rolledBackInsert))
            return false;

        rolledBackInsert.blockRecH.ref = secondBlock.blockRecordHandle;
        return writer.recordBlockInsertReference(rolledBackInsert)
            && writer.m_userBlocks[1].insertHandles.size() == 1u;
    }

bool DwgBlockRecordXrefWireTestAccess::emittedObjectHandleIndex() {
        DRW_Header header;
        dwgWriter15 writer(nullptr, &header);
        if (!writer.publishDwgObjectMapEntry(0x200u, 0u)
            || !writer.hasEmittedDwgObjectHandle(0x200u)
            || writer.publishDwgObjectMapEntry(0x200u, 1u))
            return false;

        const dwgWriter::CompoundWriteCheckpoint checkpoint =
            writer.checkpointCompoundWrite();
        if (!writer.publishDwgObjectMapEntry(0x201u, 1u))
            return false;
        writer.rollbackCompoundWrite(checkpoint);
        return writer.m_objectMap.size() == 1u
            && writer.hasEmittedDwgObjectHandle(0x200u)
            && !writer.hasEmittedDwgObjectHandle(0x201u);
    }

bool DwgBlockRecordXrefWireTestAccess::userBlockLookupIndex() {
        DRW_Header header;
        dwgWriter15 writer(nullptr, &header);
        dwgWriter15::PendingUserBlock firstBlock;
        firstBlock.blockRecordHandle = 0x100u;
        dwgWriter15::PendingUserBlock secondBlock;
        secondBlock.blockRecordHandle = 0x102u;
        writer.m_userBlocks.push_back(firstBlock);
        writer.m_userBlocks.push_back(secondBlock);

        if (writer.findUserBlock(firstBlock.blockRecordHandle)
                != &writer.m_userBlocks[0]
            || writer.findUserBlock(secondBlock.blockRecordHandle)
                != &writer.m_userBlocks[1]
            || writer.findUserBlock(0x101u) != nullptr)
            return false;

        const dwgWriter::CompoundWriteCheckpoint checkpoint =
            writer.checkpointCompoundWrite();
        dwgWriter15::PendingUserBlock appendedBlock;
        appendedBlock.blockRecordHandle = 0x104u;
        writer.m_userBlocks.push_back(appendedBlock);
        writer.invalidateUserBlockIndex();
        if (writer.findUserBlock(appendedBlock.blockRecordHandle)
            != &writer.m_userBlocks[2])
            return false;

        writer.rollbackCompoundWrite(checkpoint);
        return writer.m_userBlocks.size() == 2u
            && writer.findUserBlock(firstBlock.blockRecordHandle)
                == &writer.m_userBlocks[0]
            && writer.findUserBlock(secondBlock.blockRecordHandle)
                == &writer.m_userBlocks[1]
            && writer.findUserBlock(appendedBlock.blockRecordHandle) == nullptr;
    }

bool DwgBlockRecordXrefWireTestAccess::ownerMembershipIndex() {
        DRW_Header header;
        dwgWriter15 writer(nullptr, &header);
        dwgWriter15::PendingUserBlock firstBlock;
        firstBlock.blockRecordHandle = 0x100u;
        dwgWriter15::PendingUserBlock secondBlock;
        secondBlock.blockRecordHandle = 0x101u;
        writer.m_userBlocks.push_back(firstBlock);
        writer.m_userBlocks.push_back(secondBlock);

        DRW_Line firstEntity;
        firstEntity.handle = 0x300u;
        firstEntity.parentHandle = firstBlock.blockRecordHandle;
        if (!writer.recordBlockOwnedEntity(firstEntity)
            || writer.recordBlockOwnedEntity(firstEntity))
            return false;

        // Duplicate checks remain scoped to the original owner's list.
        DRW_Line otherOwnerEntity;
        otherOwnerEntity.handle = firstEntity.handle;
        otherOwnerEntity.parentHandle = secondBlock.blockRecordHandle;
        if (!writer.recordBlockOwnedEntity(otherOwnerEntity))
            return false;

        const dwgWriter::CompoundWriteCheckpoint checkpoint =
            writer.checkpointCompoundWrite();
        DRW_Line rolledBackEntity;
        rolledBackEntity.handle = 0x301u;
        rolledBackEntity.parentHandle = firstBlock.blockRecordHandle;
        if (!writer.recordBlockOwnedEntity(rolledBackEntity))
            return false;
        writer.rollbackCompoundWrite(checkpoint);
        if (writer.m_userBlocks[0].entityHandles.size() != 1u
            || !writer.recordBlockOwnedEntity(rolledBackEntity))
            return false;

        DRW_UnsupportedObject rawEntity;
        rawEntity.m_isEntity = true;
        rawEntity.m_isCustomClass = true;
        rawEntity.m_recordName = "CUSTOM_ENTITY";
        rawEntity.m_className = "CUSTOM_ENTITY";
        rawEntity.m_handle = 0x400u;
        rawEntity.m_blockOwnerHandle = firstBlock.blockRecordHandle;
        rawEntity.m_parentHandle = firstBlock.blockRecordHandle;
        if (!writer.canRecordRawBlockOwnedEntity(rawEntity)
            || !writer.recordRawBlockOwnedEntity(rawEntity)
            || writer.canRecordRawBlockOwnedEntity(rawEntity))
            return false;

        const dwgWriter::CompoundWriteCheckpoint rawCheckpoint =
            writer.checkpointCompoundWrite();
        DRW_UnsupportedObject rolledBackRawEntity = rawEntity;
        rolledBackRawEntity.m_handle = 0x401u;
        if (!writer.recordRawBlockOwnedEntity(rolledBackRawEntity))
            return false;
        writer.rollbackCompoundWrite(rawCheckpoint);
        return writer.canRecordRawBlockOwnedEntity(rolledBackRawEntity)
            && writer.recordRawBlockOwnedEntity(rolledBackRawEntity);
    }

bool DwgBlockRecordXrefWireTestAccess::emitAndCapture(dwgWriter15& writer, std::uint32_t handle, const std::string& name, const DRW_Coord& basePoint, int insUnits, const DwgBlockRecordWriteMetadata& metadata, std::vector<std::uint8_t>& body, std::uint32_t layoutHandle) {
        if (!writer.emitBlockRecord(handle, name, basePoint, 0x201u, 0x202u,
                                    {}, {}, insUnits, &metadata, layoutHandle)
            || writer.objectWriteFailed() || !writer.m_objectBody.isGood())
            return false;
        body = writer.m_objectBody.data();
        return !body.empty();
    }

bool DwgBlockRecordXrefWireTestAccess::emitBlockRecordAndCaptureFrame(dwgWriter15& writer, std::uint32_t handle, const std::string& name, const DRW_Coord& basePoint, int insUnits, const DwgBlockRecordWriteMetadata& metadata, const std::vector<std::uint32_t>& entityHandles, std::uint32_t layoutHandle, std::vector<std::uint8_t>& frameBytes, DRW::DwgObjectFrameReceipt& receipt) {
        if (!writer.emitBlockRecord(handle, name, basePoint, 0x201u, 0x202u,
                                    entityHandles, {}, insUnits, &metadata,
                                    layoutHandle)
            || writer.objectWriteFailed()
            || !writer.getLastDwgObjectFrame(receipt) || !receipt.valid
            || receipt.objectHandle != handle
            || receipt.version != writer.m_version)
            return false;
        frameBytes = writer.m_buf.data();
        return !frameBytes.empty();
    }

bool DwgBlockRecordXrefWireTestAccess::emitLayoutAndCapture(dwgWriter15& writer, const DRW_Layout& layout, std::vector<std::uint8_t>& frameBytes, DRW::DwgObjectFrameReceipt& receipt) {
        if (!writer.writeLayout(layout) || writer.objectWriteFailed()
            || !writer.getLastDwgObjectFrame(receipt) || !receipt.valid
            || writer.m_objectMap.empty()
            || writer.m_objectMap.back().first != layout.handle)
            return false;
        frameBytes = writer.m_buf.data();
        return !frameBytes.empty();
    }

bool DwgBlockRecordXrefWireTestAccess::acceptsBlockRecordLayoutAssociation(dwgWriter15& writer) {
        DRW_Block_Record record;
        record.name = "*Paper_Space7";
        record.layoutHandle = 0xA701u;
        const std::uint32_t handle = writer.defineBlock(record);
        if (handle == 0 || writer.m_userBlocks.size() != 1u
            || writer.m_userBlocks.front().layoutHandle != 0xA701u) {
            std::cerr << "BLOCK_RECORD layout association was not retained\n";
            return false;
        }

        record.name = "ORDINARY_NULL_LAYOUT";
        record.layoutHandle = 0;
        const auto ordinary = writer.defineBlock(record);
        if (ordinary == 0 || !writer.beginBlockContent(ordinary)
            || !writer.endBlockContent()
            || writer.m_userBlocks.back().layoutHandle != 0
            || writer.m_userBlocks.back().ownerKind
                   != dwgWriter15::BlockOwnerKind::OrdinaryBlock) {
            std::cerr << "ordinary null-layout block was not admitted\n";
            return false;
        }

        for (const bool overlay : {false, true}) {
            record.name = overlay ? "OVERLAY_NULL_LAYOUT" : "XREF_NULL_LAYOUT";
            record.flags = 4 | (overlay ? 8 : 0);
            record.layoutHandle = 0xA701u;
            const auto beforeBytes = writer.m_buf.data();
            const auto beforeMap = writer.m_objectMap;
            const auto beforeHandle = writer.highWaterHandle();
            const auto beforeBlocks = writer.m_userBlocks.size();
            if (writer.defineBlock(record) != 0
                || writer.m_buf.data() != beforeBytes
                || writer.m_objectMap != beforeMap
                || writer.highWaterHandle() != beforeHandle
                || writer.m_userBlocks.size() != beforeBlocks
                || writer.m_activeUserBlockRecordHandle != 0) {
                std::cerr << "XREF nonnull layout refusal mutated writer state\n";
                return false;
            }
            record.layoutHandle = 0;
            const auto xref = writer.defineBlock(record);
            if (xref == 0 || writer.beginBlockContent(xref)
                || writer.m_activeUserBlockRecordHandle != 0
                || !writer.beginBlockContent(ordinary)
                || !writer.endBlockContent()) {
                std::cerr << "XREF null layout/scope refusal or following scope failed\n";
                return false;
            }
        }

        for (const int failure : {dwgWriter15::kBeforeEndBlockFrame,
                                  dwgWriter15::kAfterEndBlockFrame}) {
            record.name = "XREF_RETRY_" + std::to_string(failure);
            const auto beforeBytes = writer.m_buf.data();
            const auto beforeMap = writer.m_objectMap;
            const auto beforeBlocks = writer.m_userBlocks.size();
            const auto beforeNames = writer.m_userBlockHandles;
            const auto beforeEmitted = writer.m_emittedDwgBlockEntityHandles;
            writer.setWriteFailurePointForTest(failure);
            if (writer.defineBlock(record) != 0
                || writer.m_buf.data() != beforeBytes
                || writer.m_objectMap != beforeMap
                || writer.m_userBlocks.size() != beforeBlocks
                || writer.m_userBlockHandles != beforeNames
                || writer.m_emittedDwgBlockEntityHandles != beforeEmitted
                || writer.m_activeUserBlockRecordHandle != 0
                || writer.objectWriteFailed()) {
                std::cerr << "XREF frame refusal did not roll back published state\n";
                return false;
            }
            // Handle allocation remains monotonic, but no failed frame or
            // owner may remain published. Retry on this same concrete writer.
            const auto retry = writer.defineBlock(record);
            if (retry == 0 || writer.beginBlockContent(retry)
                || !writer.beginBlockContent(ordinary)
                || !writer.endBlockContent())
                return false;
        }
        return true;
    }
