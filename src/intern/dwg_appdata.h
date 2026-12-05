// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef LIBDXFRW_DWG_APPDATA_H
#define LIBDXFRW_DWG_APPDATA_H

#include "../drw_base.h"
#include "dxf_hex.h"

#include <cstdint>
#include <iterator>
#include <list>
#include <string>
#include <vector>

// DWG stores reactor and extension-dictionary handles separately from the DXF
// code-102 groups. Admit only groups fully represented by those same handles;
// unknown application data must not silently disappear during DWG output.
namespace dwgAppData {
static inline bool readHandle(const DRW_Variant& value, int expectedCode,
                       std::uint32_t& handle) noexcept {
    if (value.code() != expectedCode || value.type() != DRW_Variant::STRING
        || value.content.s == nullptr || value.content.s->empty())
        return false;
    const std::string& text = *value.content.s;
    return DxfHex::parse(text.data(), text.data() + text.size(), handle);
}

using HandleParser = bool (*)(const DRW_Variant&, int, std::uint32_t&);

static inline bool isRepresented(const std::list<std::list<DRW_Variant>>& appData,
                                 const std::vector<std::uint32_t>& reactors,
                                 std::uint32_t xDictHandle,
                                 HandleParser parseHandle = &readHandle) {
    if (appData.empty())
        return true;

    std::vector<std::uint32_t> parsedReactors;
    bool sawXDictionary = false;
    for (const auto& group : appData) {
        if (group.size() < 2u)
            return false;
        auto field = group.cbegin();
        if (field->code() != 102 || field->type() != DRW_Variant::STRING
            || field->content.s == nullptr)
            return false;
        const std::string& opener = *field->content.s;
        ++field;
        if (opener == "ACAD_REACTORS") {
            bool closed = false;
            for (; field != group.cend(); ++field) {
                if (field->code() == 102
                    && field->type() == DRW_Variant::STRING
                    && field->content.s != nullptr
                    && *field->content.s == "}") {
                    closed = std::next(field) == group.cend();
                    break;
                }
                std::uint32_t handle = 0u;
                if (!parseHandle(*field, 330, handle))
                    return false;
                if (handle != 0u)
                    parsedReactors.push_back(handle);
            }
            if (!closed)
                return false;
        } else if (opener == "ACAD_XDICTIONARY") {
            if (sawXDictionary)
                return false;
            sawXDictionary = true;
            if (field == group.cend())
                return false;
            std::uint32_t handle = 0u;
            if (!parseHandle(*field, 360, handle))
                return false;
            ++field;
            if (field == group.cend() || field->code() != 102
                || field->type() != DRW_Variant::STRING
                || field->content.s == nullptr || *field->content.s != "}"
                || std::next(field) != group.cend() || handle != xDictHandle)
                return false;
        } else {
            return false;
        }
    }
    return parsedReactors == reactors;
}
} // namespace dwgAppData

#endif // LIBDXFRW_DWG_APPDATA_H
