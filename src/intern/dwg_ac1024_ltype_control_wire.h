// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef DWG_AC1024_LTYPE_CONTROL_WIRE_H
#define DWG_AC1024_LTYPE_CONTROL_WIRE_H

#include "dwg_fixed_handles.h"
#include "dwgobjectframe.h"
#include "dx_raster_dwg_wire.h"
#include <cstdint>
#include <utility>

// A private physical observer for one bounded AC1024 generated control and
// its immediately following LTYPE frame. This proves neither the semantic
// names of the final two slots nor eligibility for output.
namespace dwg_ac1024_ltype_control_wire {
struct Proof {
    std::uint64_t nextOffset{0u};
    DwgObjectFrame control;
};

inline bool inspect(dwgBuffer& source, DRW::Version version,
                    std::uint64_t offset, Proof& out) {
    out = {};
    if (version != DRW::AC1024) return false;
    auto probe = source.forkIndependent();
    const auto hasBodySize = [&](std::uint64_t at, std::int32_t size) {
        auto header = source.forkIndependent();
        return header.setPosition(at) && header.getModularShort() == size && header.isGood();
    };
    DwgObjectFrame frame;
    // Check sizes on a separate cursor before readAt allocates frame bodies.
    if (!hasBodySize(offset, 14) || !frame.readAt(probe, version, offset) || frame.body().size() != 14u
        || frame.objectDataBitSize() != 42u || frame.handleStreamBitSize() != 70u)
        return false;
    const auto nextOffset = probe.getPosition();
    using dx_raster_wire::detail::Bits;
    using dx_raster_wire::detail::handle;
    Bits data{frame.body().data(), 0u, 42u};
    if (data.take(2u) != 0u || data.take(8u) != DRW::DwgLTypeControlObjectType)
        return false;
    const auto self = handle(data, 0u, 0u, true);
    if (!data.good || self.length != 1u || self.value != DRW::DwgLtypeControlHandle
        || data.pos != 26u || data.shortValue() != 0u || data.pos != 28u
        || data.longValue() != 0u || data.pos != 30u || data.take(1u) != 0u
        || data.longValue() != 1u || data.pos != 41u || data.take(1u) != 0u
        || !data.good || data.pos != data.end)
        return false;
    Bits refs{frame.body().data(), 42u, 112u};
    const auto token = [&](std::uint8_t role, std::uint8_t size, std::uint32_t target) {
        const auto value = handle(refs, role, DRW::DwgLtypeControlHandle);
        return refs.good && value.role == role && value.length == size && value.value == target;
    };
    if (!token(DRW::DwgSoftPointer, 0u, 0u)
        || !token(DRW::DwgHardOwnership, 0u, 0u)
        || !token(DRW::DwgSoftOwnership, 1u, DRW::DwgLtypeContinuousHandle)
        || !token(DRW::DwgHardOwnership, 1u, DRW::DwgLtypeByLayerHandle)
        || !token(DRW::DwgHardOwnership, 1u, DRW::DwgLtypeByBlockHandle)
        || refs.take(6u) != 0u || !refs.good || refs.pos != refs.end)
        return false;

    // The selected next physical object is the fixed LTYPE at 0x0F. Bind
    // its type and self identity in addition to validating its frame CRC.
    DwgObjectFrame following;
    if (!hasBodySize(nextOffset, 29) || !following.readAt(probe, version, nextOffset)
        || following.body().size() != 29u || following.objectDataBitSize() != 208u
        || following.handleStreamBitSize() != 24u)
        return false;
    Bits next{following.body().data(), 0u, following.objectDataBitSize()};
    if (next.take(2u) != 0u || next.take(8u) != DRW::DwgLTypeObjectType)
        return false;
    const auto nextSelf = handle(next, 0u, 0u, true);
    if (!next.good || nextSelf.length != 1u || nextSelf.value != DRW::DwgLtypeByBlockHandle)
        return false;
    out.nextOffset = nextOffset;
    out.control = std::move(frame);
    return true;
}
} // namespace dwg_ac1024_ltype_control_wire
#endif
