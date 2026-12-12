// SPDX-License-Identifier: GPL-2.0-or-later
#include "fuzz_null_interface.h"

#include <cstdio>

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: %s <output-binary-dxf>\n", argv[0]);
        return 2;
    }

    FuzzNullInterface sink;
    dxfRW writer(argv[1]);
    return writer.write(&sink, DRW::AC1024, true) ? 0 : 1;
}
