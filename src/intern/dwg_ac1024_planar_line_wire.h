// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef DWG_AC1024_PLANAR_LINE_WIRE_H
#define DWG_AC1024_PLANAR_LINE_WIRE_H

#include "dx_raster_dwg_wire.h"
#include "dwg_fixed_handles.h"
#include "../drw_base.h"
#include <cmath>
#include <cstdint>
#include <cstring>

// Shared allocation-free observer for the narrow selected LINE writer shape.
// Strict field boundaries are optional so the writer retains its previous
// acceptance behavior; source proof requests the independently witnessed
// widths in addition to the value and aggregate-span checks.
namespace dwg_ac1024_planar_line_wire {
struct Geometry {
    double startX{0}, endX{0}, startY{0}, endY{0};
};

inline bool matches(dx_raster_wire::detail::Bits data,
                    dx_raster_wire::detail::Bits refs,
                    std::uint32_t currentHandle, bool strictWidths,
                    Geometry* geometry = nullptr,
                    bool implicitByLayer = false,
                    bool implicitContinuous = false,
                    bool xdictMissing = false,
                    std::uint32_t layerTarget = DRW::DwgLayer0Handle) noexcept {
    using dx_raster_wire::detail::handle;
    if (implicitByLayer && implicitContinuous) return false;
    const auto tag = data.take(2u);
    const auto type = tag == 0u ? data.take(8u) : 0u;
    const auto self = handle(data, 0u, 0u, true);
    const auto at = [&](std::uint32_t position) {
        return !strictWidths || data.pos == position;
    };
    if (!data.good || tag != 0u || type != 19u || self.length != 1u
        || self.value != currentHandle || currentHandle == DRW::NoHandle
        || !at(26u) || data.shortValue() != 0u || !at(28u)
        || data.take(1u) != 0u || data.take(2u) != 2u
        || data.longValue() != 0u || !at(33u)
        || data.take(1u) != (xdictMissing ? 1u : 0u) || data.shortValue() != 256u || !at(36u)
        || data.take(2u) != 1u || data.take(2u) != (implicitByLayer ? 0u : implicitContinuous ? 2u : 3u)
        || data.take(2u) != 0u || data.take(2u) != 0u
        || data.take(8u) != 0u || data.take(3u) != 0u
        || data.shortValue() != 0u || !at(57u) || data.take(8u) != 0x1du
        || data.pos != 65u || data.take(1u) != 1u)
        return false;
    const auto finiteDouble = [&data](double& value) {
        const std::uint64_t bits = data.little(8u);
        std::memcpy(&value, &bits, sizeof(value));
        return data.good && std::isfinite(value);
    };
    Geometry decoded;
    if (!finiteDouble(decoded.startX) || data.take(2u) != 3u
        || !finiteDouble(decoded.endX) || !finiteDouble(decoded.startY)
        || data.take(2u) != 3u || !finiteDouble(decoded.endY)
        || data.take(1u) != 1u || data.take(1u) != 1u
        || !data.good || data.pos != data.end)
        return false;
    if (xdictMissing && !implicitContinuous) return false;
    if (!xdictMissing) {
        const auto xdict = handle(refs, DRW::DwgHardOwnership, currentHandle);
        if (!refs.good || xdict.role != DRW::DwgHardOwnership || xdict.length != 0u)
            return false;
    }
    const auto layer = handle(refs, DRW::DwgHardPointer, currentHandle);
    if (!refs.good || !layerTarget || layerTarget > 0xffu
        || layer.role != DRW::DwgHardPointer || layer.length != 1u
        || layer.value != layerTarget) return false;
    if (!implicitByLayer && !implicitContinuous) {
        const auto ltype = handle(refs, DRW::DwgHardPointer, currentHandle);
        if (!refs.good || ltype.role != DRW::DwgHardPointer || ltype.length != 1u
            || ltype.value != DRW::DwgLtypeByLayerHandle)
            return false;
    }
    if (refs.pos != refs.end) return false;
    if (geometry) *geometry = decoded;
    return true;
}
} // namespace dwg_ac1024_planar_line_wire
#endif
