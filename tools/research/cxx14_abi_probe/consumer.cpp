// SPDX-License-Identifier: GPL-2.0-or-later
// Research prototype only; not an installed API or binary-compatibility claim.
#include "bridge.h"
#include <cstdio>
int main(int argc, char** argv) {
 if (argc != 2) return 2;
 dxf_line a{1.25,-2.5,3.75,4.5}, b{};
 if (dxf_line_write(argv[1], &a) || dxf_line_read(argv[1], &b)) return 3;
 if (a.x1 != b.x1 || a.y1 != b.y1 || a.x2 != b.x2 || a.y2 != b.y2) return 4;
 std::puts("PASS C++14 consumer / C ABI facade / C++17 shared lib: AC1015 LINE");
}
