// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef DWGWRITER15_LINKS_H
#define DWGWRITER15_LINKS_H

#include "dwgwriter15.h"
#include <limits>

// R2000 file callbacks may supply an entity's successor much later. Retain
// positions, never caller-owned objects. A physical receipt copied out of the
// facade freezes that frame. Explicit provider plans bypass this path.
class dwgWriter15File final : public dwgWriter15 {
public:
    using dwgWriter15::dwgWriter15;
    bool encodeEntity(DRW_Entity* entity) override;
    bool writeDwgHandles() override;
    bool orderMembers(std::vector<std::uint32_t>& handles);
    std::uint32_t lastRoot(const std::vector<std::uint32_t>& handles) const {
        for (auto it = handles.rbegin(); it != handles.rend(); ++it) {
            const auto link = links.find(*it);
            if (link == links.end() || !link->second.owner)
                return *it;
        }
        return 0;
    }
    bool hasExplicitLinkSlots(std::uint32_t handle) const {
        const auto it = links.find(handle);
        return it != links.end() && it->second.bit != 0 && !it->second.owner;
    }
    std::uint32_t compoundTail(std::uint32_t parent) const {
        auto tail = parent;
        while (tail < std::numeric_limits<std::uint32_t>::max()) {
            const auto child = links.find(tail + 1u);
            if (child == links.end() || child->second.owner != parent) break;
            ++tail;
        }
        return tail;
    }
    template<class Children>
    bool encodeChild(const Children& children, std::size_t index) {
        auto* child = children[index].get();
        const auto prev = index ? children[index - 1]->handle : 0u;
        const auto next = index + 1 < children.size() ? children[index + 1]->handle : 0u;
        // Only interior vertices/attributes with both adjacent neighbors
        // can safely use implicit links (ODA §§20.4.1–2, 20.4.16).
        const bool adjacent = prev && next && prev + 1u == child->handle
            && child->handle + 1u == next;
        ScopedDwgLegacyEntityLinks scope(adjacent ? nullptr : &m_objectBody,
            adjacent ? nullptr : &m_objectHandles, prev, next);
        return encodeEntity(child);
    }
    void freeze(std::uint32_t handle) {
        if (!handle) handle = m_lastDwgObjectFrame.objectHandle;
        const auto it = links.find(handle);
        if (it != links.end()) it->second.frozen = true;
    }
    bool relinked(std::uint32_t handle) const {
        const auto it = links.find(handle);
        return it != links.end() && (it->second.previous || it->second.next);
    }
private:
    friend class dwgWriter15;
    struct Link {
        std::size_t bit = 0;
        std::uint32_t owner = 0, previous = 0, next = 0;
        bool frozen = false;
    };
    std::unordered_map<std::uint32_t, Link> links;
    bool hasCustom = false;
    bool checked = false;
};

#endif
