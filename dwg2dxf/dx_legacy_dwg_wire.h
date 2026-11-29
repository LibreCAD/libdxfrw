// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef DX_LEGACY_DWG_WIRE_H
#define DX_LEGACY_DWG_WIRE_H

#include "drw_objects.h"
#include "dx_raster_dwg_wire.h"
#include "intern/drw_textcodec.h"
#include "intern/dxfparserlimits.h"
#include "intern/dwgutil.h"
#include <algorithm>
#include <charconv>
#include <cstdint>
#include <cmath>
#include <cstring>
#include <limits>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Shared bounded R13/R14 object framing and dictionary observer. Callers
// must additionally bind import identity, the complete graph and output.
// ODA v5.4.1 sections 20.1 and 20.4.44; only R14 has the extra dictionary RC.
namespace dx_legacy_dwg_wire {
using dx_raster_wire::detail::Bits;
using dx_raster_wire::detail::handle;
inline bool supported(DRW::Version version) noexcept {
    return version == DRW::AC1012 || version == DRW::AC1014;
}

// ODA-produced R13 dictionaries can carry hard ownership in ACAD EED even
// though the plain R13 dictionary body has no corresponding flag. Until this
// producer-specific marker has an independently qualified projection, refuse
// ambiguous or nonzero values rather than emitting a contradictory flag 0.
inline bool r13OwnershipMarkerSafe(const DRW_Dictionary& dictionary) noexcept {
    const auto equalsAscii = [](const std::string& text, std::string_view expected) noexcept {
        return text.size() == expected.size()
            && std::equal(text.begin(), text.end(), expected.begin(),
                [](unsigned char a, unsigned char b) {
                    if (a >= 'a' && a <= 'z') a = static_cast<unsigned char>(a - ('a' - 'A'));
                    if (b >= 'a' && b <= 'z') b = static_cast<unsigned char>(b - ('a' - 'A'));
                    return a == b;
                });
    };
    bool acad = false;
    bool seen = false;
    for (std::size_t i = 0; i < dictionary.extData.size(); ++i) {
        const auto* item = dictionary.extData[i];
        if (!item) return false;
        if (item->code() == 1001) {
            acad = item->type() == DRW_Variant::STRING && item->content.s
                && equalsAscii(*item->content.s, "ACAD");
        } else if (acad && item->code() == 1000
                   && item->type() == DRW_Variant::STRING && item->content.s
                   && equalsAscii(*item->content.s, "TREAT_AS_HARD")) {
            if (seen || i + 1u == dictionary.extData.size()) return false;
            seen = true;
            const auto* value = dictionary.extData[i + 1u];
            if (!value || value->code() != 1070
                || value->type() != DRW_Variant::INTEGER
                || value->i_val() != 0 || dictionary.hardOwner != 0)
                return false;
        }
    }
    return true;
}

inline bool text(Bits& bits, std::string_view expected) noexcept {
    const auto length = bits.shortValue();
    if (length != expected.size() && length != expected.size() + 1u) return false;
    for (unsigned char c : expected)
        if (bits.take(8u) != c) return false;
    if (length != expected.size() && bits.take(8u) != 0u) return false;
    return bits.good;
}

// DWG object alignment bits have no specified value. Still require that the
// complete remaining suffix is just the final, bounded byte alignment.
inline bool padding(Bits& bits) noexcept {
    return bits.good && bits.pos <= bits.end && bits.end - bits.pos < 8u
        && bits.skip(bits.end - bits.pos);
}

inline bool bitDouble(Bits& bits, double expected) noexcept {
    const auto tag = bits.take(2u);
    double value = 0.0;
    if (tag == 0u) {
        const auto raw = bits.little(8u);
        static_assert(sizeof value == sizeof raw, "DWG doubles must be 64-bit");
        std::memcpy(&value, &raw, sizeof value);
    } else if (tag == 1u) value = 1.0;
    else if (tag != 2u) return false;
    return bits.good && std::isfinite(value) && value == expected
        && (value != 0.0 || !std::signbit(value));
}

inline bool reference(Bits& bits, unsigned role, std::uint32_t base,
                      std::uint32_t expected, bool own = false) noexcept {
    const auto h = handle(bits, role, base, own);
    return bits.good && h.value == expected && (expected != 0u || h.role == role);
}

inline bool absoluteReference(Bits& bits, unsigned role, std::uint32_t base,
                               std::uint32_t expected) noexcept {
    const auto h = handle(bits, role, base);
    return bits.good && h.role == role && h.value == expected;
}

// Object-data size precedes the self handle in R2000, but follows EED in
// R13/R14. The caller supplies the EED observer and validates object fields
// before comparing its final position with bodyEnd.
template<class EedObserver>
bool frameStart(Bits& bits, DRW::Version version, std::uint32_t type,
                std::uint32_t id, std::size_t reactors,
                EedObserver observeEed, std::uint32_t& bodyEnd) noexcept {
    if (!supported(version) && version != DRW::AC1015) return false;
    if (bits.shortValue() != type) return false;
    const auto earlyEnd = version == DRW::AC1015 ? bits.little(4u) : 0u;
    if (!reference(bits, 0u, 0u, id, true) || !observeEed(bits)) return false;
    bodyEnd = version == DRW::AC1015 ? earlyEnd
                                     : static_cast<std::uint32_t>(bits.little(4u));
    return bits.longValue() == reactors && bits.good
        && bodyEnd >= bits.pos && bodyEnd <= bits.end;
}

// These versions store the owner as a soft pointer (including relative soft
// pointer encodings), reactors as absolute soft pointers, and the extension
// dictionary as a hard-owner handle, including a typed null.
template<class Reactors>
bool commonTail(Bits& bits, std::uint32_t id, std::uint32_t owner,
                const Reactors& reactors, std::uint32_t xdictionary) noexcept {
    if (!reference(bits, 4u, id, owner)) return false;
    for (const auto reactor : reactors)
        if (!absoluteReference(bits, 4u, id, reactor)) return false;
    return reference(bits, 3u, id, xdictionary);
}

inline bool metadata(const DRW_UnsupportedObject& raw, std::uint32_t id,
                     int type, std::size_t size,
                     std::uint32_t xdictionary = 0u) noexcept {
    return supported(raw.m_version) && raw.m_handle == id
        && raw.m_objectType == type && !raw.m_isEntity
        && raw.m_objectSize == size && raw.m_rawBytes.size() == size
        && raw.m_bodyBitSize == 0u && raw.m_commonHandleDataValidated
        && drwDwgCommonLinkEvidenceValidated(raw.m_commonLinkEvidence)
        && !raw.m_hasDataStorage && raw.m_xDictHandle == xdictionary;
}

// Source framing only: this does not qualify decoded text or output. Callers
// must bind APPIDs to unchanged records, independently justify the codepage
// interpretation, and check import text issues, semantics, graph and output.
// Nondefault extension and R14-byte expectations are source-only; target,
// reciprocal graph and byte semantics remain the caller's responsibility.
// String bytes are ASCII or the observed codepage-45 UTF-8 profile; integer
// support includes balanced 1002 groups, binary chunks, finite 3D points and reals, and signed
// 1070/1071 integers; handle targets require separate output graph closure.
struct NoLayerSource {
    bool operator()(std::uint64_t, const std::string&) const noexcept { return false; }
};
struct DictionarySourceProfile {
    std::uint32_t xdictionary{0u};
    std::uint8_t r14Byte{0u};
};
template<class AppIdSource, class CodepageSource, class LayerSource = NoLayerSource>
bool observeDictionaryEed(const DRW_UnsupportedObject& raw,
                       const DRW_Dictionary& model, bool nod,
                       AppIdSource appIdSource, CodepageSource codepageSource,
                       bool mlineOwner = false,
                       DRW::DwgEedLayerByteOrder order = DRW::DwgEedLayerByteOrder::LegacyLittleEndian,
                       LayerSource layerSource = {},
                       DictionarySourceProfile profile = {}) noexcept {
    static_assert(noexcept(layerSource(std::uint64_t{}, std::declval<const std::string&>())),
                  "LAYER verifier must not throw");
    static_assert(noexcept(appIdSource(std::uint32_t{}, std::declval<const std::string&>())),
                  "APPID verifier must not throw");
    static_assert(noexcept(codepageSource(std::uint16_t{}, std::uint16_t{})),
                  "EED codepage verifier must not throw");
    if ((nod && mlineOwner) || profile.r14Byte > 1u
        || (raw.m_version != DRW::AC1014 && profile.r14Byte != 0u)) return false;
    const auto id = model.handle;
    const auto size = raw.m_rawBytes.size();
    const auto count = model.m_entries.size();
    if (!metadata(raw, id, 42u, size, profile.xdictionary) || raw.m_isCustomClass
        || raw.m_hasClassDefinition || model.tType != DRW::DICTIONARY
        || id == 0u || size > UINT32_MAX / 8u || count > 64u
        || raw.m_parentHandle != model.parentHandle
        || raw.m_numReactors != model.reactorCount()
        || raw.m_reactorHandles != model.reactorHandles
        || !model.name.empty() || model.flags != 0u || model.hardOwner != profile.r14Byte
        || model.cloning != 0 || !model.hasCompleteDwgEntries()
        || !model.hasDwgCommonLinkTail() || model.countCap
        || model.xDictHandle != profile.xdictionary || model.hasDataStorageBinaryData()
        || !model.appData.empty() || model.extData.size() > 256u
        || (!model.extData.empty() && size > 4096u)
        || !model.pendingAppIdResolutions.empty()
        || !model.pendingLayerRefResolutions.empty()
        || model.reactorCount() < 0
        || model.reactorHandles.size() != static_cast<std::size_t>(model.reactorCount())
        || (nod && (model.parentHandle != 0u || !model.reactorHandles.empty()))) return false;
    for (const auto& entry : model.m_entries)
        if (entry.m_name.empty() || entry.m_handle == 0u
            || entry.m_dxfHandleCode != DRW_Dictionary::Entry::DxfHandleCode::Unspecified
            || !std::all_of(entry.m_name.begin(), entry.m_name.end(),
                            [](unsigned char c) { return c > 0u && c < 128u; })) return false;
    Bits bits{raw.m_rawBytes.data(), 0u, static_cast<std::uint32_t>(size * 8u)};
    dx_raster_wire::Proof eedProof;
    std::size_t groupDepth = 0u;
    const auto visit = [&](const dx_raster_wire::EedToken& token) noexcept {
        if (token.index >= model.extData.size()) return false;
        const auto* value = model.extData[token.index];
        if (!value || value->code() != static_cast<int>(token.code)) return false;
        if (token.code == 1001u)
            return groupDepth == 0u && token.role == 5u && token.value != 0u
                && token.value <= (std::numeric_limits<std::uint32_t>::max)()
                && value->type() == DRW_Variant::STRING && value->content.s
                && appIdSource(static_cast<std::uint32_t>(token.value), *value->content.s);
        if (token.code == 1002u && value->type() == DRW_Variant::STRING && value->content.s) {
            if (token.value == 0u && *value->content.s == "{") {
                if (groupDepth >= static_cast<std::size_t>(DRW::kMaxDxfApplicationGroupNesting)) return false;
                ++groupDepth;
                return true;
            }
            if (token.value == 1u && *value->content.s == "}" && groupDepth != 0u) {
                --groupDepth;
                return true;
            }
            return false;
        }
        if (token.code == 1000u) {
            if (value->type() != DRW_Variant::STRING || !value->content.s
                || token.value != value->content.s->size()
                || !codepageSource(token.codePageBE, token.codePageLE)) return false;
            Bits textBits{raw.m_rawBytes.data(), token.valueSpan.begin, token.valueSpan.end};
            if (textBits.take(8u) != value->content.s->size() || !textBits.skip(16u)) return false;
            bool nonAscii = false;
            for (unsigned char c : *value->content.s) {
                if (c == 0u || textBits.take(8u) != c) return false;
                nonAscii = nonAscii || c > 0x7fu;
            }
            if (nonAscii && (token.codePageBE != 45u || token.codePageLE != 0x2d00u
                || !DRW_TextCodec::isUtf8ScalarText(*value->content.s))) return false;
            return textBits.good && textBits.pos == textBits.end;
        }
        if (token.code == 1003u && value->type() == DRW_Variant::STRING
            && value->content.s && value->isLayerRef()
            && !value->activeDwgLayerReference()
            && value->rawDwgLayerReference() == token.value) {
            const auto target = dwgEed::layerHandle(token.value, order);
            return target != 0u && target <= (std::numeric_limits<std::uint32_t>::max)()
                && layerSource(target, *value->content.s);
        }
        if (token.code == 1004u && value->type() == DRW_Variant::BINARY && value->binary()) {
            const auto& bytes = *value->binary();
            if (bytes.size() != token.value) return false;
            Bits payload{raw.m_rawBytes.data(), token.valueSpan.begin, token.valueSpan.end};
            if (payload.take(8u) != bytes.size()) return false;
            for (const auto byte : bytes)
                if (payload.take(8u) != byte) return false;
            return payload.good && payload.pos == payload.end;
        }
        if (token.code == 1005u && value->type() == DRW_Variant::STRING && value->content.s) {
            const auto& text = *value->content.s;
            std::uint64_t target = 0u;
            const auto parsed = std::from_chars(text.data(), text.data() + text.size(), target, 16);
            return !text.empty() && parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size()
                && target != 0u && target <= (std::numeric_limits<std::uint32_t>::max)()
                && target == token.value;
        }
        if (token.code >= 1010u && token.code <= 1013u
            && value->type() == DRW_Variant::COORD && value->coord()) {
            const auto& point = *value->coord();
            const double components[] = {point.x, point.y, point.z};
            Bits pointBits{raw.m_rawBytes.data(), token.valueSpan.begin, token.valueSpan.end};
            for (const double component : components) {
                if (!std::isfinite(component)) return false;
                std::uint64_t expected = 0u;
                static_assert(sizeof expected == sizeof component, "DWG doubles must be 64-bit");
                std::memcpy(&expected, &component, sizeof expected);
                if (pointBits.little(8u) != expected) return false;
            }
            return pointBits.good && pointBits.pos == pointBits.end;
        }
        if (token.code >= 1040u && token.code <= 1042u
            && value->type() == DRW_Variant::DOUBLE && std::isfinite(value->d_val())) {
            static_assert(sizeof(double) == sizeof(std::uint64_t), "DWG doubles must be 64-bit");
            std::uint64_t expected = 0u;
            const double number = value->d_val();
            std::memcpy(&expected, &number, sizeof expected);
            Bits realBits{raw.m_rawBytes.data(), token.valueSpan.begin, token.valueSpan.end};
            const auto actual = realBits.little(8u);
            return realBits.good && realBits.pos == realBits.end && actual == expected;
        }
        if (token.code == 1070u && value->type() == DRW_Variant::INTEGER) {
            const auto number = value->i_val();
            return number >= -32768 && number <= 32767
                && token.value == static_cast<std::uint16_t>(number);
        }
        if (token.code == 1071u && value->type() == DRW_Variant::INTEGER)
            return token.value == static_cast<std::uint32_t>(value->i_val());
        return false;
    };
    const unsigned revision = raw.m_version == DRW::AC1012 ? 13u : 14u;
    std::uint32_t bodyEnd = 0u;
    const auto observeEed = [&](Bits& source) noexcept {
        return dx_raster_wire::detail::eed(source, revision, eedProof, visit)
                == dx_raster_wire::Status::Proven
            && eedProof.eedVariants == model.extData.size() && groupDepth == 0u;
    };
    if (!frameStart(bits, raw.m_version, 42u, id, model.reactorHandles.size(),
                    observeEed, bodyEnd) || bits.longValue() != count
        || (raw.m_version == DRW::AC1014 && bits.take(8u) != profile.r14Byte)) return false;
    for (const auto& entry : model.m_entries)
        if (!text(bits, entry.m_name)) return false;
    if (bits.pos != bodyEnd || !commonTail(bits, id, model.parentHandle,
                                           model.reactorHandles, profile.xdictionary)) return false;
    for (const auto& entry : model.m_entries)
        if (!reference(bits, 2u, id, entry.m_handle)) return false;
    return padding(bits);
}

inline bool dictionary(const DRW_UnsupportedObject& raw,
                       const DRW_Dictionary& model, bool nod,
                       bool mlineOwner = false) noexcept {
    if (!model.extData.empty()) return false;
    return observeDictionaryEed(raw, model, nod,
        [](std::uint32_t, const std::string&) noexcept { return false; },
        [](std::uint16_t, std::uint16_t) noexcept { return false; }, mlineOwner);
}

// Selected R13/R14 ASCII DICTIONARYVAR source only. Caller binds the class,
// dictionary entry, value meaning, source generation and output separately.
inline bool dictionaryVariable(const DRW_UnsupportedObject& raw,
                               const DRW_DictionaryVar& model) noexcept {
    const auto size = raw.m_rawBytes.size();
    const bool common = drwDwgCommonLinkEvidenceValidated(raw.m_commonLinkEvidence);
    if (raw.m_objectType < 500 || raw.m_objectType > std::numeric_limits<std::uint16_t>::max()
        || !supported(raw.m_version) || raw.m_handle != model.handle || raw.m_isEntity
        || raw.m_objectSize != size || size > 4096u || raw.m_bodyBitSize != 0u || raw.m_hasDataStorage
        || raw.m_commonHandleDataValidated != common
        || (!common && raw.m_commonLinkEvidence != DRW_DwgCommonLinkEvidence::Unknown)
        || (common && (!metadata(raw, model.handle, raw.m_objectType, size)
            || raw.m_parentHandle != model.parentHandle || raw.m_numReactors != 1
            || raw.m_reactorHandles != model.reactorHandles))
        || !raw.m_isCustomClass || !raw.m_hasClassDefinition || raw.m_recordName != "DICTIONARYVAR"
        || raw.m_className != "AcDbDictionaryVar"
        || model.tType != DRW::DICTIONARYVAR || !model.handle || model.handle == DRW::NoHandle
        || !model.parentHandle || model.parentHandle == DRW::NoHandle || model.parentHandle == model.handle
        || !model.name.empty() || model.flags != 0u || model.m_schema != 0
        || model.m_value.empty() || model.m_value.size() > 255u
        || !std::all_of(model.m_value.begin(), model.m_value.end(),
                        [](unsigned char c) { return c > 0u && c < 128u; })
        || model.reactorCount() != 1 || model.reactorHandles.size() != 1u
        || model.reactorHandles[0] != model.parentHandle || model.xDictHandle != 0u
        || !model.hasDwgCommonLinkTail() || model.hasDataStorageBinaryData()
        || !model.appData.empty() || !model.extData.empty()
        || !model.pendingAppIdResolutions.empty() || !model.pendingLayerRefResolutions.empty()) return false;
    Bits bits{raw.m_rawBytes.data(), 0u, static_cast<std::uint32_t>(size * 8u)};
    std::uint32_t end = 0u;
    return frameStart(bits, raw.m_version, static_cast<std::uint32_t>(raw.m_objectType),
        model.handle, 1u, [](Bits& source) noexcept { return source.shortValue() == 0u && source.good; }, end)
        && bits.take(8u) == 0u && text(bits, model.m_value) && bits.pos == end
        && commonTail(bits, model.handle, model.parentHandle, model.reactorHandles, 0u) && padding(bits);
}

template<class TableRecord>
bool symbolResourceBase(DRW::Version version, const std::vector<std::uint8_t>& bytes,
                        const TableRecord& model) noexcept {
    return supported(version) && !bytes.empty() && bytes.size() <= 4096u
        && model.handle != 0u && model.handle != DRW::NoHandle && model.flags == 64
        && model.parentHandle != 0u && model.parentHandle != DRW::NoHandle
        && model.parentHandle != model.handle && model.xDictHandle != 0u && model.xDictHandle != DRW::NoHandle
        && model.reactorCount() == 0 && model.reactorHandles.empty() && model.extData.empty()
        && model.appData.empty() && !model.hasDataStorageBinaryData()
        && model.pendingAppIdResolutions.empty() && model.pendingLayerRefResolutions.empty()
        && model.xrefBlockHandle.ref64 == 0u && model.xrefBlockHandle.ref == 0u;
}

template<class TableRecord>
bool symbolResourcePrefix(Bits& bits, DRW::Version version, std::uint32_t type,
                          const TableRecord& model, std::uint32_t& end) noexcept {
    return frameStart(bits, version, type, model.handle, 0u, [](Bits& source) noexcept {
        return source.shortValue() == 0u && source.good;
    }, end) && text(bits, model.name) && bits.take(1u) == 1u
        && bits.shortValue() == 0u && bits.take(1u) == 0u;
}

// Selected ODA R13/R14 one-member control profiles. LTYPE phantom order is
// the observed BYBLOCK/BYLAYER order, not a general normative assertion.
inline bool symbolControl(DRW::Version version, const std::vector<std::uint8_t>& bytes,
                          std::uint32_t type, std::uint32_t self, std::uint32_t member,
                          std::uint32_t byBlock = 0u, std::uint32_t byLayer = 0u) noexcept {
    if (!supported(version) || bytes.empty() || bytes.size() > 4096u
        || (type != 52u && type != 56u) || !self || !member
        || self == DRW::NoHandle || member == DRW::NoHandle || self == member
        || (type == 52u && (byBlock || byLayer))
        || (type == 56u && (!byBlock || !byLayer || byBlock == DRW::NoHandle
            || byLayer == DRW::NoHandle || byBlock == byLayer
            || byBlock == self || byLayer == self || byBlock == member || byLayer == member))) return false;
    Bits bits{bytes.data(), 0u, static_cast<std::uint32_t>(bytes.size() * 8u)};
    std::uint32_t end = 0u;
    if (!frameStart(bits, version, type, self, 0u, [](Bits& source) noexcept {
            return source.shortValue() == 0u && source.good;
        }, end) || bits.longValue() != 1u || bits.pos != end
        || !absoluteReference(bits, 4u, self, 0u) || !absoluteReference(bits, 3u, self, 0u)
        || !absoluteReference(bits, 2u, self, member)) return false;
    if (type == 56u && (!absoluteReference(bits, 3u, self, byBlock)
                        || !absoluteReference(bits, 3u, self, byLayer))) return false;
    return padding(bits);
}

// ODA backsave STANDARD STYLE source profile; caller binds its reader ticket,
// control and extension targets, graph, source identity and output separately.
inline bool standardTextStyle(DRW::Version version, const std::vector<std::uint8_t>& bytes,
                              const DRW_Textstyle& model) noexcept {
    if (!symbolResourceBase(version, bytes, model) || model.tType != DRW::STYLE
        || model.name != "STANDARD"
        || model.height != 0.0 || std::signbit(model.height) || model.width != 1.0
        || model.oblique != 0.0 || std::signbit(model.oblique)
        || model.genFlag != 0 || model.fontFamily != 0 || model.lastHeight != 2.5
        || model.font != "txt" || !model.bigFont.empty()) return false;
    Bits bits{bytes.data(), 0u, static_cast<std::uint32_t>(bytes.size() * 8u)};
    std::uint32_t end = 0u;
    if (!symbolResourcePrefix(bits, version, 53u, model, end)
        || bits.take(1u) != 0u || bits.take(1u) != 0u
        || !bitDouble(bits, model.height) || !bitDouble(bits, model.width)
        || !bitDouble(bits, model.oblique) || bits.take(8u) != static_cast<unsigned>(model.genFlag)
        || !bitDouble(bits, model.lastHeight) || !text(bits, model.font) || !text(bits, model.bigFont)
        || bits.pos != end || !commonTail(bits, model.handle, model.parentHandle,
                                          model.reactorHandles, model.xDictHandle)
        || !absoluteReference(bits, 5u, model.handle, 0u)) return false;
    return padding(bits);
}

// Selected legacy built-in LTYPE sources; control and extension targets
// still need independent graph and output qualification.
inline bool builtinLType(DRW::Version version, const std::vector<std::uint8_t>& bytes,
                         const DRW_LType& model) noexcept {
    if (!symbolResourceBase(version, bytes, model) || model.tType != DRW::LTYPE
        || (model.name != "BYBLOCK" && model.name != "BYLAYER" && model.name != "CONTINUOUS")
        || !model.desc.empty() || model.length != 0.0 || std::signbit(model.length)
        || model.alignment != 65 || model.size != 0
        || !model.path.empty() || !model.segments.empty() || !model.shapeHandles.empty()) return false;
    Bits bits{bytes.data(), 0u, static_cast<std::uint32_t>(bytes.size() * 8u)};
    std::uint32_t end = 0u;
    if (!symbolResourcePrefix(bits, version, 57u, model, end)
        || !text(bits, model.desc) || !bitDouble(bits, model.length)
        || bits.take(8u) != 65u || bits.take(8u) != 0u) return false;
    for (std::size_t i = 0; i < 256u; ++i)
        if (bits.take(8u) != 0u || !bits.good) return false;
    return bits.pos == end && commonTail(bits, model.handle, model.parentHandle,
                                        model.reactorHandles, model.xDictHandle)
        && absoluteReference(bits, 5u, model.handle, 0u) && padding(bits);
}

// Bounded R13/R14 custom XRECORD source profile: one ASCII group-1 value
// followed by one group-70 short, with no EED, reactors, object-id tail or
// extension dictionary. ODA v5.4.1 section 20.4.104 describes an RC string
// length; the RS length below is limited to the independently observed ODA and
// ACadRust producer profiles. Caller must bind the class, generation, graph,
// source-frame census and output separately.
inline bool xrecordTextShort(const DRW_UnsupportedObject& raw,
                             const DRW_XRecord& model) noexcept {
    const auto size = raw.m_rawBytes.size();
    if (!supported(raw.m_version) || raw.m_isEntity || !raw.m_isCustomClass
        || !raw.m_hasClassDefinition || raw.m_recordName != "XRECORD"
        || raw.m_className != "AcDbXrecord" || raw.m_objectType < 500
        || raw.m_objectType > std::numeric_limits<std::uint16_t>::max()
        || raw.m_handle != model.handle || raw.m_handle == 0u
        || raw.m_objectSize != size || size > 4096u || raw.m_bodyBitSize != 0u
        || raw.m_hasDataStorage || model.tType != DRW::XRECORD || model.parentHandle == 0u
        || model.parentHandle == DRW::NoHandle || model.xDictHandle != 0u
        || model.reactorCount() != 0 || !model.reactorHandles.empty()
        || !model.extData.empty() || !model.appData.empty() || !model.name.empty()
        || model.flags != 0u || model.hasDataStorageBinaryData()
        || !model.pendingAppIdResolutions.empty() || !model.pendingLayerRefResolutions.empty()
        || model.hasDwgCommonLinkTail() || model.m_cloning != 0 || model.m_rawDataValid
        || model.hasDwgRawDataSourceRecord() || !model.m_handleValues.empty()
        || model.m_values.size() != 2u || model.m_dataEntries.size() != 2u) return false;
    const auto matches = [](const std::vector<DRW_Variant>& values) {
        for (const auto& value : values)
            if (value.isLayerRef() || value.rawDwgLayerReference() || value.dwgCmColorValue())
                return false;
        return values[0].code() == 1 && values[0].type() == DRW_Variant::STRING
            && values[0].content.s != nullptr && values[0].content.s->size() <= 255u
            && std::all_of(values[0].content.s->begin(), values[0].content.s->end(),
                [](unsigned char c) { return c > 0u && c < 128u; })
            && values[1].code() == 70 && values[1].type() == DRW_Variant::INTEGER
            && values[1].i_val() >= -32768 && values[1].i_val() <= 32767;
    };
    if (!matches(model.m_values) || !matches(model.m_dataEntries)
        || *model.m_values[0].content.s != *model.m_dataEntries[0].content.s
        || model.m_values[1].i_val() != model.m_dataEntries[1].i_val()) return false;
    Bits bits{raw.m_rawBytes.data(), 0u, static_cast<std::uint32_t>(size * 8u)};
    std::uint32_t bodyEnd = 0u;
    if (!frameStart(bits, raw.m_version, static_cast<std::uint32_t>(raw.m_objectType),
            model.handle, 0u, [](Bits& source) noexcept {
                return source.shortValue() == 0u && source.good;
            }, bodyEnd)) return false;
    const auto dataBytes = bits.longValue();
    const auto start = bits.pos;
    const auto& textValue = *model.m_values[0].content.s;
    if (dataBytes != textValue.size() + 9u || bits.little(2u) != 1u
        || bits.little(2u) != textValue.size()) return false;
    const auto codepage = bits.take(8u);
    if (codepage != 30u && codepage != 45u) return false;
    for (const unsigned char c : textValue)
        if (bits.take(8u) != c) return false;
    if (bits.little(2u) != 70u
        || bits.little(2u) != static_cast<std::uint16_t>(model.m_values[1].i_val())
        || !bits.good || bits.pos != bodyEnd || bits.pos - start != dataBytes * 8u)
        return false;
    return commonTail(bits, model.handle, model.parentHandle, model.reactorHandles, 0u)
        && padding(bits);
}

// Selected ODA backsave EXTNAMES record. This observes the source frame and
// matching typed strings; it does not establish name or output semantics.
inline bool xrecordExtNames(const DRW_UnsupportedObject& raw,
                            const DRW_XRecord& model) noexcept {
    const auto size = raw.m_rawBytes.size();
    if (!supported(raw.m_version) || raw.m_isEntity || !raw.m_isCustomClass
        || !raw.m_hasClassDefinition || raw.m_recordName != "XRECORD"
        || raw.m_className != "AcDbXrecord" || raw.m_objectType < 500
        || raw.m_objectType > std::numeric_limits<std::uint16_t>::max()
        || raw.m_handle == 0u || raw.m_handle == DRW::NoHandle || raw.m_handle != model.handle
        || raw.m_objectSize != size || size > 4096u || raw.m_bodyBitSize != 0u
        || raw.m_hasDataStorage || model.tType != DRW::XRECORD
        || model.parentHandle == 0u || model.parentHandle == DRW::NoHandle || model.parentHandle == model.handle
        || model.xDictHandle != 0u || model.reactorCount() != 1
        || model.reactorHandles.size() != 1u || model.reactorHandles[0] != model.parentHandle
        || !model.extData.empty() || !model.appData.empty() || !model.name.empty()
        || model.flags != 0u || model.hasDataStorageBinaryData()
        || !model.pendingAppIdResolutions.empty() || !model.pendingLayerRefResolutions.empty()
        || model.m_cloning != 0 || model.m_rawDataValid || model.hasDwgRawDataSourceRecord() || !model.m_rawData.empty()
        || !model.m_handleValues.empty() || model.m_values.size() != 3u
        || model.m_dataEntries.size() != 3u) return false;
    const int codes[] = {102, 1, 2};
    std::size_t payload = 0u;
    for (std::size_t i = 0; i < 3u; ++i) {
        const auto& a = model.m_values[i];
        const auto& b = model.m_dataEntries[i];
        if (a.code() != codes[i] || b.code() != codes[i]
            || a.type() != DRW_Variant::STRING || b.type() != DRW_Variant::STRING
            || !a.content.s || !b.content.s || *a.content.s != *b.content.s
            || a.content.s->size() > 255u || a.isLayerRef() || b.isLayerRef()
            || a.rawDwgLayerReference() || b.rawDwgLayerReference()
            || a.dwgCmColorValue() || b.dwgCmColorValue()
            || !std::all_of(a.content.s->begin(), a.content.s->end(),
                [](unsigned char c) { return c > 0u && c < 128u; })) return false;
        payload += 5u + a.content.s->size();
    }
    if (*model.m_values[0].content.s != "EXTNAMES") return false;
    Bits bits{raw.m_rawBytes.data(), 0u, static_cast<std::uint32_t>(size * 8u)};
    std::uint32_t bodyEnd = 0u;
    if (!frameStart(bits, raw.m_version, static_cast<std::uint32_t>(raw.m_objectType),
            model.handle, 1u, [](Bits& source) noexcept {
                return source.shortValue() == 0u && source.good;
            }, bodyEnd) || bits.longValue() != payload) return false;
    for (std::size_t i = 0; i < 3u; ++i) {
        const auto& value = *model.m_values[i].content.s;
        if (bits.little(2u) != static_cast<unsigned>(codes[i])
            || bits.little(2u) != value.size() || bits.take(8u) != 45u) return false;
        for (const unsigned char c : value)
            if (bits.take(8u) != c) return false;
    }
    return bits.good && bits.pos == bodyEnd
        && commonTail(bits, model.handle, model.parentHandle, model.reactorHandles, 0u)
        && padding(bits);
}
} // namespace dx_legacy_dwg_wire
#endif
