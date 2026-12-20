#include <cstdio>
#include <cstdint>
#include <algorithm>
#include <array>
#include <cmath>
#include <cctype>
#include <chrono>
#include <cstring>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <limits>
#include <memory>
#include <map>
#include <iomanip>
#include <sstream>
#include <string>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "drw_entities.h"
#include "drw_acis.h"
#include "drw_header.h"
#include "../dxf_entity_identity_test_helpers.h"
#include "../lc3_compat_check.cpp"
#include "dwg2dxf/dx_iface.h"
#include "dwg2dxf/dx_standard_output.h"
#include "dwg2dxf/dx_dwg_class_section_wire.h"
#include "libdwgr.h"
#include "libdxfrw.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/dwgutil.h"
#include "intern/dwg_fixed_handles.h"
#include "intern/dwgreader.h"
#include "intern/dwgreader21.h"
#include "intern/dwgreader18.h"
#include "intern/dwgobjectframe.h"
#include "intern/dwg_body.h"
#include "intern/dwghatchboundary.h"
#include "intern/dwgwriter15.h"
#include "intern/dwgwriter21.h"
#include "intern/dwgwriterlayoutvalidation.h"
#include "../nonfinite_dwg_line_wire.h"
#include "intern/dwgwriter24.h"
#include "intern/dwgwriter27.h"
#include "intern/dwgwriter32.h"
#include "intern/dxfreader.h"
#include "intern/dxfwriter.h"
#include "intern/dxfreader.h"
#include "../generated_raw_dwg_object.h"
#include "../ltype_string_area_test_helpers.h"
#include "../xrecord_test_helpers.h"
#include "../test_scratch.h"

bool runModelerDxfWriterMatrix(const std::filesystem::path& parent, bool keepOutputs);
bool runModelerBlockCensusTests();
bool runModelerBlockCodecTests(const std::filesystem::path& parent, bool keep);
bool writeModelerBlockFile(const std::filesystem::path& path, bool binary);
bool verifyModelerBlockFile(const std::filesystem::path& path);
bool writeModelerBlockMissingTargetFile(const std::filesystem::path& path, bool binary);
bool runModelerBlockFailureTests(const std::filesystem::path& parent, bool keep);
bool runHatchReferenceTests(const std::filesystem::path& parent, bool keepOutputs);
bool runHatchAdmissionTests(const std::filesystem::path& parent);
bool runHatchAdapterTests(const std::filesystem::path& parent);
bool runHatchPublicationTests(const std::filesystem::path& parent);
bool runHatchPixelPresenceTests(const std::filesystem::path& parent);
bool runHatchSameDataTests(const std::filesystem::path& parent);
bool writeHatchReferenceFile(const std::filesystem::path& path, bool binary);
bool verifyHatchReferenceFile(const std::filesystem::path& path);
void drwThrowNextFixedObjectAfterFrameForTest();

// Inspect live per-read cache accounting and mutate only the decoded test
// frame, without changing the original input bytes used by retry.
class DwgReadObservationTestAccess {
public:
    static dwgReader18* live(dwgRW& facade) {
        return dynamic_cast<dwgReader18*>(facade.reader.get());
    }
    static std::size_t attempts(dwgRW& facade) {
        const auto* r=live(facade); return r ? r->m_mlineStylePreviewAttempts : 0u;
    }
    static std::size_t misses(dwgRW& facade) {
        const auto* r=live(facade); return r ? r->m_mlineStylePreviewMisses : 0u;
    }
    static std::size_t accounted(dwgRW& facade) {
        const auto* r=live(facade); return r ? r->m_mlineStylePreviewAccountedBytes : 0u;
    }
    static bool setAccounted(dwgRW& facade, std::size_t value) {
        auto* r=live(facade); if (!r) return false;
        r->m_mlineStylePreviewAccountedBytes=value; return true;
    }
    static bool arithmeticBoundaries() {
        auto total=std::numeric_limits<std::size_t>::max()-3u;
        if (!dwgReader::addMLinePreviewCharge(total,2u,1u)
            || total!=std::numeric_limits<std::size_t>::max()-1u) return false;
        const auto saved=total;
        return !dwgReader::addMLinePreviewCharge(total,2u,1u) && total==saved
            && !dwgReader::addMLinePreviewCharge(total,std::numeric_limits<std::size_t>::max(),2u)
            && total==saved;
    }
    static std::shared_ptr<const DRW_MLineStyle> snapshot(dwgRW& facade,
            std::uint32_t style, std::uint8_t elements) {
        auto* r=live(facade); if (!r || !r->objData) return {};
        const auto section=r->sections.find(secEnum::OBJECTS);
        if (section==r->sections.end() || section->second.size>r->uncompSize) return {};
        dwgBuffer bytes(r->objData.get(),section->second.size,&r->decoder);
        return r->probeMLineStylePreview(&bytes,0xdeadbeefu,style,elements);
    }
    static bool noncontiguous(dwgRW& facade, std::uint32_t style, std::uint8_t elements,
                              const std::filesystem::path& path) {
        auto* r=live(facade); if (!r || !r->objData) return false;
        const auto section=r->sections.find(secEnum::OBJECTS);
        if (section==r->sections.end() || section->second.size>r->uncompSize) return false;
        {
            std::ofstream out(path,std::ios::binary|std::ios::trunc);
            out.write(reinterpret_cast<const char*>(r->objData.get()),
                      static_cast<std::streamsize>(section->second.size));
            if (!out) return false;
        }
        std::ifstream input(path,std::ios::binary);
        if (!input) return false;
        dwgBuffer bytes(&input,&r->decoder);
        if (bytes.backingMemoryIdentity()!=nullptr) return false;
        return static_cast<bool>(r->probeMLineStylePreview(&bytes,0xdeadbeefu,style,elements));
    }
    static bool flipStyleCrc(dwgRW& facade, std::uint32_t handle) {
        auto* r=live(facade); if (!r || !r->objData) return false;
        const auto first=r->ObjectMap.find(handle), deferred=r->objObjectMap.find(handle);
        if ((first==r->ObjectMap.end())==(deferred==r->objObjectMap.end())) return false;
        const auto& object=first!=r->ObjectMap.end() ? first->second : deferred->second;
        const auto section=r->sections.find(secEnum::OBJECTS);
        if (section==r->sections.end() || section->second.size>r->uncompSize) return false;
        dwgBuffer bytes(r->objData.get(),section->second.size,&r->decoder);
        DwgObjectFrame frame;
        if (!frame.readAt(bytes,DRW::AC1024,object.loc)) return false;
        const auto crc=bytes.getPosition()-2u;
        if (crc+1u>=section->second.size) return false;
        r->objData[crc]^=1u;
        return true;
    }
    static bool flipAt(dwgRW& facade, std::size_t offset) {
        auto* r=live(facade);
        if (!r || !r->objData || offset>=r->uncompSize) return false;
        r->objData[offset]^=1u; return true;
    }
    static std::size_t styleCrcOffset(dwgRW& facade, std::uint32_t handle) {
        auto* r=live(facade); if (!r || !r->objData) return 0u;
        const auto first=r->ObjectMap.find(handle), deferred=r->objObjectMap.find(handle);
        if ((first==r->ObjectMap.end())==(deferred==r->objObjectMap.end())) return 0u;
        const auto& object=first!=r->ObjectMap.end() ? first->second : deferred->second;
        const auto section=r->sections.find(secEnum::OBJECTS);
        if (section==r->sections.end() || section->second.size>r->uncompSize) return 0u;
        dwgBuffer bytes(r->objData.get(),section->second.size,&r->decoder);
        DwgObjectFrame frame;
        return frame.readAt(bytes,DRW::AC1024,object.loc) ? bytes.getPosition()-2u : 0u;
    }
    static bool changeStyleName(dwgRW& facade, std::uint32_t handle,
                                const char* from, const char* to) {
        auto* r=live(facade); if (!r || !r->objData) return false;
        const auto first=r->ObjectMap.find(handle), deferred=r->objObjectMap.find(handle);
        if ((first==r->ObjectMap.end())==(deferred==r->objObjectMap.end())) return false;
        const auto& object=first!=r->ObjectMap.end() ? first->second : deferred->second;
        const auto section=r->sections.find(secEnum::OBJECTS);
        if (section==r->sections.end() || section->second.size>r->uncompSize) return false;
        dwgBuffer bytes(r->objData.get(),section->second.size,&r->decoder);
        DwgObjectFrame frame; if (!frame.readAt(bytes,DRW::AC1024,object.loc)) return false;
        const auto crcAt=bytes.getPosition()-2u, start=crcAt-frame.body().size();
        std::vector<std::uint8_t> pattern;
        for (unsigned i=0; from[i]; ++i) {
            if (!to[i]) return false;
            pattern.push_back(static_cast<std::uint8_t>(from[i])); pattern.push_back(0u);
        }
        if (pattern.empty() || std::strlen(from)!=std::strlen(to)) return false;
        std::size_t at=0u, count=0u;
        const auto bit=[](const std::vector<std::uint8_t>& body,std::size_t pos) {
            return (body[pos/8u] >> (7u-pos%8u)) & 1u;
        };
        for (std::size_t pos=0; pos+pattern.size()*8u<=frame.body().size()*8u; ++pos) {
            bool same=true;
            for (std::size_t b=0; b<pattern.size()*8u && same; ++b)
                same=bit(frame.body(),pos+b)==bit(pattern,b);
            if (same) { at=pos; ++count; }
        }
        if (count!=1u) return false;
        for (std::size_t i=0; from[i]; ++i) {
            const auto diff=static_cast<unsigned char>(from[i]^to[i]);
            for (unsigned b=0; b<8u; ++b) if (diff & (0x80u >> b)) {
                const auto pos=at+i*16u+b;
                r->objData[start+pos/8u]^=static_cast<std::uint8_t>(0x80u>>(pos%8u));
            }
        }
        const auto crc=bytes.crc8(0xC0C1,object.loc,static_cast<std::int32_t>(crcAt));
        r->objData[crcAt]=static_cast<std::uint8_t>(crc);
        r->objData[crcAt+1u]=static_cast<std::uint8_t>(crc>>8u);
        DwgObjectFrame verified;
        return verified.readAt(bytes,DRW::AC1024,object.loc);
    }
    static std::string probeName(dwgRW& facade, std::uint32_t style, std::uint8_t elements) {
        auto* r=live(facade); if (!r || !r->objData) return {};
        const auto section=r->sections.find(secEnum::OBJECTS);
        if (section==r->sections.end() || section->second.size>r->uncompSize) return {};
        dwgBuffer bytes(r->objData.get(),section->second.size,&r->decoder);
        const auto result=r->probeMLineStylePreview(&bytes,0xdeadbeefu,style,elements);
        return result ? result->name : std::string();
    }
    static bool probe(dwgRW& facade, std::uint32_t style, std::uint8_t elements) {
        auto* r=live(facade); if (!r || !r->objData) return false;
        const auto section=r->sections.find(secEnum::OBJECTS);
        if (section==r->sections.end() || section->second.size>r->uncompSize) return false;
        dwgBuffer bytes(r->objData.get(),section->second.size,&r->decoder);
        return static_cast<bool>(r->probeMLineStylePreview(&bytes,0xdeadbeefu,style,elements));
    }
};

class DxIfaceStyleResourceTestAccess {
public:
    static bool prepareBoundStyleOutput(const dx_data& imported,
                                        dx_iface& writer,
                                        dx_data& output) {
        if (!imported.m_verifiedXRecordImportToken
            || !imported.m_verifiedStyleResourceSource
            || !imported.dwgReadOutcome.operationSucceeded)
            return false;
        const auto selected = std::find_if(
            imported.textStyles.begin(), imported.textStyles.end(),
            [](const DRW_Textstyle& style) { return style.handle == 0x11u; });
        if (selected == imported.textStyles.end())
            return false;
        output.sourceFormat = dx_source_format::DWG;
        output.sourceVersion = DRW::AC1018;
        output.importGeneration = imported.importGeneration;
        output.dwgReadOutcome.operationSucceeded = true;
        output.m_verifiedXRecordImportToken =
            imported.m_verifiedXRecordImportToken;
        output.m_verifiedStyleResourceSource =
            imported.m_verifiedStyleResourceSource;
        output.m_standardDwgAppIdSources =
            imported.m_standardDwgAppIdSources;
        output.textStyles.push_back(*selected);
        output.appIds = imported.appIds;
        return writer.enableVerifiedStyleResourceSource(0x3u, 0x11u)
            && dx_iface::hasUnchangedVerifiedStyleResourceSource(
                output, 0x3u, 0x11u);
    }
};

class DrwEntityEncodeTestAccess {
public:
    static void markParsedProxyGraphics(DRW_Entity& entity,
                                        DRW::Version version) {
        entity.m_proxyGraphicsProvenance = {
            DRW_ProxyGraphicsOrigin::ParsedDwg,
            DRW_ProxyGraphicsEncoding::DwgBitStream,
            version, "", 0,
            static_cast<std::uint64_t>(entity.proxyGraphics.size()),
            false, false};
    }
};

const std::string& generatedTableProxyCache() {
    static const std::string bytes = std::string(1u, '\x19') + "TABLE"
        + std::string(1u, '\0') + "CACHE";
    return bytes;
}

void writeLiteralDxfLayerZeroTable(dxfWriter& tags) {
    tags.writeString(0, "SECTION"); tags.writeString(2, "TABLES");
    tags.writeString(0, "TABLE"); tags.writeString(2, "LAYER");
    tags.writeString(5, "C0"); tags.writeString(100, "AcDbSymbolTable");
    tags.writeInt16(70, 1);
    tags.writeString(0, "LAYER"); tags.writeString(5, "C1");
    tags.writeString(330, "C0");
    tags.writeString(100, "AcDbSymbolTableRecord");
    tags.writeString(100, "AcDbLayerTableRecord");
    tags.writeString(2, "0"); tags.writeInt16(70, 0);
    tags.writeInt16(62, 7); tags.writeString(6, "CONTINUOUS");
    tags.writeString(0, "ENDTAB"); tags.writeString(0, "ENDSEC");
}

class DxIfaceStandardDwgCaptureTestAccess {
public:
    static std::size_t nameProofs(const dx_iface& iface) { return iface.m_standardDwgOutputNameProofs.size(); }
    static std::size_t outputBytes(const dx_iface& iface) {
        std::size_t bytes = iface.m_standardDwgOutputNameBytes;
        for (const auto& item : iface.m_standardDwgOutputProofs)
            bytes += sizeof(std::pair<const std::uint32_t, dx_iface::StandardDwgOutputProof>)
                + 4u * sizeof(void*) + item.second.references.size() * sizeof(std::uint32_t);
        return bytes;
    }
    static void seedNameBytes(dx_iface& iface, std::size_t bytes) { iface.m_standardDwgOutputNameBytes = bytes; }
    static bool corruptNameProof(dx_iface& iface, bool owner) {
        for (auto& item : iface.m_standardDwgOutputNameProofs) if (item.second.layer) {
            if (owner) ++item.second.table;
            else ++item.second.emitted;
            return true;
        }
        return false;
    }
    // Only the small scratch TABLES stream is changed. Public source rows and
    // the independent writer identity ledger retain their original values.
    static bool rewriteLayerWire(dx_iface& iface, std::uint32_t source, unsigned fault) {
        auto& codec = *iface.dxfW;
        auto* stream = dynamic_cast<std::ostringstream*>(codec.writer->stream());
        if (!stream) return false;
        auto bytes = stream->str();
        const auto output = codec.dxfWriteEmittedSourceTableHandle(source);
        const auto saved = stream->tellp();
        dx_standard_output::InputBuffer buffer(bytes);
        std::istream input(&buffer);
        const std::string page = codec.writer->getCodePage();
        const dxfRW::DxfTablesWriteView view{bytes, codec.getVersion(), codec.binFile, page,
            dxfRW::DxfCompatibilityProfile::StandaloneSafe};
        auto budget = std::make_shared<DxfReadRetainedBudget>(DRW::kMaxDxfBinaryPayloadBytes);
        auto reader = dx_standard_output::readerFor(input, view, budget);
        if (!reader) return false;
        std::string record, table;
        std::uint32_t handle = 0u;
        unsigned depth = 0u;
        while (buffer.position() < bytes.size()) {
            int code = 0;
            if (!reader->readRec(&code)) return false;
            if (code == 0) { record = reader->getStringView(); handle = 0u; depth = 0u; }
            else if (code == 102) {
                const auto marker = reader->getStringView();
                if (!marker.empty() && marker.front() == '{') ++depth;
                else if (marker == "}" && depth != 0u) --depth;
            } else if (depth == 0u) {
                if (record == "TABLE" && code == 2) table = reader->getStringView();
                if (code == 5 && reader->isValidHandleString()) handle = reader->getHandleString();
                const bool field = fault == 12u ? record == "LAYER" && handle == output && code == 330
                    : fault == 13u ? record == "TABLE" && table == "LAYER" && code == 330
                    : fault == 14u ? record == "LAYER" && handle == output && code == 100
                        && reader->getStringView() == "AcDbLayerTableRecord"
                    : record == "LAYER" && handle == output && code == 5;
                if (!field) continue;
                const auto end = buffer.position();
                if (end < 2u) return false;
                const auto offset = fault == 14u ? end - reader->getStringView().size() - 1u : end - 2u;
                bytes[offset] = fault == 14u ? 'X' : bytes[offset] == '0' ? '1' : '0';
                stream->str(std::move(bytes)); stream->seekp(saved);
                return stream->good();
            }
        }
        return false;
    }
    static bool prepare(dx_iface& iface, dx_data& data) {
        return iface.prepareExtensionObjectGraph(&data, true);
    }
    static bool redirectExtensionProof(dx_iface& iface, std::uint32_t source, unsigned fault) {
        auto proof = iface.m_standardDwgOutputProofs.find(source);
        if (proof == iface.m_standardDwgOutputProofs.end() || !iface.dxfW) return false;
        if (fault == 1u) proof->second.extensionDictionary = 0xDEADu;
        else {
            const auto& bindings = iface.dxfW->getWritingContext()->sourceHandleToWrittenObjectMap;
            const auto target = bindings.find(fault == 2u ? 0x700u : DRW::DwgAcadGroupDictionaryHandle);
            if (target == bindings.end()) return false;
            proof->second.extensionDictionary = target->second;
        }
        return true;
    }
    static void injectTextIssues(dx_data& data, std::uint32_t handle, std::uint32_t issues) {
        data.m_standardDwgObjectFrames.at({data.importGeneration, handle}).textDecodeIssues = issues;
    }
    static bool unchanged(const dx_iface& iface) {
        return iface.hasUnchangedStandardDwgObjectSources();
    }
    static bool output(const dx_iface& iface, std::size_t count, bool published) {
        if (iface.m_standardDwgOutputProofs.size() != count) {
            std::cerr << "Output proof count=" << iface.m_standardDwgOutputProofs.size()
                      << " expected=" << count << " observed=" << iface.m_standardDwgOutputObserved << '\n';
            for (const auto& proof : iface.m_standardDwgOutputProofs)
                std::cerr << "Matched source=" << proof.first << '\n';
            if (iface.cData) for (const auto& source : iface.cData->m_standardDwgObjectFrames) {
                const auto* model = source.second.typedBaseline.get();
                if (model) std::cerr << "Source=" << source.first.second << " type=" << source.second.raw.m_objectType
                    << " common=" << static_cast<int>(source.second.raw.m_commonLinkEvidence)
                    << '/' << static_cast<int>(source.second.publication.m_commonLinkEvidence)
                    << " payload=" << source.second.payloadMatched << '/' << source.second.opaquePayload
                    << " appids=" << source.second.appIdDependencies.size()
                    << " layers=" << source.second.layerDependencies.size()
                    << " tail=" << model->hasDwgCommonLinkTail()
                    << " xflag=" << unsigned(model->extensionDictionaryFlag()) << " xdict=" << model->xDictHandle
                    << " textObserved=" << source.second.textDecodeObserved
                    << " textIssues=" << source.second.textDecodeIssues << '\n';
            }
        }
        return iface.m_standardDwgOutputProofs.size() == count
            && iface.m_standardDwgOutputPublished == published
            && (!published || (iface.m_standardDwgOutputInspected && iface.m_standardDwgOutputFinalized));
    }
};

class DwgBlockOwnershipTestAccess {
public:
    static std::pair<std::uint32_t, std::uint32_t> legacyEntityChain(
            const DRW_Block_Record& record) {
        return {record.firstEH, record.lastEH};
    }

    static std::vector<std::uint32_t> ownedEntityHandles(
            const DRW_Block_Record& record) {
        return record.entMap;
    }

    static std::pair<std::uint32_t, std::uint32_t> blockDelimiters(
            const DRW_Block_Record& record) {
        return {record.block, record.endBlock};
    }
};

class DwgBlockRecordXrefWireTestAccess {
public:
    struct CapturedObjectFrame {
        std::uint32_t offset {0u};
        std::uint32_t endOffset {0u};
        std::vector<std::uint8_t> bytes;
    };

    struct OwnedBlockFrameProbe {
        std::uint32_t blockRecordHandle {0u};
        std::array<std::uint32_t, 2> entityHandles{{0u, 0u}};
        std::uint32_t followingEntityHandle {0u};
        std::array<DRW::DwgObjectFrameReceipt, 2> entityReceipts;
        DRW::DwgObjectFrameReceipt blockRecordReceipt;
        DRW::DwgObjectFrameReceipt followingEntityReceipt;
        std::array<CapturedObjectFrame, 2> entityFrames;
        CapturedObjectFrame blockRecordFrame;
        CapturedObjectFrame followingEntityFrame;
        std::vector<std::pair<std::uint32_t, std::uint32_t>> objectMap;
    };

    struct LayoutViewportFrameProbe {
        std::uint32_t blockRecordHandle {0u};
        std::array<std::uint32_t, 2> viewportHandles{{0u, 0u}};
        std::uint32_t followingEntityHandle {0u};
        std::array<DRW::DwgObjectFrameReceipt, 2> viewportReceipts;
        DRW::DwgObjectFrameReceipt blockRecordReceipt;
        DRW::DwgObjectFrameReceipt layoutReceipt;
        DRW::DwgObjectFrameReceipt followingEntityReceipt;
        std::array<CapturedObjectFrame, 2> viewportFrames;
        CapturedObjectFrame blockRecordFrame;
        CapturedObjectFrame layoutFrame;
        CapturedObjectFrame followingEntityFrame;
        std::vector<std::pair<std::uint32_t, std::uint32_t>> objectMap;
    };

    struct LayoutDictionaryFrameProbe {
        std::uint32_t dictionaryHandle {0u};
        std::uint32_t followingEntityHandle {0u};
        DRW::DwgObjectFrameReceipt receipt;
        DRW::DwgObjectFrameReceipt followingEntityReceipt;
        CapturedObjectFrame frame;
        CapturedObjectFrame followingEntityFrame;
        std::vector<DRW::DwgNamedObjectDictionaryEntry> entries;
        std::vector<std::pair<std::uint32_t, std::uint32_t>> objectMap;
    };

    static bool captureObjectFrame(
        dwgWriter15& writer, std::uint32_t handle,
        CapturedObjectFrame& captured);

    static bool checkBuiltInBlockModes(dwgWriter15& writer);

    static bool checkR2007PrimitiveFooters();

    static bool checkR2007Polyline3dFooter();

    static bool checkR2007LwPolylineFooter();

    static bool checkR2007LayerStringBoundaries();

    static bool checkTableEntryAppDataGuards();

    static bool checkR2007GenericControlBoundaries(dwgWriter21& writer);

    static bool checkBlockControlBoundary(dwgWriter15& writer, bool withUser = false);

    static bool emitLayoutDictionaryFrameProbe(
            dwgWriter15& writer, const DRW_Dictionary& dictionary,
            LayoutDictionaryFrameProbe& probe);

    static bool emitOwnedBlockFrameProbe(
        dwgWriter15& writer, OwnedBlockFrameProbe& probe);

    static bool emitLayoutViewportFrameProbe(
            dwgWriter15& writer, DRW_Layout& layout,
            LayoutViewportFrameProbe& probe);

    static bool entityFrameCheckpointIsCompact();

    static bool blockControlUsesEmittedHandleIndex();

    static bool blockDefinitionCheckpointIsCompact();

    static bool facadeEntityRollbackIsBounded();

    static bool fixedObjectFrameAvoidsFullCheckpoint();

    template <typename Writer24, typename Next>
    static bool verifyFixedObjectClassLedger(const Next& next);

    static bool objectTransactionRejectsStaleFrameReceipt();

    static bool imageCompoundWriteVerifiesReactorReceipt();

    static bool polylineFrameBatchRollbackIsBounded();

    static bool insertFrameBatchRollbackIsBounded();

    static bool insertGridWholeFileRetry();

    static bool insertReferenceMembershipIndex();

    static bool emittedObjectHandleIndex();

    static bool userBlockLookupIndex();

    static bool ownerMembershipIndex();

    static bool emitAndCapture(
        dwgWriter15& writer, std::uint32_t handle,
        const std::string& name, const DRW_Coord& basePoint,
        int insUnits, const DwgBlockRecordWriteMetadata& metadata,
        std::vector<std::uint8_t>& body,
        std::uint32_t layoutHandle = 0);

    static bool emitBlockRecordAndCaptureFrame(
        dwgWriter15& writer, std::uint32_t handle, const std::string& name,
        const DRW_Coord& basePoint, int insUnits,
        const DwgBlockRecordWriteMetadata& metadata,
        const std::vector<std::uint32_t>& entityHandles,
        std::uint32_t layoutHandle, std::vector<std::uint8_t>& frameBytes,
        DRW::DwgObjectFrameReceipt& receipt);

    static bool emitLayoutAndCapture(
        dwgWriter15& writer, const DRW_Layout& layout,
        std::vector<std::uint8_t>& frameBytes,
        DRW::DwgObjectFrameReceipt& receipt);

    static bool acceptsBlockRecordLayoutAssociation(dwgWriter15& writer);
};

namespace {
// Standalone selectors can run concurrently with the same checks in the full driver.
class RoundTripScratch {
    std::error_code error;
public:
    explicit RoundTripScratch(const char* stem)
        : path(stem ? libdxfrw_test::reserveTestScratch(std::filesystem::temp_directory_path(), stem, error)
                    : std::filesystem::path{}) {}
    RoundTripScratch(const RoundTripScratch&) = delete;
    RoundTripScratch& operator=(const RoundTripScratch&) = delete;
    ~RoundTripScratch() { if (!path.empty()) std::filesystem::remove_all(path, error); }
    const std::filesystem::path path;
};


class LocalDwgHeaderProbe final : public dwgWriter15 {
public:
    LocalDwgHeaderProbe(DRW_Header *header, DRW::Version version)
        : dwgWriter15(nullptr, header) {
        m_version = version;
    }

    bool writesNamedObjectRootReference() {
        if (!writeDwgHeader())
            return false;
        const auto& occurrences = m_buf.handleOccurrences();
        const auto rootReferences = std::count_if(
            occurrences.cbegin(), occurrences.cend(), [](const auto& item) {
                return item.reference == DRW::DwgNamedObjectsDictionaryHandle;
            });
        return rootReferences == 1u
            && std::any_of(occurrences.cbegin(), occurrences.cend(),
                [](const auto& item) {
                    return item.reference
                            == DRW::DwgNamedObjectsDictionaryHandle
                        && item.code == DRW::DwgHardOwnership;
                });
    }
};

struct Ac1024ClassesIntegrityReceipt {
    bool valid {false};
    bool completeStreams {false};
    bool usedExtendedStringSize {false};
    std::uint32_t recordCount {0};
    std::uint32_t classDataSize {0};
    std::uint32_t bitSize {0};
    std::uint16_t maxClassNumber {0};
    std::uint64_t stringBitSize {0};
    std::size_t declaredCrcOffset {0};
    std::size_t footerCrcOffset {0};
    std::uint16_t storedCrc {0};
    std::uint16_t calculatedCrc {0};
};

std::uint16_t readLe16(const std::vector<std::uint8_t>& bytes,
                       std::size_t offset) {
    return static_cast<std::uint16_t>(bytes[offset])
        | static_cast<std::uint16_t>(bytes[offset + 1]) << 8;
}

std::uint32_t readLe32(const std::vector<std::uint8_t>& bytes,
                       std::size_t offset) {
    return static_cast<std::uint32_t>(bytes[offset])
        | static_cast<std::uint32_t>(bytes[offset + 1]) << 8
        | static_cast<std::uint32_t>(bytes[offset + 2]) << 16
        | static_cast<std::uint32_t>(bytes[offset + 3]) << 24;
}

class IndependentBitReader {
public:
    IndependentBitReader(const std::vector<std::uint8_t>& bytes,
                         std::uint64_t bitOffset)
        : m_bytes{bytes}, m_bitOffset{bitOffset} {}

    bool readBit(std::uint8_t& value) {
        if (m_bitOffset >= static_cast<std::uint64_t>(m_bytes.size()) * 8u)
            return false;
        value = static_cast<std::uint8_t>(
            (m_bytes[static_cast<std::size_t>(m_bitOffset >> 3)]
             >> (7u - static_cast<unsigned>(m_bitOffset & 7u))) & 1u);
        ++m_bitOffset;
        return true;
    }

    bool readRawByte(std::uint8_t& value) {
        value = 0;
        for (int i = 0; i < 8; ++i) {
            std::uint8_t bit = 0;
            if (!readBit(bit))
                return false;
            value = static_cast<std::uint8_t>((value << 1) | bit);
        }
        return true;
    }

    bool readRawShort(std::uint16_t& value) {
        std::uint8_t low = 0;
        std::uint8_t high = 0;
        if (!readRawByte(low) || !readRawByte(high))
            return false;
        value = static_cast<std::uint16_t>(low)
            | static_cast<std::uint16_t>(high) << 8;
        return true;
    }

    bool readRawLong(std::uint32_t& value) {
        value = 0;
        for (unsigned index = 0; index < 4; ++index) {
            std::uint8_t byte = 0;
            if (!readRawByte(byte))
                return false;
            value |= static_cast<std::uint32_t>(byte) << (index * 8u);
        }
        return true;
    }

    bool readBitShort(std::uint16_t& value) {
        std::uint8_t highCode = 0;
        std::uint8_t lowCode = 0;
        if (!readBit(highCode) || !readBit(lowCode))
            return false;
        const std::uint8_t code = static_cast<std::uint8_t>(
            (highCode << 1) | lowCode);
        if (code == 2) {
            value = 0;
            return true;
        }
        if (code == 3) {
            value = 256;
            return true;
        }
        if (code == 1) {
            std::uint8_t byte = 0;
            if (!readRawByte(byte))
                return false;
            value = byte;
            return true;
        }
        return readRawShort(value);
    }

    bool readBitLong(std::uint32_t& value) {
        std::uint8_t highCode = 0;
        std::uint8_t lowCode = 0;
        if (!readBit(highCode) || !readBit(lowCode))
            return false;
        const std::uint8_t code = static_cast<std::uint8_t>(
            (highCode << 1) | lowCode);
        if (code == 0)
            return readRawLong(value);
        if (code == 1) {
            std::uint8_t byte = 0;
            if (!readRawByte(byte))
                return false;
            value = byte;
            return true;
        }
        value = 0;
        return true;
    }

    bool readRawDouble(double& value) {
        std::uint64_t bits = 0;
        for (unsigned index = 0; index < 8; ++index) {
            std::uint8_t byte = 0;
            if (!readRawByte(byte)) return false;
            bits |= static_cast<std::uint64_t>(byte) << (index * 8u);
        }
        static_assert(sizeof(value) == sizeof(bits), "DWG uses IEEE binary64");
        std::memcpy(&value, &bits, sizeof(value));
        return true;
    }

    bool readBitDouble(double& value) {
        std::uint8_t first = 0, second = 0;
        if (!readBit(first) || !readBit(second)) return false;
        const unsigned code = (first << 1) | second;
        if (code == 0) return readRawDouble(value);
        if (code == 3) return false;
        value = code == 1 ? 1.0 : 0.0;
        return true;
    }

    std::uint64_t position() const { return m_bitOffset; }

private:
    const std::vector<std::uint8_t>& m_bytes;
    std::uint64_t m_bitOffset {0};
};

// ODA 2.14.1's reflected 0xA001 CRC, implemented bit-by-bit so this test does
// not agree with production merely because it called dwgBuffer::crc8 or
// dwgBufferW::crc16.  CLASSES starts the range immediately after its opening
// sentinel, uses seed 0xC0C1, and stops immediately before the stored RS.
std::uint16_t independentOdaCrc16(
        const std::vector<std::uint8_t>& bytes, std::size_t begin,
        std::size_t end) {
    std::uint16_t crc = 0xC0C1u;
    for (std::size_t i = begin; i < end; ++i) {
        crc = static_cast<std::uint16_t>(crc ^ bytes[i]);
        for (int bit = 0; bit < 8; ++bit) {
            crc = static_cast<std::uint16_t>(
                (crc >> 1) ^ ((crc & 1u) != 0 ? 0xA001u : 0u));
        }
    }
    return crc;
}

bool readRawShortAtBit(const std::vector<std::uint8_t>& bytes,
                       std::uint64_t bitOffset, std::uint16_t& value) {
    IndependentBitReader reader(bytes, bitOffset);
    return reader.readRawShort(value);
}

Ac1024ClassesIntegrityReceipt inspectAc1024ClassesIntegrity(
        const std::filesystem::path& path) {
    // Literal constants and the 0x7400 page size come from ODA 5.8/10.2.  The
    // local AC1024 writer emits stored R2004 pages, so reconstruct the decoded
    // section by skipping each page's independent 32-byte physical header.
    constexpr std::array<std::uint8_t, 16> beginSentinel {
        0x8D, 0xA1, 0xC4, 0xB8, 0xC4, 0xA9, 0xF8, 0xC5,
        0xC0, 0xDC, 0xF4, 0x5F, 0xE7, 0xCF, 0xB6, 0x8A};
    constexpr std::array<std::uint8_t, 16> endSentinel {
        0x72, 0x5E, 0x3B, 0x47, 0x3B, 0x56, 0x07, 0x3A,
        0x3F, 0x23, 0x0B, 0xA0, 0x18, 0x30, 0x49, 0x75};
    constexpr std::size_t pageDataSize = 0x7400u;
    constexpr std::size_t pageHeaderSize = 32u;
    constexpr std::size_t unknownTailSize = 8u;

    Ac1024ClassesIntegrityReceipt receipt;
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
        return receipt;
    const std::vector<std::uint8_t> file {
        std::istreambuf_iterator<char>{stream},
        std::istreambuf_iterator<char>{}};
    const auto begin = std::search(file.cbegin(), file.cend(),
                                   beginSentinel.cbegin(), beginSentinel.cend());
    if (begin == file.cend())
        return receipt;
    const std::size_t physicalStart = static_cast<std::size_t>(
        std::distance(file.cbegin(), begin));
    if (physicalStart > file.size()
        || file.size() - physicalStart < beginSentinel.size() + 4u)
        return receipt;
    receipt.classDataSize = readLe32(file, physicalStart + 16u);
    const std::uint64_t logicalSize64 =
        static_cast<std::uint64_t>(receipt.classDataSize) + 46u;
    if (logicalSize64 > (std::numeric_limits<std::size_t>::max)())
        return receipt;
    const std::size_t logicalSize = static_cast<std::size_t>(logicalSize64);
    std::vector<std::uint8_t> section;
    section.reserve(logicalSize);
    std::size_t physical = physicalStart;
    while (section.size() < logicalSize) {
        const std::size_t count = std::min(
            pageDataSize, logicalSize - section.size());
        if (physical > file.size() || count > file.size() - physical)
            return receipt;
        section.insert(section.end(), file.cbegin() + physical,
                       file.cbegin() + physical + count);
        physical += count;
        if (section.size() < logicalSize) {
            if (physical > file.size()
                || pageHeaderSize > file.size() - physical)
                return receipt;
            physical += pageHeaderSize;
        }
    }
    if (!std::equal(beginSentinel.cbegin(), beginSentinel.cend(),
                    section.cbegin())
        || section.size() < endSentinel.size()
        || !std::equal(endSentinel.cbegin(), endSentinel.cend(),
                       section.cend() - endSentinel.size()))
        return receipt;

    receipt.bitSize = readLe32(section, 20u);
    IndependentBitReader classHeader(section, 24u * 8u);
    if (!classHeader.readBitShort(receipt.maxClassNumber))
        return receipt;

    // AC1024 without the optional high-size RL uses the documented 159-bit
    // fixed prefix. `footerEndBit` addresses the one-bit string-present flag.
    const std::uint64_t footerEndBit =
        static_cast<std::uint64_t>(receipt.bitSize) + 159u;
    const std::uint64_t totalBits =
        static_cast<std::uint64_t>(section.size()) * 8u;
    if (footerEndBit >= totalBits || footerEndBit < 16u)
        return receipt;
    IndependentBitReader endBitReader(section, footerEndBit);
    std::uint8_t endBit = 0;
    if (!endBitReader.readBit(endBit) || endBit != 1u)
        return receipt;
    std::uint16_t lowSize = 0;
    if (!readRawShortAtBit(section, footerEndBit - 16u, lowSize))
        return receipt;
    receipt.usedExtendedStringSize = (lowSize & 0x8000u) != 0;
    receipt.stringBitSize = lowSize & 0x7FFFu;
    if (receipt.usedExtendedStringSize) {
        if (footerEndBit < 32u)
            return receipt;
        std::uint16_t highSize = 0;
        if (!readRawShortAtBit(section, footerEndBit - 32u, highSize))
            return receipt;
        receipt.stringBitSize |= static_cast<std::uint64_t>(highSize) << 15;
    }

    receipt.declaredCrcOffset =
        20u + static_cast<std::size_t>(receipt.classDataSize);
    receipt.footerCrcOffset = static_cast<std::size_t>(
        (footerEndBit + 1u + 7u) / 8u);
    if (receipt.declaredCrcOffset != receipt.footerCrcOffset
        || receipt.footerCrcOffset > section.size()
        || section.size() - receipt.footerCrcOffset
               < 2u + unknownTailSize + endSentinel.size())
        return receipt;
    receipt.storedCrc = readLe16(section, receipt.footerCrcOffset);
    receipt.calculatedCrc = independentOdaCrc16(
        section, beginSentinel.size(), receipt.footerCrcOffset);
    dx_class_wire::SectionProfile profile;
    profile.revision = 2010u; profile.trailer = dx_class_wire::Trailer::ProducerBitLong;
    profile.tail = dx_class_wire::ClassTail::BeforeEight;
    profile.requireTrueHeaderFlag = false; profile.scalarByteAlignment = true;
    const auto proof = dx_class_wire::observeSection(section.data(), section.size(), profile);
    receipt.recordCount = proof.records;
    receipt.completeStreams = proof.status == dx_class_wire::Status::Observed
        && proof.dataCursor == proof.data.end && proof.stringCursor == proof.strings.end
        && proof.strings.end - proof.strings.begin == receipt.stringBitSize;
    receipt.valid = receipt.completeStreams;
    return receipt;
}

class LocalDwgInterface : public dx_iface {
public:
    static constexpr std::size_t kStagingGrowthProbeVertexCount = 512u;
    static constexpr std::uint32_t kLayoutDictionaryHandle = 0xA604u;
    static constexpr std::uint32_t kPlotSettingsDictionaryHandle = 0xA605u;

    explicit LocalDwgInterface(dwgRW* writer = nullptr,
                               DRW::Version expectedVersion = DRW::UNKNOWNV,
                               bool registerOuterAnnotativeAppId = true,
                               std::uint32_t expectedOuterAnnotativeAppIdHandle = 0,
                               bool writeOuterAnnotativeAttdef = true);

    void writeHeader(DRW_Header& data) override;

    void writeDwgClasses() override;

    void writeBlocks() override;
    void writeBlockRecords() override;
    void writeLTypes() override;
    void writeLayers() override;
    void writeTextstyles() override;
    void writeVports() override;
    void writeDimstyles() override;
    void writeObjects() override;

    void writeNamedDictionariesAndRecords(DRW_Dictionary& dictionary);

    void writeMaterialAndIndexObjects(DRW_Dictionary& dictionary);
    void writeMalformedMaterialAndIndexObjects(
        DRW_Dictionary& dictionary, bool rejectedRasterFrameBeforeFirstWrite);

    void writeTableStylesAndSpatialFilter(DRW_Dictionary& dictionary);

    void writeGeoDataProfiles(DRW_Dictionary& dictionary);

    void writeUnderlayPointCloudAndNavisworks(DRW_Dictionary& dictionary);

    void writeEnvironmentAndUtilityObjects(DRW_Dictionary& dictionary);

    void collectDwgAppIds() override;
    void writeAppId() override;

    void writeEntities() override;
    void writeBasicAndImageEntityProfiles();
    void writeSpecialEntityProfiles();
    void writeUnderlayAndSurfaceEntityProfiles();
    void writeHatchAndRemainingEntityProfiles();

    void addLine(const DRW_Line& data) override;
    void addPoint(const DRW_Point&) override;
    void addCircle(const DRW_Circle&) override;
    void addArc(const DRW_Arc&) override;
    void addLWPolyline(const DRW_LWPolyline&) override;
    void addText(const DRW_Text& data) override;
    void addMText(const DRW_MText& data) override;
    void addEllipse(const DRW_Ellipse&) override;
    void addTrace(const DRW_Trace&) override;
    void addSolid(const DRW_Solid&) override;
    void add3dFace(const DRW_3Dface&) override;
    void addRay(const DRW_Ray&) override;
    void addXline(const DRW_Xline&) override;
    void add3DLine(const DRW_3DLine&) override;
    void addPointCloud(const DRW_PointCloud* data) override;
    void addPointCloudEx(const DRW_PointCloudEx* data) override;
    void addImage(const DRW_Image* data) override;
    void linkImage(const DRW_ImageDef* data) override;
    void addImageDefinitionReactor(
        const DRW_ImageDefinitionReactor& data) override;
    void addPolyline(const DRW_Polyline& data) override;
    void addDwgFramePublication(
        const DRW_DwgFramePublication& data) override;
    void addDwgFrameCoverageReport(
        const DRW_DwgFrameCoverageReport& data) override;
    void addSpline(const DRW_Spline* data) override;
    void addHelix(const DRW_Helix* data) override;
    void addCamera(const DRW_Camera& data) override;
    void addGeoPositionMarker(const DRW_GeoPositionMarker& data) override;
    void addTextStyle(const DRW_Textstyle& data) override;
    void addShape(const DRW_Shape& data) override;
    void addMLine(const DRW_MLine* data) override;
    void addLight(const DRW_Light& data) override;
    void addMesh(const DRW_Mesh& data) override;
    void addWipeout(const DRW_Wipeout* data) override;
    void addNavisworksModel(const DRW_NavisworksModel* data) override;
    void addUnderlay(const DRW_Underlay* data) override;
    void addSurface(const DRW_Surface* data) override;
    void addHatch(const DRW_Hatch*) override;
    void addLeader(const DRW_Leader* data) override;
    void addVport(const DRW_Vport& data) override;
    void addTolerance(const DRW_Tolerance& data) override;
    void addDimensionAssociation(
        const DRW_DimensionAssociation& data) override;
    void addEvaluationGraph(const DRW_EvaluationGraph& data) override;
    void addBlockRepresentationData(
        const DRW_BlockRepresentationData& data) override;
    void addGroup(const DRW_Group& data) override;
    void addUnsupportedObject(const DRW_UnsupportedObject& data) override;
    void addDictionary(const DRW_Dictionary& data) override;
    void addNamedObjectDictionary(const DRW_Dictionary& data) override;
    void addXRecord(const DRW_XRecord& data) override;
    void addPlotSettings(const DRW_PlotSettings* data) override;
    void addLayout(const DRW_Layout& data) override;
    void addMLineStyle(const DRW_MLineStyle& data) override;
    void addMLeaderStyle(const DRW_MLeaderStyle* data) override;
    void addDictionaryVar(const DRW_DictionaryVar& data) override;
    void addDictionaryWithDefault(
        const DRW_DictionaryWithDefault& data) override;
    void addSortEntsTable(const DRW_SortEntsTable& data) override;
    void addFieldList(const DRW_FieldList& data) override;
    void addField(const DRW_Field& data) override;
    void addRasterVariables(const DRW_RasterVariables& data) override;
    void addWipeoutVariables(const DRW_WipeoutVariables& data) override;
    void addVisualStyle(const DRW_VisualStyle& data) override;
    void addRenderSettings(const DRW_RenderSettings& data) override;
    void addMaterial(const DRW_Material& data) override;
    void addDbColor(const DRW_DbColor& data) override;
    void addLightList(const DRW_LightList& data) override;
    void addScale(const DRW_Scale& data) override;
    void addIDBuffer(const DRW_IDBuffer& data) override;
    void addLayerIndex(const DRW_LayerIndex& data) override;
    void addSpatialIndex(const DRW_SpatialIndex& data) override;
    void addTableStyle(const DRW_TableStyle& data) override;
    void addCellStyleMap(const DRW_CellStyleMap& data) override;
    void addSpatialFilter(const DRW_SpatialFilter& data) override;
    void addGeoData(const DRW_GeoData& data) override;
    void linkUnderlay(const DRW_UnderlayDefinition* data) override;
    void addPointCloudDef(const DRW_PointCloudDef& data) override;
    void addPointCloudColorMap(const DRW_PointCloudColorMap& data) override;
    void addNavisworksModelDef(const DRW_NavisworksModelDef& data) override;
    void addSunStudy(const DRW_SunStudy& data) override;
    void addMotionPath(const DRW_MotionPath& data) override;
    void addCurvePath(const DRW_CurvePath& data) override;
    void addPointPath(const DRW_PointPath& data) override;
    void addObjectPtr(const DRW_ObjectPtr& data) override;
    void addPartialViewingIndex(const DRW_PartialViewingIndex& data) override;
    void addBackground(const DRW_Background& data) override;
    void addSection(const DRW_Section& data) override;
    void addTvDeviceProperties(const DRW_TvDeviceProperties& data) override;
    void addVxControl(const DRW_VxControl& data) override;
    void addVxTableRecord(const DRW_VxTableRecord& data) override;
    void addAttDef(const DRW_Attdef& data) override;
    void addInsert(const DRW_Insert& data) override;

    bool wroteLine() const;
    bool wroteSimpleEntities() const;
    bool wroteAdvancedEntities() const;
    bool wroteOldPolyline() const;
    bool wroteStagingGrowthPolyline() const;
    bool wroteSpline() const;
    bool wroteHelix() const;
    bool readSplineR2013Fields() const;
    bool rejectedMalformedHelix() const;
    bool wroteCamera() const;
    bool rejectedMalformedCamera() const;
    bool wroteGeoPositionMarker() const;
    bool rejectedMalformedGeoPositionMarker() const;
    bool wrotePointCloud() const;
    bool wrotePointCloudEx() const;
    bool rejectedMalformedPointCloudEntity() const;
    bool rejectedMalformedPointCloudEx() const;
    bool wroteHatch() const;
    bool wroteLeader() const;
    bool wroteVport() const;
    bool wroteTolerance() const;
    bool rejectedMalformedTolerance() const;
    bool wroteRText() const;
    bool wroteArcAlignedText() const;
    bool rejectedMalformedRText() const;
    bool rejectedMalformedArcAlignedText() const;
    bool wroteDimensionAssociation() const;
    bool wroteEvaluationGraph() const;
    bool rejectedMalformedDimensionAssociation() const;
    bool rejectedMalformedEvaluationGraph() const;
    bool wroteBlockRepresentationData() const;
    bool rejectedMalformedBlockRepresentationData() const;
    bool wroteBlock() const;
    bool wroteOuterAnnotativeAttdef() const;
    bool outerAnnotativeAttdefSourceHandlePreserved() const;
    bool wroteLineAfterOuterAnnotativeAttdef() const;
    bool outerAnnotativeAppIdRegistered() const;
    std::uint32_t outerAnnotativeAppIdHandle() const;
    bool outerAnnotativeAttribSourceHandlePreserved() const;
    bool wroteInsert() const;
    bool wroteAttrib() const;
    bool wroteGroup() const;
    bool wroteObjectSet() const;
    void printObjectSetFailures() const;
    bool rejectedMalformedObject() const;
    bool rejectedMalformedStyle() const;
    bool rejectedUnmappedMLineStyleCmc() const;
    bool rejectedMalformedMLeaderStyle() const;
    bool rejectedMalformedDictionaryVar() const;
    bool rejectedMalformedDictionaryWithDefault() const;
    bool rejectedMalformedSortEntsTable() const;
    bool rejectedMalformedFieldList() const;
    bool rejectedMalformedField() const;
    bool rejectedMalformedRasterVariables() const;
    bool rasterDomainRetriesSucceeded() const;
    bool rejectedMalformedWipeoutVariables() const;
    bool rejectedMalformedVisualStyle() const;
    bool rejectedMalformedRenderSettings() const;
    bool rejectedMalformedRenderEnvironment() const;
    bool rejectedMalformedRenderGlobal() const;
    bool rejectedMalformedRenderEntry() const;
    bool rejectedMalformedRenderRapid() const;
    bool rejectedMalformedRenderMental() const;
    bool rejectedMalformedMaterial() const;
    bool rejectedUnsupportedDbColor() const;
    bool rejectedMalformedDbColor() const;
    bool wroteDbColor() const;
    bool rejectedMalformedLightList() const;
    bool rejectedMalformedScale() const;
    bool rejectedMalformedIDBuffer() const;
    bool rejectedMalformedLayerIndex() const;
    bool rejectedMalformedSpatialIndex() const;
    bool wroteTableStyle() const;
    bool wroteCellStyleMap() const;
    bool rejectedUnsupportedCellStyleMap() const;
    bool rejectedMalformedCellStyleMap() const;
    bool rejectedMalformedCellStyleMapGraph() const;
    bool rejectedMalformedTableStyle() const;
    bool rejectedUnsupportedTableStyleColor() const;
    bool rejectedUnsupportedTableStyle() const;
    bool rejectedMalformedSpatialFilter() const;
    bool wroteGeoData() const;
    bool rejectedMalformedGeoData() const;
    bool wroteGeoDataV2() const;
    bool geoDataV2DomainRetrySucceeded() const;
    bool rejectedMalformedUnderlay() const;
    bool wrotePdfUnderlay() const;
    bool wroteDgnUnderlay() const;
    bool wroteDwfUnderlay() const;
    bool wrotePointCloudDefinition() const;
    bool wrotePointCloudDefinitionEx() const;
    bool wrotePointCloudReactor() const;
    bool wrotePointCloudReactorEx() const;
    bool rejectedMalformedPointCloud() const;
    bool wrotePointCloudColorMap() const;
    bool rejectedMalformedPointCloudColorMap() const;
    bool wroteNavisworksModelDef() const;
    bool rejectedMalformedNavisworksModelDef() const;
    bool wroteSunStudy() const;
    bool rejectedMalformedSunStudy() const;
    bool wroteMotionPath() const;
    bool rejectedMalformedMotionPath() const;
    bool wroteCurvePath() const;
    bool rejectedMalformedCurvePath() const;
    bool wrotePointPath() const;
    bool rejectedMalformedPointPath() const;
    bool wroteObjectPtr() const;
    bool rejectedMalformedObjectPtr() const;
    bool wrotePartialViewingIndex() const;
    bool rejectedMalformedPartialViewingIndex() const;
    bool rejectedMalformedBackground() const;
    bool wroteBackgrounds() const;
    bool wroteSectionManager() const;
    bool wroteSectionSettings() const;
    bool rejectedUnsupportedSection() const;
    bool rejectedMalformedSection() const;
    bool wroteTvDeviceProperties() const;
    bool wroteVxControl() const;
    bool wroteVxTableRecord() const;
    bool rejectedMalformedTvDeviceProperties() const;
    bool rejectedMalformedVxControl() const;
    bool rejectedMalformedVxTableRecord() const;
    bool wroteImage() const;
    bool rejectedMalformedImage() const;
    bool readLineSeen() const;
    bool readSimpleEntitiesSeen() const;
    bool readAdvancedEntitiesSeen() const;
    bool readOldPolylineSeen() const;
    bool readStagingGrowthPolylineSeen() const;
    const std::vector<std::vector<std::uint32_t>>&
    writtenPolylineHandleChains() const;
    void setExpectedPolylineHandleChains(
        const std::vector<std::vector<std::uint32_t>>& chains);
    bool readPolylineHandleChainsMatchExpected() const;
    bool readPolylineFrameCoverageMatchesExpected() const;
    bool readSplineSeen() const;
    bool readHelixSeen() const;
    bool readCameraSeen() const;
    bool readGeoPositionMarkerSeen() const;
    bool wroteShape() const;
    bool rejectedMalformedShape() const;
    bool readShapeSeen() const;
    bool wroteMLine() const;
    bool rejectedMalformedMLine() const;
    bool readMLineSeen() const;
    bool wroteLight() const;
    bool rejectedMalformedLight() const;
    bool readLightSeen() const;
    bool wroteMesh() const;
    bool rejectedMalformedMesh() const;
    bool readMeshSeen() const;
    bool wroteWipeout() const;
    bool rejectedMalformedWipeout() const;
    bool readWipeoutSeen() const;
    bool wroteNavisworksModel() const;
    bool rejectedMalformedNavisworksModel() const;
    bool readNavisworksModelSeen() const;
    bool wroteUnderlay() const;
    bool readUnderlaySeen() const;
    bool wroteDgnUnderlayEntity() const;
    bool wroteDwfUnderlayEntity() const;
    bool readDgnUnderlayEntitySeen() const;
    bool readDwfUnderlayEntitySeen() const;
    bool wroteSurfaceSet() const;
    bool rejectedMalformedSurface() const;
    bool readSurfaceSetSeen() const;
    bool readPointCloudSeen() const;
    bool readPointCloudExSeen() const;
    bool readHatchSeen() const;
    bool readLeaderSeen() const;
    bool readLeaderMetricsSeen() const;
    bool readActiveVportDefaultSeen() const;
    bool readCallerVportColorSeen() const;
    bool readToleranceSeen() const;
    bool readRTextSeen() const;
    bool readArcAlignedTextSeen() const;
    bool readDimensionAssociationSeen() const;
    bool readEvaluationGraphSeen() const;
    bool readBlockRepresentationDataSeen() const;
    bool readInsertSeen() const;
    bool readAttribSeen() const;
    bool readOuterAnnotativeAttdefSeen() const;
    bool readLineAfterOuterAnnotativeAttdefSeen() const;
    bool readGroupSeen() const;
    bool readGroupDictionarySeen() const;
    bool readTableStyleCellStyleMapGraphSeen() const;
    const dx_data& capturedData() const;
    bool readNamedObjectDictionarySeen() const;
    bool readObjectRawCarrierSetSeen() const;
    bool readObjectSetSeen() const;
    bool readMalformedObjectSeen() const;
    bool readMalformedStyleSeen() const;
    bool readMalformedMLeaderStyleSeen() const;
    bool readMalformedDictionaryVarSeen() const;
    bool readMalformedDictionaryWithDefaultSeen() const;
    bool readMalformedSortEntsTableSeen() const;
    bool readMalformedFieldListSeen() const;
    bool readMalformedFieldSeen() const;
    bool readMalformedRasterVariablesSeen() const;
    bool readMalformedWipeoutVariablesSeen() const;
    bool readVisualStyleSeen() const;
    bool readMalformedVisualStyleSeen() const;
    bool readRenderSettingsSeen() const;
    bool readMalformedRenderSettingsSeen() const;
    bool readRenderEnvironmentSeen() const;
    bool readMalformedRenderEnvironmentSeen() const;
    bool readRenderGlobalSeen() const;
    bool readMalformedRenderGlobalSeen() const;
    bool readRenderEntrySeen() const;
    bool readMalformedRenderEntrySeen() const;
    bool readRenderRapidSeen() const;
    bool readMalformedRenderRapidSeen() const;
    bool readRenderMentalSeen() const;
    bool readMalformedRenderMentalSeen() const;
    bool readMaterialSeen() const;
    bool readMalformedMaterialSeen() const;
    bool readDbColorSeen() const;
    bool readMalformedDbColorSeen() const;
    bool readLightListSeen() const;
    bool readMalformedLightListSeen() const;
    bool readScaleSeen() const;
    bool readMalformedScaleSeen() const;
    bool readIDBufferSeen() const;
    bool readMalformedIDBufferSeen() const;
    bool readLayerIndexSeen() const;
    bool readMalformedLayerIndexSeen() const;
    bool readSpatialIndexSeen() const;
    bool readMalformedSpatialIndexSeen() const;
    bool readTableStyleSeen() const;
    bool retriedTableStyleAfterCountRefusal() const;
    bool retriedTableStyleAfterCmcRefusal() const;
    bool readCorrectedTableStyleAfterCountSeen() const;
    bool readRetriedTableStyleSeen() const;
    bool readMalformedTableStyleSeen() const;
    bool readSpatialFilterSeen() const;
    bool readMalformedSpatialFilterSeen() const;
    bool readGeoDataSeen() const;
    bool readMalformedGeoDataSeen() const;
    bool readGeoDataV2Seen() const;
    bool readPdfUnderlaySeen() const;
    bool readDgnUnderlaySeen() const;
    bool readDwfUnderlaySeen() const;
    bool readPointCloudDefinitionSeen() const;
    bool readPointCloudDefinitionExSeen() const;
    bool readPointCloudReactorSeen() const;
    bool readPointCloudReactorExSeen() const;
    bool readMalformedPointCloudSeen() const;
    bool readPointCloudColorMapSeen() const;
    bool readMalformedPointCloudColorMapSeen() const;
    bool readNavisworksModelDefSeen() const;
    bool readSunStudySeen() const;
    bool readMotionPathSeen() const;
    bool readMalformedSunStudySeen() const;
    bool readMalformedMotionPathSeen() const;
    bool readCurvePathSeen() const;
    bool readPointPathSeen() const;
    bool readObjectPtrSeen() const;
    bool readMalformedCurvePathSeen() const;
    bool readMalformedPointPathSeen() const;
    bool readMalformedObjectPtrSeen() const;
    bool readPartialViewingIndexSeen() const;
    bool readMalformedPartialViewingIndexSeen() const;
    bool readBackgroundsSeen() const;
    bool readSectionManagerSeen() const;
    bool readSectionSettingsSeen() const;
    bool readSectionSetSeen() const;
    bool readMalformedBackgroundSeen() const;
    bool readMalformedSectionSeen() const;
    bool readTvDevicePropertiesSeen() const;
    bool readVxControlSeen() const;
    bool readVxTableRecordSeen() const;
    bool readMalformedTvDevicePropertiesSeen() const;
    bool readMalformedVxControlSeen() const;
    bool readMalformedVxTableRecordSeen() const;
    bool readMalformedNavisworksModelDefSeen() const;
    bool readImageSeen() const;
    bool readImageDefSeen() const;
    bool readImageReactorSeen() const;
    void setTableStyleExpected(bool expected);
    void setCellStyleMapExpected(bool expected);
    const DRW_Line& readLine() const;

private:
    static std::vector<std::uint32_t> polylineHandleChain(
        const DRW_Polyline& polyline);
    void recordWrittenPolyline(const DRW_Polyline& polyline);

    static bool isLocalObjectHandle(std::uint32_t handle);

    dwgRW* writer_ {nullptr};
    DRW::Version expectedVersion_ {DRW::UNKNOWNV};
    bool registerOuterAnnotativeAppId_ {true};
    std::uint32_t expectedOuterAnnotativeAppIdHandle_ {0u};
    bool writeOuterAnnotativeAttdef_ {true};
    std::uint32_t outerAnnotativeAppIdHandle_ {0u};
    bool registeredOuterAnnotativeAppId_ {false};
    bool wroteLine_ {false};
    std::uint32_t modelSpaceLineHandle_ {0};
    bool wrotePoint_ {false};
    bool wroteCircle_ {false};
    bool wroteArc_ {false};
    bool wrotePolyline_ {false};
    bool wroteText_ {false};
    bool wroteMText_ {false};
    bool wroteEllipse_ {false};
    bool wroteTrace_ {false};
    bool wroteSolid_ {false};
    bool wrote3dFace_ {false};
    bool wroteRay_ {false};
    bool wroteXline_ {false};
    bool wrote3dLine_ {false};
    bool wroteOldPolyline_ {false};
    bool wroteWcsMeshPolyline_ {false};
    bool wroteStagingGrowthPolyline_ {false};
    std::vector<std::vector<std::uint32_t>> writtenPolylineHandleChains_;
    std::vector<std::vector<std::uint32_t>> expectedPolylineHandleChains_;
    std::vector<std::vector<std::uint32_t>> readPolylineHandleChains_;
    std::vector<DRW_DwgFramePublication> readDwgFramePublications_;
    DRW_DwgFrameCoverageReport readDwgFrameCoverageReport_;
    bool readDwgFrameCoverageReportSeen_ {false};
    bool wroteSpline_ {false};
    bool wroteHelix_ {false};
    bool rejectedMalformedHelix_ {false};
    bool wroteCamera_ {false};
    bool rejectedMalformedCamera_ {false};
    bool wroteGeoPositionMarker_ {false};
    bool rejectedMalformedGeoPositionMarker_ {false};
    bool wroteShape_ {false};
    DRW_Textstyle shapeStyle_;
    std::uint32_t readShapeStyleHandle_ {0};
    bool rejectedMalformedShape_ {false};
    bool wroteMLine_ {false};
    bool rejectedMalformedMLine_ {false};
    bool registeredLight_ {false};
    bool wroteLight_ {false};
    bool rejectedMalformedLight_ {false};
    bool registeredMesh_ {false};
    bool wroteMesh_ {false};
    bool rejectedMalformedMesh_ {false};
    bool wroteWipeout_ {false};
    bool rejectedMalformedWipeout_ {false};
    bool wroteNavisworksModel_ {false};
    bool rejectedMalformedNavisworksModel_ {false};
    bool wroteUnderlay_ {false};
    bool wroteDgnUnderlayEntity_ {false};
    bool wroteDwfUnderlayEntity_ {false};
    bool wroteSurfaceSet_ {false};
    bool wrotePlaneSurface_ {false};
    bool wroteExtrudedSurface_ {false};
    bool wroteRevolvedSurface_ {false};
    bool wroteSweptSurface_ {false};
    bool wroteLoftedSurface_ {false};
    bool wroteNurbsSurface_ {false};
    bool rejectedMalformedSurface_ {false};
    bool wrotePointCloud_ {false};
    bool wrotePointCloudEx_ {false};
    bool rejectedMalformedPointCloudEntity_ {false};
    bool rejectedMalformedPointCloudEx_ {false};
    bool wroteHatch_ {false};
    bool wroteLeader_ {false};
    bool wroteVport_ {false};
    bool wroteTolerance_ {false};
    bool rejectedMalformedTolerance_ {false};
    bool wroteRText_ {false};
    bool wroteArcAlignedText_ {false};
    bool rejectedMalformedRText_ {false};
    bool rejectedMalformedArcAlignedText_ {false};
    bool registeredRText_ {false};
    bool registeredArcAlignedText_ {false};
    bool registeredHelix_ {false};
    bool registeredCamera_ {false};
    bool wroteDimensionAssociation_ {false};
    bool wroteEvaluationGraph_ {false};
    bool rejectedMalformedDimensionAssociation_ {false};
    bool rejectedMalformedEvaluationGraph_ {false};
    bool wroteBlockRepresentationData_ {false};
    bool rejectedMalformedBlockRepresentationData_ {false};
    bool wroteBlock_ {false};
    bool wroteBlockPolyline_ {false};
    bool wroteBlockContent_ {false};
    bool wroteOuterAnnotativeAttdef_ {false};
    bool outerAnnotativeAttdefSourceHandlePreserved_ {false};
    bool wroteLineAfterOuterAnnotativeAttdef_ {false};
    bool outerAnnotativeAttribSourceHandlePreserved_ {false};
    bool wroteInsert_ {false};
    bool wroteAttrib_ {false};
    bool wroteGroup_ {false};
    bool registeredGroup_ {false};
    bool wroteDictionary_ {false};
    bool wroteLayoutDictionary_ {false};
    bool wrotePlotSettingsDictionary_ {false};
    bool wroteXRecord_ {false};
    bool wrotePlotSettings_ {false};
    bool wroteLayout_ {false};
    bool wroteMLineStyle_ {false};
    bool wroteMLeaderStyle_ {false};
    bool wroteDictionaryVar_ {false};
    bool wroteDictionaryWithDefault_ {false};
    bool wroteSortEntsTable_ {false};
    bool wroteFieldList_ {false};
    bool wroteField_ {false};
    bool wroteRasterVariables_ {false};
    bool wroteWipeoutVariables_ {false};
    bool wroteVisualStyle_ {false};
    bool wroteRenderSettings_ {false};
    bool wroteRenderEnvironment_ {false};
    bool wroteRenderGlobal_ {false};
    bool wroteRenderEntry_ {false};
    bool wroteRenderRapid_ {false};
    bool wroteRenderMental_ {false};
    bool wroteMaterial_ {false};
    bool wroteDbColor_ {false};
    bool wroteLightList_ {false};
    bool wroteScale_ {false};
    bool wroteIDBuffer_ {false};
    bool wroteLayerIndex_ {false};
    bool wroteSpatialIndex_ {false};
    bool wroteTableStyle_ {false};
    bool retriedTableStyleAfterCountRefusal_ {false};
    bool retriedTableStyleAfterCmcRefusal_ {false};
    bool wroteCellStyleMap_ {false};
    bool wroteSpatialFilter_ {false};
    bool wroteGeoData_ {false};
    bool wroteGeoDataV2_ {false};
    bool geoDataV2DomainRetrySucceeded_ {false};
    bool rejectedMalformedObject_ {false};
    bool rejectedMalformedStyle_ {false};
    bool rejectedUnmappedMLineStyleCmc_ {false};
    bool rejectedMalformedMLeaderStyle_ {false};
    bool rejectedMalformedDictionaryVar_ {false};
    bool rejectedMalformedDictionaryWithDefault_ {false};
    bool rejectedMalformedSortEntsTable_ {false};
    bool rejectedMalformedFieldList_ {false};
    bool rejectedMalformedField_ {false};
    bool rejectedMalformedRasterVariables_ {false};
    bool rasterDomainRetriesSucceeded_ {false};
    bool rejectedMalformedWipeoutVariables_ {false};
    bool rejectedMalformedVisualStyle_ {false};
    bool rejectedMalformedRenderSettings_ {false};
    bool rejectedMalformedRenderEnvironment_ {false};
    bool rejectedMalformedRenderGlobal_ {false};
    bool rejectedMalformedRenderEntry_ {false};
    bool rejectedMalformedRenderRapid_ {false};
    bool rejectedMalformedRenderMental_ {false};
    bool rejectedMalformedMaterial_ {false};
    bool rejectedUnsupportedDbColor_ {false};
    bool rejectedMalformedDbColor_ {false};
    bool rejectedMalformedLightList_ {false};
    bool rejectedMalformedScale_ {false};
    bool rejectedMalformedIDBuffer_ {false};
    bool rejectedMalformedLayerIndex_ {false};
    bool rejectedMalformedSpatialIndex_ {false};
    bool rejectedMalformedTableStyle_ {false};
    bool rejectedMalformedCellStyleMap_ {false};
    bool rejectedMalformedCellStyleMapGraph_ {false};
    bool rejectedUnsupportedCellStyleMap_ {false};
    bool rejectedUnsupportedTableStyleColor_ {false};
    bool rejectedUnsupportedTableStyle_ {false};
    bool rejectedMalformedSpatialFilter_ {false};
    bool rejectedMalformedGeoData_ {false};
    bool wrotePdfUnderlay_ {false};
    bool wroteDgnUnderlay_ {false};
    bool wroteDwfUnderlay_ {false};
    bool rejectedMalformedUnderlay_ {false};
    bool wrotePointCloudDefinition_ {false};
    bool wrotePointCloudDefinitionEx_ {false};
    bool wrotePointCloudReactor_ {false};
    bool wrotePointCloudReactorEx_ {false};
    bool rejectedMalformedPointCloud_ {false};
    bool wrotePointCloudColorMap_ {false};
    bool rejectedMalformedPointCloudColorMap_ {false};
    bool wroteNavisworksModelDef_ {false};
    bool rejectedMalformedNavisworksModelDef_ {false};
    bool wroteSunStudy_ {false};
    bool rejectedMalformedSunStudy_ {false};
    bool wroteMotionPath_ {false};
    bool rejectedMalformedMotionPath_ {false};
    bool wroteCurvePath_ {false};
    bool rejectedMalformedCurvePath_ {false};
    bool wrotePointPath_ {false};
    bool rejectedMalformedPointPath_ {false};
    bool wroteObjectPtr_ {false};
    bool rejectedMalformedObjectPtr_ {false};
    bool wrotePartialViewingIndex_ {false};
    bool rejectedMalformedPartialViewingIndex_ {false};
    bool wroteSolidBackground_ {false};
    bool wroteGradientBackground_ {false};
    bool wroteGroundPlaneBackground_ {false};
    bool wroteImageBackground_ {false};
    bool wroteIblBackground_ {false};
    bool wroteSkylightBackground_ {false};
    bool rejectedMalformedBackground_ {false};
    bool wroteSectionManager_ {false};
    bool wroteSectionSettings_ {false};
    bool rejectedUnsupportedSection_ {false};
    bool rejectedMalformedSection_ {false};
    bool wroteTvDeviceProperties_ {false};
    bool wroteVxControl_ {false};
    bool wroteVxTableRecord_ {false};
    bool rejectedMalformedTvDeviceProperties_ {false};
    bool rejectedMalformedVxControl_ {false};
    bool rejectedMalformedVxTableRecord_ {false};
    bool wroteImage_ {false};
    bool rejectedMalformedImage_ {false};
    bool registeredDictionary_ {false};
    bool registeredLayoutDictionary_ {false};
    bool registeredPlotSettingsDictionary_ {false};
    bool registeredMLeaderStyle_ {false};
    bool registeredDictionaryVar_ {false};
    bool registeredDictionaryWithDefault_ {false};
    bool registeredSortEntsTable_ {false};
    bool registeredFieldList_ {false};
    bool registeredField_ {false};
    bool registeredRasterVariables_ {false};
    bool registeredWipeoutVariables_ {false};
    bool registeredVisualStyle_ {false};
    bool registeredRenderSettings_ {false};
    bool registeredRenderEnvironment_ {false};
    bool registeredRenderGlobal_ {false};
    bool registeredRenderEntry_ {false};
    bool registeredRenderRapid_ {false};
    bool registeredRenderMental_ {false};
    bool registeredMaterial_ {false};
    bool registeredDbColor_ {false};
    bool registeredLightList_ {false};
    bool registeredScale_ {false};
    bool registeredIDBuffer_ {false};
    bool registeredLayerIndex_ {false};
    bool registeredSpatialIndex_ {false};
    bool registeredTableStyle_ {false};
    bool registeredCellStyleMap_ {false};
    bool registeredSpatialFilter_ {false};
    bool registeredGeoData_ {false};
    bool registeredGeoDataV2_ {false};
    bool registeredPdfUnderlay_ {false};
    bool registeredDgnUnderlay_ {false};
    bool registeredDwfUnderlay_ {false};
    bool registeredSurfaceClasses_ {false};
    bool registeredPointCloudDefinition_ {false};
    bool registeredPointCloudDefinitionEx_ {false};
    bool registeredPointCloudReactor_ {false};
    bool registeredPointCloudReactorEx_ {false};
    bool registeredPointCloudColorMap_ {false};
    bool registeredNavisworksModelDef_ {false};
    bool registeredSunStudy_ {false};
    bool registeredMotionPath_ {false};
    bool registeredCurvePath_ {false};
    bool registeredPointPath_ {false};
    bool registeredObjectPtr_ {false};
    bool registeredPartialViewingIndex_ {false};
    bool registeredSolidBackground_ {false};
    bool registeredGradientBackground_ {false};
    bool registeredGroundPlaneBackground_ {false};
    bool registeredImageBackground_ {false};
    bool registeredIblBackground_ {false};
    bool registeredSkylightBackground_ {false};
    bool registeredSectionManager_ {false};
    bool registeredSectionSettings_ {false};
    bool registeredTvDeviceProperties_ {false};
    bool registeredVxControl_ {false};
    bool registeredVxTableRecord_ {false};
    bool registeredPlotSettings_ {false};
    bool registeredDimensionAssociation_ {false};
    bool registeredEvaluationGraph_ {false};
    bool readLineSeen_ {false};
    bool readLineAfterOuterAnnotativeAttdefSeen_ {false};
    bool readPointSeen_ {false};
    bool readCircleSeen_ {false};
    bool readArcSeen_ {false};
    bool readPolylineSeen_ {false};
    bool readTextSeen_ {false};
    bool readMTextSeen_ {false};
    bool readEllipseSeen_ {false};
    bool readTraceSeen_ {false};
    bool readSolidSeen_ {false};
    bool read3dFaceSeen_ {false};
    bool readRaySeen_ {false};
    bool readXlineSeen_ {false};
    bool read3dLineSeen_ {false};
    bool readOldPolylineSeen_ {false};
    bool readWcsMeshPolylineSeen_ {false};
    bool readStagingGrowthPolylineSeen_ {false};
    bool readSplineSeen_ {false};
    bool readSplineR2013Fields_ {false};
    bool readHelixSeen_ {false};
    bool readCameraSeen_ {false};
    bool readGeoPositionMarkerSeen_ {false};
    bool readShapeSeen_ {false};
    bool readMLineSeen_ {false};
    bool readLightSeen_ {false};
    bool readMeshSeen_ {false};
    bool readWipeoutSeen_ {false};
    bool readNavisworksModelSeen_ {false};
    bool readUnderlaySeen_ {false};
    bool readDgnUnderlayEntitySeen_ {false};
    bool readDwfUnderlayEntitySeen_ {false};
    bool readPlaneSurfaceSeen_ {false};
    bool readExtrudedSurfaceSeen_ {false};
    bool readRevolvedSurfaceSeen_ {false};
    bool readSweptSurfaceSeen_ {false};
    bool readLoftedSurfaceSeen_ {false};
    bool readNurbsSurfaceSeen_ {false};
    bool readPointCloudSeen_ {false};
    bool readPointCloudExSeen_ {false};
    bool readHatchSeen_ {false};
    bool readLeaderSeen_ {false};
    bool readLeaderMetricsSeen_ {false};
    bool readActiveVportDefaultSeen_ {false};
    bool readCallerVportColorSeen_ {false};
    bool readToleranceSeen_ {false};
    bool readRTextSeen_ {false};
    bool readArcAlignedTextSeen_ {false};
    bool readDimensionAssociationSeen_ {false};
    bool readEvaluationGraphSeen_ {false};
    bool readBlockRepresentationDataSeen_ {false};
    bool readInsertSeen_ {false};
    bool readAttribSeen_ {false};
    bool readOuterAnnotativeAttdefSeen_ {false};
    bool readGroupSeen_ {false};
    bool readGroupDictionarySeen_ {false};
    bool readNamedObjectDictionarySeen_ {false};
    std::size_t readNamedObjectDictionaryCallbacks_ {0};
    bool readDictionarySeen_ {false};
    bool readLayoutDictionarySeen_ {false};
    bool readLayoutRootEntrySeen_ {false};
    bool readPlotSettingsDictionarySeen_ {false};
    bool readPlotSettingsRootEntrySeen_ {false};
    bool readXRecordSeen_ {false};
    bool readPlotSettingsSeen_ {false};
    bool readLayoutSeen_ {false};
    bool readMLineStyleSeen_ {false};
    bool readMLeaderStyleSeen_ {false};
    bool readDictionaryVarSeen_ {false};
    bool readDictionaryWithDefaultSeen_ {false};
    bool readSortEntsTableSeen_ {false};
    bool readFieldListSeen_ {false};
    bool readFieldSeen_ {false};
    bool readRasterVariablesSeen_ {false};
    bool readWipeoutVariablesSeen_ {false};
    bool readVisualStyleSeen_ {false};
    bool readRenderSettingsSeen_ {false};
    bool readRenderEnvironmentSeen_ {false};
    bool readRenderGlobalSeen_ {false};
    bool readRenderEntrySeen_ {false};
    bool readRenderRapidSeen_ {false};
    bool readRenderMentalSeen_ {false};
    bool readMaterialSeen_ {false};
    bool readDbColorSeen_ {false};
    bool readLightListSeen_ {false};
    bool readScaleSeen_ {false};
    bool readIDBufferSeen_ {false};
    bool readLayerIndexSeen_ {false};
    bool readSpatialIndexSeen_ {false};
    bool readTableStyleSeen_ {false};
    bool readCorrectedTableStyleAfterCountSeen_ {false};
    bool readRetriedTableStyleSeen_ {false};
    bool readCellStyleMapSeen_ {false};
    bool readTableStyleCellStyleMapDictionarySeen_ {false};
    bool readSpatialFilterSeen_ {false};
    bool readGeoDataSeen_ {false};
    bool readGeoDataV2Seen_ {false};
    bool tableStyleExpected_ {false};
    bool cellStyleMapExpected_ {false};
    bool readRawObjectInvariant_ {true};
    std::vector<std::uint32_t> readLocalRawObjectHandles_;
    bool readMalformedObjectSeen_ {false};
    bool readMalformedStyleSeen_ {false};
    bool readMalformedMLeaderStyleSeen_ {false};
    bool readMalformedDictionaryVarSeen_ {false};
    bool readMalformedDictionaryWithDefaultSeen_ {false};
    bool readMalformedSortEntsTableSeen_ {false};
    bool readMalformedFieldListSeen_ {false};
    bool readMalformedFieldSeen_ {false};
    bool readMalformedRasterVariablesSeen_ {false};
    bool readMalformedWipeoutVariablesSeen_ {false};
    bool readMalformedVisualStyleSeen_ {false};
    bool readMalformedRenderSettingsSeen_ {false};
    bool readMalformedRenderEnvironmentSeen_ {false};
    bool readMalformedRenderGlobalSeen_ {false};
    bool readMalformedRenderEntrySeen_ {false};
    bool readMalformedRenderRapidSeen_ {false};
    bool readMalformedRenderMentalSeen_ {false};
    bool readMalformedMaterialSeen_ {false};
    bool readMalformedDbColorSeen_ {false};
    bool readMalformedLightListSeen_ {false};
    bool readMalformedScaleSeen_ {false};
    bool readMalformedIDBufferSeen_ {false};
    bool readMalformedLayerIndexSeen_ {false};
    bool readMalformedSpatialIndexSeen_ {false};
    bool readMalformedTableStyleSeen_ {false};
    bool readMalformedSpatialFilterSeen_ {false};
    bool readMalformedGeoDataSeen_ {false};
    bool readPdfUnderlaySeen_ {false};
    bool readDgnUnderlaySeen_ {false};
    bool readDwfUnderlaySeen_ {false};
    bool readPointCloudDefinitionSeen_ {false};
    bool readPointCloudDefinitionExSeen_ {false};
    bool readPointCloudReactorSeen_ {false};
    bool readPointCloudReactorExSeen_ {false};
    bool readMalformedPointCloudSeen_ {false};
    bool readPointCloudColorMapSeen_ {false};
    bool readMalformedPointCloudColorMapSeen_ {false};
    bool readNavisworksModelDefSeen_ {false};
    bool readMalformedNavisworksModelDefSeen_ {false};
    bool readSunStudySeen_ {false};
    bool readMotionPathSeen_ {false};
    bool readMalformedSunStudySeen_ {false};
    bool readMalformedMotionPathSeen_ {false};
    bool readCurvePathSeen_ {false};
    bool readPointPathSeen_ {false};
    bool readObjectPtrSeen_ {false};
    bool readMalformedCurvePathSeen_ {false};
    bool readMalformedPointPathSeen_ {false};
    bool readMalformedObjectPtrSeen_ {false};
    bool readPartialViewingIndexSeen_ {false};
    bool readMalformedPartialViewingIndexSeen_ {false};
    bool readSolidBackgroundSeen_ {false};
    bool readGradientBackgroundSeen_ {false};
    bool readGroundPlaneBackgroundSeen_ {false};
    bool readImageBackgroundSeen_ {false};
    bool readIblBackgroundSeen_ {false};
    bool readSkylightBackgroundSeen_ {false};
    bool readMalformedBackgroundSeen_ {false};
    bool readSectionManagerSeen_ {false};
    bool readSectionSettingsSeen_ {false};
    bool readMalformedSectionSeen_ {false};
    bool readTvDevicePropertiesSeen_ {false};
    bool readVxControlSeen_ {false};
    bool readVxTableRecordSeen_ {false};
    bool readMalformedTvDevicePropertiesSeen_ {false};
    bool readMalformedVxControlSeen_ {false};
    bool readMalformedVxTableRecordSeen_ {false};
    bool readImageSeen_ {false};
    bool readImageDefSeen_ {false};
    bool readImageReactorSeen_ {false};
    std::uint32_t readImageHandle_ {0};
    std::uint32_t readImageDefinitionHandle_ {0};
    std::uint32_t readImageReactorHandle_ {0};
    DRW_Line readLine_;
    dx_data data_;
};

class LocalDwgDateTimeInterface final : public dx_iface {
public:
    explicit LocalDwgDateTimeInterface(double dateTime)
        : dateTime_(dateTime) {}

    void setDateTime(double value) noexcept { dateTime_ = value; }

    void writeHeader(DRW_Header& data) override {
        data.vars.clear();
        data.addDouble("TDCREATE", dateTime_, 40);
    }

    void writeDwgClasses() override {}
    void collectDwgAppIds() override {}
    void writeBlocks() override {}
    void writeBlockRecords() override {}
    void writeEntities() override {}
    void writeObjects() override {}
    void writeLTypes() override {}
    void writeLayers() override {}
    void writeTextstyles() override {}
    void writeVports() override {}
    void writeDimstyles() override {}
    void writeViews() override {}
    void writeUCSs() override {}
    void writeAppId() override {}
    bool finalizeDwgWrite() override { return true; }
    bool finalizeDwgWriteStructure() override { return true; }

private:
    double dateTime_;
};

class PlotSettingsNodGraphWriter final : public dx_iface {
public:
    PlotSettingsNodGraphWriter(dwgRW& output, bool explicitHandle,
                               bool emptyPageName)
        : output_(output) {
        if (explicitHandle) {
            settings_.handle = 0x1234u;
            settings_.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        }
        settings_.pageSetupName = emptyPageName
            ? std::string() : "LOCAL_GRAPH_PAGE";
        expectedPageSetupName_ = settings_.pageSetupName.empty()
            ? "LIBDXFRW_PLOTSETTINGS_" + std::to_string(settings_.handle)
            : settings_.pageSetupName;
        expectedHandle_ = settings_.handle;
        settings_.printerConfig = "Local PDF.pc3";
        settings_.marginLeft = 1.0;
        settings_.paperWidth = 210.0;
        settings_.paperHeight = 297.0;
    }

    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeDwgClasses() override {
        registered_ = output_.registerPlotSettingsObjectClass(settings_.handle);
    }
    void collectDwgAppIds() override {}
    void writeBlocks() override {}
    void writeBlockRecords() override {}
    void writeEntities() override {}
    void writeLTypes() override {}
    void writeLayers() override {}
    void writeTextstyles() override {}
    void writeVports() override {}
    void writeViews() override {}
    void writeUCSs() override {}
    void writeDimstyles() override {}
    void writeAppId() override {}
    void writeObjects() override {
        written_ = registered_ && output_.writePlotSettings(&settings_);
        DRW::DwgObjectFrameReceipt frame;
        frameCaptured_ = written_ && output_.getLastDwgObjectFrame(frame)
            && frame.valid && frame.objectHandle != 0;
        if (frameCaptured_)
            plotSettingsHandle_ = frame.objectHandle;
        if (expectedHandle_ == 0)
            expectedHandle_ = plotSettingsHandle_;
    }

    bool registered() const { return registered_; }
    bool written() const { return written_; }
    bool frameCaptured() const { return frameCaptured_; }
    std::uint32_t plotSettingsHandle() const { return plotSettingsHandle_; }
    const std::string& expectedPageSetupName() const {
        return expectedPageSetupName_;
    }
    std::uint32_t expectedHandle() const { return expectedHandle_; }

private:
    dwgRW& output_;
    DRW_PlotSettings settings_;
    std::string expectedPageSetupName_;
    std::uint32_t expectedHandle_ {0};
    bool registered_ {false};
    bool written_ {false};
    bool frameCaptured_ {false};
    std::uint32_t plotSettingsHandle_ {0};
};

class PlotSettingsNodGraphReader final : public dx_iface {
public:
    explicit PlotSettingsNodGraphReader(DRW::Version version) : version_(version) {
        cData = &data_;
        currentBlock = data_.mBlock;
    }

    void addNamedObjectDictionary(const DRW_Dictionary& dictionary) override {
        if (dictionary.handle != DRW::DwgNamedObjectsDictionaryHandle)
            return;
        ++rootCount_;
        for (const DRW_Dictionary::Entry& entry : dictionary.m_entries) {
            if (entry.m_name == "ACAD_PLOTSETTINGS") {
                ++plotSettingsRootCount_;
                plotSettingsDictionaryHandle_ = entry.m_handle;
            }
        }
    }

    void addDictionary(const DRW_Dictionary& dictionary) override {
        dictionaries_.push_back(dictionary);
    }

    void addPlotSettings(const DRW_PlotSettings* settings) override {
        if (settings != nullptr)
            plotSettings_.push_back(*settings);
    }

    void addUnsupportedObject(const DRW_UnsupportedObject& object) override {
        if (object.m_recordName == "PLOTSETTINGS")
            plotSettingsRaw_.push_back(object);
    }

    void addDwgFramePublication(const DRW_DwgFramePublication& frame) override {
        if (frame.m_recordName == "PLOTSETTINGS")
            plotSettingsFrames_.push_back(frame);
    }

    bool hasClosedGraph(const std::string& expectedPageSetupName,
                        std::uint32_t expectedHandle) const {
        const DRW_Dictionary* plotSettingsDictionary = nullptr;
        std::size_t dictionaryMatches = 0u;
        for (const DRW_Dictionary& dictionary : dictionaries_) {
            if (dictionary.handle != plotSettingsDictionaryHandle_)
                continue;
            ++dictionaryMatches;
            plotSettingsDictionary = &dictionary;
        }
        if (rootCount_ != 1u || plotSettingsRootCount_ != 1u
            || plotSettingsDictionaryHandle_ == 0
            || dictionaryMatches != 1u || plotSettingsDictionary == nullptr
            || !plotSettingsDictionary->hasCompleteDwgEntries()
            || plotSettingsDictionary->parentHandle
                != DRW::DwgNamedObjectsDictionaryHandle
            || plotSettingsDictionary->hardOwner != 1
            || plotSettingsDictionary->m_entries.size() != 1u
            || plotSettingsDictionary->m_entries.front().m_name
                != expectedPageSetupName
            || plotSettings_.size() != 1u)
            return false;
        const DRW_PlotSettings& settings = plotSettings_.front();
        if (version_ == DRW::AC1015) {
            if (!settings.hasDwgCommonLinkTail() || plotSettingsRaw_.size() != 1u
                || plotSettingsFrames_.size() != 1u)
                return false;
            const auto& raw = plotSettingsRaw_.front();
            const auto& frame = plotSettingsFrames_.front();
            if (raw.m_handle != settings.handle || frame.m_handle != settings.handle
                || !drwDwgCommonLinkEvidenceValidated(raw.m_commonLinkEvidence)
                || !drwDwgCommonLinkEvidenceValidated(frame.m_commonLinkEvidence)
                || raw.m_parentHandle != settings.parentHandle
                || frame.m_parentHandle != settings.parentHandle
                || raw.m_reactorHandles != settings.reactorHandles
                || frame.m_reactorHandles != settings.reactorHandles
                || raw.m_xDictHandle != settings.xDictHandle
                || frame.m_xDictHandle != settings.xDictHandle)
                return false;
        }
        return settings.handle != 0
            && (expectedHandle == 0 || settings.handle == expectedHandle)
            && settings.handle
                == plotSettingsDictionary->m_entries.front().m_handle
            && settings.parentHandle == plotSettingsDictionaryHandle_
            && settings.pageSetupName == expectedPageSetupName
            && settings.printerConfig == "Local PDF.pc3"
            && settings.marginLeft == 1.0
            && settings.paperWidth == 210.0
            && settings.paperHeight == 297.0;
    }

private:
    DRW::Version version_;
    std::vector<DRW_UnsupportedObject> plotSettingsRaw_;
    std::vector<DRW_DwgFramePublication> plotSettingsFrames_;
    std::size_t rootCount_ {0};
    std::size_t plotSettingsRootCount_ {0};
    std::uint32_t plotSettingsDictionaryHandle_ {0};
    std::vector<DRW_Dictionary> dictionaries_;
    std::vector<DRW_PlotSettings> plotSettings_;
    dx_data data_;
};

bool runPlotSettingsNodGraphRoundTrip(
    const std::filesystem::path& outputPath, DRW::Version version,
    bool explicitHandle = false, bool emptyPageName = false) {
    if (std::filesystem::exists(outputPath)) {
        std::cerr << "Refusing to replace existing PlotSettings graph output\n";
        return false;
    }
    dwgRW output(outputPath.string().c_str());
    PlotSettingsNodGraphWriter source(output, explicitHandle, emptyPageName);
    const bool written = output.write(&source, version, true);
    if (!written || !source.registered() || !source.written()
        || !source.frameCaptured()) {
        const DRW_OperationDiagnostic diagnostic = output.getLastDiagnostic();
        std::cerr << "PlotSettings graph write failed: " << diagnostic.code
                  << " — " << diagnostic.message << '\n';
        return false;
    }

    dwgRW input(outputPath.string().c_str());
    PlotSettingsNodGraphReader capture(version);
    const bool read = input.read(&capture, false);
    if (!read || !capture.hasClosedGraph(source.expectedPageSetupName(),
                                         source.expectedHandle())) {
        std::cerr << "PlotSettings NOD graph did not close on readback"
                  << " (read=" << read << ")\n";
        return false;
    }
    return true;
}

class CliBatchDwgSource final : public dx_iface {
public:
    explicit CliBatchDwgSource(dwgRW* writer) : writer_(writer) {}

    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeDwgClasses() override {}
    void collectDwgAppIds() override {}
    void writeBlocks() override {}
    void writeBlockRecords() override {}
    void writeEntities() override {
        if (writer_ == nullptr)
            return;
        DRW_Line line;
        line.basePoint = DRW_Coord(1.0, 2.0, 3.0);
        line.secPoint = DRW_Coord(4.0, 5.0, 6.0);
        wroteLine_ = writer_->writeLine(&line);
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
    bool finalizeDwgWrite() override { return wroteLine_; }
    bool finalizeDwgWriteStructure() override { return true; }

    bool wroteLine() const noexcept { return wroteLine_; }

private:
    dwgRW* writer_ {nullptr};
    bool wroteLine_ {false};
};

class CliPrimitiveDwgSource final : public dx_iface {
public:
    explicit CliPrimitiveDwgSource(dwgRW* writer) : writer_(writer) {}

    void writeHeader(DRW_Header& header) override {
        header.vars.clear();
        // Give native consumers an unambiguous millimetre calibration.
        header.addInt("$INSUNITS", 4, 70);
        header.addInt("$MEASUREMENT", 1, 70);
    }
    void writeDwgClasses() override {}
    void collectDwgAppIds() override {}
    void writeBlocks() override {}
    void writeBlockRecords() override {}
    void writeEntities() override {
        if (writer_ == nullptr)
            return;
        DRW_Point point;
        point.basePoint = {21.0, 22.0, 23.0};
        wrotePoint_ = writer_->writePoint(&point) && point.handle != 0u;

        DRW_Line line;
        line.basePoint = {1.0, 2.0, 3.0};
        line.secPoint = {4.0, 5.0, 6.0};
        wroteLine_ = writer_->writeLine(&line) && line.handle != 0u;

        DRW_Circle circle;
        circle.basePoint = {10.0, 11.0, 12.0};
        circle.radious = 2.5;
        wroteCircle_ = writer_->writeCircle(&circle) && circle.handle != 0u;

        DRW_Arc arc;
        arc.basePoint = {13.0, 14.0, 15.0};
        arc.radious = 3.5;
        arc.staangle = 0.25;
        arc.endangle = 1.25;
        wroteArc_ = writer_->writeArc(&arc) && arc.handle != 0u;

        DRW_Ellipse ellipse;
        ellipse.basePoint = {26.0, 27.0, 28.0};
        ellipse.secPoint = {4.0, 0.0, 0.0};
        ellipse.ratio = 0.5;
        ellipse.staparam = 0.0;
        ellipse.endparam = 6.283185307179586476925286766559;
        wroteEllipse_ = writer_->writeEllipse(&ellipse)
            && ellipse.handle != 0u;

        DRW_LWPolyline polyline;
        polyline.vertexnum = 3;
        polyline.addVertex(DRW_Vertex2D(16.0, 17.0, 0.0));
        polyline.addVertex(DRW_Vertex2D(18.0, 17.0, 0.0));
        polyline.addVertex(DRW_Vertex2D(18.0, 20.0, 0.0));
        wrotePolyline_ = writer_->writeLWPolyline(&polyline)
            && polyline.handle != 0u;

        DRW_Polyline spatialPolyline;
        spatialPolyline.flags = 8; // 3D POLYLINE; its vertices are WCS points.
        spatialPolyline.vertexcount = 4;
        const std::array<DRW_Coord, 4> spatialPoints {{
            {61.0, 62.0, 1.0}, {64.0, 62.0, 4.0},
            {65.0, 66.0, 5.0}, {70.0, 68.0, 8.0}}};
        for (const DRW_Coord& point : spatialPoints) {
            DRW_Vertex vertex(point.x, point.y, point.z, 0.0);
            vertex.setDwgSubtype(DRW_Vertex::DwgSubtype::Vertex3D);
            spatialPolyline.addVertex(vertex);
        }
        wrote3dPolyline_ = writer_->writePolyline(&spatialPolyline)
            && spatialPolyline.handle != 0u;

        // A single planar polyface quad exercises the mesh consumer route
        // independently of the wireframe 3D POLYLINE above.
        DRW_Polyline polyface;
        polyface.flags = 64;
        polyface.vertexcount = 4;
        polyface.facecount = 1;
        const std::array<DRW_Coord, 4> polyfacePoints {{
            {121.0, 122.0, 1.0}, {124.0, 122.0, 4.0},
            {124.0, 126.0, 8.0}, {121.0, 126.0, 5.0}}};
        for (const DRW_Coord& point : polyfacePoints) {
            DRW_Vertex vertex(point.x, point.y, point.z, 0.0);
            vertex.setDwgSubtype(DRW_Vertex::DwgSubtype::Polyface);
            polyface.addVertex(vertex);
        }
        DRW_Vertex polyfaceFace;
        polyfaceFace.setDwgSubtype(DRW_Vertex::DwgSubtype::PolyfaceFace);
        polyfaceFace.vindex1 = 1;
        polyfaceFace.vindex2 = 2;
        polyfaceFace.vindex3 = 3;
        polyfaceFace.vindex4 = 4;
        polyface.addVertex(polyfaceFace);
        wrotePolyface_ = writer_->writePolyline(&polyface)
            && polyface.handle != 0u;

        // SOLID is a filled surface entity that older CAD consumers can
        // represent directly even when they do not support 3DFACE/POLYFACE.
        DRW_Solid solid;
        solid.basePoint = {141.0, 142.0, 13.0};
        solid.secPoint = {144.0, 142.0, 13.0};
        // SOLID traverses corners in 1-2-4-3 order, unlike 3DFACE.
        solid.thirdPoint = {141.0, 146.0, 13.0};
        solid.fourPoint = {144.0, 146.0, 13.0};
        wroteSolid_ = writer_->writeSolid(&solid) && solid.handle != 0u;

        // A tilted planar face checks actual 3D surface transport through
        // DWG, DXF, and the native consumer, beyond wire-level entity counts.
        DRW_3Dface face;
        face.basePoint = {101.0, 102.0, 1.0};
        face.secPoint = {104.0, 102.0, 4.0};
        face.thirdPoint = {104.0, 106.0, 8.0};
        face.fourPoint = {101.0, 106.0, 5.0};
        wrote3dFace_ = writer_->write3dface(&face) && face.handle != 0u;

        DRW_Polyline closed2dPolyline;
        closed2dPolyline.flags = 1; // Closed classic 2D POLYLINE.
        closed2dPolyline.vertexcount = 4;
        const std::array<DRW_Coord, 4> closed2dPoints {{
            {91.0, 92.0, 0.0}, {95.0, 92.0, 0.0},
            {95.0, 96.0, 0.0}, {91.0, 96.0, 0.0}}};
        for (const DRW_Coord& point : closed2dPoints) {
            DRW_Vertex vertex(point.x, point.y, point.z, 0.0);
            vertex.setDwgSubtype(DRW_Vertex::DwgSubtype::Vertex2D);
            closed2dPolyline.addVertex(vertex);
        }
        wroteClosed2dPolyline_ = writer_->writePolyline(&closed2dPolyline)
            && closed2dPolyline.handle != 0u;

        DRW_Spline spline;
        spline.m_scenario = 1;
        spline.degree = 2;
        spline.nknots = 6;
        spline.ncontrol = 3;
        spline.knotslist = {0.0, 0.0, 0.0, 1.0, 1.0, 1.0};
        spline.normalVec = {0.0, 0.0, 1.0};
        spline.controllist.push_back(
            std::make_shared<DRW_Coord>(31.0, 32.0, 33.0));
        spline.controllist.push_back(
            std::make_shared<DRW_Coord>(33.0, 37.0, 35.0));
        spline.controllist.push_back(
            std::make_shared<DRW_Coord>(35.0, 32.0, 37.0));
        wroteSpline_ = writer_->writeSpline(&spline)
            && spline.handle != 0u;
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
    bool finalizeDwgWrite() override {
        return wrotePoint_ && wroteLine_ && wroteCircle_ && wroteArc_
            && wroteEllipse_ && wrotePolyline_ && wrote3dPolyline_
            && wrotePolyface_ && wroteSolid_ && wrote3dFace_
            && wroteClosed2dPolyline_ && wroteSpline_;
    }
    bool finalizeDwgWriteStructure() override { return true; }

private:
    dwgRW* writer_ {nullptr};
    bool wroteLine_ {false};
    bool wrotePoint_ {false};
    bool wroteCircle_ {false};
    bool wroteArc_ {false};
    bool wroteEllipse_ {false};
    bool wrotePolyline_ {false};
    bool wrote3dPolyline_ {false};
    bool wrotePolyface_ {false};
    bool wroteSolid_ {false};
    bool wrote3dFace_ {false};
    bool wroteClosed2dPolyline_ {false};
    bool wroteSpline_ {false};
};
}
