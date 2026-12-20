/******************************************************************************
**  libDXFrw - Library to read/write DXF files (ascii & binary)              **
**                                                                           **
**  Copyright (C) 2016-2021 A. Stebich (librecad@mail.lordofbikes.de)        **
**  Copyright (C) 2011-2015 José F. Soriano, rallazz@gmail.com               **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/


#include "libdxfrw_preamble.h"
#line 82
#define FIRSTHANDLE 48

#include "libdxfrw_detail.h"



namespace {
bool isSupportedDxfWriteVersion(DRW::Version version);
}
namespace {
bool lightPreviewResolverActive(const dxfRW* writer) noexcept;
}
namespace {
bool isQualifiedDwgWipeoutPreview(const std::string& bytes) noexcept;
}
namespace {
bool canReplayTypedProxyGraphics(const DRW_Entity& entity,
                                 DRW::Version targetVersion,
                                 const std::string& targetCodePage,
                                 const dxfRW* activeWriter);
}
namespace {
bool isSafeDxfClassMetadata(const DRW_Class& cls);
}

namespace {
bool isSupportedDxfWriteVersion(DRW::Version version){
    switch (version) {
    case DRW::AC1009:
    case DRW::AC1014:
    case DRW::AC1015:
    case DRW::AC1018:
    case DRW::AC1021:
    case DRW::AC1024:
    case DRW::AC1027:
    case DRW::AC1032:
        return true;
    default:
        return false;
    }
}
}

namespace {
bool lightPreviewResolverActive(const dxfRW* writer) noexcept{
    for (auto* scope = lightPreviewContext; scope != nullptr; scope = scope->previous)
        if (scope->writer == writer && scope->resolving) return true;
    return false;
}
}

namespace {
bool isQualifiedDwgWipeoutPreview(const std::string& bytes) noexcept{
    if (bytes.size() != 152u) return false;
    const auto* p = reinterpret_cast<const unsigned char*>(bytes.data());
    const auto word = [p](std::size_t offset) noexcept {
        return static_cast<std::uint32_t>(p[offset])
            | (static_cast<std::uint32_t>(p[offset + 1u]) << 8u)
            | (static_cast<std::uint32_t>(p[offset + 2u]) << 16u)
            | (static_cast<std::uint32_t>(p[offset + 3u]) << 24u);
    };
    if (word(0u) != 152u || word(4u) != 4u
        || word(8u) != 12u || word(12u) != 14u || word(16u) != 18u
        || word(20u) != 12u || word(24u) != 22u || word(28u) != 0xC2000000u
        || word(32u) != 12u || word(36u) != 20u || word(40u) != 1u
        || word(44u) != 108u || word(48u) != 7u || word(52u) != 4u)
        return false;
    for (std::size_t pos = 56u; pos < bytes.size(); pos += 8u) {
        const std::uint64_t bits = word(pos)
            | (static_cast<std::uint64_t>(word(pos + 4u)) << 32u);
        double value = 0.0;
        static_assert(sizeof(value) == sizeof(bits), "proxy doubles need 64-bit storage");
        std::memcpy(&value, &bits, sizeof(value));
        if (!std::isfinite(value)) return false;
    }
    return true;
}
}

namespace {
bool canReplayTypedProxyGraphics(const DRW_Entity& entity,
                                 DRW::Version targetVersion,
                                 const std::string& targetCodePage,
                                 const dxfRW* activeWriter){
    const DRW_ProxyGraphicsProvenance& provenance =
        entity.proxyGraphicsProvenance();
    if (!hasTypedProxyGraphics(entity) || !provenance.replayAuthorized
        || entity.numProxyGraph <= 0 || entity.proxyGraphics.empty()
        || entity.proxyGraphics.size()
               != static_cast<std::size_t>(entity.numProxyGraph)
        || entity.proxyGraphics.size() > DRW::kMaxDxfBinaryPayloadBytes
        || provenance.declaredByteCount != entity.proxyGraphics.size()
        || provenance.sourceVersion < DRW::AC1014
        || provenance.sourceVersion > DRW::AC1032
        || provenance.sourceVersion != targetVersion) {
        return false;
    }

    if (entity.eType == DRW::MLEADER
        || dynamic_cast<const DRW_MLeader*>(&entity) != nullptr) {
        const auto* mleader = dynamic_cast<const DRW_MLeader*>(&entity);
        if (entity.eType != DRW::MLEADER || mleader == nullptr
            || typeid(entity) != typeid(DRW_MLeader)
            || provenance.origin != DRW_ProxyGraphicsOrigin::ParsedDwg
            || provenance.encoding != DRW_ProxyGraphicsEncoding::DwgBitStream
            || provenance.sourceVersion != DRW::AC1021
            || !provenance.sourceCodePage.empty()
            || provenance.countCode != 92
            || !provenance.resourceIndicesRemappedForDxf)
            return false;
        const DRW_ProxyGraphicDecodeResult inspection =
            DRW_ProxyGraphicDecoder::inspect(entity.proxyGraphics);
        return inspection.completed()
            && inspection.consumedByteCount == entity.proxyGraphics.size();
    }

    if (entity.eType == DRW::LIGHT || dynamic_cast<const DRW_Light*>(&entity) != nullptr) {
        const auto* light = dynamic_cast<const DRW_Light*>(&entity);
        if (entity.eType != DRW::LIGHT || light == nullptr || typeid(entity) != typeid(DRW_Light)
            || lightPreviewContext == nullptr || lightPreviewContext->writer != activeWriter
            || lightPreviewContext->entity != light || !lightPreviewContext->armed) return false;
        lightPreviewContext->armed = false;
        lightPreviewContext->approved = matchesLightPreview(entity, targetVersion, targetCodePage);
        return lightPreviewContext->approved;
    }
    if (provenance.origin == DRW_ProxyGraphicsOrigin::ParsedDwg
        && (entity.eType == DRW::WIPEOUT
            || dynamic_cast<const DRW_Wipeout*>(&entity) != nullptr)) {
        const auto* wipeout = dynamic_cast<const DRW_Wipeout*>(&entity);
        if (entity.eType != DRW::WIPEOUT || wipeout == nullptr
            || wipeoutPreviewContext.writer != activeWriter
            || wipeoutPreviewContext.entity != wipeout
            || !wipeoutPreviewContext.armed) return false;
        // This permit belongs only to the outer WIPEOUT preflight. A nested
        // writer callback must never inherit it, even for the same object.
        wipeoutPreviewContext.armed = false;
        return provenance.encoding == DRW_ProxyGraphicsEncoding::DwgBitStream
            && (provenance.sourceVersion == DRW::AC1024
                || provenance.sourceVersion == DRW::AC1027
                || provenance.sourceVersion == DRW::AC1032)
            && provenance.sourceCodePage.empty() && provenance.countCode == 0
            && isQualifiedDwgWipeoutPreview(entity.proxyGraphics);
    }
    if (entity.eType == DRW::PROXYENTITY) {
        return provenance.origin == DRW_ProxyGraphicsOrigin::ParsedDwg
            && provenance.encoding == DRW_ProxyGraphicsEncoding::DwgBitStream
            && provenance.sourceVersion >= DRW::AC1018
            && provenance.sourceCodePage.empty()
            && provenance.countCode == 0;
    }
    if (entity.eType == DRW::TABLE
        || dynamic_cast<const DRW_Table*>(&entity) != nullptr) {
        const auto* table = dynamic_cast<const DRW_Table*>(&entity);
        const bool typedTable = table != nullptr
            && typeid(entity) == typeid(DRW_Table)
            && entity.eType == DRW::TABLE;
        if (!typedTable
            || provenance.origin != DRW_ProxyGraphicsOrigin::ParsedDwg
            || provenance.encoding != DRW_ProxyGraphicsEncoding::DwgBitStream
            || !provenance.sourceCodePage.empty()
            || provenance.countCode != 0)
            return false;

        // Autodesk's TABLE DXF profile stores the AcDbEntity proxy byte count
        // in group 92 and the bytes in group 310. Preserve the DWG cache as
        // opaque bytes only for same-version output; do not promote its
        // rendering semantics or reinterpret its marker/resource controls.
        const DRW_ProxyGraphicDecodeResult inspection =
            DRW_ProxyGraphicDecoder::inspect(entity.proxyGraphics);
        return inspection.completed()
            && inspection.consumedByteCount == entity.proxyGraphics.size();
    }
    if (entity.eType == DRW::INSERT
        && typeid(entity) == typeid(DRW_Insert)) {
        // A parsed-DWG INSERT cache, including the legacy fallback carrier for
        // an incomplete TABLE, remains an opaque same-revision payload. This
        // gate establishes complete chunk framing only, not display semantics.
        if (provenance.origin != DRW_ProxyGraphicsOrigin::ParsedDwg
            || provenance.encoding != DRW_ProxyGraphicsEncoding::DwgBitStream
            || !provenance.sourceCodePage.empty()
            || provenance.countCode != 0)
            return false;
        const DRW_ProxyGraphicDecodeResult inspection =
            DRW_ProxyGraphicDecoder::inspect(entity.proxyGraphics);
        return inspection.completed()
            && inspection.consumedByteCount == entity.proxyGraphics.size();
    }
    if (provenance.sourceCodePage.empty()
        || provenance.sourceCodePage != targetCodePage)
        return false;

    // Proxy groups share numbers with class-local fields, and parse/write
    // ordering is not uniform across entity types (for example MLEADER 92 and
    // OLEFRAME 310). Admit only entity types whose common-scope carrier has a
    // tested parser/writer round trip; extend this allowlist deliberately.
    switch (entity.eType) {
    case DRW::LINE:
    case DRW::POINT:
    case DRW::CIRCLE:
    case DRW::ARC:
    case DRW::ELLIPSE:
        break;
    default:
        return false;
    }

    const int expectedCountCode = targetVersion >= DRW::AC1024 ? 160 : 92;
    if (provenance.countCode != expectedCountCode)
        return false;
    if (provenance.origin == DRW_ProxyGraphicsOrigin::ParsedDxf) {
        if (provenance.encoding != DRW_ProxyGraphicsEncoding::DxfAscii
            && provenance.encoding != DRW_ProxyGraphicsEncoding::DxfBinary)
            return false;
    } else if (provenance.origin != DRW_ProxyGraphicsOrigin::CallerSupplied) {
        // DWG's graph cache has a different source grammar and no proven DXF
        // resource/index closure. It remains unavailable to this DXF writer.
        return false;
    }

    // The initial replay scope is deliberately limited to complete streams
    // containing only recognized primitive chunks. Attribute/resource-index,
    // matrix and unknown chunks remain deferred until their reference closure
    // is represented by the writer.
    const DRW_ProxyGraphicDecodeResult inspection =
        DRW_ProxyGraphicDecoder::inspect(entity.proxyGraphics);
    return inspection.completed()
        && inspection.recognizedPrimitiveChunkCount != 0u
        && inspection.recognizedControlChunkCount == 0u
        && inspection.skippedUnsupportedChunkCount == 0u
        && inspection.consumedByteCount == entity.proxyGraphics.size();
}
}

namespace {
bool isSafeDxfClassMetadata(const DRW_Class& cls){
    return !cls.className.empty()
        && cls.recName.find_first_of("\r\n") == std::string::npos
        && cls.className.find_first_of("\r\n") == std::string::npos
        && cls.appName.find_first_of("\r\n") == std::string::npos
        && cls.recName.find('\0') == std::string::npos
        && cls.className.find('\0') == std::string::npos
        && cls.appName.find('\0') == std::string::npos
        && cls.proxyFlag >= 0
        && cls.proxyFlag <= std::numeric_limits<std::uint16_t>::max()
        && cls.instanceCount >= 0
        && cls.wasaProxyFlag >= 0 && cls.wasaProxyFlag <= 1
        && cls.entityFlag >= 0 && cls.entityFlag <= 1;
}
}

bool dxfRW::readAscii(DRW_Interface *interface_, bool ext, std::string& content) {
    return readBufferImpl(interface_, ext, content, false);
}

bool dxfRW::readBuffer(DRW_Interface *interface_, bool ext, const std::string& content) {
    return readBufferImpl(interface_, ext, content, true);
}

bool dxfRW::readBufferImpl(DRW_Interface *interface_, bool ext,
                           const std::string& content, bool detectBinary) {
    WholeOperationScope operation(*this);
    if (!operation.admitted())
        return false;
    resetDxfAcdsSourceLedger();
    beginDxfIdentityDelivery();
    beginDxfEntitiesDelivery();
    beginOperationDiagnostic(DRW::OperationKind::Read);
    if (nullptr == interface_) {
        return setError(DRW::BAD_UNKNOWN);
    }
    m_textReadObservations = {};
    m_textReadObservations.codePagePolicy = m_dxfCodePagePolicy;
    beginDxfReadRetainedBudget();
    // readAscii remains explicitly ASCII; readBuffer detects the same binary
    // sentinel as file-backed reads without borrowing a mutable input stream.
    static constexpr char binarySentinel[] = "AutoCAD Binary DXF\r\n\x1a\0";
    binFile = detectBinary && content.size() >= 22u
        && std::memcmp(content.data(), binarySentinel, 22u) == 0;
    // Keep the in-memory entry point consistent with file-backed reads: each
    // document gets a fresh header rather than inheriting prior variables or
    // comments from the dxfRW object's previous operation.
    header = DRW_Header{};
    version = DRW::UNKNOWNV;
    m_sourceVersion = DRW::UNKNOWNV;
    error = DRW::BAD_NONE;
    nextentity.clear();
    m_hasPendingEntityBoundary = false;
    m_readingBlockEntities = false;
    m_readingContext.lineTypeNameMap.clear();
    m_readingContext.blockRecordMap.clear();
    m_readRawHandles.clear();
    applyExt = ext;
    iface = interface_;
    // content belongs to the caller. Reserve the logical size of the
    // library-owned stream snapshot before istringstream copies it. Keep this
    // reservation alive longer than strstream so every exit (including a
    // throwing callback or stream construction) releases it after the copy.
    DxfReadRetainedReservation snapshotReservation(m_activeDxfReadRetainedBudget,
                                                   content.size());
    if (!snapshotReservation.reserved())
        return failDxfReadRetainedBudget();
    std::istringstream strstream(content, std::ios::in | std::ios::binary);
    if (binFile) {
        strstream.seekg(22, std::ios::beg);
        if (!strstream.good()) return setError(DRW::BAD_OPEN);
        if (content.size() > 23u && static_cast<unsigned char>(content[23]) != 0u)
            reader = std::make_unique<dxfReaderBinaryR12>(&strstream);
        else
            reader = std::make_unique<dxfReaderBinary>(&strstream);
    } else {
        reader = std::make_unique<dxfReaderAscii>(&strstream);
    }
    m_readTextObservationsActive = true;
    reader->setRetainedByteBudget(m_activeDxfReadRetainedBudget);
    reader->setRecordBudget(m_dxfReadRecordBudget);
    reader->setTokenByteBudget(m_dxfReadTokenByteBudget);
    reader->setInputByteBudget(m_dxfReadInputByteBudget, binFile ? 22u : 0u);
    reader->setDecodeWorkBudget(m_dxfReadDecodeWorkBudget);
    reader->setTypedVariantNodeBudget(m_dxfReadTypedVariantNodeBudget);
    reader->setDxfTextEncoding(m_dxfTextEncoding);
    reader->setDxfCodePagePolicy(m_textReadObservations.codePagePolicy);
    reader->setClassifierProfile(
        m_useTargetLegacyClassifier
            ? DxfClassifierProfile::LibreCadMasterLegacy
            : DxfClassifierProfile::StandaloneSafe);
    m_readTokenBudgetActive = true;
    m_readInputByteBudgetActive = true;
    m_readDecodeWorkBudgetActive = true;
    WholeSourceV2::Completion wholeCompletion(dynamic_cast<WholeSourceV2::Handler*>(iface),this);
    bool isOk {processDxf()};
    if (reader->retainedByteBudget() != nullptr
        && reader->retainedByteBudget()->exceeded()) {
        failDxfReadRetainedBudget();
        isOk = false;
    }
    if (reader->tokenByteBudgetExceeded() || reader->inputByteBudgetExceeded()
        || reader->decodeWorkBudgetExceeded()
        || reader->typedVariantNodeBudgetExceeded()) {
        failDxfReadBudget();
        isOk = false;
    }
    if(wholeCompletion.active) {
        const auto next=strstream.peek();
        wholeCompletion.finish(isOk&&next==std::char_traits<char>::eof()&&strstream.eof()&&!strstream.bad());
    }
    version = (DRW::Version) reader->getVersion();
    m_sourceVersion = reader->getSourceVersion();
    m_textReadObservations = reader->textReadObservations();
    m_readTextObservationsActive = false;
    if (m_dxfAcdsSourceLedger.enabled) m_dxfAcdsSourceLedger.complete = isOk;
    if (m_dxfIdentityDelivery.state.enabled)
        m_dxfIdentityDelivery.state.complete = isOk && m_dxfIdentityDelivery.state.captured && !m_dxfIdentityDelivery.state.failed;
    if (m_dxfEntitiesDelivery.state.enabled)
        m_dxfEntitiesDelivery.state.complete = isOk && !m_dxfEntitiesDelivery.state.failed;
    reader.reset();
    return isOk;
}

std::uint32_t dxfRW::getBlockRecordHandleToWrite(const std::string& blockName) const {
    auto it = blockMap.find(dxfSymbolNameKey(blockName));
    return (it != blockMap.end()) ? it->second
                                  : static_cast<std::uint32_t>(DRW::NoHandle);
}

bool dxfRW::resolveInsertBlockRecordName(
        const DRW_Insert& insert, std::string& emittedName) const noexcept {
    emittedName.clear();
    try {
        if (!m_requireResolvedBlockOwners || version <= DRW::AC1009) {
            emittedName = insert.name;
            return !emittedName.empty();
        }

        // DWG consumers can disambiguate anonymous BLOCK_RECORD rows by
        // source handle even when their original names collide or have been
        // made unique by the adapter for DXF. Preserve that identity through
        // the BLOCK_RECORD plan instead of falling back to the lossy INSERT
        // group-2 name retained by the reader.
        if (insert.blockRecH.ref != 0u
            && insert.blockRecH.ref != DRW::NoHandle) {
            if (insert.blockRecH.ref64
                    > std::numeric_limits<std::uint32_t>::max()
                || (insert.blockRecH.ref64 != 0u
                    && insert.blockRecH.ref64 != insert.blockRecH.ref))
                return false;
            const auto sourceName = m_sourceBlockRecordNamesByHandle.find(
                insert.blockRecH.ref);
            const auto emittedHandle = m_sourceBlockRecordHandles.find(
                insert.blockRecH.ref);
            if (sourceName == m_sourceBlockRecordNamesByHandle.end()
                || emittedHandle == m_sourceBlockRecordHandles.end())
                return false;
            const std::uint32_t namedHandle = getBlockRecordHandleToWrite(
                sourceName->second);
            if (namedHandle == DRW::NoHandle
                || namedHandle != emittedHandle->second)
                return false;
            emittedName = sourceName->second;
            return !emittedName.empty();
        }

        emittedName = insert.name;
        return !emittedName.empty()
            && getBlockRecordHandleToWrite(emittedName) != DRW::NoHandle;
    } catch (...) {
        emittedName.clear();
        return false;
    }
}

std::uint32_t dxfRW::getBlockEndHandleToWrite(
        const std::string& blockName) const {
    if (version <= DRW::AC1009)
        return DRW::NoHandle;
    const std::string key = dxfSymbolNameKey(blockName);
    if (key == "*MODEL_SPACE")
        return DRW::DxfModelSpaceBlockRecordHandle + 2u;
    if (key == "*PAPER_SPACE")
        return DRW::DxfPaperSpaceBlockRecordHandle - 1u;
    const auto blockRecord = blockMap.find(key);
    if (blockRecord == blockMap.end())
        return DRW::NoHandle;
    std::uint32_t endBlockHandle = DRW::NoHandle;
    if (!checkedDxfHandleOffset(blockRecord->second, 2, endBlockHandle))
        return DRW::NoHandle;
    return endBlockHandle;
}

std::uint32_t dxfRW::preallocateEntityHandle(std::uint32_t sourceHandle) {
    if (!preflightDxfWrite() || sourceHandle == 0
        || m_writingContext.ambiguousSourceHandles.count(sourceHandle) != 0)
        return 0;
    if (m_writingContext.sourceHandleToWrittenTableMap.count(sourceHandle) != 0) {
        m_writeError = true;
        return 0;
    }
    if (m_writingContext.sourceHandleToWrittenObjectMap.count(sourceHandle)
            != 0
        || m_plannedImageSourceHandles.count(sourceHandle) != 0
        || m_sourceBlockRecordHandles.count(sourceHandle) != 0
        || m_sourceBlockRecordNamesByHandle.count(sourceHandle) != 0) {
        m_writeError = true;
        return 0;
    }
    if (m_plannedDxfGroupSourceHandles.count(sourceHandle) != 0) {
        m_writeError = true;
        return 0;
    }
    const auto existing = m_writingContext.sourceHandleToMintedMap.find(
        sourceHandle);
    if (existing != m_writingContext.sourceHandleToMintedMap.end())
        return existing->second;
    std::uint32_t emittedHandle = 0;
    try {
        if (m_referenceResolver) {
            emittedHandle = resolveReference(sourceHandle);
        } else {
            const auto explicitRemap = m_handleRemap.find(sourceHandle);
            const auto derivedRemap = m_dxfWriteHandleRemap.find(sourceHandle);
            if (explicitRemap != m_handleRemap.end())
                emittedHandle = explicitRemap->second;
            else if (derivedRemap != m_dxfWriteHandleRemap.end())
                emittedHandle = derivedRemap->second;
            else if (!allocateDxfHandle(emittedHandle))
                return 0;
        }
        if (emittedHandle == 0 || emittedHandle == DRW::NoHandle
            || isDxfFixedOutputHandle(emittedHandle)) {
            m_writeError = true;
            return 0;
        }
        for (const auto& binding :
             m_writingContext.sourceHandleToMintedMap) {
            if (binding.first != sourceHandle
                && binding.second == emittedHandle) {
                m_writeError = true;
                return 0;
            }
        }
        for (const auto& binding :
             m_writingContext.sourceHandleToWrittenTableMap) {
            if (binding.second == emittedHandle) {
                m_writeError = true;
                return 0;
            }
        }
        for (const auto& binding :
             m_writingContext.sourceHandleToWrittenObjectMap) {
            if (binding.second == emittedHandle) {
                m_writeError = true;
                return 0;
            }
        }
        m_handleAllocator->reserveForWrite(emittedHandle);
    } catch (...) {
        m_writeError = true;
        return 0;
    }
    const std::size_t mutationCheckpoint = m_dxfWriteMutations.size();
    if (m_recordStateScopeDepth != 0) {
        m_dxfWriteMutations.push_back({
            DxfWriteMutationKind::SourceHandleInsert, {}, sourceHandle,
            emittedHandle, false});
    }
    try {
        const auto inserted = m_writingContext.sourceHandleToMintedMap.emplace(
            sourceHandle, emittedHandle);
        if (!inserted.second)
            m_dxfWriteMutations.resize(mutationCheckpoint);
    } catch (...) {
        m_dxfWriteMutations.resize(mutationCheckpoint);
        throw;
    }
    return emittedHandle;
}

std::uint32_t dxfRW::preallocateTableRecordHandle(
        std::uint32_t sourceHandle) {
    if (!preflightDxfWrite() || sourceHandle == 0
        || m_writingContext.ambiguousSourceHandles.count(sourceHandle) != 0
        || m_writingContext.sourceHandleToMintedMap.count(sourceHandle) != 0
        || m_plannedDxfGroupSourceHandles.count(sourceHandle) != 0
        || m_writingContext.sourceHandleToWrittenObjectMap.count(sourceHandle) != 0) {
        m_writeError = true;
        return 0;
    }
    const auto existing =
        m_writingContext.sourceHandleToWrittenTableMap.find(sourceHandle);
    if (existing != m_writingContext.sourceHandleToWrittenTableMap.end())
        return existing->second;

    std::uint32_t emittedHandle = 0;
    const auto explicitRemap = m_handleRemap.find(sourceHandle);
    if (explicitRemap != m_handleRemap.end()) {
        emittedHandle = explicitRemap->second;
    } else if (!allocateDxfHandle(emittedHandle)) {
        m_writeError = true;
        return 0;
    }
    if (emittedHandle == 0) {
        m_writeError = true;
        return 0;
    }

    const std::size_t mutationCheckpoint = m_dxfWriteMutations.size();
    try {
        if (m_recordStateScopeDepth != 0) {
            m_dxfWriteMutations.push_back({
                DxfWriteMutationKind::SourceTableRecordInsert, {},
                sourceHandle, 0, false});
        }
        const auto inserted =
            m_writingContext.sourceHandleToWrittenTableMap.emplace(
                sourceHandle, emittedHandle);
        if (!inserted.second) {
            m_dxfWriteMutations.resize(mutationCheckpoint);
            m_writeError = true;
            return 0;
        }
    } catch (...) {
        m_dxfWriteMutations.resize(mutationCheckpoint);
        m_writeError = true;
        return 0;
    }
    return emittedHandle;
}

bool dxfRW::allocateDxfHandle(std::uint32_t& handle) noexcept {
    handle = 0;
    if (!preflightDxfSetup())
        return false;
    // Outside finalization, allocHandle() is also a pre-write setup API. Only
    // an active failed emission is blocked; caller reservations are independent.
    if (writer != nullptr && !preflightDxfWrite())
        return false;
    try {
        handle = m_handleAllocator->next();
    } catch (...) {
        m_writeError = true;
        return false;
    }
    return handle != 0;
}

std::uint32_t dxfRW::allocHandle() {
    std::uint32_t handle = 0;
    return allocateDxfHandle(handle) ? handle : 0;
}

bool dxfRW::bindSourceEntityHandle(std::uint32_t sourceHandle,
                                   std::uint32_t emittedHandle) {
    if (!preflightDxfWrite() || sourceHandle == 0 || emittedHandle == 0
        || m_writingContext.ambiguousSourceHandles.count(sourceHandle) != 0
        || m_plannedDxfGroupSourceHandles.count(sourceHandle) != 0
        || m_writingContext.sourceHandleToWrittenTableMap.count(sourceHandle) != 0)
        return false;

    const auto existing = m_writingContext.sourceHandleToMintedMap.find(
        sourceHandle);
    if (existing == m_writingContext.sourceHandleToMintedMap.end()) {
        const std::size_t mutationCheckpoint = m_dxfWriteMutations.size();
        if (m_recordStateScopeDepth != 0) {
            m_dxfWriteMutations.push_back({
                DxfWriteMutationKind::SourceHandleInsert, {}, sourceHandle,
                emittedHandle, false});
        }
        try {
            const auto inserted =
                m_writingContext.sourceHandleToMintedMap.emplace(
                    sourceHandle, emittedHandle);
            if (!inserted.second)
                m_dxfWriteMutations.resize(mutationCheckpoint);
        } catch (...) {
            m_dxfWriteMutations.resize(mutationCheckpoint);
            throw;
        }
        return true;
    }
    if (existing->second == emittedHandle)
        return true;

    // A source handle is a global identity. Once two output handles claim it,
    // remove the key so deferred references cannot silently choose one.
    const std::uint32_t previousHandle = existing->second;
    const std::size_t mutationCheckpoint = m_dxfWriteMutations.size();
    if (m_recordStateScopeDepth != 0) {
        m_dxfWriteMutations.push_back({
            DxfWriteMutationKind::SourceHandleErase, {}, sourceHandle,
            previousHandle, true});
        m_dxfWriteMutations.push_back({
            DxfWriteMutationKind::AmbiguousSourceHandleInsert, {},
            sourceHandle, 0, false});
    }
    try {
        m_writingContext.sourceHandleToMintedMap.erase(existing);
        const auto inserted =
            m_writingContext.ambiguousSourceHandles.insert(sourceHandle);
        if (!inserted.second) {
            m_writingContext.sourceHandleToMintedMap.emplace(
                sourceHandle, previousHandle);
            m_dxfWriteMutations.resize(mutationCheckpoint);
        }
    } catch (...) {
        m_writingContext.sourceHandleToMintedMap.emplace(
            sourceHandle, previousHandle);
        m_dxfWriteMutations.resize(mutationCheckpoint);
        throw;
    }
    return false;
}

void dxfRW::markSourceHandleAmbiguous(std::uint32_t sourceHandle) {
    if (!preflightDxfSetup())
        return;
    if (writer != nullptr && !preflightDxfWrite())
        return;
    if (sourceHandle == 0)
        return;
    const std::size_t mutationCheckpoint = m_dxfWriteMutations.size();
    if (m_recordStateScopeDepth != 0) {
        m_dxfWriteMutations.push_back({
            DxfWriteMutationKind::AmbiguousSourceHandleInsert, {},
            sourceHandle, 0, false});
    }
    try {
        const auto inserted =
            m_writingContext.ambiguousSourceHandles.insert(sourceHandle);
        if (!inserted.second)
            m_dxfWriteMutations.resize(mutationCheckpoint);
    } catch (...) {
        m_dxfWriteMutations.resize(mutationCheckpoint);
        throw;
    }
}

std::uint32_t dxfRW::getTextStyleHandle(const std::string& styleName) const {
    if (!styleName.empty()) {
        auto it = textStyleMap.find(dxfSymbolNameKey(styleName));
        if (it != textStyleMap.end()) return it->second;
    }
    return DRW::NoHandle;
}

void dxfRW::discardDxfWriteResults() noexcept {
    // Only traversal-derived results, never caller registrations/reservations
    // or the per-attempt omission report. All record scopes must have unwound
    // before this cleanup.
    m_dxfWriteMutations.clear();
    m_registeredDxfXdataAppIds.clear();
    m_requiredDxfXdataAppIds.clear();
    m_plannedImageDefinitions.clear();
    m_plannedImageSourceHandles.clear();
    m_regeneratedImageSourceReactors.clear();
    m_imagePlanSources.clear();
    m_imagePlanReactorSources.clear();
    m_plannedImageDictionaryHandle = 0u;
    m_dxfDefaultPlotDictionary = 0u;
    m_dxfDefaultPlotPlaceholder = 0u;
    m_dxfDefaultPlotDictionaryRecord.clear();
    m_dxfCallerPlotDictionaryTarget = 0u;
    m_dxfCallerPlotPlaceholderTarget = 0u;
    m_dxfCallerPlotDictionaryWritten = false;
    m_dxfCallerPlotPlaceholderWritten = false;
    m_dxfCallerPlotReactorTargets.clear();
    for (DRW_ImageDef *id : imageDef)
        delete id;
    imageDef.clear();
    m_writtenDxfFieldSourceHandles.clear();
    blockMap.clear();
    m_emittedDxfBlockBodyNames.clear();
    m_emittedDxfDimStyleNames.clear();
    m_pendingDxfDimensionPictureBlocks.clear();
    m_pendingDxfInsertBodyTargets.clear();
    m_pendingDxfDimstyleBlockResources.clear();
    m_currentDxfBlockName.clear();
    m_dxfBlockSectionActive = false;
    m_dxfBlockSectionComplete = false;
    m_writingContext.lineTypesMap.clear();
    m_pendingLTypeStyleReferences.clear();
    textStyleMap.clear();
    m_sourceTextStyleNamesByHandle.clear();
    m_sourceBlockRecordNamesByHandle.clear();
    m_sourceLinetypeTargetsByHandle.clear();
    m_pendingBlockRecords.clear();
    m_sourceBlockRecordHandles.clear();
    m_collectingBlockRecords = false;
    m_dxfWriteBlockRemapPhase = false;
    writingBlock = false;
    currHandle = DRW::NoHandle;
    m_dxfWriteHandleRemap.clear();
    clearDxfGroupPlan();
    m_writingContext.sourceHandleToMintedMap.clear();
    m_writingContext.sourceHandleToWrittenTableMap.clear();
    m_writtenDxfSourceTableHandles.clear();
    m_writtenDxfTableSourceHandles.clear();
    m_writtenDxfViewTableSources.clear();
    m_writingContext.sourceHandleToWrittenObjectMap.clear();
    m_writingContext.modelerSourceHandleToMintedMap.clear();
    m_writingContext.writtenSourceEntityHandles.clear();
    m_writingContext.ambiguousSourceHandles.clear();
    m_dxfClassesFrozen = false;
}

void dxfRW::resetDxfWriteSession() {
    discardDxfWriteResults();
    m_writeError = false;
    m_handleReservationFailed = false;
    error = DRW::BAD_NONE;
    m_handleAllocator->resetGenerated();
}

bool dxfRW::write(DRW_Interface *interface_, DRW::Version ver, bool bin) {
    return writeImpl(interface_, ver, bin, nullptr, nullptr);
}

bool dxfRW::writeVerified(DRW_Interface *interface_, DRW::Version ver,
                         bool bin, DRW_StagedFileVerifier verifier,
                         void* context) {
    if (!verifier)
        return setError(DRW::BAD_OPEN);
    return writeImpl(interface_, ver, bin, verifier, context);
}

// The admitted write owns the transaction and the stage string. Keep record
// scopes inside their emitters so they unwind before failWrite resets the writer.
struct dxfRW::WriteAttemptScope::File {
    dxfRW& out;
    DwgDxfOutputTransaction& output;
    const char*& stage;
    std::ofstream& stream = output.stream();
    std::unique_ptr<dxfWriter>& writer = out.writer;
    bool hasCallerPlotStyle = false;
    std::uint32_t headerMaterial = 0;
    bool needsHeaderMaterialInventory = false;

    static bool validateInputs(dxfRW& out) {
        const auto reject = [&](const char* code, const char* message, DRW::error error = DRW::BAD_OPEN) {
            const auto cause = error == DRW::BAD_VERSION ? DRW::OperationCause::ValidationFailure
                                                         : DRW::OperationCause::ResourceLimit;
            out.recordOperationDiagnostic(DRW::OperationPhase::Validation, cause, code, message);
            return out.setError(error);
        };
        if (out.m_dxfGroupsInputRejected)
            return reject("dxf-group-input-budget",
                          "GROUP records exceeded the bounded setter limits");
        if (out.m_dxfClassesInputRejected)
            return reject("dxf-class-metadata-budget",
                          "DXF CLASS metadata exceeded the bounded setter limits");
        if (out.version <= DRW::AC1009 && !out.m_dxfClasses.empty())
            return reject("dxf-class-target-version",
                          "the selected DXF revision has no CLASSES section", DRW::BAD_VERSION);
        if (out.m_dxfRootDictEntriesInputRejected)
            return reject("dxf-root-dictionary-entry-budget",
                          "root dictionary entries exceeded the bounded setter limits");
        if (out.m_dxfNamedDictObjectsInputRejected)
            return reject("dxf-named-dictionary-object-budget",
                          "named dictionary objects exceeded the bounded setter limits");
        if (out.m_dxfRawDxfSectionsInputRejected)
            return reject("dxf-raw-section-budget",
                          "raw DXF sections exceeded the bounded setter limits");
        if (out.m_dxfSourceBlockRecordsInputRejected)
            return reject("dxf-source-block-record-budget",
                          "source BLOCK_RECORD metadata exceeded the bounded setter limits");
        if (out.m_dxfCanonicalLineTypeMetadataInputRejected)
            return reject("dxf-canonical-linetype-budget",
                          "canonical LTYPE metadata exceeded the bounded setter limits");
        if (out.m_dxfResolvedWriteInputRejectedMask != 0u)
            return reject("dxf-resolved-reference-budget",
                          "resolved DXF write references exceeded the bounded setter limit");
        if (out.m_dxfHandleRemapInputRejected)
            return reject("dxf-handle-remap-budget",
                          "DXF handle remap exceeded the bounded setter limit");
        if (out.version < DRW::AC1014 && out.m_generatedNodSource)
            return reject("generated-dictionary-target-profile",
                          "source dictionary metadata requires an OBJECTS-capable DXF target", DRW::BAD_VERSION);
        return true;
    }

    bool failed() const { return out.m_writeError || writer->hasWriteError(); }

    bool failWrite() {
        if (writer != nullptr && writer->textFailure() != dxfWriter::TextFailure::NoFailure) {
            const auto failure = writer->textFailure();
            const char* code = failure == dxfWriter::TextFailure::InvalidUtf8 ? "dxf-text-invalid-utf8"
                : failure == dxfWriter::TextFailure::UnsafeRecordText ? "dxf-text-record-framing"
                : failure == dxfWriter::TextFailure::UnsupportedProfile ? "dxf-text-target-profile"
                : failure == dxfWriter::TextFailure::OpaqueText ? "dxf-text-opaque-source"
                : "dxf-text-target-loss";
            out.recordOperationDiagnostic(DRW::OperationPhase::Validation,
                DRW::OperationCause::ValidationFailure, code,
                "required text has no qualified lossless representation in this DXF target");
        }
        writer.reset();
        output.abort();
        out.m_writeError = true;
        char failureMessage[128];
        snprintf(failureMessage, sizeof(failureMessage),
                 "DXF output generation failed during %.80s", stage);
        out.recordOperationDiagnostic(
            DRW::OperationPhase::Emit, DRW::OperationCause::WriteFailure,
            "emit-failure", failureMessage);
        return out.setError(DRW::BAD_OPEN);
    }

    void enablePlotInventory() {
        if (!out.m_dxfWriteRecordInventoryEnabled)
            writer->setRecordInventoryEnabled(true,
                std::max(out.m_dxfWriteRecordInventoryLimit, std::size_t{4u * 1024u * 1024u}));
    }

    bool startWriter() {
        stage = "DXF writer initialization";
        if (out.binFile) {
            stream << "AutoCAD Binary DXF\r\n" << (char)26 << '\0';
            if (!stream.good())
                return false;
            if (out.version <= DRW::AC1009)
                writer = std::make_unique<dxfWriterBinaryR12>(&stream);
            else
                writer = std::make_unique<dxfWriterBinary>(&stream);
            DRW_DBG("dxfRW::read binary file\n");
        } else {
            writer = std::make_unique<dxfWriterAscii>(&stream);
            std::string comm = std::string("dxfrw ") + std::string(DRW_VERSION);
            if (!writer->writeString(999, comm))
                return false;
        }
        writer->setClassifierProfile(out.m_useTargetLegacyClassifier
            ? DxfClassifierProfile::LibreCadMasterLegacy
            : DxfClassifierProfile::StandaloneSafe);
        writer->setTextWritePolicy(out.m_dxfTextWritePolicy);
        writer->setRecordInventoryEnabled(out.m_dxfWriteRecordInventoryEnabled,
                                          out.m_dxfWriteRecordInventoryLimit);

        // Reserve fixed and caller-remapped handles before generating any identities.
        out.seedReservedDxf();
        stage = "DXF remap destination reservation";
        try {
            for (const auto& remap : out.m_handleRemap) {
                if (remap.second != DRW::NoHandle)
                    out.m_handleAllocator->reserveForWrite(remap.second);
            }
        } catch (...) {
            return false;
        }
        const auto callerPlotStyle = std::find_if(
            out.m_rootDictEntries.begin(), out.m_rootDictEntries.end(), [](const auto& entry) {
                return dxfSymbolNameKey(entry.first) == "ACAD_PLOTSTYLENAME";
            });
        hasCallerPlotStyle = callerPlotStyle != out.m_rootDictEntries.end();
        if (out.m_dxfCallerPlotDictionarySource != 0u) {
            std::uint64_t rootTarget = 0u;
            const auto dictionary = out.remapObjectHandle(out.m_dxfCallerPlotDictionarySource);
            const auto placeholder = out.remapObjectHandle(out.m_dxfCallerPlotPlaceholderSource);
            if (out.version <= DRW::AC1014 || !hasCallerPlotStyle
                || !parseRawDxfHandleLexeme(callerPlotStyle->second, rootTarget)
                || rootTarget != dictionary || dictionary == 0u || placeholder == 0u
                || dictionary == placeholder || isDxfFixedOutputHandle(dictionary)
                || isDxfFixedOutputHandle(placeholder))
                return false;
            try {
                out.m_handleAllocator->reserveForWrite(dictionary);
                out.m_handleAllocator->reserveForWrite(placeholder);
                out.m_dxfCallerPlotDictionaryTarget = dictionary;
                out.m_dxfCallerPlotPlaceholderTarget = placeholder;
                enablePlotInventory();
            } catch (...) {
                return false;
            }
        }

        stage = "image-definition preflight";
        if (!out.materializeImageDefinitionPlan())
            return false;
        stage = "DXF class preflight";
        if (!out.preflightDxfClasses())
            return false;
        if (out.m_dxfCallerPlotDictionaryTarget != 0u) {
            bool hasDictionaryClass = false, hasPlaceholderClass = false;
            for (const auto& cls : out.m_dxfClasses) {
                if (dxfAsciiNameEquals(cls.recName, "ACDBDICTIONARYWDFLT")
                    && dxfAsciiNameEquals(cls.className, "AcDbDictionaryWithDefault")
                    && cls.entityFlag == 0)
                    hasDictionaryClass = true;
                if (dxfAsciiNameEquals(cls.recName, "ACDBPLACEHOLDER")
                    && dxfAsciiNameEquals(cls.className, "AcDbPlaceHolder")
                    && cls.entityFlag == 0)
                    hasPlaceholderClass = true;
            }
            if (!hasDictionaryClass || !hasPlaceholderClass) return false;
        }
        return true;
    }

    bool addPlotClass(std::vector<DRW_Class>& outputClasses, const char* requested, std::string* recordName) {
        DRW_Class candidate;
        if (!out.dxfClassForRecordName(requested, candidate)) return false;
        const auto wanted = dxfSymbolNameKey(candidate.className);
        for (auto& existing : outputClasses) {
            const auto name = dxfSymbolNameKey(existing.recName);
            if (dxfSymbolNameKey(existing.className) != wanted) {
                if (name == dxfSymbolNameKey(candidate.recName)) return false;
                continue;
            }
            if ((wanted == "ACDBDICTIONARYWITHDEFAULT"
                 && name != "ACDBDICTIONARYWDFLT" && name != "DICTIONARYWDFLT")
                || (wanted == "ACDBPLACEHOLDER" && name != "ACDBPLACEHOLDER")
                || existing.entityFlag != 0
                || existing.instanceCount == std::numeric_limits<int>::max())
                return false;
            ++existing.instanceCount;
            if (recordName) *recordName = existing.recName;
            return true;
        }
        candidate.instanceCount = 1;
        if (recordName) *recordName = candidate.recName;
        outputClasses.push_back(std::move(candidate));
        return true;
    }

    bool planDefaultPlotStyle(std::vector<DRW_Class>& outputClasses) {
        if (out.version <= DRW::AC1014 || hasCallerPlotStyle)
            return true;
        // Never replace an unprojected source plot style with the generated default.
        if (out.m_generatedNodSource) {
            for (const auto& entry : out.m_generatedNodSource->m_entries)
                if (dxfSymbolNameKey(entry.m_name) == "ACAD_PLOTSTYLENAME")
                    return false;
        }
        try {
            for (const auto& entry : out.m_rootDictEntries) {
                std::uint64_t handle = 0;
                if (!parseRawDxfHandleLexeme(entry.second, handle)
                    || handle == 0u || handle > std::numeric_limits<std::uint32_t>::max())
                    return false;
                out.m_handleAllocator->reserveForWrite(static_cast<std::uint32_t>(handle));
            }
            for (const auto& dictionary : out.m_namedDictObjects) {
                const auto handle = out.remapObjectHandle(dictionary.handle);
                if (handle != 0u)
                    out.m_handleAllocator->reserveForWrite(handle);
            }
            if (!out.m_handleAllocator->isUnavailable(0xEu)
                && !out.m_handleAllocator->isUnavailable(0xFu)) {
                out.m_dxfDefaultPlotDictionary = 0xEu;
                out.m_dxfDefaultPlotPlaceholder = 0xFu;
                out.m_handleAllocator->reserveForWrite(0xEu);
                out.m_handleAllocator->reserveForWrite(0xFu);
            } else if (!out.allocateDxfHandle(out.m_dxfDefaultPlotDictionary)
                       || !out.allocateDxfHandle(out.m_dxfDefaultPlotPlaceholder)) {
                return false;
            }
            outputClasses = out.m_dxfClasses;
            if (!addPlotClass(outputClasses, "ACDBDICTIONARYWDFLT", &out.m_dxfDefaultPlotDictionaryRecord)
                || !addPlotClass(outputClasses, "ACDBPLACEHOLDER", nullptr))
                return false;
            std::size_t classBytes = 0u;
            if (!out.estimateDxfClassMetadataRetainedBytes(outputClasses, DRW::kMaxDxfBinaryPayloadBytes, classBytes))
                return false;
            enablePlotInventory();
        } catch (...) {
            return false;
        }
        return true;
    }

    bool prepareHeader(DRW_Header& header) {
        stage = "HEADER callback/validation";
        out.iface->writeHeader(header);
        bool hasHeaderMaterial = false;
        if (!header.getDxfMaterialReferenceHandle(headerMaterial, hasHeaderMaterial)
            || !header.canWriteDxfHeaderInitialPreflight(out.version)
            || !header.canWriteDxfMaterialReference(out.version)
            || !header.canWriteDxfHeaderStructure()
            || !header.canWriteDxfUnknownHeaderVariables()
            || !header.canWriteDxfLinetypeScale()
            || !header.canWriteDxfCeltscale()
            || !header.canWriteDxfPsltscale()
            || !header.canWriteDxfMsltscale(out.version)
            || !header.canWriteDxfMeasurement()
            || !header.canWriteDxfUcsBaseVariables()
            || !header.canWriteDxfDimensionVariables(out.version)
            || !header.canWriteDxfVisualStyleReferences(out.version)
            || !header.canWriteDxfCustomProperties(out.version)
            || !header.canWriteDxfRequiredVersions(out.version)
            || !header.canWriteDxfPlotStyleId(out.version))
            return false;
        if (out.version <= DRW::AC1009) {
            int pellipse = 0;
            bool present = false;
            if (!header.getDxfHeaderIntegerValue("$PELLIPSE", 70, pellipse, present)
                || (present && !out.leaveOutUnsupportedDxfWrite("PELLIPSE")))
                return false;
        }
        needsHeaderMaterialInventory = hasHeaderMaterial && headerMaterial != 0u;
        if (needsHeaderMaterialInventory) {
            headerMaterial = out.remapObjectHandle(headerMaterial);
            if (!headerMaterial)
                return false;
            const char* key = header.vars.find("$CMATERIAL") != header.vars.end()
                ? "$CMATERIAL" : "CMATERIAL";
            header.addStr(key, out.toHexStr(headerMaterial), 347);
            // Inventory the physical target for this attempt only.
            if (!out.m_dxfWriteRecordInventoryEnabled && out.m_dxfDefaultPlotDictionary == 0u)
                writer->setRecordInventoryEnabled(true, out.m_dxfWriteRecordInventoryLimit);
        }
        stage = "GROUP source-identity planning";
        return out.version <= DRW::AC1009 || out.planDxfGroupHandles();
    }

    bool headerSection(DRW_Header& header) {
        if (!out.m_dxfHeaderWriteInspector && !out.m_dxfStagedOutputAuthentication) {
            header.write(writer, out.version);
            return !failed();
        }
        const auto parent = stream.tellp();
        if (parent == std::streampos(-1))
            return false;
        RecordStateScope state(out);
        DxfWriterRecordScope record(*writer);
        header.write(writer, out.version);
        if (failed())
            return false;
        auto seed = header.m_handseedValueOffset;
        if (seed != std::streampos(-1)) {
            const auto base = static_cast<std::streamoff>(parent);
            const auto relative = static_cast<std::streamoff>(seed);
            if (base < 0 || relative < 0 || base > (std::numeric_limits<std::streamoff>::max)() - relative)
                return false;
            seed = std::streampos(base + relative);
        }
        if (!out.commitDxfWriteSection(record, [this](std::string_view bytes) {
                return out.inspectDxfWriteSection(out.m_dxfHeaderWriteInspector, bytes);
            }))
            return false;
        header.m_handseedValueOffset = seed;
        state.commit();
        return true;
    }

    bool classSection(const std::vector<DRW_Class>& outputClasses) {
        DxfWriterRecordScope record(*writer);
        const auto& classes = out.m_dxfDefaultPlotDictionary ? outputClasses : out.m_dxfClasses;
        for (const auto& cls : classes)
            if (!cls.write(writer.get(), out.version) || writer->hasWriteError())
                return false;
        return out.commitDxfWriteSection(record, [](std::string_view) { return true; });
    }

    bool entitySection() {
        if (!out.m_dxfEntitySectionsWriteInspector && !out.m_dxfStagedOutputAuthentication) {
            out.iface->writeEntities();
            return true;
        }
        RecordStateScope state(out);
        DxfWriterRecordScope record(*writer);
        out.iface->writeEntities();
        const auto inspect = [this](std::string_view bytes) {
            if (!out.m_dxfEntitySectionsWriteInspector)
                return true;
            return out.inspectDxfWriteSection([this](const auto& view) {
                return out.m_dxfEntitySectionsWriteInspector(view, "ENTITIES");
            }, bytes);
        };
        if (failed() || !out.commitDxfWriteSection(record, inspect))
            return false;
        state.commit();
        return true;
    }

    bool beginSection(const char* name) {
        return out.writeRequiredString(0, "SECTION") && out.writeRequiredString(2, name);
    }

    bool endSection() { return out.writeRequiredString(0, "ENDSEC"); }

    bool emitSections(DRW_Header& header, DRW::Version requested, const std::vector<DRW_Class>& outputClasses) {
        stage = "HEADER emission";
        if (!out.writeRequiredString(0, "SECTION") || !headerSection(header) || !endSection())
            return false;
        if (requested > DRW::AC1009) {
            stage = "CLASSES emission";
            if (!beginSection("CLASSES") || !classSection(outputClasses) || !endSection())
                return false;
        }
        if (!beginSection("TABLES"))
            return false;
        stage = "TABLES preflight";
        if (!out.writeTables(&stage) || failed() || !endSection() || !beginSection("BLOCKS"))
            return false;
        stage = "BLOCKS emission";
        if (!out.writeBlocks() || failed() || !endSection() || !beginSection("ENTITIES"))
            return false;
        stage = "ENTITIES callbacks";
        if (!entitySection() || failed() || !endSection())
            return false;
        if (out.version > DRW::AC1009) {
            if (!beginSection("OBJECTS"))
                return false;
            stage = "OBJECTS emission";
            if (!out.writeObjects() || writer->hasWriteError() || !endSection())
                return false;
        }
        stage = "raw DXF section replay";
        if ((out.m_dxfNoRawSectionsSelected && !out.m_rawDxfSections.empty()) || !out.preflightRawDxfSections())
            return false;
        if (out.m_dxfNoRawSectionsSelected)
            out.m_dxfNoRawSectionsObserved = true;
        for (const auto& section : out.m_rawDxfSections)
            if (!out.writeRawDxfSection(section) || writer->hasWriteError())
                return false;
        stage = "XDATA APPID validation";
        if (!out.validateDxfXdataAppIdRegistrations())
            return false;
        stage = "EOF emission";
        return out.writeRequiredString(0, "EOF");
    }

    bool patchHandseed(const DRW_Header& header) {
        // Use the larger of the 32-bit allocator and the raw 64-bit record census.
        if (header.m_handseedValueOffset == std::streampos(-1))
            return !out.m_dxfStagedOutputAuthentication && !writer->hasWideRecordOwner()
                && writer->largestEmittedRecordHandle() <= std::numeric_limits<std::uint32_t>::max();
        stage = "$HANDSEED backpatch";
        const std::uint64_t largest = writer->largestEmittedRecordHandle();
        if (writer->hasWideRecordOwner() || largest == UINT64_MAX)
            return false;
        const auto seed = std::max<std::uint64_t>(out.highWaterHandle(), largest + 1u);
        char buf[DRW_Header::kHandseedFieldWidth + 1];
        snprintf(buf, sizeof(buf), "%0*llX",
                 DRW_Header::kHandseedFieldWidth,
                 static_cast<unsigned long long>(seed));
        std::streampos resume = stream.tellp();
        if (resume == std::streampos(-1))
            return false;
        stream.seekp(header.m_handseedValueOffset);
        if (!stream.good())
            return false;
        stream.write(buf, DRW_Header::kHandseedFieldWidth);
        if (!stream.good())
            return false;
        stream.seekp(resume);
        if (!stream.good())
            return false;
        if (!out.m_dxfStagedOutputAuthentication)
            return true;
        const auto offset = static_cast<std::streamoff>(header.m_handseedValueOffset);
        return offset >= 0 && output.verifyRange(offset, std::string_view(buf, DRW_Header::kHandseedFieldWidth));
    }

    bool checkInventory() {
        stage = "file flush";
        stream.flush();
        if (!stream.good() || failed())
            return false;
        stage = "write inventory finalization";
        const auto dictionary = out.m_dxfCallerPlotDictionaryTarget;
        const auto placeholder = out.m_dxfCallerPlotPlaceholderTarget;
        if ((out.m_dxfWriteRecordInventoryEnabled || needsHeaderMaterialInventory
             || out.m_dxfDefaultPlotDictionary || dictionary) && !writer->finalizeRecordInventory())
            return false;
        if (dictionary && (!out.m_dxfCallerPlotDictionaryWritten || !out.m_dxfCallerPlotPlaceholderWritten
            || out.remapObjectHandle(out.m_dxfCallerPlotDictionarySource) != dictionary
            || out.remapObjectHandle(out.m_dxfCallerPlotPlaceholderSource) != placeholder
            || (!out.dxfWriteRecordHasIdentity(dictionary, "DICTIONARYWDFLT", "OBJECTS")
                && !out.dxfWriteRecordHasIdentity(dictionary, "ACDBDICTIONARYWDFLT", "OBJECTS"))
            || !out.dxfWriteRecordHasOwner(dictionary, 0xCu)
            || !out.dxfWriteRecordHasIdentity(placeholder, "ACDBPLACEHOLDER", "OBJECTS")
            || !out.dxfWriteRecordHasOwner(placeholder, dictionary)))
            return false;
        for (const auto reactor : out.m_dxfCallerPlotReactorTargets)
            if (!reactor || writer->recordHandleCount(reactor) != 1u)
                return false;
        return !needsHeaderMaterialInventory || out.dxfWriteRecordHasIdentity(headerMaterial, "MATERIAL", "OBJECTS");
    }

    bool abortPublication() {
        output.abort();
        writer.reset();
        out.m_writeError = true;
        return out.setError(DRW::BAD_OPEN);
    }

    bool publish(DRW_StagedFileVerifier verifier, void* context) {
        // Keep the finalizing guard active through publication and exception handling.
        out.m_dxfWriteFinalizing = true;
        stage = "consumer finalization callback";
        const bool accepted = out.iface->finalizeDxfWrite();
        if (!accepted || out.m_writeError
            || (out.m_dxfNoRawSectionsSelected
                && (!out.m_dxfNoRawSectionsObserved || !out.m_rawDxfSections.empty()))) {
            out.recordOperationDiagnostic(
                DRW::OperationPhase::Callback, DRW::OperationCause::WriteFailure,
                "dxf-finalize-rejected", "the consumer did not accept the completed DXF write");
            return abortPublication();
        }
        stage = "atomic output commit";
        const bool committed = verifier
            ? output.commitVerified(verifier, context)
            : output.commit();
        if (!committed) {
            out.recordOperationDiagnostic(
                verifier ? DRW::OperationPhase::Validation
                         : DRW::OperationPhase::Commit,
                verifier ? DRW::OperationCause::ValidationFailure
                         : DRW::OperationCause::CommitFailure,
                verifier ? "staged-output-verification-failed" : "commit-failure",
                verifier
                    ? "staged DXF verification or atomic publication failed"
                    : "DXF output could not be published");
            return abortPublication();
        }
        writer.reset();
        return true;
    }
};

bool dxfRW::writeImpl(DRW_Interface *interface_, DRW::Version ver, bool bin,
                      DRW_StagedFileVerifier verifier, void* context) {
    WholeOperationScope operation(*this);
    if (!operation.admitted())
        return false;
    const char* outputStage = "DXF write setup";
    const auto callbackException = [&](const std::exception* exception) {
        writer.reset();
        m_writeError = true;
        char message[128];
        if (exception)
            snprintf(message, sizeof(message), "exception during %.48s: %.56s", outputStage, exception->what());
        else
            snprintf(message, sizeof(message), "an exception escaped during %.96s", outputStage);
        recordOperationDiagnostic(DRW::OperationPhase::Callback, DRW::OperationCause::CallbackException,
                                  "callback-exception", message);
        setError(DRW::BAD_OPEN);
        return false;
    };
    try {
        WriteAttemptScope attempt(*this);
        beginOperationDiagnostic(DRW::OperationKind::Write);
        if (!isSupportedDxfWriteVersion(ver))
            return setError(DRW::BAD_VERSION);
        if (!interface_)
            return setError(DRW::BAD_UNKNOWN);
        if (m_reservationFailureGeneration != m_consumedReservationFailureGeneration) {
            m_consumedReservationFailureGeneration = m_reservationFailureGeneration;
            recordOperationDiagnostic(
                DRW::OperationPhase::Allocation,
                DRW::OperationCause::ResourceLimit,
                "handle-reservation", "a reserved DXF handle could not be allocated");
            return setError(DRW::BAD_OPEN);
        }
        resetDxfWriteSession();
        version = ver;
        binFile = bin;
        iface = interface_;
        if (!WriteAttemptScope::File::validateInputs(*this))
            return false;

        // Avoid Windows text translation of offsets used for staging and the
        // HANDSEED patch. The ASCII writer emits platform line endings.
        DwgDxfOutputTransaction output(fileName, std::ios::binary);
        if (!output.open()) {
            m_writeError = true;
            return setError(DRW::BAD_OPEN);
        }
        struct StagedRangeVerifierScope {
            DxfStagedRangeVerifier& verifier;
            ~StagedRangeVerifierScope() { verifier = {}; }
        } stagedRangeVerifierScope{m_dxfStagedRangeVerifier};
        if (m_dxfStagedOutputAuthentication) {
            m_dxfStagedRangeVerifier = [&output](std::streamoff offset,
                                                 std::string_view bytes) {
                return output.verifyRange(offset, bytes);
            };
            if (!m_rawDxfSections.empty())
                return setError(DRW::BAD_OPEN);
        }
        WriteAttemptScope::File file{*this, output, outputStage};
        if (!file.startWriter())
            return file.failWrite();
        std::vector<DRW_Class> outputClasses;
        if (!file.planDefaultPlotStyle(outputClasses))
            return file.failWrite();
        if (version > DRW::AC1009) {
            // HEADER and DIMSTYLE can reference the later BLOCK_RECORD table.
            RecordStateScope blockRecordState(*this);
            outputStage = "BLOCK_RECORD planning callbacks";
            m_collectingBlockRecords = true;
            iface->writeBlockRecords();
            m_collectingBlockRecords = false;
            if (file.failed() || !planSourceBlockRecordHandles())
                return file.failWrite();
            blockRecordState.commit();
        }
        DRW_Header header;
        if (!file.prepareHeader(header) || !file.emitSections(header, ver, outputClasses)
            || !file.patchHandseed(header) || !file.checkInventory())
            return file.failWrite();
        if (!file.publish(verifier, context))
            return false;
        attempt.commit();
        return true;
    } catch (const std::bad_alloc&) {
        writer.reset();
        m_writeError = true;
        recordOperationDiagnostic(DRW::OperationPhase::Allocation,
                                  DRW::OperationCause::ResourceLimit,
                                  "allocation-failure",
                                  "memory allocation failed during DXF write");
        setError(DRW::BAD_OPEN);
        return false;
    } catch (const std::exception& exception) {
        return callbackException(&exception);
    } catch (...) {
        return callbackException(nullptr);
    }
}

void dxfRW::seedReservedDxf() {
    // Fixed structural code-5 handles the codec writes as literals (see
    // writeTables/writeBlocks/writeBlockRecord/writeObjects). These DIFFER from
    // the DWG seedReserved() set — they are the DXF codec's own canonical values
    // and stay verbatim. Reserving them up front lets m_handleAllocator.next()
    // skip them while preserving FIRSTHANDLE (0x30) as the first minted handle.
    static const std::uint32_t fixed[] = {
        0x1,   // BLOCK_RECORD table head
        0x2,   // LAYER table head
        0x3,   // STYLE table head
        0x5,   // LTYPE table head
        0x6,   // VIEW table head
        0x7,   // UCS table head
        0x8,   // VPORT table head
        0x9,   // APPID table head
        0xA,   // DIMSTYLE table head
        0xC,   // NamedObjectsDictionary (root dict)
        0xD,   // ACAD_GROUP dictionary
        0x10,  // LAYER "0"
        0x12,  // APPID "ACAD"
        0x14,  // LTYPE "ByBlock"
        0x15,  // LTYPE "ByLayer"
        0x16,  // LTYPE "Continuous"
        0x1C,  // BLOCK "*Paper_Space"
        0x1D,  // ENDBLK "*Paper_Space"
        0x1E,  // BLOCK_RECORD "*Paper_Space"
        0x1F,  // BLOCK_RECORD "*Model_Space"
        0x20,  // BLOCK "*Model_Space"
        0x21,  // ENDBLK "*Model_Space"
    };
    for (std::uint32_t h : fixed)
        m_handleAllocator->reserve(h);
}

bool dxfRW::writeRequiredString(int code, const std::string& value) {
    if (!preflightDxfWrite() || !writer->writeString(code, value)) {
        m_writeError = true;
        return false;
    }
    return true;
}

bool dxfRW::preflightDxfWrite() noexcept {
    const auto* lightListScope = findLightListResolver(this);
    if ((lightListScope && (lightListScope->resolving || lightListScope->failed))
        || lightPreviewResolverActive(this) || m_dxfWriteInspecting || m_dxfWriteFinalizing || m_writeError || writer == nullptr || writer->hasWriteError()) {
        m_writeError = true;
        return false;
    }
    // The writer owns the profile admitted at write entry. Callback setters
    // select later operations; do not change widths partway through a file.
    // Direct record probes without a whole-file attempt retain their existing
    // configured-profile setup; they have no admitted operation to snapshot.
    if (!m_dxfWriteAttemptActive)
        writer->setClassifierProfile(m_useTargetLegacyClassifier
            ? DxfClassifierProfile::LibreCadMasterLegacy
            : DxfClassifierProfile::StandaloneSafe);
    return true;
}

bool dxfRW::preflightEntity(const DRW_Entity *ent) {
    if (!preflightDxfWrite() || ent == nullptr) {
        m_writeError = true;
        return false;
    }
    // Do not let a public tag mutation route the source-only column carrier
    // through an inherited POINT/LINE/TEXT writer and discard its payload.
    if (dynamic_cast<const DRW_MTextLegacyColumns*>(ent) != nullptr)
        return rejectDxfWriteWithReason("MTEXT", "legacy column source has no qualified serializer");
    if (!isValidDxfEntityFields(*ent)) {
        m_writeError = true;
        return false;
    }
    // R12 LINE has no per-entity linetype scale or visibility field in the
    // versioned DXF profile. Refuse to silently discard either property.
    if (version == DRW::AC1009 && ent->eType == DRW::LINE
        && dynamic_cast<const DRW_Line*>(ent) != nullptr
        && (ent->ltypeScale != 1.0 || !ent->visible))
        return rejectDxfWriteWithReason("LINE", "R12 cannot represent nondefault linetype scale or visibility");
    // Older DXF versions cannot retain a CIRCLE's explicit truecolor.
    if (version < DRW::AC1018 && ent->eType == DRW::CIRCLE
        && dynamic_cast<const DRW_Circle*>(ent) != nullptr
        && ent->color24 >= 0)
        return rejectDxfWriteWithReason("CIRCLE", "DXF before R2004 cannot represent truecolor");
    // Preserve explicit POINT alpha instead of dropping group 440 in the
    // older output profile. ByLayer and ByBlock keep their existing paths.
    std::uint32_t pointTransparency = 0;
    if (version < DRW::AC1018 && ent->eType == DRW::POINT
        && dynamic_cast<const DRW_Point*>(ent) != nullptr
        && DRW_Transparency::toDxfGroup440(ent->transparency, pointTransparency)
        && (pointTransparency & DRW_Transparency::kTypeMask)
               == DRW_Transparency::kDxfAlphaType)
        return rejectDxfWriteWithReason("POINT", "explicit transparency is not retained for this DXF target");
    if (hasTypedProxyGraphics(*ent)
        && ent->proxyGraphicsProvenance().replayAuthorized
        && !canReplayTypedProxyGraphics(
            *ent, version, writer->getCodePage(), this)) {
        m_writeError = true;
        recordOperationDiagnostic(
            DRW::OperationPhase::Validation,
            DRW::OperationCause::ValidationFailure,
            "typed-proxy-graphics-not-replayable",
            "authorized proxy cache has an unsupported source/target profile, count, or resource-dependent chunk");
        return false;
    }
    if (version >= DRW::AC1014 && !isValidDxfAppData(ent->appData)) {
        m_writeError = true;
        return false;
    }
    if (const auto* dimension = dynamic_cast<const DRW_Dimension*>(ent)) {
        const DRW_Coord scale = dimension->getAnonymousBlockScale();
        const double rotation = dimension->getAnonymousBlockRotation();
        if (!std::isfinite(scale.x) || !std::isfinite(scale.y)
            || !std::isfinite(scale.z) || !std::isfinite(rotation)) {
            m_writeError = true;
            recordOperationDiagnostic(
                DRW::OperationPhase::Validation,
                DRW::OperationCause::ValidationFailure,
                "dimension-picture-placement-nonfinite",
                "DIMENSION anonymous-block scale and rotation must be finite");
            return false;
        }
        if (scale.x != 1.0 || scale.y != 1.0 || scale.z != 1.0
            || rotation != 0.0) {
            m_writeError = true;
            recordOperationDiagnostic(
                DRW::OperationPhase::Validation,
                DRW::OperationCause::ValidationFailure,
                "dimension-picture-placement-unrepresented",
                "DXF DIMENSION has no documented mapping for non-default DWG anonymous-block placement");
            return false;
        }
    }
    return true;
}

bool dxfRW::writeEntityReferenceGroups(const DRW_Entity *ent) {
    if (ent == nullptr || !preflightDxfWrite())
        return false;

    const bool hasReactorsAppGroup =
        drw_detail::hasDxfAppReferenceGroup(ent->appData, 330);
    const bool hasXDictionaryAppGroup =
        drw_detail::hasDxfAppReferenceGroup(ent->appData, 360);

    std::vector<std::uint32_t> reactors;
    if (!ent->reactorHandles.empty() && !hasReactorsAppGroup) {
        if (!DRW::reserve(reactors,
                          static_cast<int>(ent->reactorHandles.size()))) {
            m_writeError = true;
            return false;
        }
        for (const std::uint32_t source : ent->reactorHandles) {
            if (source == 0u) {
                m_writeError = true;
                return false;
            }
            const std::uint32_t emitted = m_referenceResolver
                ? resolveReference(source) : remapObjectHandle(source);
            if (!m_referenceResolver && emitted == 0u) {
                m_writeError = true;
                return false;
            }
            if (emitted != 0u)
                reactors.push_back(emitted);
        }
    }
    const std::uint32_t sourceXDictionary = ent->xDictHandle;
    std::uint32_t emittedXDictionary = 0u;
    if (sourceXDictionary != 0u && !hasXDictionaryAppGroup) {
        emittedXDictionary = m_referenceResolver
            ? resolveReference(sourceXDictionary)
            : remapObjectHandle(sourceXDictionary);
        if (!m_referenceResolver && emittedXDictionary == 0u) {
            m_writeError = true;
            return false;
        }
    }

    if (!reactors.empty()) {
        writer->writeString(102, "{ACAD_REACTORS");
        for (const std::uint32_t reactor : reactors)
            writer->writeString(330, toHexStr(reactor));
        writer->writeString(102, "}");
    }
    if (emittedXDictionary != 0u) {
        writer->writeString(102, "{ACAD_XDICTIONARY");
        writer->writeString(360, toHexStr(emittedXDictionary));
        writer->writeString(102, "}");
    }
    return !writer->hasWriteError();
}

void dxfRW::rejectDxfClassesInput() noexcept {
    std::vector<DRW_Class>().swap(m_dxfClasses);
    m_dxfClassesFrozen = false;
    m_dxfClassesInputRejected = true;
    if (m_dxfWriteAttemptActive)
        m_writeError = true;
}

bool dxfRW::estimateDxfClassMetadataRetainedBytes(
        const std::vector<DRW_Class>& classes, std::size_t byteLimit,
        std::size_t& estimate) noexcept {
    estimate = 0u;
    if (classes.size() > kMaxDxfClassEntries
        || classes.size() > byteLimit / sizeof(DRW_Class))
        return false;
    estimate = classes.size() * sizeof(DRW_Class);
    const auto addText = [byteLimit, &estimate](
            const std::string& value) noexcept {
        if (estimate > byteLimit || value.size() >= byteLimit
            || value.size() + 1u > byteLimit - estimate)
            return false;
        estimate += value.size() + 1u;
        return true;
    };
    for (const DRW_Class& cls : classes) {
        if (!addText(cls.recName) || !addText(cls.className)
            || !addText(cls.appName))
            return false;
    }
    return true;
}

void dxfRW::setDxfClasses(const std::vector<DRW_Class>& classes) {
    if (!preflightDxfSetup())
        return;
    // Class metadata is immutable once a write has reached its CLASSES
    // section. The writer is reset after each attempt, so callers can replace
    // the persistent input before the next write.
    if (writer != nullptr && m_dxfClassesFrozen) {
        m_writeError = true;
        return;
    }
    std::size_t estimate = 0u;
    if (!estimateDxfClassMetadataRetainedBytes(
            classes, DRW::kMaxDxfBinaryPayloadBytes, estimate)) {
        rejectDxfClassesInput();
        return;
    }
    try {
        std::vector<DRW_Class> copied = classes;
        m_dxfClasses.swap(copied);
    } catch (...) {
        rejectDxfClassesInput();
        return;
    }
    m_dxfClassesInputRejected = false;
    m_dxfClassesFrozen = false;
}

void dxfRW::setDxfClasses(std::vector<DRW_Class>&& classes) {
    if (!preflightDxfSetup())
        return;
    if (writer != nullptr && m_dxfClassesFrozen) {
        m_writeError = true;
        return;
    }
    std::size_t estimate = 0u;
    if (!estimateDxfClassMetadataRetainedBytes(
            classes, DRW::kMaxDxfBinaryPayloadBytes, estimate)) {
        rejectDxfClassesInput();
        return;
    }
    m_dxfClasses = std::move(classes);
    m_dxfClassesInputRejected = false;
    m_dxfClassesFrozen = false;
}

bool dxfRW::dxfWriteClassMatches(const DRW_Class& expected) const noexcept {
    if (writer == nullptr || !m_dxfClassesFrozen || m_writeError)
        return false;
    return std::any_of(m_dxfClasses.begin(), m_dxfClasses.end(),
        [&expected](const DRW_Class& actual) {
            return actual.recName == expected.recName
                && actual.className == expected.className
                && actual.appName == expected.appName
                && actual.proxyFlag == expected.proxyFlag
                && actual.instanceCount == expected.instanceCount
                && actual.wasaProxyFlag == expected.wasaProxyFlag
                && actual.entityFlag == expected.entityFlag;
        });
}

bool dxfRW::preflightDxfClasses() {
    // R12 has no CLASSES section; retain the supplied metadata for a later
    // version rather than rejecting an otherwise valid legacy export.
    if (version <= DRW::AC1009) {
        m_dxfClassesFrozen = false;
        return true;
    }
    static_assert(kMaxDxfClassEntries == DRW::kMaxDxfClasses,
                  "DXF CLASS setter and parser limits must agree");
    std::size_t estimate = 0u;
    if (m_dxfClassesInputRejected
        || !estimateDxfClassMetadataRetainedBytes(
            m_dxfClasses, DRW::kMaxDxfBinaryPayloadBytes, estimate)) {
        m_writeError = true;
        return false;
    }

    std::unordered_set<std::string> recordNames;
    std::unordered_set<std::string> classNames;
    try {
        recordNames.reserve(m_dxfClasses.size());
        classNames.reserve(m_dxfClasses.size());
        for (const DRW_Class& cls : m_dxfClasses) {
            if (!isSafeDxfClassMetadata(cls)) {
                m_writeError = true;
                return false;
            }
            if (!cls.recName.empty()
                && !recordNames.insert(dxfSymbolNameKey(cls.recName)).second) {
                m_writeError = true;
                return false;
            }
            if (!classNames.insert(dxfSymbolNameKey(cls.className)).second) {
                m_writeError = true;
                return false;
            }
        }
    } catch (...) {
        m_writeError = true;
        return false;
    }
    m_dxfClassesFrozen = true;
    return true;
}

bool dxfRW::rejectUnsupportedDxfWrite(const char* recordName) noexcept {
    return rejectDxfWriteWithReason(recordName,
                                    "not in this DXF version");
}

bool dxfRW::leaveOutUnsupportedDxfWrite(const char* recordName) noexcept {
    if (!m_dxfWriteAttemptActive || recordName == nullptr) {
        m_writeError = true;
        return false;
    }
    try {
        const std::string label = std::string(recordName)
            + " (not in this DXF version)";
        std::size_t& count = m_leftOut[label];
        if (count != std::numeric_limits<std::size_t>::max())
            ++count;
        return true;
    } catch (...) {
        m_writeError = true;
        return false;
    }
}
