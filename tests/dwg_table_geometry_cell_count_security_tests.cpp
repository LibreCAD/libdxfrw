// SPDX-License-Identifier: GPL-2.0-or-later
#include <cstdint>
#include <iostream>
#include <vector>

#include "drw_objects.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/drw_textcodec.h"

class DwgBlockOwnershipTestAccess {
public:
    static bool parseCommon(DRW_TableGeometry& geometry, dwgBuffer& body,
                            dwgBuffer& strings, std::uint32_t handleBits) {
        return geometry.DRW_TableEntry::parseDwg(
            DRW::AC1024, &body, &strings, handleBits);
    }

    static bool parse(DRW_TableGeometry& geometry, dwgBuffer& input,
                      std::uint32_t handleBits) {
        return geometry.parseDwg(DRW::AC1024, &input, handleBits);
    }

    static std::uint32_t objectSize(const DRW_TableGeometry& geometry) {
        return geometry.objSize;
    }

    static bool cleared(const DRW_TableGeometry& geometry) {
        return geometry.handle == 0u && geometry.name.empty()
            && geometry.m_rowCount == 0 && geometry.m_columnCount == 0
            && geometry.m_cellCount == 0 && geometry.m_cells.empty()
            && geometry.reactorHandles.empty() && geometry.parentHandle == 0u
            && geometry.xDictHandle == 0u;
    }
};

namespace {

constexpr DRW::Version kVersion = DRW::AC1024;
constexpr std::int32_t kMaxCells = DRW_TableGeometry::kMaxCells;
constexpr std::uint32_t kObjectHandle = 0x500u;
constexpr std::uint32_t kFirstCellHandle = 0x2000u;

struct TableGeometryObject {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0u};
    std::uint32_t rowCount {0u};
    std::uint32_t columnCount {0u};
    std::uint32_t cellCount {0u};
    std::uint64_t bodyEndBit {0u};
    std::uint64_t handleStartBit {0u};
};

dwgHandle reference(std::uint8_t role, std::uint32_t value) {
    dwgHandle result;
    result.code = value == 0u ? DRW::DwgNullReference : role;
    result.size = 0u;
    result.ref = value;
    result.ref64 = value;
    for (std::uint32_t remaining = value; remaining != 0u;
         remaining >>= 8u)
        ++result.size;
    return result;
}

void appendBits(dwgBufferW& destination, const dwgBufferW& source) {
    const std::uint64_t bitCount = source.bitCount();
    for (std::uint64_t bit = 0u; bit < bitCount; ++bit) {
        const std::uint8_t value = static_cast<std::uint8_t>(
            (source.data()[static_cast<std::size_t>(bit / 8u)]
             >> (7u - bit % 8u)) & 1u);
        destination.putBit(value);
    }
}

void appendEmptyStringStream(dwgBufferW& object) {
    for (int bit = 0; bit < 7; ++bit)
        object.putBit(0u);
    object.putRawShort16(7u);
    object.putBit(1u);
    object.alignToByte();
}

TableGeometryObject makeTableGeometry(std::uint32_t rowCount,
                                      std::uint32_t columnCount,
                                      std::uint32_t cellCount) {
    dwgBufferW object;
    dwgBufferW body;
    dwgBufferW handles;

    body.putBitLong(static_cast<std::int32_t>(rowCount));
    body.putBitLong(static_cast<std::int32_t>(columnCount));
    body.putBitLong(static_cast<std::int32_t>(cellCount));
    for (std::uint32_t index = 0u; index < cellCount; ++index) {
        body.putBitLong(0); // cell flags
        body.putBitDouble(0.0); // width with gap
        body.putBitDouble(0.0); // height with gap
        body.putBitLong(0); // no content geometry records
    }

    object.putObjType(kVersion, 0u); // direct parser body control; dispatch is not under test
    object.putFixedHandle(0u, 2u, kObjectHandle);
    object.putBitShort(0u); // EED terminator
    object.putBitLong(0); // no reactors
    object.putBit(1u); // XDictionary absent
    appendBits(object, body);
    object.alignToByte();
    const std::uint64_t bodyEndBit = object.bitCount();
    appendEmptyStringStream(object);
    const std::uint64_t handleStartBit = object.bitCount();

    handles.putHandle(reference(DRW::DwgNullReference, 0u)); // parent
    for (std::uint32_t index = 0u; index < cellCount; ++index) {
        handles.putHandle(reference(DRW::DwgSoftPointer,
                                    kFirstCellHandle + index));
    }
    handles.alignToByte();

    TableGeometryObject result;
    result.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    result.rowCount = rowCount;
    result.columnCount = columnCount;
    result.cellCount = cellCount;
    result.bodyEndBit = bodyEndBit;
    result.handleStartBit = handleStartBit;
    object.putBytes(handles.data().data(), handles.size());
    result.bytes = object.data();
    return result;
}

bool inspectCountsCellsAndHandles(const TableGeometryObject& source,
                                 std::uint64_t& remainingBytes,
                                 std::uint64_t& objectBytesAfterCount) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer body(source.bytes.data(), source.bytes.size(), &codec);
    dwgBuffer strings = body;
    DRW_TableGeometry common;
    if (!DwgBlockOwnershipTestAccess::parseCommon(
            common, body, strings, source.handleBits))
        return false;

    const std::uint32_t objectSize =
        DwgBlockOwnershipTestAccess::objectSize(common);
    if (!body.isGood() || objectSize != source.handleStartBit
        || source.bodyEndBit > objectSize)
        return false;
    const std::int32_t rows = body.getBitLong();
    const std::int32_t columns = body.getBitLong();
    const std::int32_t cells = body.getBitLong();
    const std::uint64_t countEndBit =
        body.getPosition() * 8u + body.getBitPos();
    const std::uint64_t totalBits =
        static_cast<std::uint64_t>(source.bytes.size()) * 8u;
    const int available = body.numRemainingBytes();
    remainingBytes = available < 0 ? 0u : static_cast<std::uint64_t>(available);
    const std::uint64_t minimumCellBits =
        static_cast<std::uint64_t>(source.cellCount) * 8u;
    if (!body.isGood()
        || rows != static_cast<std::int32_t>(source.rowCount)
        || columns != static_cast<std::int32_t>(source.columnCount)
        || cells != static_cast<std::int32_t>(source.cellCount)
        || cells != kMaxCells + 1
        || static_cast<std::uint64_t>(rows)
                * static_cast<std::uint64_t>(columns)
            != static_cast<std::uint64_t>(cells)
        || rows > DRW_TableGeometry::kMaxRows
        || columns > DRW_TableGeometry::kMaxColumns
        || countEndBit >= source.bodyEndBit
        || source.bodyEndBit - countEndBit < minimumCellBits
        || remainingBytes < source.cellCount
        || source.handleBits % 8u != 0u
        || source.handleStartBit + source.handleBits != totalBits)
        return false;
    objectBytesAfterCount = (source.bodyEndBit - countEndBit) / 8u;

    for (std::uint32_t index = 0u; index < source.cellCount; ++index) {
        if (body.getBitLong() != 0
            || body.getBitDouble() != 0.0
            || body.getBitDouble() != 0.0
            || body.getBitLong() != 0)
            return false;
    }
    while (body.getPosition() * 8u + body.getBitPos() < source.bodyEndBit) {
        if (body.getBit() != 0u)
            return false;
    }
    if (!body.isGood()
        || body.getPosition() * 8u + body.getBitPos() != source.bodyEndBit)
        return false;

    dwgBuffer handles(source.bytes.data(), source.bytes.size(), &codec);
    if (!handles.setPosition(source.handleStartBit / 8u))
        return false;
    handles.setBitPos(static_cast<std::uint8_t>(source.handleStartBit % 8u));
    const dwgHandle parent = handles.getHandle();
    if (!handles.isGood() || parent.ref64 != 0u)
        return false;
    for (std::uint32_t index = 0u; index < source.cellCount; ++index) {
        const dwgHandle cell = handles.getHandle();
        if (!handles.isGood() || cell.rawCode != DRW::DwgSoftPointer
            || cell.ref64 != kFirstCellHandle + index)
            return false;
    }
    while (handles.getPosition() * 8u + handles.getBitPos() < totalBits) {
        if (handles.getBit() != 0u)
            return false;
    }
    return handles.isGood();
}

bool parse(DRW_TableGeometry& geometry, const TableGeometryObject& source) {
    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer input(source.bytes.data(), source.bytes.size(), &codec);
    const bool parsed = DwgBlockOwnershipTestAccess::parse(
        geometry, input, source.handleBits);
    if (!parsed || !input.isGood())
        std::cerr << "TABLEGEOMETRY parser rejected generated control\n";
    return parsed && input.isGood();
}

} // namespace

int main() {
    const TableGeometryObject valid = makeTableGeometry(1u, 1u, 1u);
    DRW_TableGeometry geometry;
    if (!parse(geometry, valid) || geometry.m_rowCount != 1
        || geometry.m_columnCount != 1 || geometry.m_cellCount != 1
        || geometry.m_cells.size() != 1u
        || geometry.m_cells[0].m_unknownHandle != kFirstCellHandle) {
        std::cerr << "valid AC1024 TABLEGEOMETRY count control failed\n";
        return 1;
    }

    // 73 * 137 is exactly 10,001: row and column counts stay within their
    // individual bounds while the complete cell array exceeds the cap by 1.
    const TableGeometryObject oversized = makeTableGeometry(73u, 137u,
                                                             kMaxCells + 1u);
    std::uint64_t remainingBytes = 0u;
    std::uint64_t objectBytesAfterCount = 0u;
    if (!inspectCountsCellsAndHandles(oversized, remainingBytes,
                                      objectBytesAfterCount)) {
        std::cerr << "independent prefix probe did not verify the exact "
                  << "over-limit TABLEGEOMETRY cell count and complete tail; "
                  << "bytes=" << remainingBytes << " object-bytes="
                  << objectBytesAfterCount << '\n';
        return 2;
    }

    DRW_TextCodec codec;
    codec.setVersion(kVersion, false);
    dwgBuffer malformed(oversized.bytes.data(), oversized.bytes.size(),
                        &codec);
    if (DwgBlockOwnershipTestAccess::parse(geometry, malformed,
                                          oversized.handleBits)
        || malformed.isGood()
        || !DwgBlockOwnershipTestAccess::cleared(geometry)) {
        std::cerr << "over-limit AC1024 TABLEGEOMETRY cell count was not "
                  << "refused/reset\n";
        return 3;
    }

    if (!parse(geometry, valid) || geometry.m_rowCount != 1
        || geometry.m_columnCount != 1 || geometry.m_cellCount != 1
        || geometry.m_cells.size() != 1u
        || geometry.m_cells[0].m_unknownHandle != kFirstCellHandle) {
        std::cerr << "corrected AC1024 TABLEGEOMETRY same-instance retry failed\n";
        return 4;
    }

    std::cout << "AC1024 generated TABLEGEOMETRY cell count "
              << (kMaxCells + 1) << " exceeds the reader guard "
              << kMaxCells << " with " << remainingBytes << " bytes and "
              << objectBytesAfterCount
              << " object bytes available; complete cell and handle runs; "
                 "reset/retry PASS\n";
    return 0;
}
