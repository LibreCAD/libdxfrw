// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef LIBDXFRW_DWGEEDSTAGING_H
#define LIBDXFRW_DWGEEDSTAGING_H

#include <cstddef>
#include <string>
#include <type_traits>
#include <utility>

namespace drw_detail {

// Entity and table records use different variant ownership. The EED ordering
// and handle indices are shared by both representations.
template <class Chunks, class Values, class Refs, class MakeValue>
bool stageDwgEed(Chunks& chunks, std::size_t baseIndex, Values& values,
                 Refs& appRefs, Refs& layerRefs, MakeValue makeValue) {
    try {
        for (auto& chunk : chunks) {
            const std::size_t appIndex = baseIndex + values.size();
            values.push_back(makeValue(1001, std::string{}));
            appRefs.push_back({appIndex, chunk.appHandle});
            for (auto& item : chunk.items)
                values.push_back(makeValue(std::move(item)));
            for (const auto& ref : chunk.layerRefs)
                layerRefs.push_back({appIndex + 1 + ref.itemIndex, ref.handleRef});
        }
    } catch (...) {
        return false;
    }
    return true;
}

// Table records own raw pointers while entities retain shared pointers.
template <class Values, class Staged>
void appendDwgEedValues(Values& values, Staged& staged, std::true_type) {
    for (auto& value : staged) {
        values.push_back(value.get());
        value.release();
    }
}

template <class Values, class Staged>
void appendDwgEedValues(Values& values, Staged& staged, std::false_type) {
    values.insert(values.end(), staged.begin(), staged.end());
}

template <class Values>
void restoreDwgEedValues(Values& values, std::size_t size, std::true_type) {
    while (values.size() > size) {
        delete values.back();
        values.pop_back();
    }
}

template <class Values>
void restoreDwgEedValues(Values& values, std::size_t size, std::false_type) {
    values.resize(size);
}

// Publish values and pending references together.
template <class Values, class Staged, class Refs>
bool publishDwgEed(Values& values, Staged& staged, std::size_t limit,
                   Refs& appRefs, const Refs& stagedAppRefs,
                   Refs& layerRefs, const Refs& stagedLayerRefs) {
    using RawValues = std::is_pointer<typename Values::value_type>;
    const auto oldValues = values.size();
    const auto oldAppRefs = appRefs.size();
    const auto oldLayerRefs = layerRefs.size();
    if (oldValues > limit || staged.size() > limit - oldValues)
        return false;
    try {
        appendDwgEedValues(values, staged, RawValues{});
        appRefs.insert(appRefs.end(), stagedAppRefs.begin(), stagedAppRefs.end());
        layerRefs.insert(layerRefs.end(), stagedLayerRefs.begin(), stagedLayerRefs.end());
    } catch (...) {
        restoreDwgEedValues(values, oldValues, RawValues{});
        appRefs.resize(oldAppRefs);
        layerRefs.resize(oldLayerRefs);
        return false;
    }
    return true;
}

} // namespace drw_detail

#endif
