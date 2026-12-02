// SPDX-License-Identifier: GPL-2.0-or-later
// Research prototype only; not an installed API or binary-compatibility claim.
#ifndef DXF_LINE_BRIDGE_H
#define DXF_LINE_BRIDGE_H
#ifdef __cplusplus
extern "C" {
#endif
struct dxf_line { double x1, y1, x2, y2; };
__attribute__((visibility("default"))) int dxf_line_write(const char* path, const struct dxf_line* line);
__attribute__((visibility("default"))) int dxf_line_read(const char* path, struct dxf_line* line);
#ifdef __cplusplus
}
#endif
#endif
