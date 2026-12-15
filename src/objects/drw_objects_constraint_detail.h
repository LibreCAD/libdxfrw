// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef LIBDXFRW_CONSTRAINT_NODES_DETAIL_H
#define LIBDXFRW_CONSTRAINT_NODES_DETAIL_H

#include "drw_objects.h"
#include <cstddef>
#include <cstdint>
#include <vector>

class dwgBuffer;

namespace drw_detail {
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
