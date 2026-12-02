// SPDX-License-Identifier: GPL-2.0-or-later
// Generated-input baseline observer, not a native producer or output test.
#include "dx_iface.h"
#include "dx_data.h"
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    if (argc != 5) return 2;
    const std::string target = argv[3];
    const DRW::Version version = target == "AC1009" ? DRW::AC1009
        : target == "AC1014" ? DRW::AC1014 : DRW::UNKNOWNV;
    if (version == DRW::UNKNOWNV || (std::string(argv[4]) != "0" && std::string(argv[4]) != "1")) return 2;
    dx_iface adapter;
    dx_data data;
    if (!adapter.fileImport(argv[1], &data, false) || !data.mBlock || data.mBlock->ent.size() != 1) return 3;
    const auto* text = dynamic_cast<const DRW_Text*>(data.mBlock->ent.front());
    if (!text || text->eType != DRW::TEXT || text->ltypeScale != 2.5 || !text->visible) return 4;
    const bool written = adapter.fileExport(argv[2], version, argv[4][0] == '1', &data, false);
    std::cout << "target=" << target << " binary=" << argv[4] << " importedScale=" << text->ltypeScale
              << " visible=" << text->visible << " export=" << written << '\n';
    return written ? 0 : 5;
}
