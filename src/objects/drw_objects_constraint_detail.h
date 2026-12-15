// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef LIBDXFRW_CONSTRAINT_NODES_DETAIL_H
#define LIBDXFRW_CONSTRAINT_NODES_DETAIL_H

#include "drw_objects.h"
#include <cstddef>
#include <cstdint>
#include <vector>

class dwgBuffer;

namespace drw_detail {
// Shared framing for associative objects and their history records.
struct AssocObjectFrame {
    std::uint32_t objectDataEnd = 0;
    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    std::uint64_t handleEnd = 0;
    std::uint32_t parent = 0;
    std::uint32_t xdict = 0;
    std::vector<std::uint32_t> reactors;
    bool bodyEndKnown = false;
    bool commonHandlesOk = false;
};

bool readAssocObjectFrame(AssocObjectFrame& frame, DRW::Version version,
                          dwgBuffer* body, dwgBuffer* strings, dwgBuffer& handles,
                          std::uint32_t objectSize, std::uint32_t handleBits,
                          std::uint32_t self, std::int32_t reactors,
                          std::uint8_t xdictFlag);

struct ConstraintNodesContext {
    DRW::Version version;
    std::uint32_t objectDataEnd;
    std::uint32_t stringDataEnd;
    std::uint64_t handleEndBit;
    std::int32_t groupVersion;
    std::int32_t nodeCount;
    dwgBuffer& bodyProbe;
    dwgBuffer& groupStringProbe;
    dwgBuffer& handleProbe;
    std::vector<DRW_AssociativeConstraintNode>& constraintNodes;
    std::size_t& decodedHandleCount;
    bool& boundedCountOverflow;
    bool& allocationFailure;
    bool& constraintNodesParsed;
    bool& complete;
};

void decodeConstraintNodes(ConstraintNodesContext context);
} // namespace drw_detail

#endif
