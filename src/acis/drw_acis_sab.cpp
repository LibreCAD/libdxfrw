/******************************************************************************
**  libDXFrw - Library to read/write DXF files (ascii & binary)              **
**                                                                           **
**  Copyright (C) 2026 LibreCAD (librecad.org)                                **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/

// Port of d:/data/dli/dwg-parser/src/dwg/acis/{sab,entities,geometry}.ts.
// Three layers: SAB byte decode -> record graph -> wireframe extraction.

#include "drw_acis_detail.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <exception>
#include <iomanip>
#include <limits>
#include <locale>
#include <map>
#include <new>
#include <set>
#include <sstream>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

using drw_detail::SabError;
using drw_detail::SabParseBudget;
using drw_detail::buildAcisModelImpl;
using drw_detail::captureBudget;
using drw_detail::extractAcisWireframeImpl;
using drw_detail::isEndMarker;
using drw_detail::isFiniteProjection;

namespace drw_detail {

bool isEndMarker(const std::string& t) {
    return t == "End-of-ACIS-data" || t == "End-of-ASM-data"
        || t == "End-of-ACIS-History-data";
}

// The raw-token vector retains the entity type at index 0. In the admitted
// Autodesk-modified 21800 profile, indexes 1 and 2 are the shared attribute
// pointer and entity ID; caller-built graph records without that prefix keep
// the historical offset zero. Derive this internally to preserve the layout
// of the installed DRW_SabRecord type.
std::size_t semanticTokenStart(const DRW_SabHeader& header,
                               const DRW_SabRecord& record) {
    if (header.signature == "ACIS BinaryFile" && header.version == 21800
        && !isEndMarker(record.type) && record.tokens.size() >= 3u
        && record.tokens[0].tag == DRW_SabTag::EntityType
        && record.tokens[0].sval == record.type
        && record.tokens[1].tag == DRW_SabTag::Pointer
        && record.tokens[2].tag == DRW_SabTag::Int)
        return 3u;
    return 0u;
}

TransformCandidateProfile parseTransformComponents(
    const std::string& literal, std::array<double, 12>& components,
    SabParseBudget& budget) {
    std::istringstream stream(literal);
    stream.imbue(std::locale::classic());
    for (double& component : components) {
        budget.accountExtractionWork();
        if (!(stream >> component) || !std::isfinite(component))
            return TransformCandidateProfile::Invalid;
    }
    stream >> std::ws;
    if (stream.eof())
        return TransformCandidateProfile::TwelveValues;

    double alternateComponent = 0.0;
    budget.accountExtractionWork();
    if (!(stream >> alternateComponent) || !std::isfinite(alternateComponent))
        return TransformCandidateProfile::Invalid;
    stream >> std::ws;
    return stream.eof() ? TransformCandidateProfile::ThirteenValues
                        : TransformCandidateProfile::Invalid;
}

void captureBudget(DRW_SabParseOutcome& outcome,
                   const SabParseBudget& budget) {
    outcome.recordsProcessed = budget.recordsProcessed;
    outcome.tagsProcessed = budget.tagsProcessed;
    outcome.stringBytesAccounted = budget.stringBytesAccounted;
    outcome.graphWorkUnitsProcessed = budget.graphWorkUnitsProcessed;
    outcome.graphItemsAccounted = budget.graphItemsAccounted;
    outcome.extractionWorkUnitsProcessed =
        budget.extractionWorkUnitsProcessed;
    outcome.outputItemsAccounted = budget.outputItemsAccounted;
    outcome.tokenCapacityItemsAccounted =
        budget.tokenCapacityItemsAccounted;
    outcome.typePartCapacityPeakItems = budget.typePartCapacityPeakItems;
}

} // namespace drw_detail

namespace {

static_assert(std::is_nothrow_move_assignable<DRW_SabHeader>::value,
              "SAB header publication must not throw after projection");

// ── Layer 1: SAB byte reader (sab.ts) ──────────────────────────────────────

const char* const kSignatures[] = { "ACIS BinaryFile", "ASM BinaryFile4" };

std::uint8_t bitAlignedByte(const std::uint8_t* data, std::size_t index,
                            std::uint8_t shift) {
    if (shift == 0u)
        return data[index];
    const std::uint8_t next = data[index + 1u];
    return static_cast<std::uint8_t>((data[index] << shift)
                                     | (next >> (8u - shift)));
}

bool startsWithAscii(const std::uint8_t* data, std::size_t len,
                     const char* prefix, std::uint8_t shift) {
    std::size_t plen = std::strlen(prefix);
    if (len < plen) return false;
    for (std::size_t i = 0; i < plen; ++i) {
        if (bitAlignedByte(data, i, shift)
            != static_cast<std::uint8_t>(prefix[i]))
            return false;
    }
    return true;
}

class SabByteReader {
public:
    SabByteReader(const std::uint8_t* data, std::size_t len,
                  std::uint8_t shift = 0u)
        : m_data(data), m_len(len), m_shift(shift) {}

    std::size_t index = 0;

    bool hasData() const { return index < m_len; }

    std::uint8_t readByte() {
        require(1);
        return bitAlignedByte(m_data, index++, m_shift);
    }
    std::int8_t readSignedByte() {
        return static_cast<std::int8_t>(readByte());
    }
    std::int16_t readShort() {
        const std::uint8_t low = readByte();
        const std::uint8_t high = readByte();
        return static_cast<std::int16_t>(
            static_cast<std::uint16_t>(low)
            | (static_cast<std::uint16_t>(high) << 8u));
    }
    int readInt() {
        require(4);
        if (m_shift == 0u) {
            std::int32_t value;
            std::memcpy(&value, m_data + index, sizeof(value));
            index += 4u;
            return static_cast<int>(value);
        }
        std::uint8_t bytes[4];
        for (std::size_t i = 0; i < 4u; ++i)
            bytes[i] = readByte();
        std::int32_t v;
        std::memcpy(&v, bytes, sizeof(v));   // little-endian host (MSVC/x64)
        return static_cast<int>(v);
    }
    double readFloat() {
        require(8);
        if (m_shift == 0u) {
            double value;
            std::memcpy(&value, m_data + index, sizeof(value));
            index += 8u;
            return value;
        }
        std::uint8_t bytes[8];
        for (std::size_t i = 0; i < 8u; ++i)
            bytes[i] = readByte();
        double v;
        std::memcpy(&v, bytes, sizeof(v));
        return v;
    }
    float readFloat32() {
        std::uint8_t bytes[4];
        for (std::size_t i = 0; i < 4u; ++i)
            bytes[i] = readByte();
        float value;
        std::memcpy(&value, bytes, sizeof(value));
        return value;
    }
    std::int64_t readLongLong() {
        std::uint8_t bytes[8];
        for (std::size_t i = 0; i < 8u; ++i)
            bytes[i] = readByte();
        std::int64_t value;
        std::memcpy(&value, bytes, sizeof(value));
        return value;
    }
    std::string readStr(std::size_t length, SabParseBudget& budget) {
        require(length);
        budget.accountString(length);
        if (m_shift == 0u) {
            std::string s(reinterpret_cast<const char*>(m_data + index), length);
            index += length;
            return s;
        }
        std::string s;
        s.reserve(length);
        for (std::size_t i = 0; i < length; ++i)
            s.push_back(static_cast<char>(readByte()));
        return s;
    }
    DRW_Coord readVec() {
        double x = readFloat();
        double y = readFloat();
        double z = readFloat();
        return DRW_Coord(x, y, z);
    }

private:
    const std::uint8_t* m_data;
    std::size_t m_len;
    std::uint8_t m_shift;
    void require(std::size_t n) {
        if (index > m_len || n > m_len - index) throw SabError();
    }
};

std::string readStrTag(SabByteReader& r, SabParseBudget& budget) {
    budget.consumeTag();
    if (r.readByte() != DRW_SabTag::Str) throw SabError();
    return r.readStr(r.readByte(), budget);
}
double readDoubleTag(SabByteReader& r, SabParseBudget& budget) {
    budget.consumeTag();
    if (r.readByte() != DRW_SabTag::Double) throw SabError();
    return r.readFloat();
}

DRW_SabHeader readHeader(SabByteReader& r, const std::uint8_t* data,
                         std::size_t len, std::uint8_t shift,
                         SabParseBudget& budget) {
    DRW_SabHeader h;
    for (const char* sig : kSignatures) {
        if (startsWithAscii(data, len, sig, shift)) {
            budget.accountString(std::strlen(sig));
            h.signature = sig;
            r.index = std::strlen(sig);
            break;
        }
    }
    if (h.signature.empty()) throw SabError();
    h.version = r.readInt();
    h.numRecords = r.readInt();
    h.numEntities = r.readInt();
    h.flags = r.readInt();
    h.productId = readStrTag(r, budget);
    h.acisVersion = readStrTag(r, budget);
    h.creationDate = readStrTag(r, budget);
    h.unitsInMm = readDoubleTag(r, budget);
    h.resTol = readDoubleTag(r, budget);
    h.norTol = readDoubleTag(r, budget);
    return h;
}

DRW_SabToken tok(int tag) { DRW_SabToken t; t.tag = tag; return t; }

void appendSabToken(std::vector<DRW_SabToken>& tokens,
                    DRW_SabToken&& token, SabParseBudget& budget) {
    if (tokens.size() == tokens.capacity()) {
        if (tokens.size() == tokens.max_size())
            throw SabError(true);
        const std::size_t oldCapacity = tokens.capacity();
        const std::size_t target = budget.tokenCapacityTarget(
            oldCapacity, tokens.size() + 1u);
        tokens.reserve(target);
        budget.accountTokenCapacity(oldCapacity, tokens.capacity());
    }
    tokens.push_back(std::move(token));
}

void appendTypePart(std::vector<std::string>& parts, std::string&& part,
                    SabParseBudget& budget) {
    if (parts.size() == parts.capacity()) {
        if (parts.size() == parts.max_size())
            throw SabError(true);
        const std::size_t target = budget.typePartCapacityTarget(
            parts.capacity(), parts.size() + 1u);
        parts.reserve(target);
        budget.accountTypePartCapacity(parts.capacity());
    }
    parts.push_back(std::move(part));
}

// Read one record up to RECORD_END (or a data-end marker at stream end).
DRW_SabRecord readRecord(SabByteReader& r, SabParseBudget& budget,
                         int sabVersion) {
    DRW_SabRecord out;
    std::vector<std::string> typeParts;
    std::string type;
    std::size_t subtypeLevel = 0;

    for (;;) {
        if (!r.hasData()) {
            if (isEndMarker(type) && typeParts.empty() && subtypeLevel == 0) {
                out.type = std::move(type);
                return out;
            }
            throw SabError();
        }
        budget.consumeTag();
        int tag = r.readByte();
        switch (tag) {
        case DRW_SabTag::Byte: {
            DRW_SabToken t = tok(tag); t.ival = r.readByte();
            appendSabToken(out.tokens, std::move(t), budget);
            break;
        }
        case DRW_SabTag::Char: {
            DRW_SabToken t = tok(tag); t.ival = r.readSignedByte();
            appendSabToken(out.tokens, std::move(t), budget);
            break;
        }
        case DRW_SabTag::Short: {
            DRW_SabToken t = tok(tag); t.ival = r.readShort();
            appendSabToken(out.tokens, std::move(t), budget);
            break;
        }
        case DRW_SabTag::Int: {
            DRW_SabToken t = tok(tag); t.ival = r.readInt();
            appendSabToken(out.tokens, std::move(t), budget);
            break;
        }
        case DRW_SabTag::Float: {
            DRW_SabToken t = tok(tag); t.dval = r.readFloat32();
            appendSabToken(out.tokens, std::move(t), budget);
            break;
        }
        case DRW_SabTag::Double: {
            DRW_SabToken t = tok(tag); t.dval = r.readFloat();
            appendSabToken(out.tokens, std::move(t), budget);
            break;
        }
        case DRW_SabTag::Str: {
            DRW_SabToken t = tok(tag);
            t.sval = r.readStr(r.readByte(), budget);
            appendSabToken(out.tokens, std::move(t), budget);
            break;
        }
        case DRW_SabTag::Str2: {
            const std::int16_t length = r.readShort();
            if (length < 0) throw SabError();
            DRW_SabToken t = tok(tag);
            t.sval = r.readStr(static_cast<std::size_t>(length), budget);
            appendSabToken(out.tokens, std::move(t), budget);
            break;
        }
        case DRW_SabTag::Str3: {
            const int length = r.readInt();
            if (length < 0) throw SabError();
            DRW_SabToken t = tok(tag);
            t.sval = r.readStr(static_cast<std::size_t>(length), budget);
            appendSabToken(out.tokens, std::move(t), budget);
            break;
        }
        case DRW_SabTag::Pointer: {
            DRW_SabToken t = tok(tag); t.ival = r.readInt();
            appendSabToken(out.tokens, std::move(t), budget);
            break;
        }
        case DRW_SabTag::BoolTrue: {
            DRW_SabToken t = tok(tag); t.bval = true;
            appendSabToken(out.tokens, std::move(t), budget);
            break;
        }
        case DRW_SabTag::BoolFalse: {
            DRW_SabToken t = tok(tag); t.bval = false;
            appendSabToken(out.tokens, std::move(t), budget);
            break;
        }
        case DRW_SabTag::LiteralStr: {
            const int length = r.readInt();
            if (length < 0) throw SabError();
            DRW_SabToken t = tok(tag);
            t.sval = r.readStr(static_cast<std::size_t>(length), budget);
            appendSabToken(out.tokens, std::move(t), budget);
            break;
        }
        case DRW_SabTag::EntityTypeEx: {
            appendTypePart(typeParts, r.readStr(r.readByte(), budget), budget);
            break;
        }
        case DRW_SabTag::EntityType: {
            appendTypePart(typeParts, r.readStr(r.readByte(), budget), budget);
            std::size_t nameLength = typeParts.empty() ? 0u : typeParts.size() - 1u;
            for (const std::string& part : typeParts) {
                if (part.size() > std::numeric_limits<std::size_t>::max()
                                      - nameLength)
                    throw SabError();
                nameLength += part.size();
            }
            budget.accountString(nameLength);
            std::string name;
            name.reserve(nameLength);
            for (std::size_t i = 0; i < typeParts.size(); ++i) {
                if (i) name += '-';
                name += typeParts[i];
            }
            typeParts.clear();
            if (type.empty()) {
                budget.accountString(name.size());
                type = name;
            }
            DRW_SabToken t = tok(tag);
            t.sval = std::move(name);
            appendSabToken(out.tokens, std::move(t), budget);
            break;
        }
        case DRW_SabTag::LocationVec: {
            DRW_SabToken t = tok(tag); t.vec = r.readVec();
            appendSabToken(out.tokens, std::move(t), budget);
            break;
        }
        case DRW_SabTag::DirectionVec: {
            DRW_SabToken t = tok(tag); t.vec = r.readVec();
            appendSabToken(out.tokens, std::move(t), budget);
            break;
        }
        case DRW_SabTag::Enum: {
            DRW_SabToken t = tok(tag); t.ival = r.readInt();
            appendSabToken(out.tokens, std::move(t), budget);
            break;
        }
        case DRW_SabTag::Unknown0x17: {
            DRW_SabToken t = tok(tag);
            if (sabVersion == 21200)
                t.ival = r.readLongLong();
            else
                t.dval = r.readFloat();
            appendSabToken(out.tokens, std::move(t), budget);
            break;
        }
        case DRW_SabTag::SubtypeStart: {
            if (subtypeLevel == std::numeric_limits<std::size_t>::max())
                throw SabError();
            ++subtypeLevel;
            budget.checkSubtypeDepth(subtypeLevel);
            DRW_SabToken t = tok(tag); t.ival = subtypeLevel;
            appendSabToken(out.tokens, std::move(t), budget);
            break;
        }
        case DRW_SabTag::SubtypeEnd: {
            if (subtypeLevel == 0) throw SabError();
            DRW_SabToken t = tok(tag); t.ival = subtypeLevel;
            appendSabToken(out.tokens, std::move(t), budget);
            --subtypeLevel;
            break;
        }
        case DRW_SabTag::RecordEnd:
            if (type.empty() || !typeParts.empty() || subtypeLevel != 0)
                throw SabError();
            out.type = std::move(type);
            return out;
        default:
            throw SabError();
        }
    }
}

bool parseSabPrefix(const std::uint8_t* data, std::size_t length,
                    DRW_SabData& out, DRW_SabParseOutcome& outcome,
                    SabParseBudget& budget, std::uint8_t shift = 0u) {
    out = DRW_SabData();
    outcome = DRW_SabParseOutcome();
    outcome.sourceByteCount = length;
    if (!data)
        return false;
    try {
        budget.checkInput(length);
        SabByteReader reader(data, length, shift);
        DRW_SabData parsed;
        parsed.header = readHeader(reader, data, length, shift, budget);
        if (parsed.header.numRecords < 0)
            throw SabError();

        // Pinned ACIS 21200, 21500 and 21800 sources use zero as an
        // unspecified record count and terminate the stream with an explicit
        // end marker. For 700, one ODA-authored AC1024 DWG carrying an ACIS
        // 7.00 SAB shows the same framing; see the P7 zero-count receipt.
        // Keep this empirical profile version-scoped; do not treat arbitrary
        // zero counts as complete.
        const bool unknownAcisRecordCount =
            parsed.header.signature == "ACIS BinaryFile"
            && (parsed.header.version == 700
                || parsed.header.version == 21200
                || parsed.header.version == 21500
                || parsed.header.version == 21800)
            && parsed.header.numRecords == 0;

        // A normal record needs at least EntityType + a non-empty name +
        // RecordEnd (4 bytes); the terminal marker may omit RecordEnd (3).
        // Use that lower bound to keep a corrupt positive count from causing
        // an input-independent reserve, while avoiding geometric growth for
        // ordinary known-count streams.
        const std::size_t remainingBytes = length - reader.index;
        const std::size_t remainder = remainingBytes % 4u;
        const std::size_t byteBound = remainingBytes / 4u
            + (remainder == 3u ? 1u : 0u);
        std::size_t reserveRecords = std::min(
            byteBound, budget.limits().maxRecords);
        if (!unknownAcisRecordCount && parsed.header.numRecords > 0) {
            reserveRecords = std::min(
                reserveRecords,
                static_cast<std::size_t>(parsed.header.numRecords));
        }
        parsed.records.reserve(reserveRecords);

        while (reader.hasData()) {
            budget.consumeRecord();
            DRW_SabRecord record = readRecord(
                reader, budget, parsed.header.version);
            const bool marker = isEndMarker(record.type);
            const bool autodesk21800 =
                parsed.header.signature == "ACIS BinaryFile"
                && parsed.header.version == 21800;
            if (autodesk21800 && !marker) {
                if (record.tokens.size() < 3u
                    || record.tokens[0].tag != DRW_SabTag::EntityType
                    || record.tokens[0].sval != record.type
                    || record.tokens[1].tag != DRW_SabTag::Pointer
                    || record.tokens[2].tag != DRW_SabTag::Int)
                    throw SabError();
            }
            parsed.records.push_back(std::move(record));
            if (marker)
                break;
        }

        const bool countMatched = unknownAcisRecordCount
            || parsed.records.size()
                == static_cast<std::size_t>(parsed.header.numRecords);
        if (!countMatched)
            throw SabError();

        outcome.consumedByteCount = reader.index;
        outcome.trailingByteCount = length - reader.index;
        outcome.terminalRecordSeen = !parsed.records.empty()
            && isEndMarker(parsed.records.back().type);
        outcome.recordCountKnown = !unknownAcisRecordCount;
        outcome.recordCountMatched = outcome.recordCountKnown;
        outcome.complete = outcome.trailingByteCount == 0
            && (!unknownAcisRecordCount || outcome.terminalRecordSeen);
        captureBudget(outcome, budget);
        out = std::move(parsed);
        return true;
    } catch (const SabError& error) {
        out = DRW_SabData();
        outcome = DRW_SabParseOutcome();
        outcome.sourceByteCount = length;
        captureBudget(outcome, budget);
        outcome.resourceLimitExceeded = error.resourceLimitExceeded;
        return false;
    } catch (const std::bad_alloc&) {
        out = DRW_SabData();
        outcome = DRW_SabParseOutcome();
        outcome.sourceByteCount = length;
        captureBudget(outcome, budget);
        outcome.allocationFailure = true;
        return false;
    } catch (...) {
        out = DRW_SabData();
        outcome = DRW_SabParseOutcome();
        outcome.sourceByteCount = length;
        captureBudget(outcome, budget);
        return false;
    }
}

} // namespace

// ── Layer 1 entry: drw_parseSab ────────────────────────────────────────────

bool drw_parseSabWithOutcome(const std::uint8_t* data, std::size_t length,
                             DRW_SabData& out,
                             DRW_SabParseOutcome& outcome) {
    const DRW_SabParseLimits limits;
    SabParseBudget budget(limits);
    return parseSabPrefix(data, length, out, outcome, budget);
}

bool drw_parseSabWithLimits(const std::uint8_t* data, std::size_t length,
                            DRW_SabData& out,
                            DRW_SabParseOutcome& outcome,
                            const DRW_SabParseLimits& limits) {
    SabParseBudget budget(limits);
    return parseSabPrefix(data, length, out, outcome, budget);
}

bool drw_parseSab(const std::uint8_t* data, std::size_t length,
                  DRW_SabData& out) {
    DRW_SabParseOutcome outcome;
    if (!drw_parseSabWithOutcome(data, length, out, outcome)
        || !outcome.complete) {
        out = DRW_SabData();
        return false;
    }
    return true;
}

static bool convertSabToSatV1Impl(const std::uint8_t* data, std::size_t length,
                          DRW::Version targetVersion,
                          std::vector<std::uint8_t>& out) {
    if (data == nullptr || targetVersion == DRW::UNKNOWNV)
        return false;

    DRW_SabData sab;
    if (!drw_parseSab(data, length, sab)
        || sab.header.signature != "ACIS BinaryFile"
        || (sab.header.version != 700
            && sab.header.version != 21200
            && sab.header.version != 21500)
        || (sab.header.version == 700 && targetVersion != DRW::AC1024)
        || sab.records.empty()
        || sab.records.back().type != "End-of-ACIS-data")
        return false;

    const auto satVersionForTarget = [](DRW::Version version) {
        if (version >= DRW::AC1027) return 21800;
        if (version >= DRW::AC1024) return 21500;
        if (version >= DRW::AC1021) return 21200;
        if (version >= DRW::AC1018) return 20800;
        if (version >= DRW::AC1015) return 400;
        return 106;
    };
    // ODA's AC1024 write/read control preserves this selected standard ACIS
    // 7.00 carrier as SAT 700 instead of upgrading its record grammar to the
    // Autodesk-modified 21500 dialect. Keep that exact source profile scoped
    // to AC1024; do not infer cross-version conversion.
    const std::int32_t satVersion = sab.header.version == 700
        ? 700 : satVersionForTarget(targetVersion);
    const std::int32_t historyFlags = targetVersion < DRW::AC1024
        ? 0 : (sab.header.flags & 1);
    const std::int32_t satRecordCount = static_cast<std::int32_t>(
        sab.records.size() - 1u);

    std::string text;
    std::size_t column = 0u;
    const auto appendRaw = [&text, &column](const char* bytes,
                                            std::size_t size, bool wrap) {
        std::size_t offset = 0u;
        while (offset < size) {
            if (wrap && column != 0u && column + size - offset > 255u) {
                text.push_back('\n');
                column = 0u;
            }
            const std::size_t available = wrap && size - offset > 255u
                ? 255u : size - offset;
            text.append(bytes + offset, available);
            offset += available;
            column += available;
            if (offset < size) {
                text.push_back('\n');
                column = 0u;
            }
        }
        return true;
    };
    const auto appendToken = [&appendRaw](const std::string& value) {
        return appendRaw(value.data(), value.size(), true);
    };
    const auto appendLineEnd = [&text, &column]() {
        text.push_back('\n');
        column = 0u;
    };
    const auto formatDouble = [](double value, std::string& result) {
        if (!std::isfinite(value)) return false;
        std::ostringstream stream;
        stream.imbue(std::locale::classic());
        stream << std::setprecision(std::numeric_limits<double>::max_digits10)
               << std::defaultfloat << value;
        if (!stream) return false;
        result = stream.str();
        return !result.empty();
    };
    const auto appendInteger = [&appendToken](std::int64_t value,
                                            bool pointer) {
        std::string token = pointer ? "$" : "";
        token += std::to_string(value);
        token.push_back(' ');
        return appendToken(token);
    };
    const auto appendDouble = [&formatDouble, &appendToken](double value) {
        std::string token;
        if (!formatDouble(value, token)) return false;
        token.push_back(' ');
        return appendToken(token);
    };

    if (!appendInteger(satVersion, false)
        || !appendInteger(satRecordCount, false)
        || !appendInteger(sab.header.numEntities, false)
        || !appendInteger(historyFlags, false))
        return false;
    // The header's scalar fields share a line in SAT v1.
    appendLineEnd();

    const auto appendHeaderString = [&appendRaw, &sab](const std::string& value) {
        const std::string length = (sab.header.version == 700 ? "@" : "")
            + std::to_string(value.size());
        return appendRaw(length.data(), length.size(), false)
            && appendRaw(" ", 1u, false) && appendRaw(value.data(), value.size(), false)
            && appendRaw(" ", 1u, false);
    };
    if (!appendHeaderString(sab.header.productId)
        || !appendHeaderString(sab.header.acisVersion)
        || !appendHeaderString(sab.header.creationDate))
        return false;
    appendLineEnd();

    if (!appendDouble(sab.header.unitsInMm)
        || !appendDouble(sab.header.resTol)
        || !appendDouble(sab.header.norTol))
        return false;
    appendLineEnd();

    const bool standardAcis700 = sab.header.version == 700;
    const auto booleanWord = [standardAcis700](
                                const std::string& record, bool value,
                                unsigned& ordinal, std::string& word) {
        if (record != "face" && record != "varblendsplsur"
            && record != "attrib_var_blend" && record != "bdy_geom"
            && record != "torus-surface"
            && !(standardAcis700 && record == "plane-surface"))
            ordinal = 0u;
        if (record == "sphere" || record == "plane" || record == "stripc"
            || record == "torus")
            word = value ? "reverse_v" : "forward_v";
        else if (record == "torus-surface") {
            // SAT stores the V sense first, then four interval range kinds.
            if (ordinal == 0u)
                word = value ? "reverse_v" : "forward_v";
            else if (ordinal <= 4u)
                word = value ? "F" : "I";
            else
                return false;
            ++ordinal;
        } else if (standardAcis700 && record == "plane-surface") {
            // Standard ACIS 7.00 spells the plane V sense and interval
            // kinds with the same words used by the observed ODA AC1024
            // SAT export. Preserve ordinal across the five Boolean fields.
            if (ordinal == 0u)
                word = value ? "reverse_v" : "forward_v";
            else if (ordinal <= 4u)
                word = value ? "F" : "I";
            else
                return false;
            ++ordinal;
        } else if (record == "spline" || record == "edge"
                 || record == "meshsurf" || record == "pcurve"
                 || record == "intcurve"
                 || (standardAcis700 && record == "coedge"))
            word = value ? "reversed" : "forward";
        else if (record == "surfcur" || record == "bldcur"
                 || record == "parcur" || record == "projcur"
                 || record == "perspsil")
            word = value ? "surf1" : "surf2";
        else if (record == "sweepsur")
            word = value ? "angled" : "normal";
        else if (record == "var_cross_section")
            word = value ? "radius" : "no_radius";
        else if (record == "var_radius")
            word = value ? "uncalibrated" : "calibrated";
        else if (record == "wire")
            word = value ? "in" : "out";
        else if (record == "adv_var_blend")
            word = value ? "smooth" : "sharp";
        else if (record == "attrib_fhlhead")
            word = value ? "valid" : "invalid";
        else if (record == "attrib_fhlplist" || record == "attrib_fhl_slist")
            word = value ? "visible" : "invisible";
        else if (record == "bl_ent_ent" || record == "bl_inst")
            word = value ? "set" : "unset";
        else if (record == "face") {
            static const char* const values[3][2] = {
                {"forward", "reversed"}, {"single", "double"},
                {"out", "in"}};
            if (ordinal >= 3u) return false;
            word = values[ordinal][value ? 1 : 0];
            ordinal = (ordinal + 1u) % 3u;
        } else if (record == "varblendsplsur") {
            static const char* const values[2][2] = {
                {"concave", "convex"}, {"rb_snapshot", "rb_envelope"}};
            if (ordinal >= 2u) return false;
            word = values[ordinal][value ? 1 : 0];
            ordinal = (ordinal + 1u) % 2u;
        } else if (record == "attrib_var_blend") {
            static const char* const values[3][2] = {
                {"calibrated", "uncalibrated"}, {"one_radius", "two_radii"},
                {"forward", "reversed"}};
            if (ordinal >= 3u) return false;
            word = values[ordinal][value ? 1 : 0];
            ordinal = (ordinal + 1u) % 3u;
        } else if (record == "bdy_geom") {
            static const char* const values[2][2] = {
                {"cross", "non_cross"}, {"non_smooth", "smooth"}};
            if (ordinal >= 2u) return false;
            word = values[ordinal][value ? 1 : 0];
            ordinal = (ordinal + 1u) % 2u;
        } else {
            word = value ? (standardAcis700 ? "F" : "I")
                         : (standardAcis700 ? "I" : "F");
        }
        return true;
    };

    for (std::size_t recordIndex = 0u;
         recordIndex < sab.records.size(); ++recordIndex) {
        const DRW_SabRecord& record = sab.records[recordIndex];
        const bool terminal = recordIndex + 1u == sab.records.size();
        unsigned booleanOrdinal = 0u;
        for (const DRW_SabToken& token : record.tokens) {
            std::string rendered;
            switch (token.tag) {
            case DRW_SabTag::Char:
            case DRW_SabTag::Short:
                rendered = std::to_string(token.ival);
                rendered.push_back(' ');
                if (!appendToken(rendered)) return false;
                break;
            case DRW_SabTag::Pointer:
                rendered = "$" + std::to_string(token.ival) + " ";
                if (!appendToken(rendered)) return false;
                break;
            case DRW_SabTag::Int:
                if (sab.header.version != 700)
                    rendered.push_back('$');
                rendered += std::to_string(token.ival);
                rendered.push_back(' ');
                if (!appendToken(rendered)) return false;
                break;
            case DRW_SabTag::Enum:
                rendered.push_back('$');
                rendered += std::to_string(token.ival);
                rendered.push_back(' ');
                if (!appendToken(rendered)) return false;
                break;
            case DRW_SabTag::Unknown0x17:
                if (sab.header.version == 21200) {
                    rendered = "$" + std::to_string(token.ival) + " ";
                    if (!appendToken(rendered)) return false;
                } else if (!appendDouble(token.dval)) {
                    return false;
                }
                break;
            case DRW_SabTag::Float:
            case DRW_SabTag::Double:
                if (!appendDouble(token.dval)) return false;
                break;
            case DRW_SabTag::Str:
                if (sab.header.version == 700)
                    rendered = "@";
                rendered += std::to_string(token.sval.size());
                rendered.push_back(' ');
                rendered += token.sval;
                rendered.push_back(' ');
                if (!appendToken(rendered)) return false;
                break;
            case DRW_SabTag::Str2:
            case DRW_SabTag::Str3:
            case DRW_SabTag::LiteralStr:
            case DRW_SabTag::EntityType:
                rendered = token.sval;
                rendered.push_back(' ');
                if (!appendToken(rendered)) return false;
                break;
            case DRW_SabTag::BoolTrue:
            case DRW_SabTag::BoolFalse: {
                const bool value = token.tag == DRW_SabTag::BoolTrue;
                if (!booleanWord(record.type, value, booleanOrdinal, rendered))
                    return false;
                rendered.push_back(' ');
                if (!appendToken(rendered)) return false;
                break;
            }
            case DRW_SabTag::SubtypeStart:
                if (!appendRaw("{ ", 2u, true)) return false;
                break;
            case DRW_SabTag::SubtypeEnd:
                if (!appendRaw("} ", 2u, true)) return false;
                break;
            case DRW_SabTag::LocationVec:
            case DRW_SabTag::DirectionVec:
                if (!appendDouble(token.vec.x) || !appendDouble(token.vec.y)
                    || !appendDouble(token.vec.z))
                    return false;
                break;
            default:
                return false;
            }
        }
        if (!terminal) {
            if (!appendRaw("#", 1u, false)) return false;
            appendLineEnd();
        }
    }
    if (text.empty() || text.back() != '\n')
        appendLineEnd();
    std::vector<std::uint8_t> converted(text.begin(), text.end());
    out.swap(converted);
    return true;
}

bool drw_convertSabToSatV1(const std::uint8_t* data, std::size_t length,
                          DRW::Version targetVersion,
                          std::vector<std::uint8_t>& out) {
    try {
        return convertSabToSatV1Impl(data, length, targetVersion, out);
    } catch (const std::bad_alloc&) {
        return false;
    } catch (...) {
        return false;
    }
}

namespace {

const char* const kSignaturesLocal[] = { "ACIS BinaryFile", "ASM BinaryFile4" };

std::uint8_t peekBitAlignedByte(const std::vector<unsigned char>& data,
                                std::size_t index, std::uint8_t bit) {
    if (index >= data.size()) return 0;
    if (bit == 0) return data[index];
    const std::uint8_t next = index + 1 < data.size() ? data[index + 1] : 0;
    return static_cast<std::uint8_t>((data[index] << bit) | (next >> (8 - bit)));
}

bool findSignatureAtBit(const std::vector<unsigned char>& data,
                        std::uint8_t bit, const char* signature,
                        std::size_t& offset) {
    const std::size_t length = std::strlen(signature);
    if (length == 0 || length > data.size())
        return false;

    // KMP keeps signature discovery linear even when untrusted carrier bytes
    // contain long near-matches. The pattern is tiny; this allocation is
    // bounded by the signature length, independent of input size.
    std::vector<std::size_t> prefix(length, 0u);
    for (std::size_t i = 1, matched = 0; i < length; ++i) {
        while (matched > 0 && signature[i] != signature[matched])
            matched = prefix[matched - 1];
        if (signature[i] == signature[matched])
            ++matched;
        prefix[i] = matched;
    }

    std::size_t matched = 0;
    for (std::size_t i = 0; i < data.size(); ++i) {
        const std::uint8_t byte = peekBitAlignedByte(data, i, bit);
        while (matched > 0
               && byte != static_cast<std::uint8_t>(signature[matched]))
            matched = prefix[matched - 1];
        if (byte == static_cast<std::uint8_t>(signature[matched]))
            ++matched;
        if (matched == length) {
            // i is always within the source buffer, so this also preserves
            // signature matches that end at the final source byte.
            offset = i + 1 - length;
            return true;
        }
    }
    return false;
}

bool findSignature(const std::vector<unsigned char>& data,
                   std::size_t& offset, std::uint8_t& bit) {
    for (const char* sig : kSignaturesLocal) {
        for (std::uint8_t candidateBit = 0; candidateBit < 8; ++candidateBit) {
            if (findSignatureAtBit(data, candidateBit, sig, offset)) {
                bit = candidateBit;
                return true;
            }
        }
    }
    return false;
}

} // namespace

bool drw_decodeAcisWireframeWithOutcome(
    const std::vector<unsigned char>& raw, DRW_AcisBrep& out,
    DRW_SabParseOutcome& outcome) {
    const DRW_SabParseLimits limits;
    return drw_decodeAcisWireframeWithLimits(raw, out, outcome, limits);
}

static bool decodeAcisWireframeWithLimitsImpl(
    const std::vector<unsigned char>& raw, DRW_AcisBrep& out,
    DRW_SabParseOutcome& outcome, const DRW_SabParseLimits& limits,
    DRW_SabHeader* sourceHeader) {
    out = DRW_AcisBrep();
    if (sourceHeader)
        *sourceHeader = DRW_SabHeader();
    outcome = DRW_SabParseOutcome();
    outcome.sourceByteCount = raw.size();
    if (raw.size() > limits.maxInputBytes) {
        outcome.resourceLimitExceeded = true;
        return false;
    }
    SabParseBudget budget(limits);
    try {
        budget.checkInput(raw.size());
        std::size_t offset = 0;
        std::uint8_t bit = 0;
        if (!findSignature(raw, offset, bit)) return false;
        const std::size_t candidateLength = raw.size() - offset
            - (bit == 0u ? 0u : 1u);
        DRW_SabData sab;
        const bool parsed = parseSabPrefix(
            raw.data() + offset, candidateLength, sab, outcome, budget, bit);
        if (!parsed) {
            return false;
        }
        DRW_AcisModel model;
        if (!buildAcisModelImpl(sab, model, budget)) {
            captureBudget(outcome, budget);
            return false;
        }
        if (!extractAcisWireframeImpl(model, out, budget)
            || !isFiniteProjection(out, budget)) {
            out = DRW_AcisBrep();
            captureBudget(outcome, budget);
            return false;
        }
        captureBudget(outcome, budget);
        if (sourceHeader)
            *sourceHeader = std::move(sab.header);
        return true;
    } catch (const SabError& error) {
        out = DRW_AcisBrep();
        captureBudget(outcome, budget);
        outcome.resourceLimitExceeded = error.resourceLimitExceeded;
        return false;
    } catch (const std::bad_alloc&) {
        out = DRW_AcisBrep();
        captureBudget(outcome, budget);
        outcome.allocationFailure = true;
        return false;
    } catch (...) {
        out = DRW_AcisBrep();
        captureBudget(outcome, budget);
        return false;
    }
}

bool drw_decodeAcisWireframeWithLimits(
    const std::vector<unsigned char>& raw, DRW_AcisBrep& out,
    DRW_SabParseOutcome& outcome, const DRW_SabParseLimits& limits) {
    return decodeAcisWireframeWithLimitsImpl(raw, out, outcome, limits,
                                             nullptr);
}

bool drw_decodeAcisWireframeWithHeader(
    const std::vector<unsigned char>& raw, DRW_AcisBrep& out,
    DRW_SabHeader& header, DRW_SabParseOutcome& outcome,
    const DRW_SabParseLimits& limits) {
    return decodeAcisWireframeWithLimitsImpl(raw, out, outcome, limits,
                                             &header);
}

LIBDXFRW_EXPORT bool drw_decodeAcisWireframe(
    const std::vector<unsigned char>& raw, DRW_AcisBrep& out) {
    DRW_SabParseOutcome outcome;
    if (!drw_decodeAcisWireframeWithOutcome(raw, out, outcome)
        || !outcome.complete) {
        out = DRW_AcisBrep();
        return false;
    }
    return true;
}
