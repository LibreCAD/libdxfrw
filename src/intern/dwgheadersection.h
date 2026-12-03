/******************************************************************************
**  libDXFrw - Library to read/write DXF files (ascii & binary)              **
**                                                                           **
**  Copyright (C) 2026 LibreCAD (librecad.org)                                **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**                                                                           **
**  This library is distributed in the hope that it will be useful,          **
**  but WITHOUT ANY WARRANTY; without even the implied warranty of           **
**  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the             **
**  GNU General Public License for more details.                             **
******************************************************************************/

#ifndef DWGHEADERSECTION_H
#define DWGHEADERSECTION_H

#include "dwgbuffer.h"
#include "dwgsafety.h"
#include <limits>

// ODA v5.4.1 sections 4.5 and 9 distinguish the directory's logical section
// from the inner HEADER envelope. Writer-authored sections include the optional
// word in RL. A decoded R2010 profile excludes it; admit that narrow form only
// with a matching CRC, exact sentinel and exact logical length.
// Witnessed AC1018/AC1021/AC1024 app-maintenance-55 profiles, AC1027
// app-maintenance-4 and tracked AC1032 profiles may contain a diagnosed suffix
// after the validated HEADER envelope. The suffix is not interpreted as padding.
// ACadRust 0.6.8 also emits exactly eight zero bytes after AC1018
// maintenance-0 and AC1021 maintenance-25 envelopes. Admit only that shape,
// with valid CRC and sentinels; report the suffix as unclaimed data.
enum class DwgHeaderEnvelopeError { None, Bounds, BeginSentinel, EndSentinel };

struct DwgHeaderEnvelope {
    DwgHeaderEnvelopeError error{DwgHeaderEnvelopeError::Bounds};
    bool compact{false};
    bool hasHighSizeWord{false};
    bool excludesHighSizeWord{false};
    std::uint32_t highSizeWord{0};
    std::uint64_t unclaimedBytes{0};
    std::uint64_t start{0}, payloadEnd{0}, trailerEnd{0}, offset{0};
    std::uint64_t expected{0}, observed{0};
    bool hasValues{false};
    std::uint16_t storedCrc{0};
};

inline bool dwgHeaderHasHighSizeWord(DRW::Version version,
                                     std::uint8_t appMaintenanceVersion) noexcept {
    return ((version == DRW::AC1024 || version == DRW::AC1027)
            && appMaintenanceVersion > 3u)
        || version >= DRW::AC1032;
}

inline bool dwgHeaderMayExcludeHighSizeWord(
    DRW::Version version, std::uint8_t appMaintenanceVersion) noexcept {
    return version == DRW::AC1032
        || ((version == DRW::AC1024 || version == DRW::AC1027)
            && appMaintenanceVersion > 3u);
}

inline bool dwgHeaderMayHaveUnclaimedSuffix(
    DRW::Version version, std::uint8_t appMaintenanceVersion,
    bool excludesHighSizeWord) noexcept {
    return ((version == DRW::AC1018 || version == DRW::AC1021)
            && appMaintenanceVersion == 55u && !excludesHighSizeWord)
        || (version == DRW::AC1024 && appMaintenanceVersion == 55u
            && excludesHighSizeWord)
        || (version == DRW::AC1027 && appMaintenanceVersion > 3u
            && excludesHighSizeWord)
        || (version == DRW::AC1032 && excludesHighSizeWord);
}

inline DwgHeaderEnvelope inspectDwgHeaderEnvelopeCandidate(
    const dwgBuffer& input, DRW::Version version,
    std::uint8_t appMaintenanceVersion, bool excludesHighSizeWord) {
    DwgHeaderEnvelope result;
    result.start = result.offset = input.getPosition();
    if (!input.isGood() || input.getBitPos() != 0u
        || input.size() > dwgSafety::MaxBufferSize)
        return result;
    auto probe = input.forkIndependent();
    const std::uint32_t count = probe.getRawLong32();
    if (!probe.isGood())
        return result;
    std::uint64_t dataStart = 0;
    if (!dwgSafety::add(result.start, 4u, dataStart)
        || !dwgSafety::add(dataStart, count, result.payloadEnd)
        || (excludesHighSizeWord
            && !dwgSafety::add(result.payloadEnd, 4u, result.payloadEnd)))
        return result;
    if (!excludesHighSizeWord && version == DRW::AC1015 && result.start == 0u
        && result.payloadEnd == input.size()) {
        result.compact = true;
        result.trailerEnd = result.payloadEnd;
        result.error = DwgHeaderEnvelopeError::None;
        return result;
    }
    result.hasHighSizeWord = dwgHeaderHasHighSizeWord(version,
                                                       appMaintenanceVersion);
    result.excludesHighSizeWord = excludesHighSizeWord;
    const bool eightZeroSuffixProfile = !excludesHighSizeWord
        && ((version == DRW::AC1018 && appMaintenanceVersion == 0u)
            || (version == DRW::AC1021 && appMaintenanceVersion == 25u));
    const bool suffixAllowed = eightZeroSuffixProfile || dwgHeaderMayHaveUnclaimedSuffix(
        version, appMaintenanceVersion, excludesHighSizeWord);
    if (result.start != 16u || count == 0u
        || (excludesHighSizeWord
            && (!dwgHeaderMayExcludeHighSizeWord(version,
                                                 appMaintenanceVersion)
                || !result.hasHighSizeWord))
        || (result.hasHighSizeWord && count < sizeof(std::uint32_t))
        || !dwgSafety::add(result.payloadEnd, 18u, result.trailerEnd)
        || result.trailerEnd > input.size()
        || (!suffixAllowed && !excludesHighSizeWord
            && result.trailerEnd != input.size())
        || result.payloadEnd > std::numeric_limits<std::int32_t>::max())
        return result;
    probe.setPosition(0u);
    for (std::size_t i = 0; i < 16u; ++i) {
        const auto value = probe.getRawChar8();
        if (!probe.isGood() || value != dwgSentinels::HEADER_BEGIN[i]) {
            result.error = DwgHeaderEnvelopeError::BeginSentinel;
            result.offset = i;
            result.expected = dwgSentinels::HEADER_BEGIN[i];
            result.observed = value;
            result.hasValues = probe.isGood();
            return result;
        }
    }
    if (!probe.setPosition(result.payloadEnd))
        return result;
    result.storedCrc = probe.getRawShort16();
    for (std::size_t i = 0; i < 16u; ++i) {
        const auto value = probe.getRawChar8();
        if (!probe.isGood() || value != dwgSentinels::HEADER_END[i]) {
            result.error = DwgHeaderEnvelopeError::EndSentinel;
            result.offset = result.payloadEnd + 2u + i;
            result.expected = dwgSentinels::HEADER_END[i];
            result.observed = value;
            result.hasValues = probe.isGood();
            return result;
        }
    }
    if (eightZeroSuffixProfile && result.trailerEnd != input.size()) {
        if (input.size() - result.trailerEnd != 8u)
            return result;
        for (std::size_t i = 0; i < 8u; ++i) {
            if (probe.getRawChar8() != 0u || !probe.isGood())
                return result;
        }
    }
    if (result.hasHighSizeWord) {
        if (!probe.setPosition(dataStart))
            return result;
        result.highSizeWord = probe.getRawLong32();
        if (!probe.isGood() || (excludesHighSizeWord && result.highSizeWord != 0u))
            return result;
    }
    if (excludesHighSizeWord
        || (suffixAllowed && result.trailerEnd != input.size())) {
        // Do not admit an alternative profile or a suffix around a bad CRC.
        // Exact canonical envelopes retain their existing warn-only contract.
        const auto crc = probe.crc8(0xC0C1u,
            static_cast<std::int32_t>(result.start),
            static_cast<std::int32_t>(result.payloadEnd));
        if (!probe.isGood() || crc != result.storedCrc)
            return result;
    }
    result.unclaimedBytes = input.size() - result.trailerEnd;
    result.error = DwgHeaderEnvelopeError::None;
    return result;
}

inline DwgHeaderEnvelope inspectDwgHeaderEnvelope(
    const dwgBuffer& input, DRW::Version version,
    std::uint8_t appMaintenanceVersion) {
    const auto canonical = inspectDwgHeaderEnvelopeCandidate(
        input, version, appMaintenanceVersion, false);
    if (canonical.error == DwgHeaderEnvelopeError::None
        || !dwgHeaderMayExcludeHighSizeWord(version, appMaintenanceVersion))
        return canonical;
    const auto compatible = inspectDwgHeaderEnvelopeCandidate(
        input, version, appMaintenanceVersion, true);
    const bool suffixAllowed = dwgHeaderMayHaveUnclaimedSuffix(
        version, appMaintenanceVersion, true);
    if (compatible.error == DwgHeaderEnvelopeError::BeginSentinel
        || compatible.error == DwgHeaderEnvelopeError::EndSentinel)
        return compatible;
    if (version == DRW::AC1027 && appMaintenanceVersion > 3u) {
        return compatible.error == DwgHeaderEnvelopeError::None
                && suffixAllowed
            ? compatible : canonical;
    }
    return compatible.error == DwgHeaderEnvelopeError::None
            && (suffixAllowed || compatible.unclaimedBytes == 0u)
        ? compatible : canonical;
}

inline DwgHeaderEnvelope inspectLegacyDwgHeader(const dwgBuffer& input) {
    return inspectDwgHeaderEnvelope(input, DRW::AC1015, 0u);
}

#endif
