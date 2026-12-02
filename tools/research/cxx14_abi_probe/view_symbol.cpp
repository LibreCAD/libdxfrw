// SPDX-License-Identifier: GPL-2.0-or-later
// Research only; type/layout observations are toolchain-specific.
#if __cplusplus < 201703L
#include <experimental/string_view>
using View = std::experimental::string_view;
#else
#include <string_view>
using View = std::string_view;
#endif
void accepts_view(View) {}
