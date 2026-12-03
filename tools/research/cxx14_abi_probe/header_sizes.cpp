// SPDX-License-Identifier: GPL-2.0-or-later
// Research only: layout observations depend on compiler, ABI and target.
#include "libdxfrw.h"
#include <cstdio>
int main() {
 std::printf("dxfRW=%zu DRW_Line=%zu DRW_Header=%zu DRW_Interface=%zu DRW_Layer=%zu\n", sizeof(dxfRW), sizeof(DRW_Line), sizeof(DRW_Header), sizeof(DRW_Interface), sizeof(DRW_Layer));
}
