// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "drw_entities.h"

#include <array>
#include <iostream>
#include <string>

namespace geometry_profile {
constexpr std::array<DRW::Version, 6> versions{{DRW::AC1015, DRW::AC1018,
    DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032}};
constexpr std::array<const char*, 6> names{{"AC1015", "AC1018", "AC1021",
    "AC1024", "AC1027", "AC1032"}};

inline DRW::Version versionFor(const std::string& name) {
    for (std::size_t i = 0; i < names.size(); ++i)
        if (name == names[i]) return versions[i];
    return DRW::UNKNOWNV;
}

inline void style(DRW_Entity& p, unsigned i) {
    p.color = i == 0u ? 256 : (i == 1u ? 1 : 42);
    p.lWeight = DRW_LW_Conv::dxfInt2lineWidth(i == 0u ? -1 : (i == 1u ? 25 : 50));
    p.ltypeScale = i == 0u ? 1 : (i == 1u ? 2.5 : 0.5);
    p.visible = i != 1u;
    p.lineType = i == 0u ? "BYLAYER" : (i == 1u ? "BYBLOCK" : "CONTINUOUS");
}

struct Report {
    static void coord(const DRW_Coord& p) {
        std::cout << ' ' << p.x << ' ' << p.y << ' ' << p.z;
    }
    static void common(const DRW_Entity& p) {
        std::cout << ' ' << p.color << ' ' << DRW_LW_Conv::lineWidth2dxfInt(p.lWeight)
            << ' ' << p.ltypeScale << ' ' << int(p.visible) << ' ' << p.lineType
            << ' ' << p.layer << '\n';
    }
};
}
