// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef DWG_AC1024_LTYPE_MEMBER_WIRE_H
#define DWG_AC1024_LTYPE_MEMBER_WIRE_H

#include "dwgobjectframe.h"
#include "drw_objects.h"
#include "dx_raster_dwg_wire.h"
#include <cmath>
#include <cstdint>

// Physical edge proof only, for the single ordinary-member AC1024 profile.
// The edge-only observer does not inspect the provider body. Special-slot
// meanings, map identity and output eligibility require separate evidence. Source offsets must come from an authenticated map.
namespace dwg_ac1024_ltype_member_wire {
struct Proof {
    std::uint32_t control{0u}, member{0u}, special1{0u}, special2{0u};
};
inline bool inspect(dwgBuffer& source, DRW::Version version,
                    std::uint64_t controlOffset, std::uint64_t memberOffset,
                    const Proof& expected, Proof& output) noexcept {
    const Proof required = expected;
    output = {};
    if (version != DRW::AC1024 || controlOffset == memberOffset) return false;
    try {
        auto header = source.forkIndependent();
        if (!header.setPosition(controlOffset) || header.getModularShort() != 13
            || !header.isGood()) return false;
        header = source.forkIndependent();
        if (!header.setPosition(memberOffset) || header.getModularShort() != 33
            || !header.isGood()) return false;
        auto probe = source.forkIndependent();
        DwgObjectFrame control, member;
        if (!control.readAt(probe, version, controlOffset)) return false;
        const auto controlEnd = probe.getPosition();
        if (!member.readAt(probe, version, memberOffset)) return false;
        const auto memberEnd = probe.getPosition();
        if ((controlOffset < memberEnd && memberOffset < controlEnd)
            || control.body().size() != 13u || control.objectDataBitSize() != 42u
            || member.body().size() != 33u || member.objectDataBitSize() != 240u)
            return false;
        using dx_raster_wire::detail::Bits;
        using dx_raster_wire::detail::handle;
        Bits data{control.body().data(), 0u, 42u};
        if (data.take(2u) != 0u || data.take(8u) != DRW::DwgLTypeControlObjectType)
            return false;
        const auto self = handle(data, 0u, 0u, true);
        if (!data.good || self.length != 1u || data.pos != 26u
            || data.shortValue() != 0u || data.longValue() != 0u
            || data.take(1u) != 1u || data.longValue() != 1u
            || data.take(1u) != 0u || !data.good || data.pos != data.end)
            return false;
        Bits refs{control.body().data(), 42u, 104u};
        const auto owner = handle(refs, 4u, self.value);
        const auto ordinary = handle(refs, 2u, self.value);
        const auto special1 = handle(refs, 3u, self.value);
        const auto special2 = handle(refs, 3u, self.value);
        if (!refs.good || owner.role != 4u || owner.length != 0u || owner.value != 0u
            || ordinary.role != 2u || ordinary.length != 1u || ordinary.value == 0u
            || special1.role != 3u || special1.length != 1u || special1.value == 0u
            || special2.role != 3u || special2.length != 1u || special2.value == 0u
            || ordinary.value == self.value || special1.value == self.value
            || special2.value == self.value || ordinary.value == special1.value
            || ordinary.value == special2.value || special1.value == special2.value
            || refs.take(6u) != 0u || !refs.good || refs.pos != refs.end)
            return false;
        Bits memberData{member.body().data(), 0u, 240u};
        if (memberData.take(2u) != 0u
            || memberData.take(8u) != DRW::DwgLTypeObjectType) return false;
        const auto memberSelf = handle(memberData, 0u, 0u, true);
        if (!memberData.good || memberSelf.length != 1u || memberSelf.value != ordinary.value
            || memberData.shortValue() != 0u || memberData.longValue() != 0u
            || memberData.take(1u) != 1u || !memberData.good)
            return false;
        Bits memberRefs{member.body().data(), 240u, 264u};
        const auto memberOwner = handle(memberRefs, 4u, memberSelf.value);
        const auto xref = handle(memberRefs, 5u, memberSelf.value);
        if (!memberRefs.good || memberOwner.role != 4u || memberOwner.length != 1u
            || memberOwner.value != self.value || xref.role != 5u || xref.length != 0u
            || xref.value != 0u || memberRefs.pos != memberRefs.end) return false;
        if (self.value != required.control || ordinary.value != required.member
            || special1.value != required.special1 || special2.value != required.special2)
            return false;
        output = {self.value, ordinary.value, special1.value, special2.value};
        return true;
    } catch (...) { return false; }
}
inline bool matchesContinuousModel(const DRW_LType& typed, const Proof& edge) noexcept {
    return !(typed.tType != DRW::LTYPE || typed.handle != edge.member
        || typed.parentHandle != edge.control || typed.name != "Continuous"
        || !typed.desc.empty() || typed.flags != 0x40 || typed.size != 0
        || typed.length != 0.0 || std::signbit(typed.length) || typed.alignment != 65
        || !typed.path.empty() || !typed.segments.empty() || !typed.shapeHandles.empty()
        || typed.reactorCount() != 0 || !typed.reactorHandles.empty()
        || typed.extensionDictionaryFlag() != 1u || typed.xDictHandle != 0u
        || !typed.extData.empty() || !typed.appData.empty()
        || !typed.pendingAppIdResolutions.empty() || !typed.pendingLayerRefResolutions.empty()
        || typed.xrefBlockHandle.rawCode != 5u || typed.xrefBlockHandle.code != 5u
        || typed.xrefBlockHandle.size != 0u || typed.xrefBlockHandle.ref64 != 0u
        || typed.xrefBlockHandle.ref != 0u || typed.hasDataStorageBinaryData());
}

// Adds the separately witnessed solid Continuous payload and typed callback.
// The selected R2010 string stream is exactly 172 bits; equivalent but
// differently encoded bodies are intentionally outside this profile.
inline bool inspectContinuous(dwgBuffer& source, DRW::Version version,
                              std::uint64_t controlOffset, std::uint64_t memberOffset,
                              const Proof& expected, const DRW_LType& typed,
                              Proof& output) noexcept {
    const Proof required = expected;
    output = {};
    Proof edge;
    if (!inspect(source, version, controlOffset, memberOffset, required, edge)
        || !matchesContinuousModel(typed, edge)) return false;
    try {
        auto probe = source.forkIndependent();
        DwgObjectFrame frame;
        if (!frame.readAt(probe, version, memberOffset) || frame.body().size() != 33u
            || frame.objectDataBitSize() != 240u) return false;
        using dx_raster_wire::detail::Bits;
        Bits scalar{frame.body().data(), 31u, 51u};
        if (scalar.shortValue() != 0u || scalar.take(2u) != 2u
            || scalar.take(8u) != 65u || scalar.take(8u) != 0u
            || !scalar.good || scalar.pos != scalar.end) return false;
        Bits strings{frame.body().data(), 51u, 223u};
        if (strings.shortValue() != 10u) return false;
        constexpr char name[] = "Continuous";
        for (unsigned i = 0u; i < 10u; ++i)
            if (strings.little(2u) != static_cast<unsigned char>(name[i])) return false;
        if (strings.shortValue() != 0u || !strings.good || strings.pos != strings.end)
            return false;
        Bits footer{frame.body().data(), 223u, 240u};
        if (footer.little(2u) != 172u || footer.take(1u) != 1u
            || !footer.good || footer.pos != footer.end) return false;
        output = edge;
        return true;
    } catch (...) { return false; }
}
// Private opt-in read-session receipt. Source offsets and ordinals refer to the
// reader's decoded OBJECTS map. Delivery does not grant output eligibility.
struct LiveEvidence {
    Proof edge;
    std::uint32_t controlOffset{0u}, memberOffset{0u};
    std::uint64_t controlOrdinal{0u}, memberOrdinal{0u};
    DRW_DwgFrameOffsetSpace offsetSpace{DRW_DwgFrameOffsetSpace::Unknown};
};
class LiveSink {
public:
    virtual ~LiveSink() = default;
    virtual std::uint32_t selectedContinuousLtype() const noexcept = 0;
    virtual void verifiedContinuousLtype(const LiveEvidence&) noexcept = 0;
};
} // namespace dwg_ac1024_ltype_member_wire
#endif
