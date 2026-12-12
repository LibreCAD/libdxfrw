#line 1 "tests/semantic_differential_adapter.cpp"
/******************************************************************************
** Deterministic semantic-evidence adapter for libdxfrw.                     **
**                                                                           **
** Adapter operations use the public libdxfrw API and C++17 so this source  **
** builds against standalone and LibreCAD's pinned package. Generated raw   **
** DWG controls share a test-only, spec-shaped body builder.                **
******************************************************************************/

#include "drw_interface.h"
#include "libdwgr.h"
#include "libdxfrw.h"
#include "../generated_raw_dwg_object.h"
#include "../nonfinite_dwg_line_wire.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <limits>
#include <locale>
#include <map>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#ifndef LIBDXFRW_SEMANTIC_ADAPTER_NAME
#define LIBDXFRW_SEMANTIC_ADAPTER_NAME "libdxfrw-semantic-adapter"
#endif
#ifndef LIBDXFRW_SEMANTIC_ADAPTER_PACKAGE
#define LIBDXFRW_SEMANTIC_ADAPTER_PACKAGE "libdxfrw"
#endif
#ifndef LIBDXFRW_SEMANTIC_ADAPTER_COMMIT
#define LIBDXFRW_SEMANTIC_ADAPTER_COMMIT "unknown"
#endif
#ifndef LIBDXFRW_SEMANTIC_ADAPTER_SOURCE_DIGEST
#define LIBDXFRW_SEMANTIC_ADAPTER_SOURCE_DIGEST "unknown"
#endif
#ifndef LIBDXFRW_SEMANTIC_ADAPTER_CONFIG_DIGEST
#define LIBDXFRW_SEMANTIC_ADAPTER_CONFIG_DIGEST "unknown"
#endif
#ifndef LIBDXFRW_SEMANTIC_ADAPTER_STATIC_LIBRARY_DIGEST
#define LIBDXFRW_SEMANTIC_ADAPTER_STATIC_LIBRARY_DIGEST "unknown"
#endif
#ifndef LIBDXFRW_SEMANTIC_ADAPTER_BINARY_DIGEST
#define LIBDXFRW_SEMANTIC_ADAPTER_BINARY_DIGEST "unknown"
#endif
#ifndef LIBDXFRW_SEMANTIC_ADAPTER_LINKED_CLOSURE_DIGEST
#define LIBDXFRW_SEMANTIC_ADAPTER_LINKED_CLOSURE_DIGEST "unknown"
#endif

namespace {

class Sha256 {
public:
    Sha256() { reset(); }

    void update(const void* data, std::size_t size) {
        const std::uint8_t* bytes = static_cast<const std::uint8_t*>(data);
        total_ += static_cast<std::uint64_t>(size);
        while (size != 0) {
            const std::size_t take = std::min(size, block_.size() - used_);
            std::memcpy(block_.data() + used_, bytes, take);
            used_ += take;
            bytes += take;
            size -= take;
            if (used_ == block_.size()) {
                transform(block_.data());
                used_ = 0;
            }
        }
    }

    void update(const std::string& value) { update(value.data(), value.size()); }

    std::string finish() {
        const std::uint64_t bitCount = total_ * 8u;
        const std::uint8_t marker = 0x80;
        update(&marker, 1);
        const std::uint8_t zero = 0;
        while (used_ != 56)
            update(&zero, 1);
        std::array<std::uint8_t, 8> length{};
        for (std::size_t i = 0; i < length.size(); ++i)
            length[7 - i] = static_cast<std::uint8_t>(bitCount >> (i * 8));
        update(length.data(), length.size());

        std::ostringstream out;
        out.imbue(std::locale::classic());
        out << std::hex << std::setfill('0');
        for (std::uint32_t word : state_)
            out << std::setw(8) << word;
        const std::string result = out.str();
        reset();
        return result;
    }

private:
    static std::uint32_t rotate(std::uint32_t value, unsigned count) {
        return (value >> count) | (value << (32u - count));
    }

    void reset() {
        state_ = {{0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
                   0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u}};
        block_.fill(0);
        used_ = 0;
        total_ = 0;
    }

    void transform(const std::uint8_t* input) {
        static const std::uint32_t constants[64] = {
            0x428a2f98u,0x71374491u,0xb5c0fbcfu,0xe9b5dba5u,0x3956c25bu,0x59f111f1u,0x923f82a4u,0xab1c5ed5u,
            0xd807aa98u,0x12835b01u,0x243185beu,0x550c7dc3u,0x72be5d74u,0x80deb1feu,0x9bdc06a7u,0xc19bf174u,
            0xe49b69c1u,0xefbe4786u,0x0fc19dc6u,0x240ca1ccu,0x2de92c6fu,0x4a7484aau,0x5cb0a9dcu,0x76f988dau,
            0x983e5152u,0xa831c66du,0xb00327c8u,0xbf597fc7u,0xc6e00bf3u,0xd5a79147u,0x06ca6351u,0x14292967u,
            0x27b70a85u,0x2e1b2138u,0x4d2c6dfcu,0x53380d13u,0x650a7354u,0x766a0abbu,0x81c2c92eu,0x92722c85u,
            0xa2bfe8a1u,0xa81a664bu,0xc24b8b70u,0xc76c51a3u,0xd192e819u,0xd6990624u,0xf40e3585u,0x106aa070u,
            0x19a4c116u,0x1e376c08u,0x2748774cu,0x34b0bcb5u,0x391c0cb3u,0x4ed8aa4au,0x5b9cca4fu,0x682e6ff3u,
            0x748f82eeu,0x78a5636fu,0x84c87814u,0x8cc70208u,0x90befffau,0xa4506cebu,0xbef9a3f7u,0xc67178f2u
        };
        std::uint32_t words[64];
        for (std::size_t i = 0; i < 16; ++i) {
            words[i] = (static_cast<std::uint32_t>(input[i * 4]) << 24) |
                       (static_cast<std::uint32_t>(input[i * 4 + 1]) << 16) |
                       (static_cast<std::uint32_t>(input[i * 4 + 2]) << 8) |
                       static_cast<std::uint32_t>(input[i * 4 + 3]);
        }
        for (std::size_t i = 16; i < 64; ++i) {
            const std::uint32_t s0 = rotate(words[i - 15], 7) ^
                                     rotate(words[i - 15], 18) ^
                                     (words[i - 15] >> 3);
            const std::uint32_t s1 = rotate(words[i - 2], 17) ^
                                     rotate(words[i - 2], 19) ^
                                     (words[i - 2] >> 10);
            words[i] = words[i - 16] + s0 + words[i - 7] + s1;
        }
        std::uint32_t a = state_[0], b = state_[1], c = state_[2], d = state_[3];
        std::uint32_t e = state_[4], f = state_[5], g = state_[6], h = state_[7];
        for (std::size_t i = 0; i < 64; ++i) {
            const std::uint32_t s1 = rotate(e, 6) ^ rotate(e, 11) ^ rotate(e, 25);
            const std::uint32_t choose = (e & f) ^ (~e & g);
            const std::uint32_t temp1 = h + s1 + choose + constants[i] + words[i];
            const std::uint32_t s0 = rotate(a, 2) ^ rotate(a, 13) ^ rotate(a, 22);
            const std::uint32_t majority = (a & b) ^ (a & c) ^ (b & c);
            const std::uint32_t temp2 = s0 + majority;
            h = g; g = f; f = e; e = d + temp1;
            d = c; c = b; b = a; a = temp1 + temp2;
        }
        state_[0] += a; state_[1] += b; state_[2] += c; state_[3] += d;
        state_[4] += e; state_[5] += f; state_[6] += g; state_[7] += h;
    }

    std::array<std::uint32_t, 8> state_{};
    std::array<std::uint8_t, 64> block_{};
    std::size_t used_ = 0;
    std::uint64_t total_ = 0;
};

std::string sha256(const void* data, std::size_t size) {
    Sha256 hash;
    hash.update(data, size);
    return hash.finish();
}

std::string sha256(const std::string& value) {
    return sha256(value.data(), value.size());
}

std::string jsonString(const std::string& value) {
    std::ostringstream out;
    out << '"';
    for (unsigned char ch : value) {
        switch (ch) {
        case '"': out << "\\\""; break;
        case '\\': out << "\\\\"; break;
        case '\b': out << "\\b"; break;
        case '\f': out << "\\f"; break;
        case '\n': out << "\\n"; break;
        case '\r': out << "\\r"; break;
        case '\t': out << "\\t"; break;
        default:
            if (ch < 0x20)
                out << "\\u" << std::hex << std::setw(4) << std::setfill('0')
                    << static_cast<unsigned>(ch) << std::dec;
            else
                out << static_cast<char>(ch);
        }
    }
    out << '"';
    return out.str();
}

std::string jsonNullable(const std::string& value) {
    return value.empty() ? "null" : jsonString(value);
}

std::string number(double value) {
    if (!std::isfinite(value))
        throw std::domain_error("non-finite semantic number");
    if (value == 0.0)
        value = 0.0; // normalize negative zero
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::setprecision(std::numeric_limits<double>::max_digits10) << value;
    return out.str();
}

void appendLengthFramed(std::string& destination, const std::string& value) {
    destination += std::to_string(value.size());
    destination.push_back(':');
    destination += value;
}

std::string decimal(std::int64_t value) {
    return std::to_string(value);
}

std::string unsignedDecimal(std::uint64_t value) {
    return std::to_string(value);
}

std::string hexHandle(std::uint32_t value) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::hex << std::nouppercase << value;
    return out.str();
}

std::string indexedId(const char* prefix, std::size_t index) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << prefix << ':' << std::setw(8) << std::setfill('0') << index;
    return out.str();
}

struct Field {
    std::string name;
    std::string type;
    std::string value;
};

Field stringField(const std::string& name, const std::string& value) {
    return Field{name, "string", jsonString(value)};
}
Field handleField(const std::string& name, std::uint32_t value) {
    return Field{name, "handle", jsonString(hexHandle(value))};
}
void appendIdentityHandleFields(std::vector<Field>& fields, std::uint32_t handle,
                                std::uint32_t ownerHandle) {
    if (handle != DRW::NoHandle)
        fields.push_back(handleField("handle", handle));
    if (ownerHandle != DRW::NoHandle)
        fields.push_back(handleField("ownerHandle", ownerHandle));
}
Field intField(const std::string& name, std::int64_t value) {
    return Field{name, "int64", decimal(value)};
}
Field uintField(const std::string& name, std::uint64_t value) {
    return Field{name, "uint64", unsignedDecimal(value)};
}
Field doubleField(const std::string& name, double value) {
    return Field{name, "double", number(value)};
}
Field boolField(const std::string& name, bool value) {
    return Field{name, "bool", value ? "true" : "false"};
}
std::string pointJson(const DRW_Coord& value) {
    return std::string("{\"x\":") + number(value.x) +
           ",\"y\":" + number(value.y) + ",\"z\":" +
           number(value.z) + "}";
}
Field pointField(const std::string& name, const DRW_Coord& value) {
    return Field{name, "point3d", pointJson(value)};
}

template <typename T, typename = void>
struct HasModelerDwgSourceVersion : std::false_type {};
template <typename T>
struct HasModelerDwgSourceVersion<T, std::void_t<decltype(
    std::declval<const T&>().m_dwgSourceVersion)>> : std::true_type {};

template <typename T, typename = void>
struct HasModelerDwgAcisPayload : std::false_type {};
template <typename T>
struct HasModelerDwgAcisPayload<T, std::void_t<decltype(
    std::declval<const T&>().m_dwgAcisPayload)>> : std::true_type {};

template <typename T, typename = void>
struct HasModelerDxfPayloadChunks : std::false_type {};
template <typename T>
struct HasModelerDxfPayloadChunks<T, std::void_t<decltype(
    std::declval<const T&>().m_dxfPayloadChunks)>> : std::true_type {};

template <typename T, typename = void>
struct HasModelerPayloadStatusName : std::false_type {};
template <typename T>
struct HasModelerPayloadStatusName<T, std::void_t<decltype(
    std::declval<const T&>().modelerPayloadStatusName())>> : std::true_type {};

template <typename T, typename = void>
struct HasPayloadRangeBitOffset : std::false_type {};
template <typename T>
struct HasPayloadRangeBitOffset<T, std::void_t<decltype(
    std::declval<const T&>().m_bitOffset)>> : std::true_type {};

template <typename T, typename = void>
struct HasSurfaceDxfPayloadChunks : std::false_type {};
template <typename T>
struct HasSurfaceDxfPayloadChunks<T, std::void_t<decltype(
    std::declval<const T&>().dxfPayloadChunks)>> : std::true_type {};

template <typename T, typename = void>
struct HasDwgReadObservations : std::false_type {};
template <typename T>
struct HasDwgReadObservations<T, std::void_t<decltype(
    std::declval<const T&>().getReadObservations())>> : std::true_type {};

template <typename T, typename ExpectedReturn, typename = void>
struct DwgReadObservationsMethodProfile {
    static constexpr bool present = false;
    static constexpr bool exactConstNoexceptSignature = false;
};
template <typename T, typename ExpectedReturn>
struct DwgReadObservationsMethodProfile<T, ExpectedReturn, std::void_t<
    decltype(&T::getReadObservations)>> {
    static constexpr bool present = true;
    static constexpr bool exactConstNoexceptSignature = std::is_same<
        decltype(&T::getReadObservations),
        ExpectedReturn (T::*)() const noexcept>::value;
};

struct ReadObservationsExactSignatureProbe {
    int getReadObservations() const noexcept;
};
struct ReadObservationsMutableSignatureProbe {
    int getReadObservations() noexcept;
};
struct ReadObservationsMayThrowSignatureProbe {
    int getReadObservations() const;
};
struct ReadObservationsWrongReturnSignatureProbe {
    long getReadObservations() const noexcept;
};
struct ReadObservationsAbsentSignatureProbe {};

static_assert(DwgReadObservationsMethodProfile<
                  ReadObservationsExactSignatureProbe, int>::present
              && DwgReadObservationsMethodProfile<
                  ReadObservationsExactSignatureProbe,
                  int>::exactConstNoexceptSignature,
              "self-test profile must accept the exact accessor signature");
static_assert(DwgReadObservationsMethodProfile<
                  ReadObservationsMutableSignatureProbe, int>::present
              && !DwgReadObservationsMethodProfile<
                  ReadObservationsMutableSignatureProbe,
                  int>::exactConstNoexceptSignature,
              "self-test profile must reject a non-const accessor");
static_assert(DwgReadObservationsMethodProfile<
                  ReadObservationsMayThrowSignatureProbe, int>::present
              && !DwgReadObservationsMethodProfile<
                  ReadObservationsMayThrowSignatureProbe,
                  int>::exactConstNoexceptSignature,
              "self-test profile must reject a potentially-throwing accessor");
static_assert(DwgReadObservationsMethodProfile<
                  ReadObservationsWrongReturnSignatureProbe, int>::present
              && !DwgReadObservationsMethodProfile<
                  ReadObservationsWrongReturnSignatureProbe,
                  int>::exactConstNoexceptSignature,
              "self-test profile must reject a changed accessor return type");
static_assert(!DwgReadObservationsMethodProfile<
                   ReadObservationsAbsentSignatureProbe, int>::present,
              "self-test profile must distinguish an absent accessor");

struct SemanticAdapterCapabilityProfileV1 {
#ifdef LIBDXFRW_SEMANTIC_SIDE_TARGET
    static constexpr const char* name = "semantic-adapter-capabilities-v1";
    static constexpr const char* side = "target";
    static constexpr bool dwgReadObservations = false;
    static constexpr bool modelerDwgSourceVersion = false;
    static constexpr bool modelerDwgAcisPayload = false;
    static constexpr bool modelerDxfPayloadChunks = false;
    static constexpr bool modelerPayloadStatusName = false;
    static constexpr bool payloadRangeBitOffset = false;
    static constexpr bool surfaceDxfPayloadChunks = false;
#else
    static constexpr const char* name = "semantic-adapter-capabilities-v1";
    static constexpr const char* side = "standalone";
    static constexpr bool dwgReadObservations = true;
    static constexpr bool modelerDwgSourceVersion = true;
    static constexpr bool modelerDwgAcisPayload = true;
    static constexpr bool modelerDxfPayloadChunks = true;
    static constexpr bool modelerPayloadStatusName = true;
    static constexpr bool payloadRangeBitOffset = true;
    static constexpr bool surfaceDxfPayloadChunks = true;
#endif
};

void emitCapabilityProfile(std::ostream& out) {
    const auto boolean = [](bool value) {
        return value ? "true" : "false";
    };
    out << "{\"schema\":1,\"name\":"
        << jsonString(SemanticAdapterCapabilityProfileV1::name)
        << ",\"side\":"
        << jsonString(SemanticAdapterCapabilityProfileV1::side)
        << ",\"capabilities\":{"
        << "\"dwgReadObservations\":"
        << boolean(SemanticAdapterCapabilityProfileV1::dwgReadObservations)
        << ",\"modelerDwgSourceVersion\":"
        << boolean(SemanticAdapterCapabilityProfileV1::modelerDwgSourceVersion)
        << ",\"modelerDwgAcisPayload\":"
        << boolean(SemanticAdapterCapabilityProfileV1::modelerDwgAcisPayload)
        << ",\"modelerDxfPayloadChunks\":"
        << boolean(SemanticAdapterCapabilityProfileV1::modelerDxfPayloadChunks)
        << ",\"modelerPayloadStatusName\":"
        << boolean(SemanticAdapterCapabilityProfileV1::modelerPayloadStatusName)
        << ",\"payloadRangeBitOffset\":"
        << boolean(SemanticAdapterCapabilityProfileV1::payloadRangeBitOffset)
        << ",\"surfaceDxfPayloadChunks\":"
        << boolean(SemanticAdapterCapabilityProfileV1::surfaceDxfPayloadChunks)
        << "}}";
}

#ifdef LIBDXFRW_SEMANTIC_SIDE_TARGET
static_assert(DwgReadObservationsMethodProfile<dwgRW, void>::present
                  == SemanticAdapterCapabilityProfileV1::dwgReadObservations,
              "pinned target getReadObservations capability changed");
static_assert(!SemanticAdapterCapabilityProfileV1::dwgReadObservations,
              "target profile must declare no read-observations API");
static_assert(HasModelerDwgSourceVersion<DRW_ModelerGeometry>::value
                  == SemanticAdapterCapabilityProfileV1::modelerDwgSourceVersion,
              "pinned LibreCAD target capability profile changed: "
              "DRW_ModelerGeometry::m_dwgSourceVersion must be absent");
static_assert(HasModelerDwgAcisPayload<DRW_ModelerGeometry>::value
                  == SemanticAdapterCapabilityProfileV1::modelerDwgAcisPayload,
              "pinned LibreCAD target capability profile changed: "
              "DRW_ModelerGeometry::m_dwgAcisPayload must be absent");
static_assert(HasModelerDxfPayloadChunks<DRW_ModelerGeometry>::value
                  == SemanticAdapterCapabilityProfileV1::modelerDxfPayloadChunks,
              "pinned LibreCAD target capability profile changed: "
              "DRW_ModelerGeometry::m_dxfPayloadChunks must be absent");
static_assert(HasModelerPayloadStatusName<DRW_ModelerGeometry>::value
                  == SemanticAdapterCapabilityProfileV1::modelerPayloadStatusName,
              "pinned LibreCAD target capability profile changed: "
              "DRW_ModelerGeometry::modelerPayloadStatusName must be absent");
static_assert(HasPayloadRangeBitOffset<DRW_ModelerPayloadRange>::value
                  == SemanticAdapterCapabilityProfileV1::payloadRangeBitOffset,
              "pinned LibreCAD target capability profile changed: "
              "DRW_ModelerPayloadRange::m_bitOffset must be absent");
static_assert(HasSurfaceDxfPayloadChunks<DRW_Surface>::value
                  == SemanticAdapterCapabilityProfileV1::surfaceDxfPayloadChunks,
              "pinned LibreCAD target capability profile changed: "
              "DRW_Surface::dxfPayloadChunks must be absent");
static_assert(SemanticAdapterCapabilityProfileV1::name[0] != '\0',
              "target capability profile must have a name");
#else
static_assert(DwgReadObservationsMethodProfile<
                  dwgRW, DwgReadObservations>::present
              == SemanticAdapterCapabilityProfileV1::dwgReadObservations
              && DwgReadObservationsMethodProfile<
                  dwgRW, DwgReadObservations>::exactConstNoexceptSignature,
              "standalone capability profile requires "
              "DwgReadObservations getReadObservations() const noexcept");
static_assert(HasModelerDwgSourceVersion<DRW_ModelerGeometry>::value
                  == SemanticAdapterCapabilityProfileV1::modelerDwgSourceVersion
              && std::is_same<decltype(std::declval<DRW_ModelerGeometry&>()
                                           .m_dwgSourceVersion),
                              DRW::Version>::value,
              "standalone capability profile requires the typed DWG source version");
static_assert(HasModelerDwgAcisPayload<DRW_ModelerGeometry>::value
                  == SemanticAdapterCapabilityProfileV1::modelerDwgAcisPayload
              && std::is_same<decltype(std::declval<DRW_ModelerGeometry&>()
                                           .m_dwgAcisPayload),
                              std::vector<std::uint8_t>>::value,
              "standalone capability profile requires the exact DWG ACIS payload vector");
static_assert(HasModelerDxfPayloadChunks<DRW_ModelerGeometry>::value
                  == SemanticAdapterCapabilityProfileV1::modelerDxfPayloadChunks
              && std::is_same<decltype(std::declval<DRW_ModelerGeometry&>()
                                           .m_dxfPayloadChunks),
                              std::vector<DRW_ModelerPayloadChunk>>::value,
              "standalone capability profile requires ordered DXF modeler chunks");
static_assert(HasModelerPayloadStatusName<DRW_ModelerGeometry>::value
                  == SemanticAdapterCapabilityProfileV1::modelerPayloadStatusName
              && std::is_same<
                  decltype(&DRW_ModelerGeometry::modelerPayloadStatusName),
                  const char* (DRW_ModelerGeometry::*)() const noexcept>::value,
              "standalone capability profile requires the exact payload-status accessor");
static_assert(HasPayloadRangeBitOffset<DRW_ModelerPayloadRange>::value
                  == SemanticAdapterCapabilityProfileV1::payloadRangeBitOffset
              && std::is_same<decltype(std::declval<DRW_ModelerPayloadRange&>()
                                           .m_bitOffset),
                              std::uint8_t>::value,
              "standalone capability profile requires bit-precise payload ranges");
static_assert(HasSurfaceDxfPayloadChunks<DRW_Surface>::value
                  == SemanticAdapterCapabilityProfileV1::surfaceDxfPayloadChunks
              && std::is_same<decltype(std::declval<DRW_Surface&>()
                                           .dxfPayloadChunks),
                              std::vector<DRW_ModelerPayloadChunk>>::value,
              "standalone capability profile requires ordered DXF surface chunks");
static_assert(SemanticAdapterCapabilityProfileV1::name[0] != '\0',
              "standalone capability profile must have a name");
#endif

template <typename T>
bool setModelerDwgSourceVersion(T& modeler, DRW::Version version) {
    if constexpr (HasModelerDwgSourceVersion<T>::value) {
        modeler.m_dwgSourceVersion = version;
        return true;
    }
    return false;
}

template <typename T>
bool setModelerDwgAcisPayload(T& modeler,
                              const std::vector<std::uint8_t>& payload) {
    if constexpr (HasModelerDwgAcisPayload<T>::value) {
        modeler.m_dwgAcisPayload = payload;
        return true;
    }
    return false;
}

template <typename T>
bool setModelerDxfPayloadChunk(T& modeler) {
    if constexpr (HasModelerDxfPayloadChunks<T>::value) {
        using Chunks = typename std::decay<decltype(
            modeler.m_dxfPayloadChunks)>::type;
        using Chunk = typename Chunks::value_type;
        Chunk chunk(310, 1, 2);
        modeler.m_dxfPayloadChunks.push_back(chunk);
        return true;
    }
    return false;
}

template <typename T>
bool setSurfaceDxfPayloadChunk(T& surface) {
    if constexpr (HasSurfaceDxfPayloadChunks<T>::value) {
        using Chunks = typename std::decay<decltype(
            surface.dxfPayloadChunks)>::type;
        using Chunk = typename Chunks::value_type;
        Chunk chunk(310, 1, 2);
        surface.dxfPayloadChunks.push_back(chunk);
        return true;
    }
    return false;
}

template <typename T>
bool setPayloadRangeBitOffset(T& range, std::size_t bitOffset) {
    if constexpr (HasPayloadRangeBitOffset<T>::value) {
        range.m_bitOffset = bitOffset;
        return true;
    }
    return false;
}

struct CallbackRow {
    std::string id;
    std::size_t ordinal = 0;
    std::string kind;
    std::string recordId;
    std::string blockContextId;
    std::vector<std::string> carrierIds;
};
struct RecordRow {
    std::string id;
    std::size_t callbackOrdinal = 0;
    std::string kind;
    std::string recordClass;
    std::string entity;
    std::string sourceHandle;
    std::string ownerHandle;
    std::string blockId;
    std::vector<Field> fields;
};
struct NodeRow {
    std::string id;
    std::string kind;
    std::string recordId;
    std::string handle;
};
struct EdgeRow {
    std::string id;
    std::string kind;
    std::string from;
    std::string to;
    std::string disposition;
};
struct CarrierRow {
    std::string id;
    std::string source;
    std::size_t size = 0;
    std::string digest;
    std::string disposition;
    std::string recordId;
    std::string sourceHandle;
};
struct UnsupportedRow {
    std::string id;
    std::string kind;
    std::string source;
    std::string recordId;
    std::string carrierId;
    std::string diagnosticId;
    std::string disposition;
    std::string reason;
};
struct DiagnosticRow {
    std::string id;
    std::size_t index = 0;
    std::string severity;
    std::string stage;
    std::string code;
    std::string path;
    std::string messageDigest;
};

class SemanticSink final : public DRW_Interface {
public:
    explicit SemanticSink(const std::string& facade = std::string(),
                          const std::string& direction = std::string())
        : facade_(facade), direction_(direction) {}

    std::vector<CallbackRow> callbacks;
    std::vector<RecordRow> records;
    std::vector<NodeRow> nodes;
    std::vector<EdgeRow> edges;
    std::vector<CarrierRow> carriers;
    std::vector<UnsupportedRow> unsupported;
    std::vector<DiagnosticRow> diagnostics;

    void configureWrite(dxfRW* writer) {
        dxfWriter_ = writer;
        dwgWriter_ = nullptr;
        writeRecipeSucceeded_ = true;
    }
    void configureWrite(dwgRW* writer) {
        dxfWriter_ = nullptr;
        dwgWriter_ = writer;
        writeRecipeSucceeded_ = true;
    }
    bool writeRecipeSucceeded() const { return writeRecipeSucceeded_; }
    void enable3DConsumerProbe() { threeDConsumerProbe_ = true; }
    void exerciseDefaultMPolygonFallback(const DRW_MPolygon& polygon) {
        DRW_Interface::addMPolygon(&polygon);
    }
    std::vector<DRW_Polyline> meshFallbackPolylines;
    std::vector<DRW_Line> meshFallbackLines;
    std::vector<DRW_Line> faceFallbackLines;
    std::vector<DRW_Line> traceFallbackLines;
    void exerciseDefault3DFaceFallback(const DRW_3Dface& face) {
        struct ResetFlag {
            bool& flag;
            ~ResetFlag() { flag = false; }
        } reset{collect3DFaceFallbackLines_};
        collect3DFaceFallbackLines_ = true;
        DRW_Interface::add3dFace(face);
    }
    void exerciseDefaultTraceFallback(const DRW_Trace& trace) {
        struct ResetFlag {
            bool& flag;
            ~ResetFlag() { flag = false; }
        } reset{collectTraceFallbackLines_};
        collectTraceFallbackLines_ = true;
        DRW_Interface::addTrace(trace);
    }
    void exerciseDefaultSolidFallback(const DRW_Solid& solid) {
        struct ResetFlag {
            bool& flag;
            ~ResetFlag() { flag = false; }
        } reset{collectTraceFallbackLines_};
        collectTraceFallbackLines_ = true;
        DRW_Interface::addSolid(solid);
    }
    void exerciseDefaultMeshFallback(const DRW_Mesh& mesh) {
        struct ResetFlag {
            bool& flag;
            ~ResetFlag() { flag = false; }
        } reset{collectMeshFallbackPolylines_};
        collectMeshFallbackPolylines_ = true;
        DRW_Interface::addMesh(mesh);
    }
    void enableNestedMTextAttributeProbe() {
        nestedMTextAttributeProbe_ = true;
    }
    void enablePlaneSurfaceInlinePayloadProbe() {
        planeSurfaceInlinePayloadProbe_ = true;
    }
    void enableModelerCarrierProbe() { modelerCarrierProbe_ = true; }
    void enablePartialDwgReadbackControl() {
        partialDwgReadbackControl_ = true;
    }
    void enableOpaqueDwgReadbackControl() {
        opaqueDwgReadbackControl_ = true;
        opaqueDwgReadbackObject_ = libdxfrw_test::makeRawCustomObject(
            DRW::AC1027, 500, 0x700u, "SEMANTIC_OPAQUE_TEST",
            "AcDbSemanticOpaqueTest", "LIBDXFRW_SEMANTIC_TEST");
    }

    void addHeader(const DRW_Header*) override {
        addCallback("addHeader");
        addUnsupported("headerPayload", "header", std::string(), std::string(),
                       std::string(), "excluded");
    }
    void addLType(const DRW_LType& d) override { addTable("addLType", "LTYPE", d); }
    void addLayer(const DRW_Layer& d) override { addTable("addLayer", "LAYER", d); }
    void addDimStyle(const DRW_Dimstyle& d) override { addTable("addDimStyle", "DIMSTYLE", d); }
    void addVport(const DRW_Vport& d) override { addTable("addVport", "VPORT", d); }
    void addTextStyle(const DRW_Textstyle& d) override { addTable("addTextStyle", "STYLE", d); }
    void addAppId(const DRW_AppId& d) override { addTable("addAppId", "APPID", d); }

#define SEMANTIC_OPAQUE_VALUE(method, type, token) \
    void method(const type& value) override { \
        (void)value; \
        addOpaqueTyped(#method, token); \
    }
#define SEMANTIC_OPAQUE_POINTER(method, type, token) \
    void method(const type* value) override { \
        if (value == nullptr) addNullDiagnostic(#method); \
        else addOpaqueTyped(#method, token); \
    }

    SEMANTIC_OPAQUE_VALUE(addViewportEntityHeader, DRW_ViewportEntityHeader, "VPORT_ENTITY_HEADER")
    SEMANTIC_OPAQUE_VALUE(addVxControl, DRW_VxControl, "VX_CONTROL")
    SEMANTIC_OPAQUE_VALUE(addVxTableRecord, DRW_VxTableRecord, "VX_TABLE_RECORD")
    SEMANTIC_OPAQUE_VALUE(addTvDeviceProperties, DRW_TvDeviceProperties, "TVDEVICEPROPERTIES")
    SEMANTIC_OPAQUE_VALUE(addCsacDocumentOptions, DRW_CsacDocumentOptions, "CSACDOCUMENTOPTIONS")
    SEMANTIC_OPAQUE_VALUE(addContextDataManager, DRW_ContextDataManager, "CONTEXTDATAMANAGER")
    SEMANTIC_OPAQUE_VALUE(addUCS, DRW_UCS, "UCS")
    SEMANTIC_OPAQUE_VALUE(addView, DRW_View, "VIEW")
    SEMANTIC_OPAQUE_VALUE(addTolerance, DRW_Tolerance, "TOLERANCE")
    SEMANTIC_OPAQUE_VALUE(addDictionary, DRW_Dictionary, "DICTIONARY")
    SEMANTIC_OPAQUE_VALUE(addDictionaryWithDefault, DRW_DictionaryWithDefault, "DICTIONARYWDFLT")
    SEMANTIC_OPAQUE_VALUE(addDictionaryVar, DRW_DictionaryVar, "DICTIONARYVAR")
    SEMANTIC_OPAQUE_VALUE(addXRecord, DRW_XRecord, "XRECORD")
    SEMANTIC_OPAQUE_VALUE(addField, DRW_Field, "FIELD")
    SEMANTIC_OPAQUE_VALUE(addFieldList, DRW_FieldList, "FIELDLIST")
    SEMANTIC_OPAQUE_VALUE(addDataTable, DRW_DataTable, "DATATABLE")
    SEMANTIC_OPAQUE_VALUE(addDynamicBlockObject, DRW_DynamicBlockObject, "DYNAMIC_BLOCK_OBJECT")
    SEMANTIC_OPAQUE_VALUE(addRasterVariables, DRW_RasterVariables, "RASTERVARIABLES")
    SEMANTIC_OPAQUE_VALUE(addWipeoutVariables, DRW_WipeoutVariables, "WIPEOUTVARIABLES")
    SEMANTIC_OPAQUE_VALUE(addSortEntsTable, DRW_SortEntsTable, "SORTENTSTABLE")
    SEMANTIC_OPAQUE_VALUE(addMaterial, DRW_Material, "MATERIAL")
    SEMANTIC_OPAQUE_VALUE(addTableStyle, DRW_TableStyle, "TABLESTYLE")
    SEMANTIC_OPAQUE_VALUE(addTableContent, DRW_TableContentObject, "TABLECONTENT")
    SEMANTIC_OPAQUE_VALUE(addObjectContextData, DRW_ObjectContextData, "OBJECTCONTEXTDATA")
    SEMANTIC_OPAQUE_VALUE(addCellStyleMap, DRW_CellStyleMap, "CELLSTYLEMAP")
    SEMANTIC_OPAQUE_VALUE(addLayout, DRW_Layout, "LAYOUT")
    SEMANTIC_OPAQUE_VALUE(addMLineStyle, DRW_MLineStyle, "MLINESTYLE")
    SEMANTIC_OPAQUE_VALUE(addDwgFramePublication, DRW_DwgFramePublication, "DWG_FRAME_PUBLICATION")
    SEMANTIC_OPAQUE_VALUE(addDwgDictionaryMembership, DRW_DwgDictionaryMembership, "DWG_DICTIONARY_MEMBERSHIP")
    SEMANTIC_OPAQUE_VALUE(addDwgDictionaryWithDefaultMembership, DRW_DwgDictionaryWithDefaultMembership, "DWG_DICTIONARY_DEFAULT_MEMBERSHIP")
    SEMANTIC_OPAQUE_VALUE(addDwgGroupMembership, DRW_DwgGroupMembership, "DWG_GROUP_MEMBERSHIP")
    SEMANTIC_OPAQUE_VALUE(addDwgSortEntsMembership, DRW_DwgSortEntsMembership, "DWG_SORTENTS_MEMBERSHIP")
    SEMANTIC_OPAQUE_VALUE(addDwgFieldListMembership, DRW_DwgFieldListMembership, "DWG_FIELDLIST_MEMBERSHIP")
    SEMANTIC_OPAQUE_VALUE(addDwgTypedReference, DRW_DwgTypedReference, "DWG_TYPED_REFERENCE")
    SEMANTIC_OPAQUE_VALUE(addDwgBlockReachability, DRW_DwgBlockReachability, "DWG_BLOCK_REACHABILITY")
    SEMANTIC_OPAQUE_VALUE(addDwgFrameCoverageReport, DRW_DwgFrameCoverageReport, "DWG_FRAME_COVERAGE")
    SEMANTIC_OPAQUE_VALUE(addDwgClassCoverageReport, DRW_DwgClassCoverageReport, "DWG_CLASS_COVERAGE")
    SEMANTIC_OPAQUE_VALUE(addDataStorage, DRW_DataStorageSection, "DATASTORAGE")
    SEMANTIC_OPAQUE_VALUE(addDxfClass, DRW_Class, "DXF_CLASS")

#ifdef LIBDXFRW_SEMANTIC_SIDE_STANDALONE
    void addNamedObjectDictionary(const DRW_Dictionary& d) override {
        std::vector<Field> fields;
        fields.push_back(stringField("recordClass", "DICTIONARY"));
        fields.push_back(stringField("entity", "DICTIONARY"));
        appendIdentityHandleFields(fields, d.handle, d.parentHandle);
        fields.push_back(stringField("name", d.name));
        fields.push_back(intField("cloning", d.cloning));
        fields.push_back(intField("hardOwner", d.hardOwner));
        fields.push_back(uintField("entryCount", d.m_entries.size()));
        fields.push_back(boolField(
            "entriesComplete",
            facade_ == "dwgRW" ? d.hasCompleteDwgEntries()
                                : d.hasCompleteDxfEntries()));
        for (std::size_t i = 0; i < d.m_entries.size(); ++i) {
            const std::string prefix = "entry." + std::to_string(i);
            fields.push_back(stringField(prefix + ".name", d.m_entries[i].m_name));
            fields.push_back(uintField(prefix + ".handle", d.m_entries[i].m_handle));
        }
        const std::size_t recordIndex = addRecord(
            "addNamedObjectDictionary", "table", "DICTIONARY", fields);
        addOwnerEdges(records[recordIndex], d.handle, d.parentHandle);
        for (const DRW_Dictionary::Entry& entry : d.m_entries) {
            if (entry.m_handle != 0)
                addEdge("handleReference", "node:" + records[recordIndex].id,
                        ensureHandleNode(entry.m_handle));
        }
        addExcluded(records[recordIndex].id, "dictionaryExtensionsAndRawData");
    }
#endif

    void addBlock(const DRW_Block& d) override {
        std::vector<Field> fields = entityFields(d, "BLOCK", "BLOCK");
        fields.push_back(stringField("name", d.name));
        fields.push_back(intField("flags", d.flags));
        const std::size_t recordIndex = addRecord("addBlock", "block", "BLOCK", fields);
        addOwnerEdges(records[recordIndex], d.handle, d.parentHandle);
        currentBlockId_ = "node:" + records[recordIndex].id;
        for (NodeRow& node : nodes) {
            if (node.id == currentBlockId_) {
                node.kind = "block";
                break;
            }
        }
        addExcluded(records[recordIndex].id, "unmodeledBlockPayload");
    }
#ifdef LIBDXFRW_SEMANTIC_SIDE_STANDALONE
    void addBlockEnd(const DRW_Block& d) override {
        std::vector<Field> fields = entityFields(d, "ENDBLK", "ENDBLK");
        addEntityRecord("addBlockEnd", "ENDBLK", std::move(fields), d, true);
    }

    void addBlockRecord(const DRW_Block_Record& d) override {
        std::vector<Field> fields;
        fields.push_back(stringField("recordClass", "BLOCK_RECORD"));
        fields.push_back(stringField("entity", "BLOCK_RECORD"));
        appendIdentityHandleFields(fields, d.handle, d.parentHandle);
        fields.push_back(stringField("name", d.name));
        fields.push_back(intField("flags", d.flags));
        fields.push_back(intField("insertionUnits", d.insUnits));
        fields.push_back(pointField("basePoint", d.basePoint));
        fields.push_back(stringField("xrefPath", d.xrefPath));
        fields.push_back(stringField("description", d.description));
        fields.push_back(boolField("canExplode", d.canExplode));
        fields.push_back(intField("blockScaling", d.blockScaling));
        fields.push_back(uintField("layoutHandle", d.layoutHandle));
        fields.push_back(uintField("insertCount", d.insertCount));
        fields.push_back(uintField("insertHandleCount", d.insertHandles.size()));
        for (std::size_t i = 0; i < d.insertHandles.size(); ++i)
            fields.push_back(uintField("insertHandle." + std::to_string(i),
                                       d.insertHandles[i]));
        const std::size_t recordIndex = addRecord(
            "addBlockRecord", "table", "BLOCK_RECORD", fields);
        addOwnerEdges(records[recordIndex], d.handle, d.parentHandle);
        if (d.layoutHandle != 0)
            addEdge("handleReference", "node:" + records[recordIndex].id,
                    ensureHandleNode(d.layoutHandle));
        if (!d.previewData.empty()) {
            const std::string carrierId = addCarrier(
                "blockRecordPreview", d.previewData.data(), d.previewData.size(),
                "preserved", records[recordIndex].id);
            callbacks[records[recordIndex].callbackOrdinal].carrierIds.push_back(
                carrierId);
        }
        addExcluded(records[recordIndex].id, "unmodeledBlockRecordPayload");
    }
#endif
    void setBlock(int handle) override {
        const std::string handleNode = ensureHandleNode(static_cast<std::uint32_t>(handle));
        for (NodeRow& node : nodes) {
            if (node.id == handleNode) {
                node.kind = "block";
                break;
            }
        }
        addCallback("setBlock", std::string(), handleNode);
        currentBlockId_ = handleNode;
    }
    void endBlock() override {
        addCallback("endBlock", std::string(), currentBlockId_);
        currentBlockId_.clear();
    }

    void addPoint(const DRW_Point& d) override {
        std::vector<Field> fields = entityFields(d, "POINT", "POINT");
        fields.push_back(pointField("basePoint", d.basePoint));
        fields.push_back(pointField("extrusion", d.extPoint));
        fields.push_back(doubleField("thickness", d.thickness));
        fields.push_back(doubleField("xAxisAngle", d.xAxisAngle));
        addEntityRecord("addPoint", "POINT", fields, d, false);
    }
    void addLine(const DRW_Line& d) override {
        if (collectMeshFallbackPolylines_)
            meshFallbackLines.push_back(d);
        if (collect3DFaceFallbackLines_)
            faceFallbackLines.push_back(d);
        if (collectTraceFallbackLines_)
            traceFallbackLines.push_back(d);
        std::vector<Field> fields = entityFields(d, "LINE", "LINE");
        fields.push_back(pointField("start", d.basePoint));
        fields.push_back(pointField("end", d.secPoint));
        fields.push_back(pointField("extrusion", d.extPoint));
        fields.push_back(doubleField("thickness", d.thickness));
        addEntityRecord("addLine", "LINE", fields, d, false);
    }
    void add3DLine(const DRW_3DLine& d) override {
        std::vector<Field> fields = entityFields(d, "3DLINE", "3DLINE");
        fields.push_back(pointField("start", d.basePoint));
        fields.push_back(pointField("end", d.secPoint));
        fields.push_back(pointField("extrusion", d.extPoint));
        fields.push_back(doubleField("thickness", d.thickness));
        addEntityRecord("add3DLine", "3DLINE", fields, d, false);
    }
    void addRay(const DRW_Ray& d) override { addLineLike("addRay", "RAY", d); }
    void addXline(const DRW_Xline& d) override { addLineLike("addXline", "XLINE", d); }
    void addArc(const DRW_Arc& d) override {
        std::vector<Field> fields = entityFields(d, "ARC", "ARC");
        fields.push_back(pointField("center", d.basePoint));
        fields.push_back(doubleField("radius", d.radious));
        fields.push_back(doubleField("thickness", d.thickness));
        fields.push_back(pointField("extrusion", d.extPoint));
        fields.push_back(doubleField("startAngleRadians", d.staangle));
        fields.push_back(doubleField("endAngleRadians", d.endangle));
        addEntityRecord("addArc", "ARC", fields, d, false);
    }
    void addCircle(const DRW_Circle& d) override {
        std::vector<Field> fields = entityFields(d, "CIRCLE", "CIRCLE");
        fields.push_back(pointField("center", d.basePoint));
        fields.push_back(doubleField("radius", d.radious));
        fields.push_back(doubleField("thickness", d.thickness));
        fields.push_back(pointField("extrusion", d.extPoint));
        addEntityRecord("addCircle", "CIRCLE", fields, d, false);
    }
    void addEllipse(const DRW_Ellipse& d) override {
        std::vector<Field> fields = entityFields(d, "ELLIPSE", "ELLIPSE");
        fields.push_back(pointField("center", d.basePoint));
        fields.push_back(pointField("majorAxis", d.secPoint));
        fields.push_back(doubleField("ratio", d.ratio));
        fields.push_back(doubleField("startParameter", d.staparam));
        fields.push_back(doubleField("endParameter", d.endparam));
        fields.push_back(pointField("extrusion", d.extPoint));
        addEntityRecord("addEllipse", "ELLIPSE", fields, d, false);
    }
    void addLWPolyline(const DRW_LWPolyline& d) override {
        std::vector<Field> fields = entityFields(d, "LWPOLYLINE", "LWPOLYLINE");
        fields.push_back(intField("flags", d.flags));
        fields.push_back(doubleField("elevation", d.elevation));
        fields.push_back(pointField("extrusion", d.extPoint));
        fields.push_back(doubleField("thickness", d.thickness));
        fields.push_back(uintField("vertexCount", d.vertlist.size()));
        for (std::size_t i = 0; i < d.vertlist.size(); ++i) {
            const std::string prefix = "vertex." + std::to_string(i);
            const auto& vertex = d.vertlist[i];
            fields.push_back(boolField(prefix + ".present",
                                       static_cast<bool>(vertex)));
            if (!vertex)
                continue;
            fields.push_back(doubleField(prefix + ".x", vertex->x));
            fields.push_back(doubleField(prefix + ".y", vertex->y));
            fields.push_back(doubleField(prefix + ".startWidth", vertex->stawidth));
            fields.push_back(doubleField(prefix + ".endWidth", vertex->endwidth));
            fields.push_back(doubleField(prefix + ".bulge", vertex->bulge));
            fields.push_back(intField(prefix + ".identifier", vertex->identifier));
        }
        addEntityRecord("addLWPolyline", "LWPOLYLINE", fields, d, false);
    }
    SEMANTIC_OPAQUE_POINTER(addMLine, DRW_MLine, "MLINE")
    SEMANTIC_OPAQUE_POINTER(addUnderlay, DRW_Underlay, "UNDERLAY")
    SEMANTIC_OPAQUE_VALUE(addShape, DRW_Shape, "SHAPE")
    SEMANTIC_OPAQUE_VALUE(addOle2Frame, DRW_Ole2Frame, "OLE2FRAME")
    SEMANTIC_OPAQUE_VALUE(addOleFrame, DRW_OleFrame, "OLEFRAME")
    SEMANTIC_OPAQUE_VALUE(addProxyEntity, DRW_ProxyEntity, "PROXY_ENTITY")
    SEMANTIC_OPAQUE_POINTER(linkUnderlay, DRW_UnderlayDefinition, "UNDERLAYDEFINITION")
    void addPolyline(const DRW_Polyline& d) override {
        if (collectMeshFallbackPolylines_)
            meshFallbackPolylines.push_back(d);
        std::vector<Field> fields = entityFields(d, "POLYLINE", "POLYLINE");
        fields.push_back(pointField("basePoint", d.basePoint));
        fields.push_back(pointField("extrusion", d.extPoint));
        fields.push_back(doubleField("thickness", d.thickness));
        fields.push_back(intField("flags", d.flags));
        fields.push_back(doubleField("defaultStartWidth", d.defstawidth));
        fields.push_back(doubleField("defaultEndWidth", d.defendwidth));
        fields.push_back(intField("declaredVertexCount", d.vertexcount));
        fields.push_back(intField("declaredFaceCount", d.facecount));
        fields.push_back(intField("smoothM", d.smoothM));
        fields.push_back(intField("smoothN", d.smoothN));
        fields.push_back(intField("curveType", d.curvetype));
        fields.push_back(uintField("vertexCount", d.vertlist.size()));
        if (d.dwgSeqEndHandle() != DRW::NoHandle)
            fields.push_back(handleField("seqEndHandle", d.dwgSeqEndHandle()));
        for (std::size_t i = 0; i < d.vertlist.size(); ++i)
            appendVertexFields(fields, d.vertlist[i].get(), i);
        addEntityRecord("addPolyline", "POLYLINE", fields, d, false);
    }
    void addSpline(const DRW_Spline* d) override {
        if (d == nullptr) { addNullDiagnostic("addSpline"); return; }
        std::vector<Field> fields = entityFields(*d, "SPLINE", "SPLINE");
        appendSplineFields(fields, *d);
        addEntityRecord("addSpline", "SPLINE", fields, *d, false);
    }
    void addHelix(const DRW_Helix* d) override {
        if (d == nullptr) { addNullDiagnostic("addHelix"); return; }
        std::vector<Field> fields = entityFields(*d, "HELIX", "HELIX");
        appendSplineFields(fields, *d);
        fields.push_back(intField("helixMajorVersion", d->m_majorVersion));
        fields.push_back(intField("helixMaintenanceVersion", d->m_maintVersion));
        fields.push_back(pointField("axisBasePoint", d->axisBasePt));
        fields.push_back(pointField("startPoint", d->startPt));
        fields.push_back(pointField("axisVector", d->axisVector));
        fields.push_back(doubleField("radius", d->radius));
        fields.push_back(doubleField("turns", d->turns));
        fields.push_back(doubleField("turnHeight", d->turnHeight));
        fields.push_back(boolField("handedness", d->handedness));
        fields.push_back(intField("constraintType", d->constraintType));
        addEntityRecord("addHelix", "HELIX", fields, *d, false);
    }
    void addMesh(const DRW_Mesh& d) override {
        std::vector<Field> fields = entityFields(d, "MESH", "MESH");
        fields.push_back(intField("version", d.version));
        fields.push_back(boolField("blendCrease", d.blendCrease));
        fields.push_back(intField("subdivisionLevel", d.subdivisionLevel));
        fields.push_back(intField("unknown", d.unknown));
        fields.push_back(uintField("legacySubdivVertexCount", d.subdivVertices.size()));
        for (std::size_t i = 0; i < d.subdivVertices.size(); ++i)
            fields.push_back(pointField("legacySubdivVertex." + std::to_string(i),
                                        d.subdivVertices[i]));
        fields.push_back(uintField("vertexCount", d.vertices.size()));
        for (std::size_t i = 0; i < d.vertices.size(); ++i)
            fields.push_back(pointField("vertex." + std::to_string(i), d.vertices[i]));
        fields.push_back(uintField("faceCount", d.faces.size()));
        for (std::size_t i = 0; i < d.faces.size(); ++i) {
            const std::string facePrefix = "face." + std::to_string(i);
            fields.push_back(uintField(facePrefix + ".vertexCount", d.faces[i].size()));
            for (std::size_t j = 0; j < d.faces[i].size(); ++j)
                fields.push_back(intField(facePrefix + ".vertex." +
                                          std::to_string(j), d.faces[i][j]));
        }
        fields.push_back(uintField("edgeCount", d.edges.size()));
        for (std::size_t i = 0; i < d.edges.size(); ++i) {
            const std::string edgePrefix = "edge." + std::to_string(i);
            fields.push_back(intField(edgePrefix + ".start", d.edges[i].first));
            fields.push_back(intField(edgePrefix + ".end", d.edges[i].second));
        }
        fields.push_back(uintField("creaseCount", d.creases.size()));
        for (std::size_t i = 0; i < d.creases.size(); ++i)
            fields.push_back(doubleField("crease." + std::to_string(i), d.creases[i]));
        fields.push_back(uintField("propertyOverrideCount", d.propertyOverrides.size()));
        for (std::size_t i = 0; i < d.propertyOverrides.size(); ++i) {
            const std::string prefix = "propertyOverride." + std::to_string(i);
            fields.push_back(intField(prefix + ".subEntityMarker",
                                      d.propertyOverrides[i].subEntityMarker));
            fields.push_back(uintField(prefix + ".propertyTypeCount",
                                      d.propertyOverrides[i].propertyTypes.size()));
            for (std::size_t j = 0; j < d.propertyOverrides[i].propertyTypes.size(); ++j)
                fields.push_back(intField(prefix + ".propertyType." +
                    std::to_string(j), d.propertyOverrides[i].propertyTypes[j]));
        }
        addEntityRecord("addMesh", "MESH", fields, d, false);
    }
    void addKnot(const DRW_Entity& d) override { addBasicEntity("addKnot", "KNOT", d); }
    void addInsert(const DRW_Insert& d) override {
        std::vector<Field> fields = entityFields(d, "INSERT", "INSERT");
        fields.push_back(stringField("blockName", d.name));
        fields.push_back(pointField("insertionPoint", d.basePoint));
        fields.push_back(pointField("extrusion", d.extPoint));
        fields.push_back(doubleField("xScale", d.xscale));
        fields.push_back(doubleField("yScale", d.yscale));
        fields.push_back(doubleField("zScale", d.zscale));
        fields.push_back(doubleField("rotationAngle", d.angle));
        fields.push_back(intField("columnCount", d.colcount));
        fields.push_back(intField("rowCount", d.rowcount));
        fields.push_back(doubleField("columnSpacing", d.colspace));
        fields.push_back(doubleField("rowSpacing", d.rowspace));
        fields.push_back(uintField("attributeCount", d.attlist.size()));
        fields.push_back(boolField("hasSequenceEnd",
                                   static_cast<bool>(d.seqEndEntity)));
        for (std::size_t i = 0; i < d.attlist.size(); ++i) {
            const std::string prefix = "attribute." + std::to_string(i);
            if (!d.attlist[i]) {
                fields.push_back(boolField(prefix + ".present", false));
                continue;
            }
            fields.push_back(boolField(prefix + ".present", true));
            if (d.attlist[i]->handle != DRW::NoHandle)
                fields.push_back(handleField(prefix + ".handle", d.attlist[i]->handle));
            fields.push_back(stringField(prefix + ".tag", d.attlist[i]->tag));
            fields.push_back(stringField(prefix + ".text", d.attlist[i]->text));
            fields.push_back(pointField(prefix + ".insertionPoint", d.attlist[i]->basePoint));
            fields.push_back(pointField(prefix + ".extrusion", d.attlist[i]->extPoint));
            fields.push_back(doubleField(prefix + ".height", d.attlist[i]->height));
            fields.push_back(doubleField(prefix + ".rotationAngle", d.attlist[i]->angle));
            fields.push_back(doubleField(prefix + ".widthScale", d.attlist[i]->widthscale));
            fields.push_back(doubleField(prefix + ".oblique", d.attlist[i]->oblique));
            fields.push_back(intField(prefix + ".textGeneration", d.attlist[i]->textgen));
            fields.push_back(intField(prefix + ".horizontalAlignment",
                                      static_cast<int>(d.attlist[i]->alignH)));
            fields.push_back(intField(prefix + ".verticalAlignment",
                                      static_cast<int>(d.attlist[i]->alignV)));
            fields.push_back(stringField(prefix + ".style", d.attlist[i]->style));
            fields.push_back(intField(prefix + ".flags", d.attlist[i]->attribFlags));
            fields.push_back(intField(prefix + ".fieldLength", d.attlist[i]->m_fieldLength));
            fields.push_back(boolField(prefix + ".lockPosition", d.attlist[i]->lockPosition));
            fields.push_back(intField(prefix + ".attributeVersion", d.attlist[i]->attVersion));
            fields.push_back(intField(prefix + ".attributeType",
                                      d.attlist[i]->m_attributeType));
            fields.push_back(boolField(prefix + ".hasMText",
                                      static_cast<bool>(d.attlist[i]->mtext)));
            if (d.attlist[i]->mtext) {
                fields.push_back(stringField(prefix + ".mtext.text",
                                             d.attlist[i]->mtext->text));
                fields.push_back(doubleField(prefix + ".mtext.height",
                                             d.attlist[i]->mtext->height));
                fields.push_back(pointField(prefix + ".mtext.insertionPoint",
                                            d.attlist[i]->mtext->basePoint));
                fields.push_back(doubleField(prefix + ".mtext.rotationAngle",
                                             d.attlist[i]->mtext->angle));
            }
        }
        addEntityRecord("addInsert", "INSERT", fields, d, false);
    }
    SEMANTIC_OPAQUE_VALUE(addTable, DRW_Table, "TABLE")
    void addTrace(const DRW_Trace& d) override {
        std::vector<Field> fields = entityFields(d, "TRACE", "TRACE");
        fields.push_back(pointField("corner.0", d.basePoint));
        fields.push_back(pointField("corner.1", d.secPoint));
        fields.push_back(pointField("corner.2", d.thirdPoint));
        fields.push_back(pointField("corner.3", d.fourPoint));
        fields.push_back(doubleField("thickness", d.thickness));
        fields.push_back(pointField("extrusion", d.extPoint));
        addEntityRecord("addTrace", "TRACE", fields, d, false);
    }
    void add3dFace(const DRW_3Dface& d) override {
        std::vector<Field> fields = entityFields(d, "3DFACE", "3DFACE");
        fields.push_back(pointField("corner.0", d.basePoint));
        fields.push_back(pointField("corner.1", d.secPoint));
        fields.push_back(pointField("corner.2", d.thirdPoint));
        fields.push_back(pointField("corner.3", d.fourPoint));
        fields.push_back(intField("invisibleEdgeFlags", d.invisibleflag));
        fields.push_back(doubleField("thickness", d.thickness));
        fields.push_back(pointField("extrusion", d.extPoint));
        addEntityRecord("add3dFace", "3DFACE", fields, d, false);
    }
    void addModelerGeometry(const DRW_ModelerGeometry& d) override {
        std::vector<Field> fields = entityFields(d, "MODELER_GEOMETRY",
                                                 "MODELER_GEOMETRY");
        std::vector<std::string> excludedFields;
        fields.push_back(intField("entityType", static_cast<int>(d.eType)));
        fields.push_back(intField("modelerVersion", d.m_modelerVersion));
        if (!appendModelerDwgSourceVersionField(fields, d))
            excludedFields.push_back("dwgSourceVersion");
        fields.push_back(uintField("bodyBitSize", d.m_bodyBitSize));
        fields.push_back(uintField("objectSize", d.m_objectSize));
        fields.push_back(boolField("isEmpty", d.m_isEmpty));
        fields.push_back(boolField("hasModelerData", d.m_hasModelerData));
        if (!appendModelerPayloadStatusField(fields, d))
            excludedFields.push_back("modelerPayloadStatus");
        fields.push_back(boolField("modelerDataUnknownBit", d.m_modelerDataUnknownBit));
        fields.push_back(boolField("hasWireframe", d.m_hasWireframe));
        fields.push_back(handleField("historyHandle", d.m_historyHandle));
        fields.push_back(boolField("hasRawBytes", !d.m_rawBytes.empty()));
        fields.push_back(uintField("rawByteCount", d.m_rawBytes.size()));
        if (!appendModelerDwgAcisPayloadFields(fields, d))
            excludedFields.push_back("dwgInlineAcisPayload");
        if (!appendModelerDxfPayloadChunkFields(fields, d, d.m_rawBytes))
            excludedFields.push_back("dxfPayloadChunks");
        appendDataStorageFields(fields, d);
        fields.push_back(stringField("rawByteCarrierKind",
            facade_ == "dwgRW" && direction_ == "read"
                ? "dwgObjectFrameBody-unclassified-payload"
                : facade_ == "dxfRW"
                    ? "dxfEntityInlineModelerPayload"
                    : "unknown"));
        fields.push_back(boolField("derivedWireframeDecoded", d.m_wireframeDecoded));
        fields.push_back(uintField("derivedWireframeVertexCount", d.m_wireframe.vertices.size()));
        fields.push_back(uintField("derivedWireframeEdgeCount", d.m_wireframe.edges.size()));
        fields.push_back(uintField("derivedWireframeFaceCount", d.m_wireframe.faces.size()));
        fields.push_back(uintField("payloadRangeCount", d.m_payloadRanges.size()));
        for (std::size_t i = 0; i < d.m_payloadRanges.size(); ++i) {
            const std::string prefix = "payloadRange." + std::to_string(i);
            const DRW_ModelerPayloadRange& range = d.m_payloadRanges[i];
            fields.push_back(intField(prefix + ".kind", static_cast<int>(range.m_kind)));
            fields.push_back(intField(prefix + ".section", static_cast<int>(range.m_section)));
            fields.push_back(uintField(prefix + ".offset", range.m_offset));
            if (!appendPayloadRangeBitOffset(fields, prefix, range))
                excludedFields.push_back(prefix + ".bitOffset");
            fields.push_back(uintField(prefix + ".length", range.m_length));
            fields.push_back(uintField(prefix + ".declaredByteSize", range.m_declaredByteSize));
            fields.push_back(intField(prefix + ".consistency", static_cast<int>(range.m_consistency)));
            fields.push_back(intField(prefix + ".confidence", static_cast<int>(range.m_confidence)));
            fields.push_back(stringField(prefix + ".markerText", range.m_markerText));
        }
        const std::size_t recordIndex = addEntityRecord(
            "addModelerGeometry", "MODELER_GEOMETRY", fields, d, false);
        for (const std::string& source : excludedFields)
            addExcluded(records[recordIndex].id, source);
        if (d.m_historyHandle != 0) {
            addEdge("historyReference", "node:" + records[recordIndex].id,
                    ensureHandleNode(d.m_historyHandle));
        }
        if (!d.m_rawBytes.empty()) {
            const std::string carrierName = facade_ == "dwgRW" && direction_ == "read"
                ? "dwgModelerObjectFrameBody-unclassified-payload"
                : facade_ == "dxfRW"
                    ? "dxfModelerEntityInlinePayload"
                    : "unclassifiedModelerBytes";
            attachCarrierToRecord(recordIndex, carrierName,
                                  d.m_rawBytes.data(), d.m_rawBytes.size());
        }
        attachModelerDwgAcisPayloadCarrier(recordIndex, d);
    }
    SEMANTIC_OPAQUE_VALUE(addLight, DRW_Light, "LIGHT")
    SEMANTIC_OPAQUE_VALUE(addCamera, DRW_Camera, "CAMERA")
    SEMANTIC_OPAQUE_VALUE(addGeoPositionMarker, DRW_GeoPositionMarker, "GEOPOSITIONMARKER")
    SEMANTIC_OPAQUE_VALUE(addSectionObject, DRW_SectionObject, "SECTIONOBJECT")
    void addSolid(const DRW_Solid& d) override {
        std::vector<Field> fields = entityFields(d, "SOLID", "SOLID");
        fields.push_back(pointField("corner.0", d.basePoint));
        fields.push_back(pointField("corner.1", d.secPoint));
        fields.push_back(pointField("corner.2", d.thirdPoint));
        fields.push_back(pointField("corner.3", d.fourPoint));
        fields.push_back(doubleField("thickness", d.thickness));
        fields.push_back(pointField("extrusion", d.extPoint));
        addEntityRecord("addSolid", "SOLID", fields, d, false);
    }
    void addMText(const DRW_MText& d) override {
        std::vector<Field> fields = entityFields(d, "MTEXT", "MTEXT");
        fields.push_back(stringField("text", d.text));
        fields.push_back(pointField("insertion", d.basePoint));
        fields.push_back(doubleField("height", d.height));
        fields.push_back(stringField("style", d.style));
        addEntityRecord("addMText", "MTEXT", fields, d, true);
    }
    void addText(const DRW_Text& d) override {
        if (const auto* value = dynamic_cast<const DRW_RText*>(&d)) {
            std::vector<Field> fields = entityFields(*value, "RTEXT", "RTEXT");
            fields.push_back(stringField("text", value->text));
            fields.push_back(intField("flags", value->m_rTextFlags));
            fields.push_back(pointField("insertion", value->basePoint));
            fields.push_back(pointField("extrusion", value->extPoint));
            fields.push_back(doubleField("rotation", value->angle));
            fields.push_back(doubleField("height", value->height));
            fields.push_back(stringField("style", value->style));
            addEntityRecord("addText", "RTEXT", fields, *value, false);
            return;
        }
        if (const auto* value = dynamic_cast<const DRW_ArcAlignedText*>(&d)) {
            std::vector<Field> fields = entityFields(*value, "ARCALIGNEDTEXT", "ARCALIGNEDTEXT");
            fields.push_back(stringField("text", value->text));
            fields.push_back(pointField("center", value->m_center));
            fields.push_back(doubleField("radius", value->m_radius));
            fields.push_back(doubleField("startAngle", value->m_startAngle));
            fields.push_back(doubleField("endAngle", value->m_endAngle));
            fields.push_back(stringField("textSize", value->m_textSize));
            fields.push_back(stringField("xScale", value->m_xScale));
            fields.push_back(stringField("characterSpacing", value->m_charSpacing));
            fields.push_back(stringField("offsetFromArc", value->m_offsetFromArc));
            fields.push_back(stringField("rightOffset", value->m_rightOffset));
            fields.push_back(stringField("leftOffset", value->m_leftOffset));
            fields.push_back(stringField("fontName", value->m_fontName));
            fields.push_back(stringField("bigFontName", value->m_bigFontName));
            fields.push_back(intField("rawColor", value->m_rawColor));
            fields.push_back(handleField("arcHandle", value->m_arcHandle));
            addEntityRecord("addText", "ARCALIGNEDTEXT", fields, *value, true);
            return;
        }
        std::vector<Field> fields = entityFields(d, "TEXT", "TEXT");
        fields.push_back(stringField("text", d.text));
        fields.push_back(pointField("insertion", d.basePoint));
        fields.push_back(doubleField("height", d.height));
        fields.push_back(doubleField("rotation", d.angle));
        fields.push_back(stringField("style", d.style));
        addEntityRecord("addText", "TEXT", fields, d, false);
    }
    SEMANTIC_OPAQUE_VALUE(addAttDef, DRW_Attdef, "ATTDEF")
    void addDimAlign(const DRW_DimAligned* d) override { addDimension("addDimAlign", "DIMALIGNED", d); }
    void addDimLinear(const DRW_DimLinear* d) override { addDimension("addDimLinear", "DIMLINEAR", d); }
    void addDimRadial(const DRW_DimRadial* d) override {
        if (d == nullptr) { addNullDiagnostic("addDimRadial"); return; }
        if (const auto* value = dynamic_cast<const DRW_DimLargeRadial*>(d)) {
            std::vector<Field> fields = dimensionFields(*value, "LARGE_RADIAL");
            fields.push_back(pointField("center", value->getCenterPoint()));
            fields.push_back(pointField("chord", value->getChordPoint()));
            fields.push_back(pointField("overrideCenter", value->overrideCenterPoint));
            fields.push_back(pointField("jogPoint", value->jogPoint));
            fields.push_back(doubleField("jogAngle", value->jogAngle));
            fields.push_back(doubleField("leaderLength", value->getLeaderLength()));
            addEntityRecord("addDimRadial", "LARGE_RADIAL", fields, *value, false);
            return;
        }
        addDimension("addDimRadial", "DIMRADIAL", d);
    }
    void addDimDiametric(const DRW_DimDiametric* d) override { addDimension("addDimDiametric", "DIMDIAMETRIC", d); }
    void addDimAngular(const DRW_DimAngular* d) override { addDimension("addDimAngular", "DIMANGULAR", d); }
    void addDimAngular3P(const DRW_DimAngular3p* d) override { addDimension("addDimAngular3P", "DIMANGULAR3P", d); }
    void addDimOrdinate(const DRW_DimOrdinate* d) override { addDimension("addDimOrdinate", "DIMORDINATE", d); }
    void addDimArc(const DRW_DimArc* d) override { addDimension("addDimArc", "DIMARC", d); }
    void addLeader(const DRW_Leader* d) override { addPointerEntity("addLeader", "LEADER", d); }
    void addHatch(const DRW_Hatch* d) override {
        if (d == nullptr) { addNullDiagnostic("addHatch"); return; }
        if (!threeDConsumerProbe_) {
            addPointerEntity("addHatch", "HATCH", d);
            return;
        }
        std::vector<Field> fields = entityFields(*d, "HATCH", "HATCH");
        fields.push_back(stringField("name", d->name));
        fields.push_back(intField("solid", d->solid));
        fields.push_back(intField("associative", d->associative));
        fields.push_back(doubleField("elevation", d->basePoint.z));
        fields.push_back(pointField("extrusion", d->extPoint));
        fields.push_back(uintField("loopCount", d->looplist.size()));
        for (std::size_t i = 0; i < d->looplist.size(); ++i) {
            const auto& loop = d->looplist[i];
            if (!loop) {
                fields.push_back(boolField("loop." + std::to_string(i)
                                               + ".present", false));
                continue;
            }
            const std::string prefix = "loop." + std::to_string(i) + ".";
            fields.push_back(boolField(prefix + "present", true));
            fields.push_back(intField(prefix + "type", loop->type));
            fields.push_back(uintField(prefix + "objectCount",
                                       loop->objlist.size()));
            for (std::size_t j = 0; j < loop->objlist.size(); ++j) {
                const auto* polyline = dynamic_cast<const DRW_LWPolyline*>(
                    loop->objlist[j].get());
                if (polyline == nullptr)
                    continue;
                fields.push_back(uintField(prefix + "vertexCount",
                                           polyline->vertlist.size()));
                fields.push_back(boolField(prefix + "closed",
                                           (polyline->flags & 1) != 0));
                for (std::size_t k = 0; k < polyline->vertlist.size(); ++k) {
                    const auto& vertex = polyline->vertlist[k];
                    if (!vertex)
                        continue;
                    const std::string vertexPrefix = prefix + "vertex."
                        + std::to_string(k) + ".";
                    const DRW_Coord ocs{vertex->x, vertex->y, 0.0};
                    fields.push_back(pointField(vertexPrefix + "ocs", ocs));
                    fields.push_back(pointField(vertexPrefix + "wcs",
                                                d->boundaryPointToWcs(ocs)));
                }
            }
        }
        addEntityRecord("addHatch", "HATCH", std::move(fields), *d, false);
    }
    void addMPolygon(const DRW_MPolygon* d) override {
        if (d == nullptr) { addNullDiagnostic("addMPolygon"); return; }
        std::vector<Field> fields = entityFields(*d, "MPOLYGON", "MPOLYGON");
        fields.push_back(boolField("solid", d->solid != 0));
        fields.push_back(boolField("associative", d->associative != 0));
        fields.push_back(stringField("name", d->name));
        fields.push_back(intField("hpattern", d->hpattern));
        fields.push_back(doubleField("basePoint.z", d->basePoint.z));
        fields.push_back(doubleField("extPoint.x", d->extPoint.x));
        fields.push_back(doubleField("extPoint.y", d->extPoint.y));
        fields.push_back(doubleField("extPoint.z", d->extPoint.z));
        fields.push_back(intField("fillColorAci", d->fillColorAci));
        fields.push_back(intField("fillColorRgb", d->fillColorRgb));
        fields.push_back(stringField("fillColorName", d->fillColorName));
        fields.push_back(intField("loopCount", d->loopsnum));
        if (threeDConsumerProbe_) {
            fields.push_back(doubleField("elevation", d->basePoint.z));
            fields.push_back(pointField("extrusion", d->extPoint));
            for (std::size_t i = 0; i < d->looplist.size(); ++i) {
                const auto& loop = d->looplist[i];
                if (!loop)
                    continue;
                const std::string prefix = "loop." + std::to_string(i) + ".";
                fields.push_back(intField(prefix + "type", loop->type));
                fields.push_back(uintField(prefix + "objectCount",
                                           loop->objlist.size()));
                for (const auto& boundary : loop->objlist) {
                    const auto* polyline =
                        dynamic_cast<const DRW_LWPolyline*>(boundary.get());
                    if (polyline == nullptr)
                        continue;
                    fields.push_back(uintField(prefix + "vertexCount",
                                               polyline->vertlist.size()));
                    fields.push_back(boolField(prefix + "closed",
                                               (polyline->flags & 1) != 0));
                    for (std::size_t j = 0; j < polyline->vertlist.size(); ++j) {
                        const auto& vertex = polyline->vertlist[j];
                        if (!vertex)
                            continue;
                        const std::string vertexPrefix = prefix + "vertex."
                            + std::to_string(j) + ".";
                        const DRW_Coord ocs{vertex->x, vertex->y, 0.0};
                        fields.push_back(pointField(vertexPrefix + "ocs", ocs));
                        fields.push_back(pointField(vertexPrefix + "wcs",
                            d->boundaryPointToWcs(ocs)));
                    }
                }
            }
        }
        addEntityRecord("addMPolygon", "MPOLYGON", fields, *d, false);
    }
    void addViewport(const DRW_Viewport& d) override { addBasicEntity("addViewport", "VIEWPORT", d); }
    void addImage(const DRW_Image* d) override { addPointerEntity("addImage", "IMAGE", d); }
    void linkImage(const DRW_ImageDef* d) override {
        if (d == nullptr) { addNullDiagnostic("linkImage"); return; }
        addTable("linkImage", "IMAGEDEF", *d);
    }
    SEMANTIC_OPAQUE_POINTER(addWipeout, DRW_Wipeout, "WIPEOUT")
    SEMANTIC_OPAQUE_POINTER(addPointCloud, DRW_PointCloud, "POINTCLOUD")
    SEMANTIC_OPAQUE_POINTER(addPointCloudEx, DRW_PointCloudEx, "POINTCLOUDEX")
    SEMANTIC_OPAQUE_POINTER(addNavisworksModel, DRW_NavisworksModel, "NAVISWORKSMODEL")
    void addSurface(const DRW_Surface* d) override {
        if (d == nullptr) { addNullDiagnostic("addSurface"); return; }
        std::string entity = "SURFACE";
        switch (d->eType) {
        case DRW::PLANESURFACE: entity = "PLANESURFACE"; break;
        case DRW::EXTRUDEDSURFACE: entity = "EXTRUDEDSURFACE"; break;
        case DRW::REVOLVEDSURFACE: entity = "REVOLVEDSURFACE"; break;
        case DRW::SWEPTSURFACE: entity = "SWEPTSURFACE"; break;
        case DRW::LOFTEDSURFACE: entity = "LOFTEDSURFACE"; break;
        case DRW::NURBSURFACE: entity = "NURBSURFACE"; break;
        default: break;
        }
        std::vector<Field> fields = entityFields(*d, entity, entity);
        std::vector<std::string> excludedFields;
        appendSurfaceFields(fields, *d, excludedFields);
        const std::size_t recordIndex = addEntityRecord(
            "addSurface", entity, fields, *d, false);
        for (const std::string& source : excludedFields)
            addExcluded(records[recordIndex].id, source);
        if (!d->rawAcisData.empty()) {
            const std::string carrierName = facade_ == "dwgRW" && direction_ == "read"
                ? "dwgSurfaceReaderPayload-unclassified"
                : facade_ == "dxfRW"
                    ? "dxfSurfaceEntityInlineAcis"
                    : "unclassifiedSurfaceBytes";
            attachCarrierToRecord(recordIndex, carrierName,
                                  d->rawAcisData.data(), d->rawAcisData.size());
        }
        if (const auto* swept = dynamic_cast<const DRW_SweptSurface*>(d)) {
            if (!swept->sweepData.empty())
                attachCarrierToRecord(recordIndex, "surfaceSweepData",
                    swept->sweepData.data(), swept->sweepData.size());
            if (!swept->pathData.empty())
                attachCarrierToRecord(recordIndex, "surfacePathData",
                    swept->pathData.data(), swept->pathData.size());
        }
        if (const auto* lofted = dynamic_cast<const DRW_LoftedSurface*>(d)) {
            for (std::size_t i = 0; i < lofted->dxfReferenceData.size(); ++i) {
                const DRW_Variant& value = lofted->dxfReferenceData[i];
                if (value.type() == DRW_Variant::BINARY && value.binary() != nullptr &&
                    !value.binary()->empty()) {
                    const std::string carrierName = "loftDxfReference." +
                        std::to_string(i) + ".group" + std::to_string(value.code());
                    attachCarrierToRecord(recordIndex, carrierName,
                        value.binary()->data(), value.binary()->size());
                }
            }
        }
    }
    SEMANTIC_OPAQUE_POINTER(addMLeader, DRW_MLeader, "MULTILEADER")
    SEMANTIC_OPAQUE_POINTER(addMLeaderStyle, DRW_MLeaderStyle, "MLEADERSTYLE")
    SEMANTIC_OPAQUE_VALUE(addDbColor, DRW_DbColor, "DBCOLOR")
    SEMANTIC_OPAQUE_VALUE(addVisualStyle, DRW_VisualStyle, "VISUALSTYLE")
    SEMANTIC_OPAQUE_VALUE(addScale, DRW_Scale, "SCALE")
    SEMANTIC_OPAQUE_VALUE(addDimensionAssociation, DRW_DimensionAssociation, "DIMASSOC")
    SEMANTIC_OPAQUE_VALUE(addEvaluationGraph, DRW_EvaluationGraph, "EVALUATION_GRAPH")
    SEMANTIC_OPAQUE_VALUE(addBlockRepresentationData, DRW_BlockRepresentationData, "BLOCKREPRESENTATIONDATA")
    SEMANTIC_OPAQUE_VALUE(addDetailViewStyle, DRW_DetailViewStyle, "DETAILVIEWSTYLE")
    SEMANTIC_OPAQUE_VALUE(addSectionViewStyle, DRW_SectionViewStyle, "SECTIONVIEWSTYLE")
    SEMANTIC_OPAQUE_VALUE(addBreakData, DRW_BreakData, "BREAKDATA")
    SEMANTIC_OPAQUE_VALUE(addBreakPointRef, DRW_BreakPointRef, "BREAKPOINTREF")
    SEMANTIC_OPAQUE_VALUE(addGroup, DRW_Group, "GROUP")
    SEMANTIC_OPAQUE_VALUE(addImageDefinitionReactor, DRW_ImageDefinitionReactor, "IMAGEDEF_REACTOR")
    SEMANTIC_OPAQUE_VALUE(addSpatialFilter, DRW_SpatialFilter, "SPATIAL_FILTER")
    SEMANTIC_OPAQUE_VALUE(addGeoData, DRW_GeoData, "GEODATA")
    SEMANTIC_OPAQUE_VALUE(addTableGeometry, DRW_TableGeometry, "TABLEGEOMETRY")
    SEMANTIC_OPAQUE_VALUE(addAcDbPlaceholder, DRW_AcDbPlaceholder, "ACDBPLACEHOLDER")
    SEMANTIC_OPAQUE_VALUE(addVbaProject, DRW_VbaProject, "VBA_PROJECT")
    SEMANTIC_OPAQUE_VALUE(addProxyObject, DRW_ProxyObject, "PROXY_OBJECT")
    SEMANTIC_OPAQUE_VALUE(addSun, DRW_Sun, "SUN")
    SEMANTIC_OPAQUE_VALUE(addLightList, DRW_LightList, "LIGHTLIST")
    SEMANTIC_OPAQUE_VALUE(addDataLink, DRW_DataLink, "DATALINK")
    SEMANTIC_OPAQUE_VALUE(addGeoMapImage, DRW_GeoMapImage, "GEOMAPIMAGE")
    SEMANTIC_OPAQUE_VALUE(addBackground, DRW_Background, "BACKGROUND")
    SEMANTIC_OPAQUE_VALUE(addPointCloudDef, DRW_PointCloudDef, "POINTCLOUDDEF")
    SEMANTIC_OPAQUE_VALUE(addNavisworksModelDef, DRW_NavisworksModelDef, "NAVISWORKSMODELDEF")
    SEMANTIC_OPAQUE_VALUE(addPointCloudColorMap, DRW_PointCloudColorMap, "POINTCLOUDCOLORMAP")
    SEMANTIC_OPAQUE_VALUE(addSunStudy, DRW_SunStudy, "SUNSTUDY")
    SEMANTIC_OPAQUE_VALUE(addLayerFilter, DRW_LayerFilter, "LAYERFILTER")
    SEMANTIC_OPAQUE_VALUE(addMotionPath, DRW_MotionPath, "MOTIONPATH")
    SEMANTIC_OPAQUE_VALUE(addCurvePath, DRW_CurvePath, "CURVEPATH")
    SEMANTIC_OPAQUE_VALUE(addPointPath, DRW_PointPath, "POINTPATH")
    SEMANTIC_OPAQUE_VALUE(addObjectPtr, DRW_ObjectPtr, "OBJECT_PTR")
    SEMANTIC_OPAQUE_VALUE(addPartialViewingIndex, DRW_PartialViewingIndex, "PARTIAL_VIEWING_INDEX")
    SEMANTIC_OPAQUE_VALUE(addRenderSettings, DRW_RenderSettings, "RENDER_SETTINGS")
    SEMANTIC_OPAQUE_VALUE(addSection, DRW_Section, "SECTION")
    SEMANTIC_OPAQUE_VALUE(addAssociativeObject, DRW_AssociativeObject, "ASSOCIATIVE_OBJECT")
    SEMANTIC_OPAQUE_VALUE(addAcShHistoryObject, DRW_AcShHistoryObject, "ACSH_HISTORY_OBJECT")
    SEMANTIC_OPAQUE_VALUE(addIDBuffer, DRW_IDBuffer, "IDBUFFER")
    SEMANTIC_OPAQUE_VALUE(addIndex, DRW_Index, "INDEX")
    SEMANTIC_OPAQUE_VALUE(addLayerIndex, DRW_LayerIndex, "LAYER_INDEX")
    SEMANTIC_OPAQUE_VALUE(addSpatialIndex, DRW_SpatialIndex, "SPATIAL_INDEX")

#undef SEMANTIC_OPAQUE_POINTER
#undef SEMANTIC_OPAQUE_VALUE

    void addUnsupportedObject(const DRW_UnsupportedObject& d) override {
        const std::string recordClass = !d.m_recordName.empty()
            ? d.m_recordName
            : (!d.m_className.empty() ? d.m_className
                                      : "DWG_TYPE_" + std::to_string(d.m_objectType));
        std::vector<Field> fields;
        fields.push_back(stringField("recordClass", recordClass));
        fields.push_back(stringField("entity", recordClass));
        fields.push_back(intField("objectType", d.m_objectType));
        appendIdentityHandleFields(fields, d.m_handle, d.m_parentHandle);
        fields.push_back(boolField("isEntity", d.m_isEntity));
        fields.push_back(uintField("rawByteCount", d.m_rawBytes.size()));
        const std::size_t recordIndex = addRecord("addUnsupportedObject", "unsupported", recordClass, fields);
        addOwnerEdges(records[recordIndex], d.m_handle, d.m_parentHandle);
        const std::size_t callbackIndex = records[recordIndex].callbackOrdinal;
        const std::string carrierId = addCarrier("dwgUnsupportedObject", d.m_rawBytes.data(),
                                                 d.m_rawBytes.size(), "preserved",
                                                 records[recordIndex].id);
        callbacks[callbackIndex].carrierIds.push_back(carrierId);
        addUnsupported("opaqueObject", "dwg", records[recordIndex].id,
                       carrierId, std::string(), "preserved");
    }
    void addRawDwgSection(const DRW_RawDwgSection& d) override {
        const std::size_t callbackIndex = addCallback("addRawDwgSection");
        const std::string carrierId = addCarrier("rawDwgSection:" + d.m_name,
                                                 d.m_data.data(), d.m_data.size(),
                                                 "preserved", std::string());
        callbacks[callbackIndex].carrierIds.push_back(carrierId);
        addUnsupported("opaqueSection", "dwg", std::string(), carrierId,
                       std::string(), "preserved");
    }
    void addRawDxfObject(const DRW_RawDxfObject& d) override { addRawDxf("addRawDxfObject", "rawDxfObject", d); }
    void addRawDxfEntity(const DRW_RawDxfObject& d) override { addRawDxf("addRawDxfEntity", "rawDxfEntity", d); }
    void addRawDxfSection(const DRW_RawDxfSection& d) override {
        const std::string bytes = serializeVariants(d.m_groups);
        const std::size_t callbackIndex = addCallback("addRawDxfSection");
        const std::string carrierId = addCarrier("rawDxfSection:" + d.m_name,
                                                 bytes.data(), bytes.size(),
                                                 "preservedCanonical", std::string());
        callbacks[callbackIndex].carrierIds.push_back(carrierId);
        addUnsupported("opaqueSection", "dxf", std::string(), carrierId,
                       std::string(), "preservedCanonical");
    }

    void addComment(const char* comment) override {
        const std::size_t callbackIndex = addCallback("addComment");
        if (comment != nullptr) {
            const std::string value(comment);
            callbacks[callbackIndex].carrierIds.push_back(
                addCarrier("dxfComment", value.data(), value.size(),
                           "observed", std::string()));
        }
    }
    void addPlotSettings(const DRW_PlotSettings* d) override {
        if (d == nullptr) { addNullDiagnostic("addPlotSettings"); return; }
        addTable("addPlotSettings", "PLOTSETTINGS", *d);
    }

    void writeHeader(DRW_Header& header) override {
        if (partialDwgReadbackControl_ || opaqueDwgReadbackControl_)
            header.vars.clear();
        addCallback("writeHeader");
    }
    void writeDwgClasses() override {
        addCallback("writeDwgClasses");
        if (opaqueDwgReadbackControl_) {
            if (dwgWriter_ == nullptr) {
                writeRecipeSucceeded_ = false;
                return;
            }
            writeRecipeSucceeded_ = dwgWriter_->registerRawDwgObjectClass(
                &opaqueDwgReadbackObject_) && writeRecipeSucceeded_;
        }
    }
    void collectDwgAppIds() override { addCallback("collectDwgAppIds"); }
    void writeBlocks() override {
        addCallback("writeBlocks");
        if (!threeDConsumerProbe_ || dxfWriter_ == nullptr)
            return;

        DRW_Block childBlock;
        childBlock.name = "PROBE_NESTED_CHILD";
        childBlock.basePoint = DRW_Coord{1.0, -2.0, 0.5};
        bool wrote = dxfWriter_->writeBlock(&childBlock);

        DRW_Line childGeometry;
        childGeometry.layer = "probe_nested_geometry";
        childGeometry.basePoint = DRW_Coord{1.0, 2.0, 3.0};
        childGeometry.secPoint = DRW_Coord{4.0, -1.0, 2.0};
        wrote = dxfWriter_->writeLine(&childGeometry) && wrote;

        DRW_Block parentBlock;
        parentBlock.name = "PROBE_NESTED_PARENT";
        parentBlock.basePoint = DRW_Coord{-3.0, 2.0, 1.0};
        wrote = dxfWriter_->writeBlock(&parentBlock) && wrote;

        DRW_Insert nestedArray;
        nestedArray.layer = "probe_nested_inner_insert";
        nestedArray.name = "PROBE_NESTED_CHILD";
        nestedArray.basePoint = DRW_Coord{4.0, 5.0, 6.0};
        nestedArray.extPoint = DRW_Coord{0.0, 0.0, 1.0};
        nestedArray.xscale = 1.5;
        nestedArray.yscale = 0.5;
        nestedArray.zscale = 2.0;
        nestedArray.angle = 0.3;
        nestedArray.colcount = 2;
        nestedArray.rowcount = 2;
        nestedArray.colspace = 7.0;
        nestedArray.rowspace = 11.0;
        wrote = dxfWriter_->writeInsert(&nestedArray) && wrote;
        writeRecipeSucceeded_ = wrote && writeRecipeSucceeded_;
    }
    void writeBlockRecords() override {
        addCallback("writeBlockRecords");
        if (!threeDConsumerProbe_ || dxfWriter_ == nullptr)
            return;
        bool wrote = dxfWriter_->writeBlockRecord("PROBE_NESTED_CHILD", 0);
        wrote = dxfWriter_->writeBlockRecord("PROBE_NESTED_PARENT", 0)
            && wrote;
        writeRecipeSucceeded_ = wrote && writeRecipeSucceeded_;
    }
    void writeEntities() override;
    void writeLTypes() override { addCallback("writeLTypes"); }
    void writeLayers() override { addCallback("writeLayers"); }
    void writeTextstyles() override { addCallback("writeTextstyles"); }
    void writeVports() override { addCallback("writeVports"); }
    void writeDimstyles() override { addCallback("writeDimstyles"); }
    void writeObjects() override {
        addCallback("writeObjects");
        if (opaqueDwgReadbackControl_) {
            if (dwgWriter_ == nullptr) {
                writeRecipeSucceeded_ = false;
                return;
            }
            writeRecipeSucceeded_ = dwgWriter_->writeRawDwgObject(
                &opaqueDwgReadbackObject_) && writeRecipeSucceeded_;
        }
    }
    bool finalizeDwgWrite() override {
        addCallback("finalizeDwgWrite");
        return true;
    }
    bool finalizeDwgWriteStructure() override {
        addCallback("finalizeDwgWriteStructure");
        return true;
    }
#ifdef LIBDXFRW_SEMANTIC_SIDE_STANDALONE
    bool finalizeDxfWrite() override {
        addCallback("finalizeDxfWrite");
        return true;
    }
    void addDwgTemplateDescription(const std::string&) override {
        addCallback("addDwgTemplateDescription");
    }
    bool addProxySubentityMarker(std::uint32_t, std::uint32_t) override {
        addCallback("addProxySubentityMarker");
        return false;
    }
#endif
    void writeAppId() override { addCallback("writeAppId"); }
    void writeViews() override { addCallback("writeViews"); }
    void writeUCSs() override { addCallback("writeUCSs"); }

    void addOperationFailure(int code, const std::string& stage,
                             const std::string& path,
                             const std::string& operation) {
        addDiagnostic("error", stage,
                      operation + "-error-" + std::to_string(code), path,
                      stage + ": libdxfrw " + operation + " failed");
    }

    bool addWriteResult(const std::string& path, const std::string& digest,
                        std::uint64_t size, const std::string& format,
                        const std::string& version) {
        std::ifstream input(path.c_str(), std::ios::binary);
        if (!input)
            return false;
        std::vector<std::uint8_t> bytes;
        std::array<char, 65536> buffer{};
        while (input) {
            input.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
            const std::streamsize count = input.gcount();
            if (count > 0)
                bytes.insert(bytes.end(), buffer.data(), buffer.data() + count);
        }
        if (input.bad())
            return false;
        std::vector<Field> fields;
        fields.push_back(stringField("recordClass", "WRITE_RESULT"));
        fields.push_back(stringField("entity", "WRITE_RESULT"));
        fields.push_back(stringField("sha256", digest));
        fields.push_back(uintField("byteSize", size));
        fields.push_back(stringField("format", format));
        fields.push_back(stringField("version", version));
        const std::size_t recordIndex = addRecord("writeResult", "artifact",
                                                  "WRITE_RESULT", fields);
        const std::string carrierId = addCarrier("generatedOutput", bytes.data(),
            bytes.size(), "observed", records[recordIndex].id);
        callbacks[records[recordIndex].callbackOrdinal].carrierIds.push_back(carrierId);
        return true;
    }

    void addIntegrityDiagnostic(const DwgIntegrityDiagnostic& d) {
        std::ostringstream message;
        message.imbue(std::locale::classic());
        message << "schema=" << d.schemaVersion << ";phase=" << static_cast<int>(d.phase)
                << ";kind=" << static_cast<int>(d.kind)
                << ";section=" << d.sectionName
                << ";logicalSection=" << d.logicalSectionId
                << ";descriptor=" << d.sectionDescriptorId;
        if (d.hasPageId) message << ";page=" << d.pageId;
        if (d.hasFileOffset) message << ";offset=" << d.fileOffset;
        if (d.hasLogicalHandle) message << ";handle=" << d.logicalHandle;
        if (d.hasExpected) message << ";expected=" << d.expected;
        if (d.hasObserved) message << ";observed=" << d.observed;
        addDiagnostic(d.severity == DwgIntegritySeverity::Error ? "error" : "warning",
                      "integrity",
                      "dwg-integrity-" + std::to_string(static_cast<int>(d.kind)),
                      "/diagnostics/integrity", message.str());
    }

    std::size_t fieldCount() const {
        std::size_t total = 0;
        for (const RecordRow& row : records)
            total += row.fields.size();
        return total;
    }

private:
    void addOpaqueTyped(const std::string& callback,
                        const std::string& recordClass) {
        std::vector<Field> fields;
        fields.push_back(stringField("recordClass", recordClass));
        fields.push_back(stringField("entity", recordClass));
        const std::size_t recordIndex = addRecord(callback, "unsupported",
                                                  recordClass, fields);
        addUnsupported("semanticFields", callback, records[recordIndex].id,
                       std::string(), std::string(), "excluded");
    }

    std::size_t addCallback(const std::string& kind,
                            const std::string& recordId = std::string(),
                            const std::string& explicitBlock = std::string()) {
        const std::size_t ordinal = callbacks.size();
        callbacks.push_back(CallbackRow{indexedId("callback", ordinal), ordinal,
            kind, recordId, explicitBlock.empty() ? currentBlockId_ : explicitBlock, {}});
        return ordinal;
    }

    std::size_t addRecord(const std::string& callbackKind, const std::string& kind,
                          const std::string& recordClass, std::vector<Field> fields) {
        const std::string recordId = indexedId("record", records.size());
        const std::size_t callbackIndex = addCallback(callbackKind, recordId);
        records.push_back(RecordRow{recordId, callbackIndex, kind, recordClass,
                                    recordClass, std::string(), std::string(),
                                    currentBlockId_, std::move(fields)});
        nodes.push_back(NodeRow{"node:" + recordId, "record", recordId, std::string()});
        if (!currentBlockId_.empty())
            addEdge("blockMembership", "node:" + recordId, nodeId(currentBlockId_));
        return records.size() - 1;
    }

    template <typename T>
    void addTable(const std::string& callback, const std::string& recordClass,
                  const T& d) {
        std::vector<Field> fields;
        fields.push_back(stringField("recordClass", recordClass));
        fields.push_back(stringField("entity", recordClass));
        appendIdentityHandleFields(fields, d.handle, d.parentHandle);
        fields.push_back(stringField("name", d.name));
        fields.push_back(intField("flags", d.flags));
        const std::size_t recordIndex = addRecord(callback, "table", recordClass, fields);
        addOwnerEdges(records[recordIndex], d.handle, d.parentHandle);
        addExcluded(records[recordIndex].id, "tablePayload");
    }

    std::vector<Field> entityFields(const DRW_Entity& d,
                                    const std::string& recordClass,
                                    const std::string& entity) {
        std::vector<Field> fields;
        fields.push_back(stringField("recordClass", recordClass));
        fields.push_back(stringField("entity", entity));
        appendIdentityHandleFields(fields, d.handle, d.parentHandle);
        fields.push_back(stringField("layer", d.layer));
        fields.push_back(stringField("lineType", d.lineType));
        fields.push_back(intField("color", d.color));
        fields.push_back(intField("color24", d.color24));
        fields.push_back(boolField("visible", d.visible));
        fields.push_back(intField("space", static_cast<int>(d.space)));
        return fields;
    }

    std::size_t addEntityRecord(const std::string& callback,
                                const std::string& recordClass,
                                std::vector<Field> fields, const DRW_Entity& d,
                                bool hasExcludedFields) {
        (void)hasExcludedFields;
        const std::size_t recordIndex = addRecord(callback, "entity", recordClass,
                                                  std::move(fields));
        RecordRow& record = records[recordIndex];
        addOwnerEdges(record, d.handle, d.parentHandle);
        const std::size_t callbackIndex = record.callbackOrdinal;
        if (!d.proxyGraphics.empty()) {
            const std::string carrierId = addCarrier("entityProxyGraphics",
                d.proxyGraphics.data(), d.proxyGraphics.size(), "preserved", record.id);
            callbacks[callbackIndex].carrierIds.push_back(carrierId);
        }
        if (!d.dataStorageData.empty()) {
            const std::string carrierId = addCarrier("dwgLinkedDataStoragePayload",
                d.dataStorageData.data(), d.dataStorageData.size(), "preserved", record.id);
            callbacks[callbackIndex].carrierIds.push_back(carrierId);
        }
        addExcluded(record.id, "unmodeledCommonEntityOrSubtypeFields");
        return recordIndex;
    }

    template <typename T>
    void addBasicEntity(const std::string& callback, const std::string& recordClass,
                        const T& d) {
        addEntityRecord(callback, recordClass,
                        entityFields(d, recordClass, recordClass), d, true);
    }

    template <typename T>
    void addPointerEntity(const std::string& callback, const std::string& recordClass,
                          const T* d) {
        if (d == nullptr) { addNullDiagnostic(callback); return; }
        addBasicEntity(callback, recordClass, *d);
    }

    std::vector<Field> dimensionFields(const DRW_Dimension& d,
                                       const std::string& recordClass) {
        auto fields = entityFields(d, recordClass, recordClass);
        fields.push_back(pointField("definitionPointWcs", d.getDefPoint()));
        fields.push_back(pointField("textPointOcs", d.getTextPoint()));
        fields.push_back(pointField("extrusion", d.getExtrusion()));
        fields.push_back(intField("dimensionType", d.type));
        fields.push_back(stringField("text", d.getText()));
        fields.push_back(stringField("style", d.getStyle()));
        if (const auto* aligned = dynamic_cast<const DRW_DimAligned*>(&d)) {
            fields.push_back(pointField("clonePointOcs", aligned->getClonepoint()));
            fields.push_back(pointField("definition1Wcs", aligned->getDef1Point()));
            fields.push_back(pointField("definition2Wcs", aligned->getDef2Point()));
        } else if (const auto* angular = dynamic_cast<const DRW_DimAngular*>(&d)) {
            fields.push_back(pointField("firstLine1Wcs", angular->getFirstLine1()));
            fields.push_back(pointField("firstLine2Wcs", angular->getFirstLine2()));
            fields.push_back(pointField("secondLine1Wcs", angular->getSecondLine1()));
            fields.push_back(pointField("arcPointOcs", angular->getDimPoint()));
        } else if (const auto* angular = dynamic_cast<const DRW_DimAngular3p*>(&d)) {
            fields.push_back(pointField("firstLineWcs", angular->getFirstLine()));
            fields.push_back(pointField("secondLineWcs", angular->getSecondLine()));
            fields.push_back(pointField("vertexWcs", angular->getVertexPoint()));
        } else if (const auto* radial = dynamic_cast<const DRW_DimRadial*>(&d)) {
            if (dynamic_cast<const DRW_DimLargeRadial*>(radial) == nullptr)
                fields.push_back(pointField("diameterPointWcs", radial->getDiameterPoint()));
        } else if (const auto* diametric = dynamic_cast<const DRW_DimDiametric*>(&d)) {
            fields.push_back(pointField("diameter1Wcs", diametric->getDiameter1Point()));
        } else if (const auto* ordinate = dynamic_cast<const DRW_DimOrdinate*>(&d)) {
            fields.push_back(pointField("featureWcs", ordinate->getFirstLine()));
            fields.push_back(pointField("leaderEndWcs", ordinate->getSecondLine()));
        } else if (const auto* arc = dynamic_cast<const DRW_DimArc*>(&d)) {
            fields.push_back(pointField("extension1Wcs", arc->getExtLine1()));
            fields.push_back(pointField("extension2Wcs", arc->getExtLine2()));
            fields.push_back(pointField("arcCenterWcs", arc->getArcCenter()));
            fields.push_back(boolField("isPartial", arc->isPartial));
            fields.push_back(boolField("hasLeader", arc->hasLeader));
            // ARC_DIMENSION's optional leader grammar is distinct from the
            // ordinary angular dimension's OCS group16; preserve raw fields
            // without inferring a leader coordinate conversion.
            fields.push_back(pointField("leader1Stored", arc->getLeaderPt1()));
            fields.push_back(pointField("leader2Stored", arc->leaderPt2));
        }
        return fields;
    }

    void addDimension(const std::string& callback, const std::string& recordClass,
                      const DRW_Dimension* d) {
        if (d == nullptr) { addNullDiagnostic(callback); return; }
        addEntityRecord(callback, recordClass, dimensionFields(*d, recordClass), *d, true);
    }

    void attachCarrierToRecord(std::size_t recordIndex, const std::string& source,
                               const void* bytes, std::size_t size) {
        if (recordIndex >= records.size())
            return;
        const std::string carrierId = addCarrier(source, bytes, size,
                                                  "preserved",
                                                  records[recordIndex].id);
        const std::size_t callbackIndex = records[recordIndex].callbackOrdinal;
        if (callbackIndex < callbacks.size())
            callbacks[callbackIndex].carrierIds.push_back(carrierId);
    }

    void appendDataStorageFields(std::vector<Field>& fields,
                                 const DRW_Entity& entity) const {
        fields.push_back(boolField("hasDataStorageBinaryData",
                                   entity.hasDataStorageBinaryData()));
        fields.push_back(boolField("hasDataStorageRecord",
                                   entity.hasDataStorageRecord));
        fields.push_back(uintField("dataStorageByteCount",
                                   entity.dataStorageData.size()));
        fields.push_back(uintField("dataStorageHandle",
                                   entity.dataStorageHandle));
        fields.push_back(stringField("dataStorageHandleKey",
                                     entity.dataStorageHandleKey));
        fields.push_back(uintField("dataStorageSegmentIndex",
                                   entity.dataStorageSegmentIndex));
        fields.push_back(uintField("dataStorageSchemaIndex",
                                   entity.dataStorageSchemaIndex));
        fields.push_back(boolField("hasDataStoragePayloadMarker",
                                   entity.hasDataStoragePayloadMarker));
        fields.push_back(uintField("dataStoragePayloadMarkerOffset",
                                   entity.dataStoragePayloadMarkerOffset));
        fields.push_back(uintField("dataStoragePayloadMarkerLength",
                                   entity.dataStoragePayloadMarkerLength));
        fields.push_back(stringField("dataStoragePayloadMarkerSection",
                                     entity.dataStoragePayloadMarkerSection));
    }

    template <typename T>
    bool appendModelerDwgSourceVersionField(
        std::vector<Field>& fields, const T& modeler) const {
        if constexpr (HasModelerDwgSourceVersion<T>::value) {
            fields.push_back(intField("dwgSourceVersion",
                                      static_cast<int>(modeler.m_dwgSourceVersion)));
            return true;
        }
        return false;
    }

    template <typename T>
    bool appendModelerDwgAcisPayloadFields(
        std::vector<Field>& fields, const T& modeler) const {
        if constexpr (HasModelerDwgAcisPayload<T>::value) {
            fields.push_back(boolField("hasDwgInlineAcisPayload",
                                       !modeler.m_dwgAcisPayload.empty()));
            fields.push_back(uintField("dwgInlineAcisByteCount",
                                       modeler.m_dwgAcisPayload.size()));
            return true;
        }
        return false;
    }

    template <typename T>
    bool appendModelerDxfPayloadChunkFields(
        std::vector<Field>& fields, const T& modeler,
        const std::vector<std::uint8_t>& bytes) const {
        if constexpr (HasModelerDxfPayloadChunks<T>::value) {
            appendPayloadChunkFields(fields, "dxfPayloadChunk",
                                     modeler.m_dxfPayloadChunks, bytes);
            return true;
        }
        return false;
    }

    template <typename T>
    bool appendModelerPayloadStatusField(
        std::vector<Field>& fields, const T& modeler) const {
        if constexpr (HasModelerPayloadStatusName<T>::value) {
            fields.push_back(stringField("modelerPayloadStatus",
                                         modeler.modelerPayloadStatusName()));
            return true;
        }
        return false;
    }

    template <typename T>
    void attachModelerDwgAcisPayloadCarrier(
        std::size_t recordIndex, const T& modeler) {
        if constexpr (HasModelerDwgAcisPayload<T>::value) {
            if (!modeler.m_dwgAcisPayload.empty()) {
                attachCarrierToRecord(recordIndex,
                                      facade_ == "dwgRW" && direction_ == "read"
                                          ? "dwgModelerInlineAcisPayload"
                                          : "unclassifiedModelerInlineAcisPayload",
                                      modeler.m_dwgAcisPayload.data(),
                                      modeler.m_dwgAcisPayload.size());
            }
        }
    }

    template <typename T>
    bool appendPayloadRangeBitOffset(std::vector<Field>& fields,
                                    const std::string& prefix,
                                    const T& range) const {
        if constexpr (HasPayloadRangeBitOffset<T>::value) {
            fields.push_back(uintField(prefix + ".bitOffset", range.m_bitOffset));
            return true;
        }
        return false;
    }

    template <typename Chunks>
    void appendPayloadChunkFields(
        std::vector<Field>& fields, const std::string& name,
        const Chunks& chunks, const std::vector<std::uint8_t>& bytes) const {
        fields.push_back(uintField(name + ".count", chunks.size()));
        for (std::size_t i = 0; i < chunks.size(); ++i) {
            const auto& chunk = chunks[i];
            const std::string prefix = name + "." + std::to_string(i);
            const bool inBounds = chunk.m_offset <= bytes.size()
                && chunk.m_length <= bytes.size() - chunk.m_offset;
            fields.push_back(intField(prefix + ".groupCode", chunk.m_groupCode));
            fields.push_back(uintField(prefix + ".offset", chunk.m_offset));
            fields.push_back(uintField(prefix + ".length", chunk.m_length));
            fields.push_back(boolField(prefix + ".inBounds", inBounds));
        }
    }

    void appendVertexFields(std::vector<Field>& fields, const DRW_Vertex* vertex,
                            std::size_t index) const {
        const std::string prefix = "vertex." + std::to_string(index);
        if (vertex == nullptr) {
            fields.push_back(boolField(prefix + ".present", false));
            return;
        }
        fields.push_back(boolField(prefix + ".present", true));
        fields.push_back(pointField(prefix + ".position", vertex->basePoint));
        fields.push_back(pointField(prefix + ".extrusion", vertex->extPoint));
        fields.push_back(doubleField(prefix + ".startWidth", vertex->stawidth));
        fields.push_back(doubleField(prefix + ".endWidth", vertex->endwidth));
        fields.push_back(doubleField(prefix + ".bulge", vertex->bulge));
        fields.push_back(intField(prefix + ".flags", vertex->flags));
        fields.push_back(doubleField(prefix + ".tangentDirection", vertex->tgdir));
        fields.push_back(intField(prefix + ".faceIndex1", vertex->vindex1));
        fields.push_back(intField(prefix + ".faceIndex2", vertex->vindex2));
        fields.push_back(intField(prefix + ".faceIndex3", vertex->vindex3));
        fields.push_back(intField(prefix + ".faceIndex4", vertex->vindex4));
        fields.push_back(intField(prefix + ".identifier", vertex->identifier));
        fields.push_back(intField(prefix + ".dwgSubtype",
                                  static_cast<int>(vertex->dwgSubtype())));
        if (vertex->handle != DRW::NoHandle)
            fields.push_back(handleField(prefix + ".handle", vertex->handle));
        if (vertex->parentHandle != DRW::NoHandle)
            fields.push_back(handleField(prefix + ".ownerHandle", vertex->parentHandle));
    }

    void appendSplineFields(std::vector<Field>& fields,
                            const DRW_Spline& spline) const {
        fields.push_back(pointField("normal", spline.normalVec));
        fields.push_back(pointField("startTangent", spline.tgStart));
        fields.push_back(pointField("endTangent", spline.tgEnd));
        fields.push_back(intField("flags", spline.flags));
        fields.push_back(intField("degree", spline.degree));
        fields.push_back(intField("scenario", spline.m_scenario));
        fields.push_back(intField("splineFlags1", spline.m_splineFlags1));
        fields.push_back(intField("knotParameterization", spline.m_knotParam));
        fields.push_back(intField("declaredKnotCount", spline.nknots));
        fields.push_back(intField("declaredControlPointCount", spline.ncontrol));
        fields.push_back(intField("declaredFitPointCount", spline.nfit));
        fields.push_back(doubleField("knotTolerance", spline.tolknot));
        fields.push_back(doubleField("controlTolerance", spline.tolcontrol));
        fields.push_back(doubleField("fitTolerance", spline.tolfit));
        fields.push_back(uintField("knotCount", spline.knotslist.size()));
        for (std::size_t i = 0; i < spline.knotslist.size(); ++i)
            fields.push_back(doubleField("knot." + std::to_string(i),
                                         spline.knotslist[i]));
        fields.push_back(uintField("weightCount", spline.weightlist.size()));
        for (std::size_t i = 0; i < spline.weightlist.size(); ++i)
            fields.push_back(doubleField("weight." + std::to_string(i),
                                         spline.weightlist[i]));
        fields.push_back(uintField("controlPointCount", spline.controllist.size()));
        for (std::size_t i = 0; i < spline.controllist.size(); ++i) {
            const std::string prefix = "controlPoint." + std::to_string(i);
            fields.push_back(boolField(prefix + ".present",
                                       static_cast<bool>(spline.controllist[i])));
            if (spline.controllist[i])
                fields.push_back(pointField(prefix + ".position",
                                            *spline.controllist[i]));
        }
        fields.push_back(uintField("fitPointCount", spline.fitlist.size()));
        for (std::size_t i = 0; i < spline.fitlist.size(); ++i) {
            const std::string prefix = "fitPoint." + std::to_string(i);
            fields.push_back(boolField(prefix + ".present",
                                       static_cast<bool>(spline.fitlist[i])));
            if (spline.fitlist[i])
                fields.push_back(pointField(prefix + ".position", *spline.fitlist[i]));
        }
    }

    template <std::size_t N>
    void appendTransformFields(std::vector<Field>& fields,
                               const std::string& name,
                               const std::array<double, N>& values) const {
        fields.push_back(uintField(name + ".count", values.size()));
        for (std::size_t i = 0; i < values.size(); ++i)
            fields.push_back(doubleField(name + "." + std::to_string(i), values[i]));
    }

    void appendHandleVector(std::vector<Field>& fields, const std::string& name,
                            const std::vector<std::uint32_t>& handles) const {
        fields.push_back(uintField(name + ".count", handles.size()));
        for (std::size_t i = 0; i < handles.size(); ++i)
            fields.push_back(handleField(name + "." + std::to_string(i), handles[i]));
    }

    void appendVariantFields(std::vector<Field>& fields, const std::string& name,
                             const std::vector<DRW_Variant>& values) const {
        fields.push_back(uintField(name + ".count", values.size()));
        for (std::size_t i = 0; i < values.size(); ++i) {
            const DRW_Variant& value = values[i];
            const std::string prefix = name + "." + std::to_string(i);
            fields.push_back(intField(prefix + ".groupCode", value.code()));
            fields.push_back(intField(prefix + ".type", static_cast<int>(value.type())));
            fields.push_back(boolField(prefix + ".layerReference", value.isLayerRef()));
            switch (value.type()) {
            case DRW_Variant::STRING:
                fields.push_back(stringField(prefix + ".value", value.c_str()));
                break;
            case DRW_Variant::INTEGER:
                fields.push_back(intField(prefix + ".value", value.i_val()));
                break;
            case DRW_Variant::INTEGER64:
                fields.push_back(intField(prefix + ".value", value.i64_val()));
                break;
            case DRW_Variant::DOUBLE:
                fields.push_back(doubleField(prefix + ".value", value.d_val()));
                break;
            case DRW_Variant::COORD:
                if (value.coord() != nullptr)
                    fields.push_back(pointField(prefix + ".value", *value.coord()));
                break;
            case DRW_Variant::BINARY:
                fields.push_back(uintField(prefix + ".byteCount",
                    value.binary() == nullptr ? 0 : value.binary()->size()));
                break;
            case DRW_Variant::INVALID:
                break;
            }
        }
    }

    template <typename T>
    bool appendSurfaceDxfPayloadChunkFields(
        std::vector<Field>& fields, const T& surface) const {
        if constexpr (HasSurfaceDxfPayloadChunks<T>::value) {
            appendPayloadChunkFields(fields, "dxfAcisChunk",
                                     surface.dxfPayloadChunks,
                                     surface.rawAcisData);
            return true;
        }
        return false;
    }

    void appendSurfaceFields(std::vector<Field>& fields,
                             const DRW_Surface& surface,
                             std::vector<std::string>& excludedFields) const {
        fields.push_back(intField("uIsolines", surface.uIsolines));
        fields.push_back(intField("vIsolines", surface.vIsolines));
        fields.push_back(intField("modelerFormatVersion", surface.modelerFormatVersion));
        fields.push_back(boolField("acisEmpty", surface.acisEmpty));
        fields.push_back(intField("acisVersion", surface.acisVersion));
        fields.push_back(boolField("hasRawAcisData", !surface.rawAcisData.empty()));
        fields.push_back(uintField("rawAcisByteCount", surface.rawAcisData.size()));
        if (!appendSurfaceDxfPayloadChunkFields(fields, surface))
            excludedFields.push_back("dxfAcisChunks");
        appendDataStorageFields(fields, surface);
        fields.push_back(stringField("rawAcisCarrierKind",
            facade_ == "dwgRW" && direction_ == "read"
                ? "dwgSurfaceReaderPayload-unclassified"
                : facade_ == "dxfRW"
                    ? "dxfEntityInlineAcis"
                    : "unknown"));
        fields.push_back(boolField("hasRawDwgBody", surface.hasRawDwgBody));
        fields.push_back(uintField("rawDwgBodyBitSize", surface.rawDwgBodyBitSize));
        fields.push_back(intField("rawDwgBodyVersion",
                                  static_cast<int>(surface.rawDwgBodyVersion)));
        fields.push_back(uintField("dwgClassNum", surface.dwgClassNum));
        fields.push_back(boolField("dwgPayloadDecoded", surface.dwgPayloadDecoded));
        fields.push_back(boolField("derivedWireframeDecoded", surface.m_wireframeDecoded));
        fields.push_back(uintField("derivedWireframeVertexCount",
                                   surface.m_wireframe.vertices.size()));
        fields.push_back(uintField("derivedWireframeEdgeCount",
                                   surface.m_wireframe.edges.size()));
        fields.push_back(uintField("derivedWireframeFaceCount",
                                   surface.m_wireframe.faces.size()));
        appendHandleVector(fields, "crossSectionHandle", surface.crossSectionHandles);
        appendHandleVector(fields, "guideCurveHandle", surface.guideCurveHandles);

        if (const auto* value = dynamic_cast<const DRW_ExtrudedSurface*>(&surface)) {
            fields.push_back(uintField("classId", value->classId));
            fields.push_back(pointField("sweepVector", value->sweepVector));
            appendTransformFields(fields, "extrudedTransform", value->extrudedTransform);
            appendTransformFields(fields, "sweepEntityTransform", value->sweepEntityTransform);
            appendTransformFields(fields, "pathEntityTransform", value->pathEntityTransform);
            fields.push_back(doubleField("draftAngle", value->draftAngle));
            fields.push_back(doubleField("draftStartDistance", value->draftStartDistance));
            fields.push_back(doubleField("draftEndDistance", value->draftEndDistance));
            fields.push_back(doubleField("twistAngle", value->twistAngle));
            fields.push_back(doubleField("scaleFactor", value->scaleFactor));
            fields.push_back(doubleField("alignAngle", value->alignAngle));
            fields.push_back(boolField("solid", value->solid));
            fields.push_back(intField("sweepAlignmentFlags", value->sweepAlignmentFlags));
            fields.push_back(intField("pathFlags", value->pathFlags));
            fields.push_back(boolField("alignStart", value->alignStart));
            fields.push_back(boolField("bank", value->bank));
            fields.push_back(boolField("basePointSet", value->basePointSet));
            fields.push_back(boolField("sweepEntityTransformComputed",
                                       value->sweepEntityTransformComputed));
            fields.push_back(boolField("pathEntityTransformComputed",
                                       value->pathEntityTransformComputed));
            fields.push_back(pointField("referenceVector", value->referenceVector));
        } else if (const auto* value = dynamic_cast<const DRW_RevolvedSurface*>(&surface)) {
            fields.push_back(uintField("classId", value->classId));
            fields.push_back(uintField("id", value->id));
            fields.push_back(pointField("axisPoint", value->axisPoint));
            fields.push_back(pointField("axisVector", value->axisVector));
            fields.push_back(doubleField("revolveAngle", value->revolveAngle));
            fields.push_back(doubleField("startAngle", value->startAngle));
            appendTransformFields(fields, "transform", value->transform);
            fields.push_back(doubleField("draftAngle", value->draftAngle));
            fields.push_back(doubleField("draftStartDistance", value->draftStartDistance));
            fields.push_back(doubleField("draftEndDistance", value->draftEndDistance));
            fields.push_back(doubleField("twistAngle", value->twistAngle));
            fields.push_back(boolField("solid", value->solid));
            fields.push_back(boolField("closeToAxis", value->closeToAxis));
        } else if (const auto* value = dynamic_cast<const DRW_SweptSurface*>(&surface)) {
            fields.push_back(uintField("classVersion", value->classVersion));
            fields.push_back(uintField("sweepEntityId", value->sweepEntityId));
            fields.push_back(uintField("sweepDataByteCount", value->sweepData.size()));
            fields.push_back(uintField("pathEntityId", value->pathEntityId));
            fields.push_back(uintField("pathDataByteCount", value->pathData.size()));
            appendTransformFields(fields, "sweepEntityTransform", value->sweepEntityTransform);
            appendTransformFields(fields, "pathEntityTransform", value->pathEntityTransform);
            appendTransformFields(fields, "sweepEntityTransformed", value->sweepEntityTransformed);
            appendTransformFields(fields, "pathEntityTransformed", value->pathEntityTransformed);
            fields.push_back(doubleField("draftAngle", value->draftAngle));
            fields.push_back(doubleField("draftStartDistance", value->draftStartDistance));
            fields.push_back(doubleField("draftEndDistance", value->draftEndDistance));
            fields.push_back(doubleField("twistAngle", value->twistAngle));
            fields.push_back(doubleField("scaleFactor", value->scaleFactor));
            fields.push_back(doubleField("alignAngle", value->alignAngle));
            fields.push_back(boolField("solid", value->solid));
            fields.push_back(intField("sweepAlignmentFlags", value->sweepAlignmentFlags));
            fields.push_back(intField("pathFlags", value->pathFlags));
            fields.push_back(boolField("alignStart", value->alignStart));
            fields.push_back(boolField("bank", value->bank));
            fields.push_back(boolField("basePointSet", value->basePointSet));
            fields.push_back(boolField("sweepEntityTransformComputed",
                                       value->sweepEntityTransformComputed));
            fields.push_back(boolField("pathEntityTransformComputed",
                                       value->pathEntityTransformComputed));
            fields.push_back(pointField("referenceVector", value->referenceVector));
        } else if (const auto* value = dynamic_cast<const DRW_LoftedSurface*>(&surface)) {
            appendTransformFields(fields, "loftEntityTransform", value->loftEntityTransform);
            fields.push_back(intField("planeNormalLoftingType", value->planeNormalLoftingType));
            fields.push_back(doubleField("startDraftAngle", value->startDraftAngle));
            fields.push_back(doubleField("endDraftAngle", value->endDraftAngle));
            fields.push_back(doubleField("startDraftMagnitude", value->startDraftMagnitude));
            fields.push_back(doubleField("endDraftMagnitude", value->endDraftMagnitude));
            fields.push_back(boolField("arcLengthParameterization", value->arcLengthParameterization));
            fields.push_back(boolField("noTwist", value->noTwist));
            fields.push_back(boolField("alignDirection", value->alignDirection));
            fields.push_back(boolField("simpleSurfaces", value->simpleSurfaces));
            fields.push_back(boolField("closedSurfaces", value->closedSurfaces));
            fields.push_back(boolField("solid", value->solid));
            fields.push_back(boolField("ruledSurface", value->ruledSurface));
            fields.push_back(boolField("virtualGuide", value->virtualGuide));
            fields.push_back(intField("numCrossSections", value->numCrossSections));
            fields.push_back(intField("numGuideCurves", value->numGuideCurves));
            fields.push_back(handleField("pathCurveHandle", value->pathCurveHandle));
            appendVariantFields(fields, "dxfReferenceData", value->dxfReferenceData);
        } else if (const auto* value = dynamic_cast<const DRW_NurbsSurface*>(&surface)) {
            fields.push_back(intField("short170", value->short170));
            fields.push_back(boolField("cvHullDisplay", value->cvHullDisplay));
            fields.push_back(pointField("uvec1", value->uvec1));
            fields.push_back(pointField("vvec1", value->vvec1));
            fields.push_back(pointField("uvec2", value->uvec2));
            fields.push_back(pointField("vvec2", value->vvec2));
        }
    }

    template <typename T>
    void addLineLike(const std::string& callback, const std::string& recordClass,
                     const T& d) {
        std::vector<Field> fields = entityFields(d, recordClass, recordClass);
        fields.push_back(pointField("start", d.basePoint));
        fields.push_back(pointField("direction", d.secPoint));
        addEntityRecord(callback, recordClass, fields, d, false);
    }

    void addOwnerEdges(RecordRow& record, std::uint32_t handle,
                       std::uint32_t ownerHandle) {
        if (handle != DRW::NoHandle) {
            record.sourceHandle = hexHandle(handle);
            for (NodeRow& node : nodes) {
                if (node.recordId == record.id) {
                    node.handle = hexHandle(handle);
                    break;
                }
            }
            addEdge("handleReference", "node:" + record.id,
                    ensureHandleNode(handle));
        }
        if (ownerHandle != DRW::NoHandle) {
            record.ownerHandle = hexHandle(ownerHandle);
            const std::string owner = ensureHandleNode(ownerHandle);
            addEdge("owner", "node:" + record.id, owner);
        }
    }

    std::string ensureHandleNode(std::uint32_t handle) {
        const std::string id = "node:handle:" + hexHandle(handle);
        if (nodeIds_.insert(std::make_pair(id, true)).second)
            nodes.push_back(NodeRow{id, "handle", std::string(), hexHandle(handle)});
        return id;
    }

    std::string nodeId(const std::string& recordOrNode) const {
        return recordOrNode.compare(0, 5, "node:") == 0
            ? recordOrNode : "node:" + recordOrNode;
    }

    void addEdge(const std::string& kind, const std::string& from,
                 const std::string& to) {
        edges.push_back(EdgeRow{indexedId("edge", edges.size()), kind, from, to,
                                "observed"});
    }

    std::string addCarrier(const std::string& source, const void* bytes,
                           std::size_t size, const std::string& disposition,
                           const std::string& recordId) {
        const std::string id = indexedId("carrier", carriers.size());
        static const std::uint8_t empty = 0;
        std::string sourceHandle;
        for (const RecordRow& record : records) {
            if (record.id == recordId) {
                sourceHandle = record.sourceHandle;
                break;
            }
        }
        const std::string sourcePath = recordId.empty()
            ? "/opaqueCarriers/" + pointerSegment(source)
            : "/records/" + pointerSegment(recordId) + "/" + pointerSegment(source);
        carriers.push_back(CarrierRow{id, sourcePath, size,
            sha256(size == 0 ? static_cast<const void*>(&empty) : bytes, size),
            disposition, recordId, sourceHandle});
        return id;
    }

    void addUnsupported(const std::string& kind, const std::string& source,
                        const std::string& recordId, const std::string& carrierId,
                        const std::string& diagnosticId,
                        const std::string& disposition) {
        const std::string reason = disposition == "excluded"
            ? "adapterFieldCoverageExcluded" : "opaqueBytesPreserved";
        const std::string sourcePath = !recordId.empty()
            ? "/records/" + pointerSegment(recordId) + "/" + pointerSegment(source)
            : (!carrierId.empty()
                ? "/opaqueCarriers/" + pointerSegment(carrierId) + "/" +
                    pointerSegment(source)
                : "/unsupportedContent/" + pointerSegment(source));
        unsupported.push_back(UnsupportedRow{indexedId("unsupported", unsupported.size()),
            kind, sourcePath, recordId, carrierId, diagnosticId, disposition, reason});
    }

    void addExcluded(const std::string& recordId, const std::string& source) {
        addUnsupported("semanticFields", source, recordId, std::string(),
                       std::string(), "excluded");
    }

    void addDiagnostic(const std::string& severity, const std::string& stage,
                       const std::string& code,
                       const std::string& path, const std::string& message) {
        const std::size_t index = diagnostics.size();
        diagnostics.push_back(DiagnosticRow{indexedId("diagnostic", index), index,
            severity, stage, code, path, sha256(message)});
    }

    void addNullDiagnostic(const std::string& callback) {
        addCallback(callback);
        addDiagnostic("error", "callback", "null-callback-payload-1", "/callbacks",
                      callback + " received a null payload");
    }

    static std::string variantValue(const DRW_Variant& value) {
        std::ostringstream out;
        out.imbue(std::locale::classic());
        out << value.code() << ':' << static_cast<int>(value.type()) << ':';
        switch (value.type()) {
        case DRW_Variant::STRING: out << value.c_str(); break;
        case DRW_Variant::INTEGER: out << value.i_val(); break;
        case DRW_Variant::INTEGER64: out << value.i64_val(); break;
        case DRW_Variant::DOUBLE: out << number(value.d_val()); break;
        case DRW_Variant::COORD:
            if (value.coord() != nullptr)
                out << number(value.coord()->x) << ',' << number(value.coord()->y)
                    << ',' << number(value.coord()->z);
            break;
        case DRW_Variant::BINARY:
            if (value.binary() != nullptr) {
                out << value.binary()->size() << ':';
                for (std::uint8_t byte : *value.binary())
                    out << std::hex << std::setw(2) << std::setfill('0')
                        << static_cast<unsigned>(byte);
            }
            break;
        case DRW_Variant::INVALID: out << "invalid"; break;
        }
        return out.str();
    }

    static std::string pointerSegment(const std::string& value) {
        std::string result;
        for (char ch : value) {
            if (ch == '~') result += "~0";
            else if (ch == '/') result += "~1";
            else result.push_back(ch);
        }
        return result;
    }

    static std::string serializeVariants(const std::vector<DRW_Variant>& values) {
        std::string result;
        for (const DRW_Variant& value : values) {
            const std::string encoded = variantValue(value);
            appendLengthFramed(result, encoded);
        }
        return result;
    }

    void addRawDxf(const std::string& callback, const std::string& source,
                   const DRW_RawDxfObject& d) {
        std::vector<Field> fields;
        fields.push_back(stringField("recordClass", d.name));
        fields.push_back(stringField("entity", d.name));
        appendIdentityHandleFields(fields, d.handle, d.parentHandle);
        const std::size_t recordIndex = addRecord(callback, "unsupported", d.name, fields);
        addOwnerEdges(records[recordIndex], d.handle, d.parentHandle);
        const std::string bytes = serializeVariants(d.groups);
        const std::string carrierId = addCarrier(source, bytes.data(), bytes.size(),
                                                 "preservedCanonical",
                                                 records[recordIndex].id);
        callbacks[records[recordIndex].callbackOrdinal].carrierIds.push_back(carrierId);
        addUnsupported("opaqueRecord", "dxf", records[recordIndex].id,
                       carrierId, std::string(), "preservedCanonical");
    }

    std::string facade_;
    std::string direction_;
    std::string currentBlockId_;
    std::map<std::string, bool> nodeIds_;
    dxfRW* dxfWriter_ = nullptr;
    dwgRW* dwgWriter_ = nullptr;
    bool writeRecipeSucceeded_ = true;
    bool collectMeshFallbackPolylines_ = false;
    bool collect3DFaceFallbackLines_ = false;
    bool collectTraceFallbackLines_ = false;
    bool threeDConsumerProbe_ = false;
    bool nestedMTextAttributeProbe_ = false;
    bool planeSurfaceInlinePayloadProbe_ = false;
    bool modelerCarrierProbe_ = false;
    bool partialDwgReadbackControl_ = false;
    bool opaqueDwgReadbackControl_ = false;
    DRW_UnsupportedObject opaqueDwgReadbackObject_;
};
}
