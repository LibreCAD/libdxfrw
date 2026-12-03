#!/bin/bash
# Research only; these type/symbol results are for the selected GCC toolchain.
set -euo pipefail
if [[ $# != 2 ]]; then
    echo "usage: $0 GCC_CXX NEW_OUTPUT_DIR" >&2
    exit 2
fi
cxx=$1
out=$2
here=$(cd "$(dirname "$0")" && pwd)
mkdir "$out"
"$cxx" --version | head -1
if "$cxx" -std=c++14 -Wall -Wextra -Werror -pedantic-errors -fsyntax-only "$here/standard_view.cpp" >"$out/standard-view-cxx14.log" 2>&1; then
    echo 'Selected compiler unexpectedly offers std::string_view under strict C++14; reassess.' >&2
    exit 1
fi
"$cxx" -std=c++14 -Wall -Wextra -Werror -pedantic-errors -c "$here/view_symbol.cpp" -o "$out/view14.o"
"$cxx" -std=c++17 -Wall -Wextra -Werror -pedantic-errors -c "$here/view_symbol.cpp" -o "$out/view17.o"
nm -gU "$out/view14.o" | c++filt | tee "$out/symbol14.txt"
nm -gU "$out/view17.o" | c++filt | tee "$out/symbol17.txt"
if cmp -s "$out/symbol14.txt" "$out/symbol17.txt"; then
    echo 'Selected toolchain returned identical view symbols; reassess.' >&2
    exit 1
fi
"$cxx" -std=c++17 -Wall -Wextra -Werror -pedantic-errors "$here/optional_layout.cpp" -o "$out/optional-layout"
"$out/optional-layout" | tee "$out/optional-layout.txt"
