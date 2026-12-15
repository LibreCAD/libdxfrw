// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

class GroupReader final : public LC3CompatCheck {
public:
    void addGroup(const DRW_Group& group) override {
        if (group.handle == 0x900u
            && group.parentHandle == DRW::DwgAcadGroupDictionaryHandle
            && group.m_entityHandles == std::vector<std::uint32_t>{0x451u})
            parentGroup = true;
    }
    bool parentGroup {false};
};
