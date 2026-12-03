// SPDX-License-Identifier: GPL-2.0-or-later
// Research only; type/layout observations are toolchain-specific.
#include <experimental/optional>
#include <optional>
#include <cstdint>
#include <cstdio>
#include <type_traits>
int main() {
 using A = std::experimental::optional<std::uint64_t>;
 using B = std::optional<std::uint64_t>;
 std::printf("experimental=%zu/%zu std=%zu/%zu same-type=%d trivially-copyable=%d/%d\n",sizeof(A),alignof(A),sizeof(B),alignof(B),static_cast<int>(std::is_same<A,B>::value),static_cast<int>(std::is_trivially_copyable<A>::value),static_cast<int>(std::is_trivially_copyable<B>::value));
}
