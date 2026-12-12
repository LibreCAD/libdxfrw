// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "drw_base.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgobjectframe.h"
#include "intern/dwgwriter24.h"
#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

namespace dwg_ac1024_count_frame {
constexpr DRW::Version kVersion = DRW::AC1024;

struct Frame {
    std::vector<std::uint8_t> body;
    std::uint32_t handleStreamBits{0u};
};

class FrameWriter final : public dwgWriter24 {
public:
    using dwgWriter24::dwgWriter24;

    bool copyFrame(std::uint32_t handle, Frame& output) const {
        const auto found = std::find_if(
            m_objectMap.cbegin(), m_objectMap.cend(),
            [handle](const std::pair<std::uint32_t, std::uint32_t>& item) {
                return item.first == handle;
            });
        if (found == m_objectMap.cend())
            return false;
        const auto& bytes = buffer();
        if (found->second >= bytes.size())
            return false;
        dwgBuffer source(bytes.data(), bytes.size());
        DwgObjectFrame objectFrame;
        if (!objectFrame.readAt(source, kVersion, found->second))
            return false;
        output.body = objectFrame.body();
        output.handleStreamBits = objectFrame.handleStreamBitSize();
        return !output.body.empty();
    }
};

} // namespace dwg_ac1024_count_frame
