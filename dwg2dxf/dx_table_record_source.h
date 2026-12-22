// SPDX-License-Identifier: GPL-2.0-or-later
// Internal source comparison. The caller authenticates the whole read, census,
// raw/model callbacks and codec context and accounts for the work before use.
#pragma once
#include "intern/dxfwholesource.h"
#include "drw_interface.h"
#include "drw_objects.h"
#include <cstring>
#include <string_view>
#include <type_traits>

namespace dx_table_record_source {
using Whole = WholeSourceV2::Source;
using Field = WholeSourceV2::Field;
using Census = DRW_DxfIdentitySource;

inline bool marker(const Field& f, const DRW_DxfPhysicalRecordSpan& span) noexcept {
    return f.code == 0 && f.kind == DxfReadRecordView::Text && !f.ignored
        && !span.ignoredComment && f.ordinal == span.ordinal
        && f.begin == span.beginOffset && f.end == span.endOffset;
}

inline bool matchesGroup(const Whole& whole, const Field& f,
                         const DRW_Variant& value, std::string_view spelling) noexcept {
    if (f.code != value.code() || value.isLayerRef() || value.rawDwgLayerReference()
        || value.dwgCmColorValue() || (whole.binary() ? !spelling.empty() : whole.raw(f) != spelling))
        return false;
    switch (f.kind) {
    case DxfReadRecordView::Integer:
        return value.type() == DRW_Variant::INTEGER && value.i_val() == f.integer;
    case DxfReadRecordView::WideInteger:
        return value.type() == DRW_Variant::INTEGER64 && value.i64_val() == f.wide;
    case DxfReadRecordView::Real:
        return value.type() == DRW_Variant::DOUBLE
            && std::memcmp(&value.content.d, &f.real, sizeof(double)) == 0;
    case DxfReadRecordView::Text:
    case DxfReadRecordView::Binary:
        return value.type() == DRW_Variant::STRING && value.content.s
            && *value.content.s == whole.raw(f);
    }
    return false;
}

inline bool matches(const Whole& whole, const Census::Record& record,
                    const DRW_RawDxfObject& raw, DRW::Version version, std::string_view name) noexcept {
    if (whole.state() != WholeSourceV2::State::ThroughEof || whole.version() != version
        || raw.m_version != version || raw.name != name || raw.hasRawValues == whole.binary()
        || raw.groups.size() != raw.rawValues.size() || record.kind != Census::Kind::TableRecord
        || record.name != name || !record.marker.ordinal
        || record.endMarker.ordinal <= record.marker.ordinal
        || record.endMarker.ordinal > whole.fieldCount())
        return false;
    const auto open = whole.field(record.marker.ordinal - 1u);
    const auto end = whole.field(record.endMarker.ordinal - 1u);
    if (!whole.bounds(open) || !whole.bounds(end) || !marker(open, record.marker)
        || !marker(end, record.endMarker) || whole.value(open) != name)
        return false;
    std::size_t group = 0u, previousEnd = open.end;
    for (std::size_t i = open.ordinal; i < end.ordinal - 1u; ++i) {
        const auto f = whole.field(i);
        if (!whole.bounds(f) || f.ordinal != i + 1u || f.code == 0
            || f.begin != previousEnd || f.end <= f.begin)
            return false;
        previousEnd = f.end;
        if (f.ignored) {
            if (f.code != 999) return false;
            continue;
        }
        if (group >= raw.groups.size()
            || !matchesGroup(whole, f, raw.groups[group], raw.rawValues[group]))
            return false;
        ++group;
    }
    return group == raw.groups.size() && previousEnd == end.begin;
}

template<class Model>
struct MlineRelation {
    static constexpr bool layer = std::is_same_v<Model, DRW_Layer>;
    static_assert(layer || std::is_same_v<Model, DRW_LType>);
    static constexpr std::string_view name = layer ? "LAYER" : "LTYPE";
    enum class Result { Match, Refused, Limit };
    struct Limits { std::size_t fields = 4096u, groups = 4096u, work = 64u * 1024u * 1024u; };
    struct Proof { Result result = Result::Refused; std::size_t charged = 0u; };

    static Proof compare(const Whole& whole, const Census::Record& record,
                         const DRW_RawDxfObject& raw, Limits limits = {}) noexcept {
        // Precharge two byte comparisons per field (spelling and typed text)
        // plus the scalar, bounds, ordinal and container checks.
        std::size_t bytes = 0u, fields = 0u, total = 0u;
        if (whole.fieldCount() > limits.fields || raw.groups.size() > limits.groups
            || !WholeSourceV2::product(whole.peakBytes(), 2u, bytes)
            || !WholeSourceV2::product(whole.fieldCount(), 32u, fields)
            || !WholeSourceV2::sum(bytes, fields, total)
            || !WholeSourceV2::sum(total, 512u, total) || total > limits.work)
            return {Result::Limit, 0u};
        const bool match = matches(whole, record, raw, DRW::AC1027, name);
        return {match ? Result::Match : Result::Refused, total};
    }
};
} // namespace dx_table_record_source

using mline_layer_relation = dx_table_record_source::MlineRelation<DRW_Layer>;
using mline_ltype_relation = dx_table_record_source::MlineRelation<DRW_LType>;
