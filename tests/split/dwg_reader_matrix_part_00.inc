#line 1 "tests/dwg_reader_matrix_tests.cpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <new>
#include <optional>
#include <sstream>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "libdwgr.h"
#include "dx_iface.h"
#include "drw_classes.h"

#include "intern/dwgreader15.h"
#include "intern/dwgreader18.h"
#include "intern/dwgreader21.h"
#include "intern/dwgreader24.h"
#include "intern/dwgreader27.h"
#include "intern/dwgreader32.h"
#include "intern/dwgreaderR11.h"
#include "intern/dwgreaderR1_40.h"
#include "intern/dwgreader.h"
#include "intern/dwgbufferw.h"
#include "intern/dwgutil.h"
#include "intern/drw_textcodec.h"
#include "intern/dwgtemplate.h"
#include "intern/dwgheadersection.h"
#include "intern/dxfwriter.h"
#include "intern/dwg_header_time.h"
#include "intern/dwgobjectframe.h"
#include "../persistent_manager_test_helpers.h"
#include "../associative_constraint_group_test_helpers.h"
#include "intern/dwgwriter15.h"
#include "intern/dwgwriter18.h"
#include "intern/dwgwriter21.h"
#include "intern/dwgwriter24.h"
#include "intern/dwgwriter27.h"
#include "intern/dwgwriter32.h"
#include "intern/dwgsafety.h"

class DwgBlockRecordXrefWireTestAccess {
public:
    static bool handleTail(dwgWriter15& writer, std::uint32_t handle, std::uint16_t type,
                           const std::vector<std::uint8_t>& expected) {
        const auto version = writer.m_version;
        const auto it = std::find_if(writer.m_objectMap.begin(), writer.m_objectMap.end(),
            [handle](const auto& entry) { return entry.first == handle; });
        auto& bytes = writer.m_buf.data();
        dwgBuffer input(bytes.data(), bytes.size());
        DwgObjectFrame frame;
        if (it == writer.m_objectMap.end() || !frame.readAt(input, version, it->second)) return false;
        dwgBuffer body(frame.body().data(), frame.body().size());
        if (body.getObjType(version) != type) return false;
        const auto start = version < DRW::AC1024 ? body.getRawLong32() : frame.objectDataBitSize();
        if (!body.setPosition(start / 8u)) return false;
        body.setBitPos(start % 8u);
        for (auto byte : expected)
            if (body.getRawChar8() != byte) return false;
        return body.isGood() && frame.body().size() * 8u - start - expected.size() * 8u < 8u;
    }

    static bool ac1015LtypeCount(std::uint16_t count) {
        DRW_Header header;
        dwgWriter15 writer(nullptr, &header);
        if (!writer.prepareDwgClassManifest() || !writer.writeFileHeaderStub()
            || !writer.writeDwgHeader() || !writer.writeDwgClasses()) return false;
        for (std::uint32_t i = 1; i < count; ++i) {
            DRW_LType type;
            type.updateValues("T" + std::to_string(i), "test", 2, 1.0, {.5, -.5});
            if (!writer.addLType(type)) return false;
        }
        if (!writer.writeDwgObjects()) return false;
        const auto it = std::find_if(writer.m_objectMap.cbegin(), writer.m_objectMap.cend(),
            [](const auto& entry) { return entry.first == DRW::DwgLtypeControlHandle; });
        if (it == writer.m_objectMap.cend()) return false;
        auto& bytes = writer.m_buf.data();
        dwgBuffer input(bytes.data(), bytes.size());
        DwgObjectFrame frame;
        if (!frame.readAt(input, DRW::AC1015, it->second)) return false;
        dwgBuffer body(frame.body().data(), frame.body().size());
        if (body.getObjType(DRW::AC1015) != DRW::DwgLTypeControlObjectType) return false;
        const auto boundary = body.getRawLong32();
        if (body.getHandle().ref != DRW::DwgLtypeControlHandle || body.getBitShort() != 0
            || body.getBitLong() != 0) return false;
        dwgBuffer tag = body.forkIndependent();
        if (tag.get2Bits() != (count < 256u ? 1u : 0u)
            || body.getBitLong() != count
            || body.getPosition() * 8u + body.getBitPos() != boundary) return false;
        const auto owner = body.getHandle(), xdict = body.getHandle();
        if (owner.code != DRW::DwgSoftPointer || owner.ref != 0
            || xdict.code != DRW::DwgHardOwnership || xdict.ref != 0) return false;
        for (std::uint32_t index = 0; index < count + 2u; ++index) {
            const auto child = body.getHandle();
            const auto expectedRole = index < count ? DRW::DwgSoftOwnership
                                                    : DRW::DwgHardOwnership;
            const bool fixedIdentityMatches = index == 0u
                ? child.ref == DRW::DwgLtypeContinuousHandle
                : (index == count
                       ? child.ref == DRW::DwgLtypeByLayerHandle
                       : (index == count + 1u
                              ? child.ref == DRW::DwgLtypeByBlockHandle
                              : true));
            if (!body.isGood() || child.code != expectedRole
                || !fixedIdentityMatches) return false;
        }
        dwgBuffer reread(frame.body().data(), frame.body().size());
        DRW_ObjControl control;
        return control.parseDwg(DRW::AC1015, &reread, 0)
            && control.orderedHandleSlots.size() == static_cast<std::size_t>(count) + 2u;
    }
};

class DwgHeaderCurrentTestAccess {
public:
    static std::array<std::uint32_t, 19> offsets(const dwgWriter& writer) {
        return writer.m_headerCurrentReferenceBits;
    }
};

class DrwObjectEncodeTestAccess {
public:
    static bool encodeLtype(DRW_LType& type, DRW::Version version, dwgBufferW& data,
                            dwgBufferW& strings, dwgBufferW& handles, bool typedLegacy) {
        return type.encodeDwgForWriter(version, &data, &strings, &handles, typedLegacy);
    }
    static bool encodeLayer(DRW_Layer& layer, DRW::Version version, dwgBufferW& data,
                            dwgBufferW& strings, dwgBufferW& handles, bool typedLegacy) {
        return layer.encodeDwgForWriter(version, &data, &strings, &handles, typedLegacy);
    }
    static bool encodeTextstyle(DRW_Textstyle& style, DRW::Version version,
                                dwgBufferW& data, dwgBufferW& strings,
                                dwgBufferW& handles, bool typedLegacy) {
        return style.encodeDwgForWriter(version, &data, &strings, &handles, typedLegacy);
    }
    static bool encodeDictionary(DRW_Dictionary& dictionary, DRW::Version version,
                                 dwgBufferW& data, dwgBufferW& strings,
                                 dwgBufferW& handles, bool typedNulls) {
        return dictionary.encodeDwgImpl(version, &data, &strings, &handles,
                                        false, typedNulls);
    }
    static bool encodeDimstyle(DRW_Dimstyle& style, DRW::Version version,
                               dwgBufferW& data, dwgBufferW& strings,
                               dwgBufferW& handles, bool typedNulls) {
        return style.encodeDwgForWriter(version, &data, &strings, &handles,
                                        typedNulls);
    }
    static bool encodeAppId(DRW_AppId& appId, DRW::Version version,
                            dwgBufferW& data, dwgBufferW& strings,
                            dwgBufferW& handles, bool typedNull) {
        return appId.encodeDwgForWriter(version, &data, &strings, &handles,
                                        typedNull);
    }
    static bool encodeVport(DRW_Vport& viewport, DRW::Version version,
                            dwgBufferW& data, dwgBufferW& strings,
                            dwgBufferW& handles, bool typedNulls) {
        return viewport.encodeDwgForWriter(version, &data, &strings, &handles,
                                           typedNulls);
    }
};

class DrwHeaderEncodeTestAccess {
public:
    static void setControlHandles(DRW_Header& header) {
        header.blockCtrl = 0xa1u;
        header.layerCtrl = 0xa2u;
        header.styleCtrl = 0xa3u;
        header.linetypeCtrl = 0xa4u;
        header.viewCtrl = 0xa5u;
        header.ucsCtrl = 0xa6u;
        header.vportCtrl = 0xa7u;
        header.appidCtrl = 0xa8u;
        header.dimstyleCtrl = 0xa9u;
        header.vpEntHeaderCtrl = 0xaau;
    }
    static void decodeFlags(DRW_Header& header, std::uint32_t flags) {
        header.decodeDwgHeaderFlags(flags);
    }
    static bool encodeFlags(const DRW_Header& header, std::uint32_t& flags) {
        return header.encodeDwgHeaderFlags(flags);
    }
    static std::uint32_t rawFlags(const DRW_Header& header) {
        return header.m_dwgHeaderFlags;
    }
    static bool dxfFlagsWritable(const DRW_Header& header) {
        return header.canWriteDxfHeaderFlags();
    }
    static void setRawFlags(DRW_Header& header, std::uint32_t flags) {
        header.m_dwgHeaderFlags = flags;
    }
};

class DwgBlockOwnershipTestAccess {
public:
    static bool parse(DRW_Block_Record& record, DRW::Version version,
                      dwgBuffer& buffer) {
        return record.parseDwg(version, &buffer);
    }

    static void setEntityHandles(DRW_Block_Record& record,
                                 std::vector<std::uint32_t> handles) {
        record.entMap = std::move(handles);
    }

    static void setLegacyEntityChain(DRW_Block_Record& record,
                                     std::uint32_t first,
                                     std::uint32_t last) {
        record.firstEH = first;
        record.lastEH = last;
    }

    static void setDelimiters(DRW_Block_Record& record,
                              std::uint32_t block,
                              std::uint32_t endBlock) {
        record.block = block;
        record.endBlock = endBlock;
    }
};

class DwgTemplateTestAccess {
public:
    static void setInterface(dwgRW& reader, DRW_Interface* interface_) {
        reader.iface = interface_;
    }
};

std::vector<std::uint8_t> makeGeneratedR2000XrefBlockRecord(
    DRW::Version version, std::uint16_t xrefIndexPlusOne, bool overlaid,
    bool xrefUnloaded = false, int wrongBodyRoleField = -1,
    std::uint8_t relativeBlockControlCode = 0u) {
    dwgBufferW output;
    output.putObjType(version,
                      static_cast<std::uint16_t>(DRW::BLOCK_RECORD));
    output.putRawLong32(0u); // Legacy object-size sentinel: inline handles.

    const auto makeHandle = [](std::uint8_t code, std::uint32_t reference) {
        dwgHandle value;
        value.code = code;
        value.ref = reference;
        return value;
    };
    int bodyRoleField = 0;
    const auto putBodyHandle = [&output, &makeHandle, &bodyRoleField,
                                wrongBodyRoleField](std::uint8_t code,
                                                    std::uint32_t reference) {
        if (bodyRoleField++ == wrongBodyRoleField)
            code = code == DRW::DwgSoftPointer ? DRW::DwgHardPointer
                : DRW::DwgSoftPointer;
        output.putHandle(makeHandle(code, reference));
    };
    output.putHandle(makeHandle(
        0u, relativeBlockControlCode != 0u ? 2u : 0x200u));
    // Object's own handle.
    output.putBitShort(0u); // EED terminator.
    output.putBitLong(0); // Reactor count.
    if (version > DRW::AC1015)
        output.putBoolBit(false); // No extension dictionary; pointer follows.

    output.putVariableText(version, "XREF_TEST");
    output.putBoolBit(true); // is_xref_ref
    output.putBitShort(xrefIndexPlusOne);
    output.putBoolBit(true); // xref-dependent
    output.putBoolBit(false); // anonymous
    output.putBoolBit(false); // has attributes
    output.putBoolBit(true); // BLOCK is an XREF
    output.putBoolBit(overlaid);
    output.putBoolBit(xrefUnloaded); // Wire 0 means loaded (ODA §20.4.52).
    output.put3BitDouble(DRW_Coord(0.0, 0.0, 0.0));
    output.putVariableText(version, "refs/linked.dwg");
    output.putRawChar8(0u); // No INSERT references; terminates the list.
    output.putVariableText(version, "generated XREF test");
    output.putBitLong(0); // Preview size.

    // Common table links followed by BLOCK_HEADER links. XREF records do not
    // carry first/last entity handles, so the next reference is ENDBLK.
    if (relativeBlockControlCode != 0u) {
        // ODA §2.13 codes 0x6/0x8/0xA/0xC encode relative soft pointers.
        if (relativeBlockControlCode == 0x0Au
            || relativeBlockControlCode == 0x0Cu)
            output.putFixedHandle(relativeBlockControlCode, 1u, 1u);
        else
            output.putHandle(makeHandle(relativeBlockControlCode, 0u));
    } else {
        putBodyHandle(DRW::DwgSoftPointer, 0x10u); // BLOCK_CONTROL
    }
    output.putHandle(makeHandle(DRW::DwgHardOwnership, 0u)); // XDictionary
    putBodyHandle(DRW::DwgHardPointer, 0u); // XREF pointer
    putBodyHandle(DRW::DwgHardOwnership, 0x201u); // BLOCK
    putBodyHandle(DRW::DwgHardOwnership, 0x202u); // ENDBLK
    putBodyHandle(DRW::DwgHardPointer, 0u); // LAYOUT
    return output.data();
}

std::vector<std::uint8_t> makeGeneratedR2000NonXrefBlockRecord(
    DRW::Version version, int wrongBodyRoleField = -1) {
    dwgBufferW output;
    output.putObjType(version,
                      static_cast<std::uint16_t>(DRW::BLOCK_RECORD));
    output.putRawLong32(0u); // Legacy object-size sentinel: inline handles.

    const auto makeHandle = [](std::uint8_t code, std::uint32_t reference) {
        dwgHandle value;
        value.code = code;
        value.ref = reference;
        return value;
    };
    int bodyRoleField = 0;
    const auto putBodyHandle = [&output, &makeHandle, &bodyRoleField,
                                wrongBodyRoleField](std::uint8_t code,
                                                    std::uint32_t reference) {
        if (bodyRoleField++ == wrongBodyRoleField)
            code = code == DRW::DwgSoftPointer ? DRW::DwgHardPointer
                : DRW::DwgSoftPointer;
        output.putHandle(makeHandle(code, reference));
    };
    output.putHandle(makeHandle(DRW::DwgNullReference, 0x200u));
    output.putBitShort(0u); // EED terminator.
    output.putBitLong(0); // Reactor count.
    if (version > DRW::AC1015)
        output.putBoolBit(false); // XDictionary handle follows.
    output.putVariableText(version, "BLOCK_ROLE_TEST");
    output.putBoolBit(false); // is_xref_ref
    output.putBitShort(0u); // xrefindex+1
    output.putBoolBit(false); // xref-dependent
    output.putBoolBit(false); // anonymous
    output.putBoolBit(false); // has attributes
    output.putBoolBit(false); // not an XREF
    output.putBoolBit(false); // not overlaid
    if (version > DRW::AC1014)
        output.putBoolBit(false); // loaded (wire zero)
    if (version > DRW::AC1015)
        output.putBitLong(2); // Owned Object Count.
    output.put3BitDouble(DRW_Coord(0.0, 0.0, 0.0));
    output.putVariableText(version, "");
    output.putRawChar8(1u); // Two non-zero INSERT count markers.
    output.putRawChar8(1u);
    output.putRawChar8(0u); // INSERT count terminator.
    output.putVariableText(version, "generated BLOCK_HEADER handle test");
    output.putBitLong(0); // Preview size.
    putBodyHandle(DRW::DwgSoftPointer, 0x10u); // BLOCK_CONTROL
    output.putHandle(makeHandle(DRW::DwgHardOwnership, 0x203u)); // XDictionary
    putBodyHandle(DRW::DwgHardPointer, 0u); // XREF pointer
    putBodyHandle(DRW::DwgHardOwnership, 0x201u); // BLOCK
    if (version > DRW::AC1015) {
        putBodyHandle(DRW::DwgHardOwnership, 0x210u); // Owned entity 1
        putBodyHandle(DRW::DwgHardOwnership, 0x211u); // Owned entity 2
    } else {
        putBodyHandle(DRW::DwgSoftPointer, 0x210u); // First entity
        putBodyHandle(DRW::DwgSoftPointer, 0x211u); // Last entity
    }
    putBodyHandle(DRW::DwgHardOwnership, 0x202u); // ENDBLK
    putBodyHandle(DRW::DwgSoftPointer, 0x220u); // INSERT 1
    putBodyHandle(DRW::DwgSoftPointer, 0x221u); // INSERT 2
    putBodyHandle(DRW::DwgHardPointer, 0x230u); // LAYOUT
    return output.data();
}

void setAttribNextForTest(DRW_Attrib& attribute, std::uint32_t nextHandle);

class PolylineStageTestReader final : public dwgReader21 {
public:
    using dwgReader::walkBlockRecordEntities;
    using Outcome = DwgMappedEntityOutcome;
    using StageFailure = DwgPolylineStageFailurePoint;
    using PendingStateForAccounting = PendingPolylineState;
    using OrphanStateForAccounting = OrphanPolylineVertexState;

    PolylineStageTestReader()
        : dwgReader21(std::make_unique<dwgBuffer>(nullptr, 0u), nullptr) {
        version = DRW::AC1021;
    }

    bool addFrame(std::uint32_t handle) {
        return ObjectMap.emplace(handle, objHandle(0u, handle, handle)).second;
    }

    void setReaderVersionForTest(DRW::Version value) {
        version = value;
        decoder.setVersion(value, false);
    }

    void setLegacyNextForTest(std::uint32_t value) { nextEntLink = value; }
    std::uint32_t legacyNextForTest() const { return nextEntLink; }
    bool isQuarantinedForTest(std::uint32_t handle) const {
        return m_quarantinedEntityHandles.find(handle)
            != m_quarantinedEntityHandles.end();
    }

    bool setSourceOrdinal(std::uint32_t handle, std::uint64_t ordinal) {
        const auto found = ObjectMap.find(handle);
        if (found == ObjectMap.end())
            return false;
        found->second.sourceOrdinal = ordinal;
        return true;
    }

    bool seedPendingCoverageForTest(std::uint32_t handle) {
        const auto found = ObjectMap.find(handle);
        if (found == ObjectMap.end() || !m_dwgSourceFrameLedger.empty() ||
            !m_dwgSourceFrameIndexes.empty())
            return false;
        DRW_DwgFrameCoverageEntry entry;
        entry.m_handle = handle;
        entry.m_sourceOffset = found->second.loc;
        entry.m_sourceMapOrdinal = found->second.sourceOrdinal;
        entry.m_sourceOffsetSpace = found->second.sourceOffsetSpace;
        try {
            m_dwgSourceFrameLedger.push_back(entry);
            if (!m_dwgSourceFrameIndexes.emplace(handle, 0u).second) {
                m_dwgSourceFrameLedger.clear();
                return false;
            }
        } catch (...) {
            m_dwgSourceFrameLedger.clear();
            m_dwgSourceFrameIndexes.clear();
            return false;
        }
        m_dwgFrameCoverageStatus = DRW_DwgFrameCoverageStatus::InProgress;
        return true;
    }

    void configureResidualRestoreForTest(std::uint32_t handle,
                                         std::size_t restoreAttempts) {
        m_residualRestoreHandle = handle;
        m_residualRestoreAttempts = restoreAttempts;
        m_residualReadAttempts = 0u;
    }

    std::size_t residualReadAttemptsForTest() const noexcept {
        return m_residualReadAttempts;
    }

    bool readDwgEntity(dwgBuffer *dbuf, objHandle &obj, DRW_Interface &intfa,
                       bool *frameFailure,
                       DwgIntegrityAddressSpace offsetSpace) override {
        if (obj.handle != m_residualRestoreHandle) {
            return dwgReader21::readDwgEntity(dbuf, obj, intfa, frameFailure,
                                               offsetSpace);
        }
        ++m_residualReadAttempts;
        if (m_residualRestoreAttempts != 0u) {
            --m_residualRestoreAttempts;
            if (!ObjectMap.emplace(obj.handle, obj).second) {
                if (frameFailure != nullptr)
                    *frameFailure = true;
                return false;
            }
            return false;
        }

        DRW_DwgFramePublication publication;
        publication.m_handle = obj.handle;
        publication.m_version = version;
        publication.m_sourceOffset = obj.loc;
        publication.m_sourceMapOrdinal = obj.sourceOrdinal;
        publication.m_sourceOffsetSpace = obj.sourceOffsetSpace;
        publication.m_hasSourceLocation = true;
        publication.m_encodedType = static_cast<int>(obj.type);
        publication.m_resolvedType = static_cast<int>(obj.type);
        publication.m_isEntity = true;
        publication.m_carrier = DRW_DwgFramePublication::Carrier::Typed;
        if (!publishDwgFramePublication(intfa, std::move(publication))) {
            if (frameFailure != nullptr)
                *frameFailure = true;
            return false;
        }
        return true;
    }

    bool runEntitySweep(std::vector<std::uint8_t>& source,
                        DRW_Interface& sink) {
        dwgBuffer input(source.data(), source.size(), &decoder);
        return dwgReader::readDwgEntities(
            sink, &input, DwgIntegrityAddressSpace::PhysicalFile);
    }

    bool addEncodedEntityFrame(
        std::vector<std::uint8_t>& source, std::uint32_t type,
        std::uint32_t handle,
        const std::function<bool(dwgBufferW*, dwgBufferW*)>& encode,
        DRW::Version frameVersion = DRW::AC1021) {
        dwgBufferW body;
        dwgBufferW handles;
        if (!encode(&body, &handles) || !body.isGood() || !handles.isGood())
            return false;
        const std::uint64_t objectDataBits = body.bitCount();
        const bool inlineLegacyHandles =
            frameVersion > DRW::AC1014 && frameVersion < DRW::AC1021;
        if (body.size() == 0u ||
            body.size() > static_cast<std::size_t>(
                              (std::numeric_limits<std::uint32_t>::max)() / 8u) ||
            handles.size() > (std::numeric_limits<std::size_t>::max)() -
                                 body.size())
            return false;

        const std::uint8_t bsCode =
            static_cast<std::uint8_t>((body.data()[0] >> 6u) & 0x03u);
        const std::size_t objectSizeBitOffset =
            (bsCode == 0x01u) ? 10u : (bsCode == 0x00u) ? 18u : 2u;
        if (inlineLegacyHandles) {
            body.patchRawLong32AtBit(
                objectSizeBitOffset, static_cast<std::uint32_t>(objectDataBits));
            if (!handles.data().empty())
                body.putBytes(handles.data().data(), handles.data().size());
            body.alignToByte();
        } else {
            body.alignToByte();
            handles.alignToByte();
            body.patchRawLong32AtBit(
                objectSizeBitOffset,
                static_cast<std::uint32_t>(body.size() * 8u));
        }
        if (!body.isGood() || !handles.isGood())
            return false;

        dwgBufferW frame;
        const std::size_t sourceOffset = source.size();
        const std::size_t frameStart = frame.size();
        const std::size_t totalBodyBytes =
            body.size() + (inlineLegacyHandles ? 0u : handles.size());
        if (totalBodyBytes > static_cast<std::size_t>(
                                 (std::numeric_limits<std::int32_t>::max)()))
            return false;
        frame.putModularShort(static_cast<std::int32_t>(totalBodyBytes));
        frame.putBytes(body.data().data(), body.data().size());
        if (!inlineLegacyHandles && !handles.data().empty())
            frame.putBytes(handles.data().data(), handles.data().size());
        const std::uint16_t crc =
            frame.crc16(0xC0C1u, frameStart, frame.size());
        frame.putRawShort16(crc);
        if (!frame.isGood() || sourceOffset > static_cast<std::size_t>(
                                                (std::numeric_limits<std::int32_t>::max)()) ||
            !ObjectMap.emplace(handle,
                               objHandle(type, handle,
                                         static_cast<std::uint32_t>(sourceOffset)))
                 .second)
            return false;
        source.insert(source.end(), frame.data().begin(), frame.data().end());
        return true;
    }

    bool preflightPolylineOwnership(
        const std::vector<const DRW_Block_Record*>& records,
        std::vector<std::uint8_t>& source) {
        decoder.setVersion(version, false);
        dwgBuffer input(source.data(), source.size(), &decoder);
        return preflightMappedPolylineOwnership(records, &input);
    }

    bool hasInvalidPolylineOwner(std::uint32_t handle) const {
        return m_invalidPolylineOwners.find(handle) !=
               m_invalidPolylineOwners.end();
    }
    std::size_t entityParseFailures() const { return m_entityParseFailures; }
    const std::vector<DwgEntityFailureDiagnostic>& entityFailures() const {
        return m_entityFailureDiagnostics;
    }
    bool readHandleMapSection(std::vector<std::uint8_t>& bytes) {
        dwgBuffer mapBuffer(bytes.data(), bytes.size());
        return dwgReader::readDwgHandles(
            &mapBuffer, 0u, bytes.size(),
            (std::numeric_limits<std::uint64_t>::max)(),
            DwgIntegrityAddressSpace::DecodedBuffer, 77);
    }

    Outcome stageParent(DRW_Polyline parent, DRW_Interface &interface,
                        bool &frameRemainsInMap) {
        return stageWithFrame(
            parent.handle, interface, frameRemainsInMap,
            [this, &parent, &interface](
                const DRW_DwgFramePublication &publication) {
                return stagePendingPolyline(std::move(parent), publication,
                                            interface);
            });
    }

    Outcome stageInsert(DRW_Insert insert, DRW_Interface &interface,
                        bool &frameRemainsInMap) {
        return stageWithFrame(
            insert.handle, interface, frameRemainsInMap,
            [this, &insert, &interface](
                const DRW_DwgFramePublication &publication) {
                return stagePendingInsert(std::move(insert), publication,
                                          interface);
            });
    }

    Outcome stageAttribute(std::uint32_t sourceFrameHandle,
                           std::uint32_t ownerHandle,
                           std::uint32_t attributeHandle,
                           DRW_Interface &interface,
                           bool &frameRemainsInMap,
                           std::uint32_t nextHandle = DRW::NoHandle) {
        DRW_Attrib attribute;
        attribute.handle = attributeHandle;
        attribute.parentHandle = ownerHandle;
        setAttribNextForTest(attribute, nextHandle);
        auto staged = std::make_shared<DRW_Attrib>(std::move(attribute));
        return stageWithFrame(
            sourceFrameHandle, interface, frameRemainsInMap,
            [this, &staged, &interface](
                const DRW_DwgFramePublication &publication) {
                return stagePendingAttribute(std::move(staged), publication,
                                             interface);
            });
    }

    Outcome stageVertex(DRW_Vertex vertex, DRW_Interface &interface,
                        bool &frameRemainsInMap) {
        return stageWithFrame(
            vertex.handle, interface, frameRemainsInMap,
            [this, &vertex, &interface](
                const DRW_DwgFramePublication &publication) {
                return stagePendingPolylineVertex(std::move(vertex),
                                                  publication, interface);
            });
    }

    Outcome stageSequenceEnd(std::uint32_t handle, std::uint32_t owner,
                             DRW_Interface &interface,
                             bool &frameRemainsInMap) {
        return stageWithFrame(
            handle, interface, frameRemainsInMap,
            [this, handle, owner, &interface](
                const DRW_DwgFramePublication &publication) {
                return stagePendingSeqEnd(handle, owner, publication,
                                          interface);
            });
    }

    bool validateState() { return validateStagedCompoundState(); }
    bool hasOrphan(std::uint32_t owner) const {
        return m_orphanPolylineVertexStates.find(owner) !=
               m_orphanPolylineVertexStates.end();
    }
    bool hasPending(std::uint32_t owner) const {
        return m_pendingPolylineStates.find(owner) !=
               m_pendingPolylineStates.end();
    }
    bool hasPendingInsert(std::uint32_t owner) const {
      return m_pendingInsertStates.find(owner) != m_pendingInsertStates.end();
    }
    bool hasOrphanAttributeOwner(std::uint32_t owner) const {
      return m_orphanAttribStates.find(owner) != m_orphanAttribStates.end();
    }
    std::size_t pendingAttributeCount(std::uint32_t owner) const {
      const auto found = m_pendingInsertStates.find(owner);
      return found == m_pendingInsertStates.end()
                 ? 0u
                 : found->second.attributes.size();
    }
    std::size_t orphanAttributeCount(std::uint32_t owner) const {
      const auto found = m_orphanAttribStates.find(owner);
      return found == m_orphanAttribStates.end()
                 ? 0u
                 : found->second.attributes.size();
    }
    std::size_t stagedAttributeIndexSize() const {
      return m_stagedAttributeIndex.size();
    }
    void setExpectedAttributeBudgetForTest(std::size_t count) {
      m_stagedInsertExpectedAttributeCount = count;
    }
    void terminalizeInsert(std::uint32_t owner) {
      terminalizeInsertGroup(owner, DwgInsertTerminalReason::MalformedGroup);
    }
    void terminalizeOrphanAttributes(std::uint32_t owner) {
      terminalizeOrphanAttribOwner(owner);
    }
    std::size_t pendingVertexCount(std::uint32_t owner) const {
        const auto found = m_pendingPolylineStates.find(owner);
        return found == m_pendingPolylineStates.end()
                   ? 0u
                   : found->second.vertices.size();
    }
    bool hasOrphanClaim(std::uint32_t owner, std::uint32_t child) const {
        return m_polylineOrphanClaims.containsOwner(owner, child);
    }
    std::size_t stagingBytes() const { return m_polylineStagingBytes; }
    std::size_t ownerMapBucketCount() const {
        return m_pendingPolylineStates.bucket_count() +
               m_orphanPolylineVertexStates.bucket_count();
    }
    std::size_t ownerMapBucketBytes() const {
        return ownerMapBucketCount() * sizeof(void *);
    }
    bool stagedStateIsEmpty() const {
        return m_pendingPolylineStates.empty() &&
               m_orphanPolylineVertexStates.empty() &&
               m_polylineDeclaredClaims.empty() &&
               m_polylineOrphanClaims.empty() &&
               m_polylineStagingBytes == ownerMapBucketBytes();
    }
    bool abandonState() { return abandonStagedCompoundState(); }
    void failStageAt(StageFailure point) {
        setPolylineStageFailurePointForTest(point);
    }
    void terminalize(std::uint32_t owner) {
        terminalizePendingPolylineState(owner,
                                        DwgInsertTerminalReason::MalformedGroup);
    }
    void finalizeCoverage(DRW_Interface &interface, bool readCompleted) {
        finalizeDwgFrameCoverage(interface, readCompleted);
    }
    const std::vector<DRW_DwgFrameCoverageEntry>& coverageEntries() const {
        return m_dwgSourceFrameLedger;
    }
    bool coverageIntegrityViolation() const {
        return m_dwgFrameCoverageIntegrityViolation;
    }

private:
    std::uint32_t m_residualRestoreHandle{DRW::NoHandle};
    std::size_t m_residualRestoreAttempts{0u};
    std::size_t m_residualReadAttempts{0u};

    template <typename Operation>
    Outcome stageWithFrame(std::uint32_t handle, DRW_Interface &interface,
                           bool &frameRemainsInMap, Operation operation) {
        (void)interface;
        const auto found = ObjectMap.find(handle);
        if (found == ObjectMap.end()) {
            frameRemainsInMap = false;
            return Outcome::Rejected;
        }
        DwgFrameMapLease activeLease;
        if (!detachDwgSourceFrame(ObjectMap, found, activeLease)) {
            frameRemainsInMap = ObjectMap.find(handle) != ObjectMap.end();
            return Outcome::Rejected;
        }
        DRW_DwgFramePublication publication;
        publication.m_handle = handle;
        publication.m_version = version;
        publication.m_sourceOffset = activeLease.source.offset;
        publication.m_sourceMapOrdinal = activeLease.source.ordinal;
        publication.m_sourceOffsetSpace = activeLease.source.offsetSpace;
        publication.m_hasSourceLocation = activeLease.hasCoverage;
        publication.m_encodedType = static_cast<int>(activeLease.object.type);
        publication.m_resolvedType = publication.m_encodedType;
        publication.m_isEntity = true;
        publication.m_carrier = DRW_DwgFramePublication::Carrier::Typed;
        DwgFrameMapLease *const previousLease = m_activeEntityFrameLease;
        m_activeEntityFrameLease = &activeLease;
        Outcome outcome = Outcome::Rejected;
        try {
            outcome = operation(publication);
        } catch (...) {
            outcome = Outcome::Rejected;
        }
        m_activeEntityFrameLease = previousLease;
        if (activeLease.isDetached())
            (void)restoreDwgSourceFrame(activeLease);
        frameRemainsInMap = ObjectMap.find(handle) != ObjectMap.end();
        return outcome;
    }
};

class PolylinePublicationSink final : public dx_iface {
public:
    void addLine(const DRW_Line& value) override { lines.push_back(value); }
    void addInsert(const DRW_Insert& value) override {
        inserts.push_back(value);
    }
    void addPolyline(const DRW_Polyline& value) override {
        polylines.push_back(value);
    }
    void addDwgFramePublication(
        const DRW_DwgFramePublication& value) override {
        framePublications.push_back(value);
    }
    void addDwgFrameCoverageReport(
        const DRW_DwgFrameCoverageReport& value) override {
        coverageReports.push_back(value);
    }

    std::vector<DRW_Insert> inserts;
    std::vector<DRW_Line> lines;
    std::vector<DRW_Polyline> polylines;
    std::vector<DRW_DwgFramePublication> framePublications;
    std::vector<DRW_DwgFrameCoverageReport> coverageReports;
};

class DrwEntityEncodeTestAccess {
public:
    static void setNextLink(DRW_Entity& entity, std::uint32_t nextHandle) {
        entity.nextEntLink = nextHandle;
    }
    static void setImplicitLinks(DRW_Entity& entity) {
        entity.haveNextLinks = 1u;
    }
    static void addPolylineHandle(DRW_Polyline& polyline,
                                  std::uint32_t handle) {
        polyline.hadlesList.push_back(handle);
    }

    static bool encodeBlock(DRW_Block& block, DRW::Version version,
                            dwgBufferW* body, dwgBufferW* strings,
                            dwgBufferW* handles) {
        return block.encodeDwg(version, body, 0u, strings, handles);
    }

    static bool encodeLine(DRW_Line& line, DRW::Version version,
                           dwgBufferW* body, dwgBufferW* strings,
                           dwgBufferW* handles) {
        // Only the dedicated EED control has the two APPID groups at these
        // offsets. Orphan APPID references make otherwise ordinary LINE
        // frames invalid and must not be attached to unrelated controls.
        if (!line.extData.empty()) {
            line.dwgEedAppIdWriteRefs = {{0u, 0x123u}, {3u, 0x456u}};
            line.dwgEedLayerWriteRefs.clear();
        }
        return line.encodeDwg(version, body, 0u, strings, handles);
    }

    static bool encodePolyline(DRW_Polyline& polyline, DRW::Version version,
                               dwgBufferW* body, dwgBufferW* handles) {
        return polyline.encodeDwg(version, body, 0u, nullptr, handles);
    }

    static bool encodeVertex(DRW_Vertex& vertex, DRW::Version version,
                             dwgBufferW* body, dwgBufferW* handles) {
        return vertex.encodeDwg(version, body, 0u, nullptr, handles);
    }

    static bool encodeVertexWithLegacyLinks(
        DRW_Vertex& vertex, DRW::Version version, dwgBufferW* body,
        dwgBufferW* handles, std::uint32_t previous, std::uint32_t next) {
        ScopedDwgLegacyEntityLinks links(body, handles, previous, next);
        if (!vertex.encodeDwg(version, body, 0u, nullptr, handles))
            return false;
        if (version != DRW::AC1015)
            return true;

        // R2000 previous/next fields use relative pointer codes (A/C). The
        // general entity writer hook emits absolute soft-pointer tokens, so
        // rebuild this fixture's known common handle tail explicitly.
        dwgBufferW exactHandles;
        const auto putReference = [&exactHandles](std::uint8_t code,
                                                   std::uint32_t reference) {
            dwgHandle value;
            value.code = code;
            value.ref = reference;
            exactHandles.putHandle(value);
        };
        if (vertex.parentHandle != DRW::NoHandle)
            putReference(DRW::DwgSoftPointer, vertex.parentHandle);
        putReference(DRW::DwgHardOwnership, 0u); // xdictionary
        const auto putRelative = [&putReference, &vertex](std::uint32_t target) {
            if (target == 0u) {
                putReference(DRW::DwgNullReference, 0u);
            } else if (target >= vertex.handle) {
                putReference(0x0Au, target - vertex.handle);
            } else {
                putReference(0x0Cu, vertex.handle - target);
            }
        };
        putRelative(previous);
        putRelative(next);
        putReference(DRW::DwgNullReference, 0u); // layer
        handles->swap(exactHandles);
        return handles->isGood();
    }

    static bool encodeSequenceEnd(DRW_SeqEnd& sequenceEnd,
                                  DRW::Version version, dwgBufferW* body,
                                  dwgBufferW* handles) {
        return sequenceEnd.encodeDwg(version, body, 0u, nullptr, handles);
    }

    static bool encodeViewport(DRW_Viewport& viewport, DRW::Version version,
                               dwgBufferW* body, dwgBufferW* strings,
                               dwgBufferW* handles) {
        return viewport.encodeDwg(version, body, 0u, strings, handles);
    }

    static bool corruptSecondEedBinaryLength(dwgBufferW& body,
                                              std::uint8_t replacement) {
        std::vector<std::uint8_t>& bytes = body.data();
        if (bytes.empty())
            return false;
        dwgBuffer cursor(bytes.data(), bytes.size());
        if (cursor.getObjType(DRW::AC1027) != 19
            || !cursor.getHandle().ref)
            return false;
        for (unsigned int chunk = 0; chunk < 2u; ++chunk) {
            const std::uint16_t dataSize = cursor.getBitShort();
            const dwgHandle app = cursor.getHandle();
            if (!cursor.isGood() || dataSize == 0u || app.ref == 0u)
                return false;
            if (chunk == 0u) {
                std::vector<std::uint8_t> skipped(dataSize);
                if (!cursor.getBytes(skipped.data(), skipped.size())
                    || !cursor.isGood())
                    return false;
                continue;
            }
            if (cursor.getRawChar8() != 4u || !cursor.isGood())
                return false;
            const std::uint64_t lengthStart =
                cursor.getPosition() * 8u + cursor.getBitPos();
            if (cursor.getRawChar8() != 2u || !cursor.isGood())
                return false;
            for (unsigned int bit = 0; bit < 8u; ++bit) {
                const std::uint64_t target = lengthStart + bit;
                const std::size_t byteIndex =
                    static_cast<std::size_t>(target / 8u);
                const unsigned int bitIndex =
                    static_cast<unsigned int>(target & 7u);
                if (byteIndex >= bytes.size())
                    return false;
                const std::uint8_t mask = static_cast<std::uint8_t>(
                    1u << (7u - bitIndex));
                const bool set =
                    (replacement & (1u << (7u - bit))) != 0u;
                bytes[byteIndex] = static_cast<std::uint8_t>(
                    set ? (bytes[byteIndex] | mask)
                        : (bytes[byteIndex] & static_cast<std::uint8_t>(~mask)));
            }
            return true;
        }
        return false;
    }
};

void setAttribNextForTest(DRW_Attrib& attribute, std::uint32_t nextHandle) {
    DrwEntityEncodeTestAccess::setNextLink(attribute, nextHandle);
}

namespace {

static_assert(static_cast<unsigned>(DwgIntegrityCheckKind::TemplateDescriptionUnsupported) == 29u,
              "Template diagnostics must not overlap LibreCAD recovery categories");
static_assert(static_cast<unsigned>(DwgIntegrityCheckKind::HeaderSectionBounds) == 21u
                  && static_cast<unsigned>(DwgIntegrityCheckKind::HeaderSectionSentinel) == 22u
                  && static_cast<unsigned>(DwgIntegrityCheckKind::HeaderSectionCrc) == 23u,
              "HEADER integrity categories append to the stable diagnostic contract");
static_assert(static_cast<unsigned>(DwgIntegrityCheckKind::HeaderSectionCompatibility) == 24u
                  && static_cast<unsigned>(DwgIntegrityCheckKind::HeaderSectionUnclaimedData) == 25u,
              "compatible HEADER observations append without renumbering prior categories");
static_assert(static_cast<unsigned>(DwgIntegrityCheckKind::NamedObjectDictionaryReference) == 26u,
              "NOD reference observations append without renumbering prior categories");
static_assert(static_cast<unsigned>(DwgIntegrityCheckKind::TableControlHandleRole) == 40u,
              "table-control role observations append without renumbering prior categories");
static_assert(static_cast<unsigned>(DwgIntegrityCheckKind::TableControlNullMember) == 41u,
              "table-control null-member observations append without renumbering prior categories");
static_assert(static_cast<unsigned>(DwgIntegrityCheckKind::BlockRecordBodyHandleRole) == 42u,
              "legacy BLOCK_HEADER role diagnostics append without renumbering prior categories");
static_assert(static_cast<unsigned>(DwgIntegrityCheckKind::EntityLayerHandleRole) == 37u
                  && static_cast<unsigned>(DwgIntegrityCheckKind::EntityLineTypeHandleRole) == 38u
                  && static_cast<unsigned>(DwgIntegrityCheckKind::LayerLineTypeHandleRole) == 39u,
              "existing reference-role categories retain their stable values");

struct TestContext {
    int failures {0};

    void expect(bool condition, const std::string& label) {
        if (!condition) {
            ++failures;
            std::cerr << "FAIL: " << label << '\n';
        }
    }
};

std::uint64_t r2007CrcBitwiseReference(std::uint64_t seed,
                                       const std::uint8_t* data,
                                       std::size_t size, bool mirrored) {
    const std::uint64_t polynomial = mirrored
        ? 0x95ac9329ac4bc9b5ULL : 0x42f0e1eba9ea3693ULL;
    const auto updateByte = [&](std::uint8_t byte) {
        if (mirrored) {
            seed ^= byte;
            for (int bit = 0; bit < 8; ++bit)
                seed = (seed & 1u) != 0u
                    ? (seed >> 1u) ^ polynomial : seed >> 1u;
        } else {
            seed ^= static_cast<std::uint64_t>(byte) << 56u;
            for (int bit = 0; bit < 8; ++bit)
                seed = (seed & (std::uint64_t{1} << 63u)) != 0u
                    ? (seed << 1u) ^ polynomial : seed << 1u;
        }
    };
    std::size_t offset = 0u;
    while (size - offset >= 8u) {
        for (const std::size_t index : {6u, 7u, 4u, 5u, 2u, 3u, 0u, 1u})
            updateByte(data[offset + index]);
        offset += 8u;
    }
    const std::size_t remainder = size - offset;
    if (remainder >= 4u) {
        for (const std::size_t index : {2u, 3u, 0u, 1u})
            updateByte(data[offset + index]);
        for (std::size_t index = 4u; index < remainder; ++index)
            updateByte(data[offset + index]);
    } else {
        for (std::size_t index = 0u; index < remainder; ++index)
            updateByte(data[offset + index]);
    }
    return mirrored ? seed : ~seed;
}

// Source-derived diagnostic only: mirrors LibreDWG's current decode_rs()
// gather of the systematic bytes from interleaved AC1021 codewords. It
// intentionally does not check or correct parity bytes.
std::vector<std::uint8_t> r2007DeinterleaveReference(
    const std::uint8_t* encoded, std::size_t encodedSize,
    std::uint32_t blockCount, std::size_t messageSize) {
    constexpr std::size_t codewordSize = 255u;
    const auto maxSize = std::numeric_limits<std::size_t>::max();
    if (encoded == nullptr || blockCount == 0u || messageSize == 0u
        || messageSize >= codewordSize
        || static_cast<std::uint64_t>(blockCount)
            > static_cast<std::uint64_t>(maxSize / codewordSize))
        return {};
    const std::size_t blockCountSize = static_cast<std::size_t>(blockCount);
    const std::size_t requiredSize = blockCountSize * codewordSize;
    if (encodedSize < requiredSize
        || blockCountSize > maxSize / messageSize)
        return {};

    std::vector<std::uint8_t> payload(blockCountSize * messageSize);
    for (std::uint32_t block = 0u; block < blockCount; ++block) {
        for (std::size_t byte = 0u; byte < messageSize; ++byte) {
            payload[static_cast<std::size_t>(block) * messageSize + byte] =
                encoded[byte * blockCountSize + block];
        }
    }
    return payload;
}

// ODA v5.4.1 §5.11's ten-bit CRC-random-encoding decode map, kept separate
// from the production helper so the manual page probe can cross-check it.
std::uint64_t r2007DecodeCrcSeedReference(std::uint64_t encoded) {
    const auto high = static_cast<std::uint32_t>(encoded >> 32u);
    const auto low = static_cast<std::uint32_t>(encoded);
    std::uint64_t seed = 0u;
    if ((high & 0x08000000u) != 0u) seed |= 0x001u;
    if ((high & 0x00200000u) != 0u) seed |= 0x002u;
    if ((high & 0x00008000u) != 0u) seed |= 0x004u;
    if ((high & 0x00000200u) != 0u) seed |= 0x008u;
    if ((high & 0x00000008u) != 0u) seed |= 0x010u;
    if ((low & 0x20000000u) != 0u) seed |= 0x020u;
    if ((low & 0x00800000u) != 0u) seed |= 0x040u;
    if ((low & 0x00020000u) != 0u) seed |= 0x080u;
    if ((low & 0x00000800u) != 0u) seed |= 0x100u;
    if ((low & 0x00000020u) != 0u) seed |= 0x200u;
    return seed;
}

std::uint64_t r2007UpdateSeed1Reference(std::uint64_t seed,
                                        std::uint64_t dataLength) {
    seed = (seed + dataLength) * 0x343fdULL + 0x269ec3ULL;
    seed |= seed * (0x343fdULL << 32u) + (0x269ec3ULL << 32u);
    return ~seed;
}

struct RangeComparisonCounter {
    explicit RangeComparisonCounter(std::size_t* count = nullptr) : count(count) {}
    bool operator()(std::uint64_t lhs, std::uint64_t rhs) const noexcept {
        if (count != nullptr)
            ++*count;
        return lhs < rhs;
    }
    std::size_t* count;
};

struct NameComparisonCounter {
    explicit NameComparisonCounter(std::size_t* count = nullptr) : count(count) {}
    bool operator()(const std::string& lhs, const std::string& rhs) const noexcept {
        if (count != nullptr)
            ++*count;
        return lhs < rhs;
    }
    std::size_t* count;
};

struct RangeAllocationFailure {
    static bool failNext;
};

bool RangeAllocationFailure::failNext = false;

template <typename T>
struct ThrowOnceAllocator {
    using value_type = T;
    template <typename U> struct rebind { using other = ThrowOnceAllocator<U>; };
    ThrowOnceAllocator() = default;
    template <typename U>
    ThrowOnceAllocator(const ThrowOnceAllocator<U>&) noexcept {}

    T* allocate(std::size_t count) {
        if (RangeAllocationFailure::failNext) {
            RangeAllocationFailure::failNext = false;
            throw std::bad_alloc();
        }
        return std::allocator<T>{}.allocate(count);
    }
    void deallocate(T* value, std::size_t count) noexcept {
        std::allocator<T>{}.deallocate(value, count);
    }
    template <typename U> bool operator==(const ThrowOnceAllocator<U>&) const noexcept {
        return true;
    }
    template <typename U> bool operator!=(const ThrowOnceAllocator<U>&) const noexcept {
        return false;
    }
};

struct AllocationAccounting {
    std::size_t liveBytes{0u};
    std::size_t peakBytes{0u};
    std::size_t allocationCalls{0u};
    bool deallocationUnderflow{false};
};

template <typename T>
struct AllocationAccountingAllocator {
    using value_type = T;
    template <typename U>
    struct rebind { using other = AllocationAccountingAllocator<U>; };

    explicit AllocationAccountingAllocator(
        AllocationAccounting* accounting = nullptr) noexcept
        : m_accounting(accounting) {}
    template <typename U>
    AllocationAccountingAllocator(
        const AllocationAccountingAllocator<U>& other) noexcept
        : m_accounting(other.accounting()) {}

    T* allocate(std::size_t count) {
        if (count > std::numeric_limits<std::size_t>::max() / sizeof(T))
            throw std::bad_alloc();
        const std::size_t bytes = count * sizeof(T);
        T* result = std::allocator<T>{}.allocate(count);
        if (m_accounting != nullptr) {
            if (bytes > std::numeric_limits<std::size_t>::max()
                            - m_accounting->liveBytes) {
                std::allocator<T>{}.deallocate(result, count);
                throw std::bad_alloc();
            }
            m_accounting->liveBytes += bytes;
            m_accounting->peakBytes = std::max(
                m_accounting->peakBytes, m_accounting->liveBytes);
            ++m_accounting->allocationCalls;
        }
        return result;
    }

    void deallocate(T* value, std::size_t count) noexcept {
        if (m_accounting != nullptr) {
            const std::size_t bytes = count * sizeof(T);
            if (bytes > m_accounting->liveBytes)
                m_accounting->deallocationUnderflow = true;
            else
                m_accounting->liveBytes -= bytes;
        }
        std::allocator<T>{}.deallocate(value, count);
    }

    AllocationAccounting* accounting() const noexcept { return m_accounting; }

    template <typename U>
    bool operator==(
        const AllocationAccountingAllocator<U>& other) const noexcept {
        return m_accounting == other.accounting();
    }
    template <typename U>
    bool operator!=(
        const AllocationAccountingAllocator<U>& other) const noexcept {
        return !(*this == other);
    }

private:
    template <typename>
    friend struct AllocationAccountingAllocator;
    AllocationAccounting* m_accounting;
};

void testPolylineOwnershipPreflightIndex(TestContext& t) {
    using Index = dwgReaderDetail::PolylineOwnershipPreflightIndex;
    constexpr std::uint32_t firstOwner = 41001u;
    constexpr std::uint32_t secondOwner = 41002u;
    constexpr std::uint32_t thirdOwner = 41003u;
    constexpr std::uint32_t sharedChild = 42001u;
    Index ownership;
    const bool firstClaimsAdded =
        ownership.registerClaim(firstOwner, sharedChild, 0u,
                                dwgSafety::MaxPolylineStagingBytes) &&
        ownership.registerClaim(firstOwner, sharedChild, 0u,
                                dwgSafety::MaxPolylineStagingBytes) &&
        ownership.markInvalid(firstOwner, 0u,
                              dwgSafety::MaxPolylineStagingBytes);
    const bool competingClaimsAdded =
        ownership.registerClaim(secondOwner, sharedChild, 0u,
                                dwgSafety::MaxPolylineStagingBytes) &&
        ownership.registerClaim(thirdOwner, sharedChild, 0u,
                                dwgSafety::MaxPolylineStagingBytes);
    t.expect(firstClaimsAdded && competingClaimsAdded &&
                 ownership.isInvalid(firstOwner) &&
                 ownership.isInvalid(secondOwner) &&
                 ownership.isInvalid(thirdOwner) &&
                 ownership.invalidOwnerCount() == 3u &&
                 ownership.referenceCount() == 4u &&
                 ownership.chargedBytes() >=
                     4u * dwgReaderDetail::PolylineOwnershipReferenceChargeBytes,
             "POLYLINE ownership preflight retains every competing parent while charging repeated references");

    Index bounded;
    const std::size_t firstClaimBytes =
        dwgReaderDetail::PolylineOwnershipReferenceChargeBytes +
        dwgReaderDetail::PolylineOwnershipClaimNodeChargeBytes;
    const bool boundedFirstClaim = bounded.registerClaim(
        firstOwner, sharedChild, 0u, firstClaimBytes);
    const std::size_t beforeConflict = bounded.chargedBytes();
    const std::size_t conflictBytes =
        dwgReaderDetail::PolylineOwnershipReferenceChargeBytes +
        2u * dwgReaderDetail::PolylineClaimOwnerNodeChargeBytes;
    const bool conflictBudgetRefused = !bounded.registerClaim(
        secondOwner, sharedChild, 0u, beforeConflict + conflictBytes - 1u);
    const bool conflictRetryPassed = bounded.registerClaim(
        secondOwner, sharedChild, 0u, beforeConflict + conflictBytes);
    t.expect(boundedFirstClaim && conflictBudgetRefused &&
                 bounded.chargedBytes() == beforeConflict + conflictBytes &&
                 bounded.isInvalid(firstOwner) &&
                 bounded.isInvalid(secondOwner) && conflictRetryPassed &&
                 !bounded.registerClaim(DRW::NoHandle, sharedChild, 0u,
                                        dwgSafety::MaxPolylineStagingBytes),
             "POLYLINE preflight budget refusal is atomic and the exact retry admits conflict quarantine");
}

void testPolylineStagingAllocationRequestEstimates(TestContext& t) {
    using Handle = std::uint32_t;
    using TrackedOwnerSet = std::set<
        Handle, std::less<Handle>, AllocationAccountingAllocator<Handle>>;
    using TrackedClaimValue = std::pair<const Handle, TrackedOwnerSet>;
    using TrackedClaimMap = std::map<
        Handle, TrackedOwnerSet, std::less<Handle>,
        AllocationAccountingAllocator<TrackedClaimValue>>;

    AllocationAccounting treeAccounting;
    std::size_t ownerCount = 0u;
    std::size_t claimMapBaselineBytes = 0u;
    bool treePopulationSucceeded = true;
    {
        TrackedClaimMap claims(
            std::less<Handle>{},
            AllocationAccountingAllocator<TrackedClaimValue>(&treeAccounting));
        claimMapBaselineBytes = treeAccounting.liveBytes;
        for (Handle handle = 1u; handle <= 3u; ++handle) {
            TrackedOwnerSet owners(
                std::less<Handle>{},
                AllocationAccountingAllocator<Handle>(&treeAccounting));
            const auto inserted = claims.emplace(handle, std::move(owners));
            treePopulationSucceeded = treePopulationSucceeded
                && inserted.second;
            const Handle lastOwner = handle == 1u ? 4u : 2u;
            for (Handle owner = 1u; owner <= lastOwner; ++owner) {
                treePopulationSucceeded =
                    inserted.first->second.insert(owner).second
                    && treePopulationSucceeded;
                ++ownerCount;
            }
        }
        const std::size_t modeledTreeLiveBytes = claimMapBaselineBytes
            + claims.size()
                * dwgReaderDetail::PolylineClaimHandleNodeChargeBytes
            + ownerCount
                * dwgReaderDetail::PolylineClaimOwnerNodeChargeBytes;
        const std::size_t modeledTreePeakBytes = modeledTreeLiveBytes
            + claims.size()
                * dwgReaderDetail::PolylineClaimOwnerNodeChargeBytes;
        t.expect(treePopulationSucceeded && claims.size() == 3u
                     && ownerCount == 8u
                     && treeAccounting.peakBytes <= modeledTreePeakBytes
                     && treeAccounting.liveBytes <= modeledTreeLiveBytes
                     && treeAccounting.allocationCalls != 0u
                     && !treeAccounting.deallocationUnderflow,
                 "POLYLINE tree-node estimate covers requested map/set node bytes on this STL");
        claims.clear();
        t.expect(treeAccounting.liveBytes <= claimMapBaselineBytes
                     && !treeAccounting.deallocationUnderflow,
                 "POLYLINE tracked tree nodes release requested bytes while retaining only map control storage on clear");
    }
    t.expect(treeAccounting.liveBytes == 0u
                 && !treeAccounting.deallocationUnderflow,
             "POLYLINE map control storage releases when the map is destroyed");

    using PendingState = PolylineStageTestReader::PendingStateForAccounting;
    using OrphanState = PolylineStageTestReader::OrphanStateForAccounting;
    using PendingPair = std::pair<const Handle, PendingState>;
    using OrphanPair = std::pair<const Handle, OrphanState>;
    using TrackedPendingMap = std::unordered_map<
        Handle, PendingState, std::hash<Handle>, std::equal_to<Handle>,
        AllocationAccountingAllocator<PendingPair>>;
    using TrackedOrphanMap = std::unordered_map<
        Handle, OrphanState, std::hash<Handle>, std::equal_to<Handle>,
        AllocationAccountingAllocator<OrphanPair>>;
    AllocationAccounting ownerMapAccounting;
    bool ownerMapPopulationSucceeded = true;
    std::size_t retainedBucketBytes = 0u;
    std::size_t postReserveContainerBytes = 0u;
    {
        TrackedPendingMap pending(
            0u, std::hash<Handle>{}, std::equal_to<Handle>{},
            AllocationAccountingAllocator<PendingPair>(&ownerMapAccounting));
        TrackedOrphanMap orphans(
            0u, std::hash<Handle>{}, std::equal_to<Handle>{},
            AllocationAccountingAllocator<OrphanPair>(&ownerMapAccounting));
        const std::size_t initialBucketsBytes =
            (pending.bucket_count() + orphans.bucket_count()) * sizeof(void *);
        pending.reserve(8u);
        orphans.reserve(8u);
        // Capture the actual allocator baseline after reserve. Container
        // control storage may be allocated lazily by reserve(), and reported
        // bucket_count() may include implicit storage not yet allocated.
        postReserveContainerBytes = ownerMapAccounting.liveBytes;
        const std::size_t pendingBuckets = pending.bucket_count();
        const std::size_t orphanBuckets = orphans.bucket_count();
        for (Handle handle = 1u; handle <= 8u; ++handle)
            ownerMapPopulationSucceeded = pending.emplace(handle, PendingState{}).second
                && ownerMapPopulationSucceeded;
        for (Handle handle = 101u; handle <= 108u; ++handle)
            ownerMapPopulationSucceeded = orphans.emplace(handle, OrphanState{}).second
                && ownerMapPopulationSucceeded;
        const std::size_t ownerMapNodeBytes =
            pending.size() * (sizeof(PendingPair) + 5u * sizeof(void *))
            + orphans.size() * (sizeof(OrphanPair) + 5u * sizeof(void *));
        // The measured post-reserve baseline includes the real final bucket
        // arrays and any STL controls. Add the original bucket estimate to
        // bound a transient replacement peak without relying on allocator
        // internals to report implicit buckets.
        const std::size_t modeledOwnerMapLive =
            postReserveContainerBytes + ownerMapNodeBytes;
        const std::size_t modeledOwnerMapPeak = postReserveContainerBytes
            + initialBucketsBytes + ownerMapNodeBytes;
        t.expect(ownerMapPopulationSucceeded && pending.size() == 8u
                     && orphans.size() == 8u
                     && pending.bucket_count() == pendingBuckets
                     && orphans.bucket_count() == orphanBuckets
                     && ownerMapAccounting.peakBytes <= modeledOwnerMapPeak
                     && ownerMapAccounting.liveBytes <= modeledOwnerMapLive
                     && ownerMapAccounting.allocationCalls != 0u
                     && !ownerMapAccounting.deallocationUnderflow,
                 "POLYLINE pending/orphan node and bucket estimates cover allocator requests without rehash");
        pending.clear();
        orphans.clear();
        retainedBucketBytes =
            (pending.bucket_count() + orphans.bucket_count()) * sizeof(void *);
        t.expect(ownerMapAccounting.liveBytes <= postReserveContainerBytes
                     && !ownerMapAccounting.deallocationUnderflow,
                 "POLYLINE pending/orphan clear releases tracked nodes and retains only reserved container storage");
    }
    t.expect(ownerMapAccounting.liveBytes == 0u && retainedBucketBytes != 0u
                 && !ownerMapAccounting.deallocationUnderflow,
             "POLYLINE tracked owner-map allocations release when the map is destroyed");
}

void testDisjointRangeIndex(TestContext& t) {
    using Range = std::pair<std::uint64_t, std::uint64_t>;
    std::vector<Range> candidates;
    for (std::uint64_t start = 0; start < 6; ++start) {
        for (std::uint64_t end = start + 1; end <= 6; ++end)
            candidates.emplace_back(start, end);
    }

    bool differentialMatch = true;
    for (const auto& first : candidates) {
        for (const auto& second : candidates) {
            for (const auto& third : candidates) {
                dwgSafety::DisjointRangeIndex<> index;
                std::vector<Range> reference;
                for (const auto& range : {first, second, third}) {
                    const bool expected = std::none_of(
                        reference.cbegin(), reference.cend(),
                        [&range](const Range& existing) {
                            return range.first < existing.second
                                && existing.first < range.second;
                        });
                    const bool observed = dwgSafety::tryInsertSectionPageRange(
                        index, range.first, range.second - range.first)
                        == dwgSafety::SectionPageRangeResult::Inserted;
                    differentialMatch = differentialMatch
                        && (observed == expected);
                    if (expected)
                        reference.push_back(range);
                }
            }
        }
    }
    t.expect(differentialMatch,
             "ordered interval admission matches first-arrival vector semantics for 9,261 triples");

    dwgSafety::DisjointRangeIndex<> boundaries;
    t.expect(dwgSafety::tryInsertSectionPageRange(boundaries, 0, 4)
                     == dwgSafety::SectionPageRangeResult::Inserted
                 && dwgSafety::tryInsertSectionPageRange(boundaries, 4, 5)
                     == dwgSafety::SectionPageRangeResult::Inserted
                 && dwgSafety::tryInsertSectionPageRange(boundaries, 3, 2)
                     == dwgSafety::SectionPageRangeResult::Overlap
                 && dwgSafety::tryInsertSectionPageRange(boundaries, 0, 1)
                     == dwgSafety::SectionPageRangeResult::Overlap
                 && dwgSafety::tryInsertSectionPageRange(boundaries, 8, 2)
                     == dwgSafety::SectionPageRangeResult::Overlap
                 && dwgSafety::tryInsertSectionPageRange(boundaries, 7, 0)
                     == dwgSafety::SectionPageRangeResult::Empty,
             "interval index accepts adjacency and rejects predecessor/successor overlap and empty ranges");
    t.expect(dwgSafety::tryInsertSectionPageRange(
                 boundaries, (std::numeric_limits<std::uint64_t>::max)(), 1)
                 == dwgSafety::SectionPageRangeResult::Overflow,
             "checked section range admission rejects overflowing interval ends");

    const auto compareWork = [](std::size_t count, int order) {
        std::size_t comparisons = 0;
        dwgSafety::DisjointRangeIndex<RangeComparisonCounter> index(
            RangeComparisonCounter{&comparisons});
        for (std::size_t i = 0; i < count; ++i) {
            std::size_t slot = i;
            if (order == 1)
                slot = count - i - 1;
            else if (order == 2)
                slot = (i * 197u) % count;
            if (!index.insert(slot * 4u, slot * 4u + 2u))
                return std::numeric_limits<std::size_t>::max();
        }
        return comparisons;
    };
    for (int order = 0; order < 3; ++order) {
        const std::size_t small = compareWork(128, order);
        const std::size_t large = compareWork(512, order);
        t.expect(small < 128u * 40u && large < 512u * 40u
                     && large < small * 8u,
                 "128/512 interval comparison envelopes remain ordered-logarithmic across insertion orders");
    }

    using FailingRangeIndex = dwgSafety::DisjointRangeIndex<
        std::less<std::uint64_t>,
        ThrowOnceAllocator<std::pair<const std::uint64_t, std::uint64_t>>>;
    FailingRangeIndex recoverable;
    const bool firstInserted = dwgSafety::tryInsertSectionPageRange(
        recoverable, 0, 2)
        == dwgSafety::SectionPageRangeResult::Inserted;
    RangeAllocationFailure::failNext = true;
    const bool reportedResourceFailure = dwgSafety::tryInsertSectionPageRange(
        recoverable, 4, 6)
        == dwgSafety::SectionPageRangeResult::ResourceFailure;
    const bool retainedAfterFailure = recoverable.size() == 1;
    const bool recovered = dwgSafety::tryInsertSectionPageRange(
        recoverable, 4, 6)
        == dwgSafety::SectionPageRangeResult::Inserted;
    const bool insertedAfterRecovery = recoverable.size() == 2;
    recoverable.clear();
    t.expect(firstInserted && reportedResourceFailure && retainedAfterFailure && recovered
                 && insertedAfterRecovery && recoverable.empty(),
             "allocation failure leaves the staged range index reusable and clearable");
}

void testMappedPolylineCrossBlockOwnership(TestContext& t) {
    constexpr DRW::Version version = DRW::AC1021;
    constexpr std::uint32_t vertexType = 0x0Bu;
    constexpr std::uint32_t sequenceEndType = 0x06u;
    constexpr std::uint32_t polylineType =
        static_cast<std::uint32_t>(dwgType::POLYLINE_3D);

    const auto appendPolyline = [polylineType, version](
        PolylineStageTestReader& reader, std::vector<std::uint8_t>& source,
        std::uint32_t blockHandle, std::uint32_t parentHandle,
        std::uint32_t childHandle, std::uint32_t sequenceEndHandle,
        std::size_t childOccurrences = 1u) {
        DRW_Vertex vertex;
        vertex.handle = childHandle;
        vertex.parentHandle = blockHandle;
        vertex.setDwgSubtype(DRW_Vertex::DwgSubtype::Vertex3D);

        DRW_Polyline polyline;
        polyline.handle = parentHandle;
        polyline.parentHandle = blockHandle;
        polyline.flags = 8;
        for (std::size_t i = 0; i < childOccurrences; ++i)
            polyline.addVertex(vertex);
        polyline.setDwgSeqEndHandle(sequenceEndHandle);
        return reader.addEncodedEntityFrame(
            source, polylineType, parentHandle,
            [&polyline, version](dwgBufferW* body, dwgBufferW* handles) {
                return DrwEntityEncodeTestAccess::encodePolyline(
                    polyline, version, body, handles);
            });
    };
    const auto appendVertex = [vertexType, version](
        PolylineStageTestReader& reader, std::vector<std::uint8_t>& source,
        std::uint32_t blockHandle, std::uint32_t vertexHandle) {
        DRW_Vertex vertex;
        vertex.handle = vertexHandle;
        vertex.parentHandle = blockHandle;
        vertex.setDwgSubtype(DRW_Vertex::DwgSubtype::Vertex3D);
        return reader.addEncodedEntityFrame(
            source, vertexType, vertexHandle,
            [&vertex, version](dwgBufferW* body, dwgBufferW* handles) {
                return DrwEntityEncodeTestAccess::encodeVertex(
                    vertex, version, body, handles);
            });
    };
    const auto appendSequenceEnd = [sequenceEndType, version](
        PolylineStageTestReader& reader, std::vector<std::uint8_t>& source,
        std::uint32_t blockHandle, std::uint32_t sequenceEndHandle) {
        DRW_SeqEnd sequenceEnd;
        sequenceEnd.handle = sequenceEndHandle;
        sequenceEnd.parentHandle = blockHandle;
        return reader.addEncodedEntityFrame(
            source, sequenceEndType, sequenceEndHandle,
            [&sequenceEnd, version](dwgBufferW* body, dwgBufferW* handles) {
                return DrwEntityEncodeTestAccess::encodeSequenceEnd(
                    sequenceEnd, version, body, handles);
            });
    };

    PolylineStageTestReader uniqueReader;
    std::vector<std::uint8_t> uniqueSource;
    DRW_Block_Record uniqueBlock;
    uniqueBlock.handle = 0x900u;
    constexpr std::uint32_t uniqueParent = 0x100u;
    constexpr std::uint32_t uniqueChild = 0x101u;
    constexpr std::uint32_t uniqueSequenceEnd = 0x102u;
    DwgBlockOwnershipTestAccess::setEntityHandles(uniqueBlock,
                                                  {uniqueParent});
    const bool uniqueFramesEncoded =
        appendPolyline(uniqueReader, uniqueSource, uniqueBlock.handle,
                       uniqueParent, uniqueChild, uniqueSequenceEnd) &&
        appendVertex(uniqueReader, uniqueSource, uniqueBlock.handle,
                     uniqueChild) &&
        appendSequenceEnd(uniqueReader, uniqueSource, uniqueBlock.handle,
                          uniqueSequenceEnd);
    const std::vector<const DRW_Block_Record*> uniqueRecords{&uniqueBlock};
    const bool uniqueOwnerAccepted = uniqueFramesEncoded &&
        uniqueReader.preflightPolylineOwnership(uniqueRecords, uniqueSource);
    t.expect(uniqueFramesEncoded,
             "unique-owner POLYLINE, VERTEX, and SEQEND source frames encode");
    t.expect(uniqueOwnerAccepted,
             "unique-owner source frames pass mapped ownership preflight");
    t.expect(uniqueOwnerAccepted && uniqueReader.ObjectMap.size() == 3u &&
                 uniqueReader.entityParseFailures() == 0u &&
                 !uniqueReader.hasInvalidPolylineOwner(uniqueParent),
             "source-framed 3D POLYLINE with a unique block owner passes ownership preflight");

    PolylineStageTestReader sharedReader;
    std::vector<std::uint8_t> sharedSource;
    DRW_Block_Record firstBlock;
    DRW_Block_Record secondBlock;
    firstBlock.handle = 0x910u;
    secondBlock.handle = 0x911u;
    constexpr std::uint32_t firstParent = 0x110u;
    constexpr std::uint32_t secondParent = 0x111u;
    constexpr std::uint32_t sharedChild = 0x120u;
    constexpr std::uint32_t firstSequenceEnd = 0x121u;
    constexpr std::uint32_t secondSequenceEnd = 0x122u;
    DwgBlockOwnershipTestAccess::setEntityHandles(firstBlock, {firstParent});
    DwgBlockOwnershipTestAccess::setEntityHandles(secondBlock, {secondParent});
    const bool sharedFramesEncoded =
        appendPolyline(sharedReader, sharedSource, firstBlock.handle,
                       firstParent, sharedChild, firstSequenceEnd) &&
        appendPolyline(sharedReader, sharedSource, secondBlock.handle,
                       secondParent, sharedChild, secondSequenceEnd) &&
        appendVertex(sharedReader, sharedSource, firstBlock.handle,
                     sharedChild) &&
        appendSequenceEnd(sharedReader, sharedSource, firstBlock.handle,
                          firstSequenceEnd) &&
        appendSequenceEnd(sharedReader, sharedSource, secondBlock.handle,
                          secondSequenceEnd);
    const std::vector<const DRW_Block_Record*> sharedRecords{
        &firstBlock, &secondBlock};
    const bool sharedOwnerContained = sharedFramesEncoded &&
        sharedReader.preflightPolylineOwnership(sharedRecords, sharedSource);
    t.expect(sharedFramesEncoded,
             "cross-block POLYLINE, shared VERTEX, and SEQEND source frames encode");
    t.expect(sharedOwnerContained,
             "cross-block shared child is contained by mapped ownership preflight");
    bool diagnosticsMatch = sharedReader.entityFailures().size() == 2u;
    for (const auto& diagnostic : sharedReader.entityFailures()) {
        const bool firstMatches =
            diagnostic.handle == firstParent &&
            diagnostic.blockRecordHandle == firstBlock.handle;
        const bool secondMatches =
            diagnostic.handle == secondParent &&
            diagnostic.blockRecordHandle == secondBlock.handle;
        diagnosticsMatch = diagnosticsMatch &&
            diagnostic.type == dwgType::POLYLINE_3D &&
            diagnostic.phase ==
                dwgReader::DwgEntityFailurePhase::Aggregate &&
            (firstMatches || secondMatches);
    }
    t.expect(sharedOwnerContained && sharedReader.ObjectMap.empty() &&
                 sharedReader.entityParseFailures() == 2u &&
                 sharedReader.hasInvalidPolylineOwner(firstParent) &&
                 sharedReader.hasInvalidPolylineOwner(secondParent) &&
                 diagnosticsMatch,
             "cross-block shared child quarantines both actual POLYLINE frames, their child and SEQEND frames, and attributes both failures");

    PolylineStageTestReader duplicateReader;
    std::vector<std::uint8_t> duplicateSource;
    DRW_Block_Record duplicateBlock;
    duplicateBlock.handle = 0x920u;
    constexpr std::uint32_t duplicateParent = 0x130u;
    constexpr std::uint32_t duplicateChild = 0x131u;
    constexpr std::uint32_t duplicateSequenceEnd = 0x132u;
    DwgBlockOwnershipTestAccess::setEntityHandles(duplicateBlock,
                                                  {duplicateParent});
    const bool duplicateFramesEncoded =
        appendPolyline(duplicateReader, duplicateSource,
                       duplicateBlock.handle, duplicateParent,
                       duplicateChild, duplicateSequenceEnd, 2u) &&
        appendVertex(duplicateReader, duplicateSource,
                     duplicateBlock.handle, duplicateChild) &&
        appendSequenceEnd(duplicateReader, duplicateSource,
                          duplicateBlock.handle, duplicateSequenceEnd);
    const std::vector<const DRW_Block_Record*> duplicateRecords{
        &duplicateBlock};
    const bool duplicateChildRejected = duplicateFramesEncoded &&
        !duplicateReader.preflightPolylineOwnership(duplicateRecords,
                                                   duplicateSource);
    const auto duplicateFailure = duplicateReader.entityFailures().begin();
    const bool duplicateDiagnosticMatches =
        duplicateReader.entityFailures().size() == 1u &&
        duplicateFailure != duplicateReader.entityFailures().end() &&
        duplicateFailure->handle == duplicateParent &&
        duplicateFailure->blockRecordHandle == duplicateBlock.handle &&
        duplicateFailure->type == dwgType::POLYLINE_3D &&
        duplicateFailure->phase ==
            dwgReader::DwgEntityFailurePhase::Aggregate;
    t.expect(duplicateFramesEncoded,
             "same-owner duplicate-child POLYLINE source frames encode");
    t.expect(duplicateChildRejected,
             "same-owner duplicate VERTEX references are rejected by mapped ownership preflight");
    t.expect(duplicateChildRejected && duplicateReader.ObjectMap.empty() &&
                 duplicateReader.entityParseFailures() == 1u &&
                 duplicateReader.hasInvalidPolylineOwner(duplicateParent) &&
                 duplicateDiagnosticMatches,
             "same-owner duplicate child quarantines the parent, child, and SEQEND and records one owner-scoped aggregate failure");

    PolylineStageTestReader sameBlockReader;
    std::vector<std::uint8_t> sameBlockSource;
    DRW_Block_Record sameBlock;
    sameBlock.handle = 0x930u;
    constexpr std::uint32_t sameBlockFirstParent = 0x140u;
    constexpr std::uint32_t sameBlockSecondParent = 0x141u;
    constexpr std::uint32_t sameBlockSharedChild = 0x142u;
    constexpr std::uint32_t sameBlockFirstSequenceEnd = 0x143u;
    constexpr std::uint32_t sameBlockSecondSequenceEnd = 0x144u;
    DwgBlockOwnershipTestAccess::setEntityHandles(
        sameBlock, {sameBlockFirstParent, sameBlockSecondParent});
    const bool sameBlockFramesEncoded =
        appendPolyline(sameBlockReader, sameBlockSource, sameBlock.handle,
                       sameBlockFirstParent, sameBlockSharedChild,
                       sameBlockFirstSequenceEnd) &&
        appendPolyline(sameBlockReader, sameBlockSource, sameBlock.handle,
                       sameBlockSecondParent, sameBlockSharedChild,
                       sameBlockSecondSequenceEnd) &&
        appendVertex(sameBlockReader, sameBlockSource, sameBlock.handle,
                     sameBlockSharedChild) &&
        appendSequenceEnd(sameBlockReader, sameBlockSource, sameBlock.handle,
                          sameBlockFirstSequenceEnd) &&
        appendSequenceEnd(sameBlockReader, sameBlockSource, sameBlock.handle,
                          sameBlockSecondSequenceEnd);
    const std::vector<const DRW_Block_Record*> sameBlockRecords{&sameBlock};
    const bool sameBlockConflictContained = sameBlockFramesEncoded &&
        sameBlockReader.preflightPolylineOwnership(sameBlockRecords,
                                                    sameBlockSource);
    bool sameBlockDiagnosticsMatch =
        sameBlockReader.entityFailures().size() == 2u;
    for (const auto& diagnostic : sameBlockReader.entityFailures()) {
        const bool firstMatches =
            diagnostic.handle == sameBlockFirstParent;
        const bool secondMatches =
            diagnostic.handle == sameBlockSecondParent;
        sameBlockDiagnosticsMatch = sameBlockDiagnosticsMatch &&
            diagnostic.blockRecordHandle == sameBlock.handle &&
            diagnostic.type == dwgType::POLYLINE_3D &&
            diagnostic.phase ==
                dwgReader::DwgEntityFailurePhase::Aggregate &&
            (firstMatches || secondMatches);
    }
    t.expect(sameBlockFramesEncoded,
             "same-block competing POLYLINE parents and shared-child source frames encode");
    t.expect(sameBlockConflictContained,
             "same-block shared VERTEX is contained by ownership preflight");
    t.expect(sameBlockConflictContained && sameBlockReader.ObjectMap.empty() &&
                 sameBlockReader.entityParseFailures() == 2u &&
                 sameBlockReader.hasInvalidPolylineOwner(sameBlockFirstParent) &&
                 sameBlockReader.hasInvalidPolylineOwner(sameBlockSecondParent) &&
                 sameBlockDiagnosticsMatch,
             "same-block child conflict quarantines both parent frames, the shared VERTEX, and both SEQENDs while preserving per-parent diagnostics");
}

void testAc1015LegacyPolylineChainValidation(TestContext& t) {
    constexpr DRW::Version version = DRW::AC1015;
    constexpr std::uint32_t parentHandle = 0x2B000u;
    constexpr std::uint32_t firstVertexHandle = 0x2B001u;
    constexpr std::uint32_t lastVertexHandle = 0x2B002u;
    constexpr std::uint32_t sequenceEndHandle = 0x2B003u;
    constexpr std::uint32_t polylineType =
        static_cast<std::uint32_t>(dwgType::POLYLINE_3D);
    constexpr std::uint32_t vertexType = 0x0Bu;
    constexpr std::uint32_t sequenceEndType = 0x06u;

    enum class Fault { None, Cycle, ForeignVertex, WrongTailType, ForeignSequence };

    const auto encodeCase = [version, parentHandle, firstVertexHandle,
                             lastVertexHandle, sequenceEndHandle,
                             polylineType, vertexType, sequenceEndType](
                               PolylineStageTestReader& reader,
                               std::vector<std::uint8_t>& source,
                               Fault fault) {
        DRW_Polyline polyline;
        polyline.handle = parentHandle;
        polyline.flags = 8;
        polyline.setDwgSeqEndHandle(sequenceEndHandle);
        for (const auto handle : {firstVertexHandle, lastVertexHandle}) {
            DRW_Vertex vertex;
            vertex.handle = handle;
            vertex.parentHandle = parentHandle;
            vertex.basePoint.x = handle == firstVertexHandle ? 1.0 : 2.0;
            vertex.setDwgSubtype(DRW_Vertex::DwgSubtype::Vertex3D);
            polyline.addVertex(vertex);
        }

        const bool parentEncoded = reader.addEncodedEntityFrame(
            source, polylineType, parentHandle,
            [&polyline, version, firstVertexHandle, lastVertexHandle,
             sequenceEndHandle](dwgBufferW* body, dwgBufferW* handles) {
                ScopedDwgLegacyEntityLinks links(body, handles, 0u, 0u);
                if (!DrwEntityEncodeTestAccess::encodePolyline(
                        polyline, version, body, handles))
                    return false;
                dwgBufferW exactHandles;
                const auto putReference = [&exactHandles](
                    std::uint8_t code, std::uint32_t reference) {
                    dwgHandle value;
                    value.code = code;
                    value.ref = reference;
                    exactHandles.putHandle(value);
                };
                putReference(DRW::DwgHardOwnership, 0u); // xdictionary
                putReference(DRW::DwgNullReference, 0u); // previous
                putReference(DRW::DwgNullReference, 0u); // next
                putReference(DRW::DwgNullReference, 0u); // layer
                putReference(DRW::DwgSoftPointer, firstVertexHandle);
                putReference(DRW::DwgSoftPointer, lastVertexHandle);
                putReference(DRW::DwgHardOwnership, sequenceEndHandle);
                handles->swap(exactHandles);
                return handles->isGood();
            }, version);
        const auto appendVertex = [&reader, &source, fault, parentHandle,
                                   firstVertexHandle, vertexType, version](
                                     std::uint32_t handle,
                                     std::uint32_t previous,
                                     std::uint32_t next) {
            if (fault == Fault::WrongTailType && handle != firstVertexHandle) {
                DRW_Line line;
                line.handle = handle;
                line.parentHandle = parentHandle;
                return reader.addEncodedEntityFrame(source,
                    static_cast<std::uint32_t>(dwgType::LINE), handle,
                    [&line, version](dwgBufferW* body, dwgBufferW* handles) {
                        return DrwEntityEncodeTestAccess::encodeLine(
                            line, version, body, nullptr, handles);
                    }, version);
            }
            DRW_Vertex vertex;
            vertex.handle = handle;
            vertex.parentHandle = fault == Fault::ForeignVertex && handle == firstVertexHandle
                ? 0x2B099u : parentHandle;
            vertex.basePoint.x = handle == firstVertexHandle ? 1.0 : 2.0;
            vertex.setDwgSubtype(DRW_Vertex::DwgSubtype::Vertex3D);
            if (fault == Fault::Cycle && handle == firstVertexHandle)
                next = firstVertexHandle;
            return reader.addEncodedEntityFrame(
                source, vertexType, handle,
                [&vertex, previous, next, version](dwgBufferW* body,
                                          dwgBufferW* handles) {
                    return DrwEntityEncodeTestAccess::encodeVertexWithLegacyLinks(
                        vertex, version, body, handles, previous, next);
                }, version);
        };
        const bool verticesEncoded = appendVertex(firstVertexHandle, 0u,
                                                   lastVertexHandle)
            && appendVertex(lastVertexHandle, firstVertexHandle, 0u);

        DRW_SeqEnd sequenceEnd;
        sequenceEnd.handle = sequenceEndHandle;
        sequenceEnd.parentHandle = fault == Fault::ForeignSequence ? 0x2B099u : parentHandle;
        const bool sequenceEncoded = reader.addEncodedEntityFrame(
            source, sequenceEndType, sequenceEndHandle,
            [&sequenceEnd, version](dwgBufferW* body, dwgBufferW* handles) {
                return DrwEntityEncodeTestAccess::encodeSequenceEnd(
                    sequenceEnd, version, body, handles);
            }, version);
        return parentEncoded && verticesEncoded && sequenceEncoded;
    };

    PolylineStageTestReader validReader;
    validReader.setReaderVersionForTest(version);
    std::vector<std::uint8_t> validSource;
    PolylinePublicationSink validSink;
    const bool validEncoded = encodeCase(validReader, validSource, Fault::None);
    const bool validWalked = validEncoded
        && validReader.runEntitySweep(validSource, validSink);
    t.expect(validEncoded,
             "generated AC1015 POLYLINE control frames encode");
    t.expect(validWalked && validReader.entityParseFailures() == 0u,
             "valid generated AC1015 POLYLINE chain completes without record failures");
    const bool oneValidPolyline = validWalked
        && validSink.polylines.size() == 1u;
    const bool twoValidVertices = oneValidPolyline
        && validSink.polylines.front().vertlist.size() == 2u;
    bool validOrder = twoValidVertices;
    if (twoValidVertices) {
        validOrder = validSink.polylines.front().vertlist[0] != nullptr
            && validSink.polylines.front().vertlist[1] != nullptr
            && validSink.polylines.front().vertlist[0]->handle
                == firstVertexHandle
            && validSink.polylines.front().vertlist[1]->handle
                == lastVertexHandle;
    }
    t.expect(oneValidPolyline && twoValidVertices && validOrder,
             "valid AC1015 chain publishes one POLYLINE with both linked vertices in order");
    t.expect(validReader.ObjectMap.empty()
                 && validReader.stagedStateIsEmpty()
                 && validReader.validateState(),
             "valid AC1015 POLYLINE chain consumes its source frames and validates staged state");

    PolylineStageTestReader cycleReader;
    cycleReader.setReaderVersionForTest(version);
    std::vector<std::uint8_t> cycleSource;
    PolylinePublicationSink cycleSink;
    const bool cycleEncoded = encodeCase(cycleReader, cycleSource, Fault::Cycle);
    const bool cycleWalked = cycleEncoded
        && cycleReader.runEntitySweep(cycleSource, cycleSink);
    t.expect(cycleEncoded,
             "generated AC1015 cyclic POLYLINE control frames encode");
    t.expect(cycleEncoded && !cycleWalked,
             "AC1015 repeated VERTEX next-link fails the reader sweep");
    t.expect(cycleSink.polylines.empty()
                 && cycleSink.framePublications.empty(),
             "generated AC1015 POLYLINE repeated VERTEX next-link is rejected without publishing the parent or children");
    const bool onlyQuarantinedChildrenRemain =
        cycleReader.ObjectMap.size() == 3u
        && cycleReader.ObjectMap.find(firstVertexHandle)
            != cycleReader.ObjectMap.end()
        && cycleReader.ObjectMap.find(lastVertexHandle)
            != cycleReader.ObjectMap.end()
        && cycleReader.ObjectMap.find(sequenceEndHandle)
            != cycleReader.ObjectMap.end()
        && cycleReader.isQuarantinedForTest(firstVertexHandle)
        && cycleReader.isQuarantinedForTest(lastVertexHandle)
        && cycleReader.isQuarantinedForTest(sequenceEndHandle);
    t.expect(onlyQuarantinedChildrenRemain,
             "AC1015 cyclic POLYLINE keeps only quarantined child frames after bounded sweep failure");
    t.expect(cycleReader.stagedStateIsEmpty(),
             "AC1015 cyclic POLYLINE rejection leaves no staged compound state");
    t.expect(cycleReader.validateState(),
             "AC1015 cyclic POLYLINE rejection leaves valid quarantine bookkeeping");
    for (const Fault fault : {Fault::ForeignVertex, Fault::WrongTailType, Fault::ForeignSequence}) {
        PolylineStageTestReader reader;
        reader.setReaderVersionForTest(version);
        std::vector<std::uint8_t> source;
        PolylinePublicationSink sink;
        const bool encoded = encodeCase(reader, source, fault);
        DRW_Block_Record record;
        record.name = "*Model_Space";
        DwgBlockOwnershipTestAccess::setLegacyEntityChain(
            record, parentHandle, sequenceEndHandle);
        dwgBuffer input(source.data(), source.size());
        const bool walked = encoded && reader.walkBlockRecordEntities(
            &record, &input, sink);
        t.expect(encoded && !walked && sink.polylines.empty(),
                 "AC1015 foreign VERTEX, non-VERTEX tail or foreign SEQEND rejects the group");
        if (fault == Fault::WrongTailType)
            t.expect(!reader.isQuarantinedForTest(lastVertexHandle),
                     "a LINE referenced as a VERTEX is not quarantined");
        if (fault == Fault::ForeignVertex)
            t.expect(!reader.isQuarantinedForTest(firstVertexHandle),
                     "a foreign VERTEX is not quarantined");
        if (fault == Fault::ForeignSequence)
            t.expect(!reader.isQuarantinedForTest(sequenceEndHandle),
                     "a foreign SEQEND is not quarantined");
        PolylinePublicationSink sweepSink;
        const bool swept = encoded && reader.runEntitySweep(source, sweepSink);
        t.expect(swept && sweepSink.polylines.empty() && reader.stagedStateIsEmpty()
                     && reader.validateState(),
                 "AC1015 malformed POLYLINE leaves valid staged state");
    }
}
void testAc1015LegacySharedInsertWalk(TestContext& t) {
    struct InsertFrame : DRW_Insert { using DRW_Insert::encodeDwg; };
    struct AttributeFrame : DRW_Attrib { using DRW_Attrib::encodeDwg; };
    constexpr auto version = DRW::AC1015;
    constexpr std::uint32_t block = 0x50u, first = 0x10u, second = 0x13u,
        shared = 0x11u, lineHandle = 0x16u;
    struct Scenario {
        unsigned boundaryFault;
        bool foreignLine;
        bool foreignSequence;
    };
    for (const Scenario scenario : {
             Scenario{0u, false, false}, Scenario{0u, false, true},
             Scenario{0u, true, false}, Scenario{0u, true, true},
             Scenario{1u, false, false}, Scenario{2u, false, false}}) {
        const auto boundaryFault = scenario.boundaryFault;
        const bool foreignLine = scenario.foreignLine;
        const bool foreignSequence = scenario.foreignSequence;
        PolylineStageTestReader reader;
        reader.setReaderVersionForTest(version);
        std::vector<std::uint8_t> source;
        const auto parent = [&](std::uint32_t handle, std::uint32_t attribute,
                                std::uint32_t sequence, unsigned fault = 0u) {
            InsertFrame value;
            value.handle = handle;
            value.parentHandle = block;
            value.blockRecH.ref = 0x60u;
            dwgHandle ref;
            ref.ref = attribute;
            value.attribHandles = {ref, ref};
            value.seqendH.ref = sequence;
            return reader.addEncodedEntityFrame(source, 0x07u, handle,
                [&](dwgBufferW* body, dwgBufferW* handles) {
                    if (!value.encodeDwg(version, body, 0u, nullptr, handles))
                        return false;
                    dwgBufferW exact;
                    const auto put = [&exact](std::uint8_t code, std::uint32_t target) {
                        dwgHandle h;
                        h.code = code;
                        h.ref = target;
                        exact.putHandle(h);
                    };
                    put(DRW::DwgSoftPointer, block);
                    put(DRW::DwgHardOwnership, 0u);
                    put(DRW::DwgNullReference, 0u);
                    put(DRW::DwgHardPointer, 0x60u);
                    put(fault == 1u ? DRW::DwgNullReference : DRW::DwgSoftPointer,
                        fault == 1u ? 0u : attribute);
                    put(fault == 2u ? DRW::DwgNullReference : DRW::DwgSoftPointer,
                        fault == 2u ? 0u : attribute);
                    put(DRW::DwgHardOwnership, sequence);
                    handles->swap(exact);
                    return handles->isGood();
                }, version);
        };
        const auto attribute = [&](std::uint32_t handle, std::uint32_t owner) {
            AttributeFrame value;
            value.handle = handle;
            value.parentHandle = owner;
            value.text = "value";
            value.tag = "TAG";
            value.height = 1.0;
            return reader.addEncodedEntityFrame(source, 0x02u, handle,
                [&](dwgBufferW* body, dwgBufferW* handles) {
                    return value.encodeDwg(version, body, 0u, nullptr, handles);
                }, version);
        };
        const auto sequence = [&](std::uint32_t handle, std::uint32_t owner) {
            DRW_SeqEnd value;
            value.handle = handle;
            value.parentHandle = owner;
            return reader.addEncodedEntityFrame(source, 0x06u, handle,
                [&](dwgBufferW* body, dwgBufferW* handles) {
                    return DrwEntityEncodeTestAccess::encodeSequenceEnd(value, version, body, handles);
                }, version);
        };
        DRW_Line line;
        line.handle = lineHandle;
        line.parentHandle = block;
        const bool encoded = parent(first, shared, 0x12u)
            && attribute(shared, first) && sequence(0x12u, first)
            && parent(second, foreignLine ? lineHandle : shared, 0x15u, boundaryFault)
            && sequence(0x15u, foreignSequence ? 0x99u : second)
            && reader.addEncodedEntityFrame(source, static_cast<std::uint32_t>(dwgType::LINE),
                lineHandle, [&](dwgBufferW* body, dwgBufferW* handles) {
                    return DrwEntityEncodeTestAccess::encodeLine(line, version, body, nullptr, handles);
                }, version);
        t.expect(encoded, "legacy shared INSERT frames encode");
        if (!encoded) return;
        DRW_Block_Record record;
        record.handle = block;
        record.name = "LEGACY_SHARED_INSERT";
        DwgBlockOwnershipTestAccess::setLegacyEntityChain(record, first, lineHandle);
        PolylinePublicationSink sink;
        dwgBuffer input(source.data(), source.size());
        (void)reader.walkBlockRecordEntities(&record, &input, sink, block, block);
        t.expect(reader.entityParseFailures() > 0u,
                 "legacy shared INSERT reports the contained rejection");
        t.expect(sink.inserts.size() == 1u && sink.inserts.front().handle == first
                     && sink.inserts.front().attlist.size() == 1u,
                 "legacy shared INSERT keeps the first group");
        if (boundaryFault != 0u) {
            t.expect(sink.lines.empty() && !reader.isQuarantinedForTest(lineHandle),
                     "an incomplete ATTRIB range cannot redirect or quarantine the next LINE");
        } else if (foreignLine && foreignSequence)
            t.expect(!reader.isQuarantinedForTest(lineHandle),
                     "a LINE referenced as an ATTRIB is not quarantined");
        if (boundaryFault == 0u) {
            if (foreignSequence)
                t.expect(sink.lines.empty(), "a foreign INSERT SEQEND cannot redirect the walk");
            else
                t.expect(sink.lines.size() == 1u && sink.lines.front().handle == lineHandle,
                         "legacy shared INSERT continues to the following LINE");
        }
        t.expect(reader.stagedStateIsEmpty() && reader.validateState(),
                 "legacy shared INSERT leaves valid staged state");
    }
}

void testAc1015LegacySharedPolylineWalk(TestContext& t) {
    constexpr auto version = DRW::AC1015;
    constexpr std::uint32_t block = 0x50u, first = 0x10u, second = 0x14u,
        shared = 0x12u, lineHandle = 0x17u;
    for (const bool foreignSequence : {false, true}) {
        PolylineStageTestReader reader;
        reader.setReaderVersionForTest(version);
        std::vector<std::uint8_t> source;
        const auto parent = [&](std::uint32_t handle, std::uint32_t firstVertex,
                                std::uint32_t lastVertex, std::uint32_t sequence) {
            DRW_Polyline value;
            value.handle = handle;
            value.parentHandle = block;
            value.flags = 8;
            value.setDwgSeqEndHandle(sequence);
            for (const auto child : {firstVertex, lastVertex}) {
                DRW_Vertex vertex;
                vertex.handle = child;
                vertex.parentHandle = handle;
                vertex.setDwgSubtype(DRW_Vertex::DwgSubtype::Vertex3D);
                value.addVertex(vertex);
            }
            return reader.addEncodedEntityFrame(source, static_cast<std::uint32_t>(dwgType::POLYLINE_3D),
                handle, [&](dwgBufferW* body, dwgBufferW* handles) {
                    if (!DrwEntityEncodeTestAccess::encodePolyline(value, version, body, handles))
                        return false;
                    dwgBufferW exact;
                    const auto put = [&exact](std::uint8_t code, std::uint32_t ref) {
                        dwgHandle h;
                        h.code = code;
                        h.ref = ref;
                        exact.putHandle(h);
                    };
                    put(DRW::DwgSoftPointer, block);
                    put(DRW::DwgHardOwnership, 0u);
                    put(DRW::DwgNullReference, 0u);
                    put(DRW::DwgSoftPointer, firstVertex);
                    put(DRW::DwgSoftPointer, lastVertex);
                    put(DRW::DwgHardOwnership, sequence);
                    handles->swap(exact);
                    return handles->isGood();
                }, version);
        };
        const auto vertex = [&](std::uint32_t handle, std::uint32_t owner,
                                std::uint32_t previous, std::uint32_t next) {
            DRW_Vertex value;
            value.handle = handle;
            value.parentHandle = owner;
            value.setDwgSubtype(DRW_Vertex::DwgSubtype::Vertex3D);
            return reader.addEncodedEntityFrame(source, 0x0bu, handle,
                [&](dwgBufferW* body, dwgBufferW* handles) {
                    return DrwEntityEncodeTestAccess::encodeVertexWithLegacyLinks(
                        value, version, body, handles, previous, next);
                }, version);
        };
        const auto sequence = [&](std::uint32_t handle, std::uint32_t owner) {
            DRW_SeqEnd value;
            value.handle = handle;
            value.parentHandle = owner;
            return reader.addEncodedEntityFrame(source, 0x06u, handle,
                [&](dwgBufferW* body, dwgBufferW* handles) {
                    return DrwEntityEncodeTestAccess::encodeSequenceEnd(value, version, body, handles);
                }, version);
        };
        DRW_Line line;
        line.handle = lineHandle;
        line.parentHandle = block;
        const bool encoded = parent(first, 0x11u, shared, 0x13u)
            && vertex(0x11u, first, 0u, shared) && vertex(shared, first, 0x11u, 0u)
            && sequence(0x13u, first) && parent(second, shared, 0x15u, 0x16u)
            && vertex(0x15u, second, 0u, 0u)
            && sequence(0x16u, foreignSequence ? 0x99u : second)
            && reader.addEncodedEntityFrame(source, static_cast<std::uint32_t>(dwgType::LINE),
                lineHandle, [&](dwgBufferW* body, dwgBufferW* handles) {
                    return DrwEntityEncodeTestAccess::encodeLine(line, version, body, nullptr, handles);
                }, version);
        t.expect(encoded, "legacy shared POLYLINE frames encode");
        if (!encoded) return;
        DRW_Block_Record record;
        record.handle = block;
        record.name = "LEGACY_SHARED_POLYLINE";
        DwgBlockOwnershipTestAccess::setLegacyEntityChain(record, first, lineHandle);
        PolylinePublicationSink sink;
        dwgBuffer input(source.data(), source.size());
        const bool walked = reader.walkBlockRecordEntities(&record, &input, sink, block, block);
        t.expect(!walked && reader.entityParseFailures() > 0u,
                 "legacy shared POLYLINE reports the contained rejection");
        t.expect(sink.polylines.size() == 1u && sink.polylines.front().handle == first
                     && sink.polylines.front().vertlist.size() == 2u,
                 "legacy shared POLYLINE keeps the first group");
        if (foreignSequence)
            t.expect(sink.lines.empty(), "a foreign SEQEND cannot redirect the legacy walk");
        else
            t.expect(sink.lines.size() == 1u && sink.lines.front().handle == lineHandle,
                     "legacy shared POLYLINE continues to the following LINE");
        t.expect(reader.stagedStateIsEmpty() && reader.validateState(),
                 "legacy shared POLYLINE leaves valid staged state");
    }
}
}
