/* Bounded selected-field observation of AC1012/AC1014/AC1018 producer backsave profiles.
 * Caller bytes and typed models are untrusted: a match is not source/CRC
 * authentication, full typed-model equality, graph closure or output authority.
 * ODA v5.4.1 introduces CELLSTYLEMAP in 2008; do not generalize this profile.
 */
#ifndef DWG_CELLSTYLEMAP_AC1018_CANDIDATE_H
#define DWG_CELLSTYLEMAP_AC1018_CANDIDATE_H
#include "drw_objects.h"
#include <array>
#include <cstdint>
#include <memory>
class DwgVerifiedTableCandidateTicket;
namespace DwgCellStyleMapAc1018Candidate {
struct Ref {std::uint32_t target{0u};std::uint64_t startBit{0u},endBit{0u};};
struct Style {
    int id{0},styleClass{0};std::uint64_t startBit{0u},endBit{0u};
    Ref textStyle;std::array<Ref,6> linetypes{};
};
struct Result {
    std::uint16_t classNumber{0u};std::uint32_t handle{0u},owner{0u},dataEndBit{0u};
    std::uint64_t ownerStartBit{0u},handleEndBit{0u};std::array<Style,3> styles{};
};
// Styles remain in wire order [3,1,2]. CMC 0xc8 stays an opaque packed word.
// Failure clears result. Unobserved typed fields are not certified.
bool inspect(const DRW_UnsupportedObject&,const DRW_CellStyleMap&,Result&) noexcept;
// Separately selected AC1012/AC1014 compatibility profiles observe the legacy
// size position and typed-null extension dictionary; it does not authorize
// typed publication, output, or a general legacy support claim.
bool inspectAc1014(const DRW_UnsupportedObject&,const DRW_CellStyleMap&,Result&) noexcept;
bool inspectAc1012(const DRW_UnsupportedObject&,const DRW_CellStyleMap&,Result&) noexcept;
// Decode only after the matching source-profile observer succeeds. The returned
// model is not a reader publication, source ticket, graph proof or output grant.
std::unique_ptr<DRW_CellStyleMap> decodeLegacy(const DRW_UnsupportedObject&,
                                               Result&) noexcept;
// Bind the decoded candidate to the exact reader-created frame, class and
// source identity. The returned model remains provisional and mutable.
std::unique_ptr<DRW_CellStyleMap> decodeLegacyFromTicket(
    const DwgVerifiedTableCandidateTicket&,const DRW_UnsupportedObject&,
    Result&) noexcept;
}
#endif
