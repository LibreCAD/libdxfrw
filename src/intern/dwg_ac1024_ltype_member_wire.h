// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef DWG_AC1024_LTYPE_MEMBER_WIRE_H
#define DWG_AC1024_LTYPE_MEMBER_WIRE_H

#include "dwgobjectframe.h"
#include "drw_objects.h"
#include "dx_raster_dwg_wire.h"
#include <array>
#include <cmath>
#include <cstddef>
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
// Caller-owned observations and generation stamps must all come from one
// read. This joins only the selected edge to the complete frame-disposition
// report; it does not establish HEADER, other graph edges, or output support.
struct CensusInput {
    std::uint64_t generation{0u}, evidenceGeneration{0u}, coverageGeneration{0u};
    std::uint64_t controlGeneration{0u}, memberGeneration{0u}, modelGeneration{0u};
    bool readSucceeded{false};
    std::uint32_t evidenceCount{0u}, coverageCount{0u}, controlCount{0u}, memberCount{0u}, modelCount{0u};
    const LiveEvidence* evidence{nullptr};
    const DRW_DwgFrameCoverageReport* coverage{nullptr};
    const DRW_DwgFramePublication* control{nullptr};
    const DRW_DwgFramePublication* member{nullptr};
    const DRW_LType* model{nullptr};
};
struct CensusProof {
    std::uint64_t generation{0u};
    std::uint32_t control{0u}, member{0u};
    std::size_t frameCount{0u};
};
inline bool inspectCensus(const CensusInput& input, CensusProof& output) noexcept {
    output = {};
    if (!input.readSucceeded || input.evidenceCount != 1u || input.coverageCount != 1u
        || input.controlCount != 1u || input.memberCount != 1u || input.modelCount != 1u
        || input.generation == 0u
        || input.evidenceGeneration != input.generation || input.coverageGeneration != input.generation
        || input.controlGeneration != input.generation || input.memberGeneration != input.generation
        || input.modelGeneration != input.generation || !input.evidence || !input.coverage
        || !input.control || !input.member || !input.model) return false;
    const auto& e = *input.evidence;
    const auto& c = *input.control;
    const auto& m = *input.member;
    const auto& report = *input.coverage;
    if (e.offsetSpace != DRW_DwgFrameOffsetSpace::DecodedBuffer
        || e.edge.control == 0u || e.edge.member == 0u || e.edge.special1 == 0u || e.edge.special2 == 0u
        || e.edge.control == DRW::NoHandle || e.edge.member == DRW::NoHandle
        || e.edge.special1 == DRW::NoHandle || e.edge.special2 == DRW::NoHandle
        || e.edge.control == e.edge.member || e.edge.control == e.edge.special1
        || e.edge.control == e.edge.special2 || e.edge.member == e.edge.special1
        || e.edge.member == e.edge.special2 || e.edge.special1 == e.edge.special2
        || e.controlOffset == e.memberOffset || e.controlOrdinal == e.memberOrdinal
        || !report.m_complete || report.m_status != DRW_DwgFrameCoverageStatus::FinalizedComplete
        || report.m_entries.size() < 2u || report.m_entries.size() > 1000000u
        || !matchesContinuousModel(*input.model, e.edge)) return false;
    const auto matchesPublication = [&](const DRW_DwgFramePublication& row,
                                        std::uint32_t handle, std::uint32_t offset,
                                        std::uint64_t ordinal, int type,
                                        DRW_DwgFramePublication::Carrier carrier) {
        return row.m_version == DRW::AC1024 && row.m_handle == handle
            && row.m_hasSourceLocation && row.m_sourceOffset == offset
            && row.m_sourceMapOrdinal == ordinal && row.m_sourceOffsetSpace == e.offsetSpace
            && row.m_encodedType == type && row.m_resolvedType == type
            && row.m_carrier == carrier && !row.m_isEntity && !row.m_isCustomClass
            && !row.m_classStreamOrdinal && row.m_className.empty();
    };
    if (!matchesPublication(c, e.edge.control, e.controlOffset, e.controlOrdinal,
                            DRW::DwgLTypeControlObjectType, DRW_DwgFramePublication::Carrier::Control)
        || c.m_recordName != "LTYPE_CONTROL" || c.m_controlHandles.size() != 3u
        || c.m_controlHandles[0] != e.edge.member || c.m_controlHandles[1] != e.edge.special1
        || c.m_controlHandles[2] != e.edge.special2
        || !matchesPublication(m, e.edge.member, e.memberOffset, e.memberOrdinal,
                               DRW::DwgLTypeObjectType, DRW_DwgFramePublication::Carrier::Typed)
        || m.m_recordName != "linetype" || m.m_parentHandle != e.edge.control
        || m.m_commonLinkEvidence != DRW_DwgCommonLinkEvidence::Validated
        || !m.m_commonHandleDataValidated || m.m_numReactors != 0 || !m.m_reactorHandles.empty()
        || m.m_xDictFlag != 1u || m.m_xDictHandle != 0u) return false;
    unsigned controlMatches = 0u, memberMatches = 0u;
    unsigned special1Matches = 0u, special2Matches = 0u;
    for (const auto& row : report.m_entries) {
        if (row.m_disposition != DRW_DwgFrameDisposition::Published || row.m_publicationCount != 1u)
            return false;
        // Bind both recorded special-slot targets without assigning their
        // disputed names or implying their object types and body semantics.
        if (row.m_handle == e.edge.special1 && ++special1Matches > 1u) return false;
        if (row.m_handle == e.edge.special2 && ++special2Matches > 1u) return false;
        if (row.m_handle != e.edge.control && row.m_handle != e.edge.member) {
            // Source-map ordinals are unique, and offsets identify frames
            // within their offset space. A competing row makes the selected
            // control/member identity ambiguous even when handles differ.
            if (row.m_sourceMapOrdinal == e.controlOrdinal
                || row.m_sourceMapOrdinal == e.memberOrdinal
                || (row.m_sourceOffsetSpace == e.offsetSpace
                    && (row.m_sourceOffset == e.controlOffset
                        || row.m_sourceOffset == e.memberOffset))) return false;
            continue;
        }
        const bool control = row.m_handle == e.edge.control;
        if (row.m_sourceOffset != (control ? e.controlOffset : e.memberOffset)
            || row.m_sourceMapOrdinal != (control ? e.controlOrdinal : e.memberOrdinal)
            || row.m_sourceOffsetSpace != e.offsetSpace) return false;
        if (control) ++controlMatches; else ++memberMatches;
        if (controlMatches > 1u || memberMatches > 1u) return false;
    }
    if (controlMatches != 1u || memberMatches != 1u
        || special1Matches != 1u || special2Matches != 1u) return false;
    output = {input.generation, e.edge.control, e.edge.member, report.m_entries.size()};
    return true;
}
// Optional second-stage join: callers retain one publication per special
// target and stamp both in the same read generation as the selected census.
// This checks fixed LTYPE identity and owner, not special-slot semantics or
// the target body. The previous census observer remains independently usable.
struct SpecialTargetPublications {
    std::uint64_t firstGeneration{0u}, secondGeneration{0u};
    std::uint32_t firstCount{0u}, secondCount{0u};
    const DRW_DwgFramePublication* first{nullptr};
    const DRW_DwgFramePublication* second{nullptr};
};
struct SpecialTargetProof {
    std::uint64_t generation{0u};
    std::uint32_t control{0u}, member{0u}, first{0u}, second{0u};
    std::size_t frameCount{0u};
};
inline bool inspectSpecialTargetPublications(
        const CensusInput& input, const SpecialTargetPublications& targets,
        SpecialTargetProof& output) noexcept {
    output = {};
    CensusProof selected;
    if (!inspectCensus(input, selected) || targets.firstCount != 1u
        || targets.secondCount != 1u || targets.firstGeneration != input.generation
        || targets.secondGeneration != input.generation || !targets.first || !targets.second)
        return false;
    const auto& edge = input.evidence->edge;
    const auto valid = [&](const DRW_DwgFramePublication& row, std::uint32_t handle) {
        return row.m_version == DRW::AC1024 && row.m_handle == handle
            && row.m_hasSourceLocation && row.m_sourceOffsetSpace == input.evidence->offsetSpace
            && row.m_encodedType == DRW::DwgLTypeObjectType
            && row.m_resolvedType == DRW::DwgLTypeObjectType
            && row.m_carrier == DRW_DwgFramePublication::Carrier::Typed
            && !row.m_isEntity && !row.m_isCustomClass && !row.m_classStreamOrdinal
            && row.m_className.empty() && row.m_recordName == "linetype"
            && row.m_commonLinkEvidence == DRW_DwgCommonLinkEvidence::Validated
            && row.m_commonHandleDataValidated && row.m_parentHandle == edge.control;
    };
    if (!valid(*targets.first, edge.special1) || !valid(*targets.second, edge.special2)) return false;
    unsigned firstMatches = 0u, secondMatches = 0u;
    for (const auto& row : input.coverage->m_entries) {
        const auto matchesLocation = [&](const DRW_DwgFramePublication& p) {
            return row.m_sourceOffset == p.m_sourceOffset && row.m_sourceMapOrdinal == p.m_sourceMapOrdinal
                && row.m_sourceOffsetSpace == p.m_sourceOffsetSpace;
        };
        if (row.m_handle == edge.special1) {
            if (!matchesLocation(*targets.first) || ++firstMatches > 1u) return false;
        } else if (row.m_handle == edge.special2) {
            if (!matchesLocation(*targets.second) || ++secondMatches > 1u) return false;
        }
        const auto collides = [&](const DRW_DwgFramePublication& p) {
            return row.m_handle != p.m_handle
                && (row.m_sourceMapOrdinal == p.m_sourceMapOrdinal
                    || (row.m_sourceOffsetSpace == p.m_sourceOffsetSpace
                        && row.m_sourceOffset == p.m_sourceOffset));
        };
        if (collides(*targets.first) || collides(*targets.second)) return false;
    }
    if (firstMatches != 1u || secondMatches != 1u) return false;
    output = {selected.generation, edge.control, edge.member, edge.special1,
              edge.special2, selected.frameCount};
    return true;
}
// Optional physical common-frame join for the narrow observed AC1024 shape.
// The caller supplies the decoded OBJECTS buffer associated with the census;
// this helper does not establish that association and never retains bytes.
// Only common fields and handle tails are checked for the two special targets:
// their names, pattern bodies and disputed slot meanings remain uninspected.
struct SpecialFrameProof {
    std::uint64_t generation{0u};
    std::uint32_t control{0u}, member{0u}, first{0u}, second{0u};
};
inline bool inspectSpecialCommonFrames(
        dwgBuffer& source, DRW::Version version, const CensusInput& input,
        const SpecialTargetPublications& targets, SpecialFrameProof& output) noexcept {
    output = {};
    SpecialTargetProof joined;
    if (version != DRW::AC1024 || !inspectSpecialTargetPublications(input, targets, joined)) return false;
    try {
        const auto& evidence = *input.evidence;
        Proof selected;
        if (!inspectContinuous(source, version, evidence.controlOffset, evidence.memberOffset,
                               evidence.edge, *input.model, selected)) return false;
        const std::array<std::uint64_t, 4> offsets = {{evidence.controlOffset, evidence.memberOffset,
            targets.first->m_sourceOffset, targets.second->m_sourceOffset}};
        for (std::size_t i=2u; i<offsets.size(); ++i) {
            auto header = source.forkIndependent();
            if (!header.setPosition(offsets[i]) || header.getModularShort() != 27
                || !header.isGood()) return false;
        }
        std::array<DwgObjectFrame, 4> frames;
        std::array<std::uint64_t, 4> ends{};
        for (std::size_t i=0u; i<frames.size(); ++i) {
            auto cursor = source.forkIndependent();
            if (!frames[i].readAt(cursor, version, offsets[i])) return false;
            ends[i] = cursor.getPosition();
            if (ends[i] <= offsets[i]) return false;
            for (std::size_t j=0u; j<i; ++j)
                if (offsets[i] < ends[j] && offsets[j] < ends[i]) return false;
        }
        const auto matches = [&](const DwgObjectFrame& frame, std::uint32_t expectedHandle) {
            if (frame.body().size() != 27u || frame.objectDataBitSize() != 192u) return false;
            using dx_raster_wire::detail::Bits;
            using dx_raster_wire::detail::handle;
            Bits data{frame.body().data(), 0u, 192u};
            if (data.take(2u) != 0u || data.take(8u) != DRW::DwgLTypeObjectType) return false;
            const auto self = handle(data, 0u, 0u, true);
            if (!data.good || self.length != 1u || self.value != expectedHandle || data.pos != 26u
                || data.shortValue() != 0u || data.longValue() != 0u || data.take(1u) != 1u
                || !data.good || data.pos != 31u) return false;
            Bits refs{frame.body().data(), 192u, 216u};
            const auto owner = handle(refs, 4u, self.value);
            const auto xref = handle(refs, 5u, self.value);
            return refs.good && owner.role == 4u && owner.length == 1u && owner.value == evidence.edge.control
                && xref.role == 5u && xref.length == 0u && xref.value == 0u && refs.pos == refs.end;
        };
        if (!matches(frames[2], joined.first) || !matches(frames[3], joined.second)) return false;
        output = {joined.generation, joined.control, joined.member, joined.first, joined.second};
        return true;
    } catch (...) { return false; }
}
} // namespace dwg_ac1024_ltype_member_wire
#endif
