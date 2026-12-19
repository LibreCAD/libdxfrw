// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef DRW_OBJECT_PARSE_FAILURE_H
#define DRW_OBJECT_PARSE_FAILURE_H

#include "intern/dwgbuffer.h"

namespace drw_detail {

// Failed bounded object parses invalidate the cursor and clear partial state.
template <typename Reset>
auto makeDwgObjectParseFailure(dwgBuffer* buffer, Reset reset) {
    return [buffer, reset]() {
        if (buffer != nullptr)
            buffer->invalidate();
        reset();
        return false;
    };
}

} // namespace drw_detail

#endif
