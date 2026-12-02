#!/bin/bash
# Research only; the facade is not the installed API or an ABI qualification.
set -euo pipefail
if [[ $# != 4 ]]; then
    echo "usage: $0 OLD_PREFIX CURRENT_INSTALL NEW_OUTPUT_DIR EZDXF_PYTHON" >&2
    exit 2
fi
old=$1
current=$2
out=$3
peer=$4
here=$(cd "$(dirname "$0")" && pwd)
root=$(git -C "$here" rev-parse --show-toplevel)
mkdir "$out"
expected=80d2cd9d292cd05321987c3da15fc512a094b62187a425cc94718b8513ca99e4
actual=$(shasum -a 256 "$old/lib/libdxfrw.a" | awk '{print $1}')
[[ "$actual" == "$expected" ]] || { echo "unrecognized old archive: $actual" >&2; exit 1; }
for header in drw_base.h drw_classes.h drw_entities.h drw_header.h drw_interface.h drw_objects.h libdwgr.h libdxfrw.h; do
    git -C "$root" show "d2fd96b9ebe07660a9bfbbd33124eb34aad07ca2:src/$header" > "$out/expected-$header"
    cmp "$out/expected-$header" "$old/include/libdxfrw/$header"
done
nm -gU "$current/lib/libdxfrw.3.dylib" | sort > "$out/current-symbols-before.txt"
shasum -a 256 "$current/lib/libdxfrw.3.dylib" > "$out/current-dylib-before.sha256"
clang++ -arch x86_64 -std=c++14 -Wall -Wextra -Werror -pedantic-errors \
    -I"$old/include/libdxfrw" "$here/legacy_adapter.cpp" "$old/lib/libdxfrw.a" -o "$out/old-consumer"
arch -x86_64 "$out/old-consumer" "$out/old.dxf"
# Compare header definitions using the same target/compiler, without linking.
clang++ -arch arm64 -std=c++17 -Wall -Wextra -Werror -pedantic-errors \
    -I"$old/include/libdxfrw" "$here/header_sizes.cpp" -o "$out/old-header-sizes"
clang++ -arch arm64 -std=c++17 -Wall -Wextra -Werror -pedantic-errors \
    -I"$current/include/libdxfrw" "$here/header_sizes.cpp" -o "$out/current-header-sizes"
"$out/old-header-sizes" | tee "$out/old-header-sizes.txt"
"$out/current-header-sizes" | tee "$out/current-header-sizes.txt"
if clang++ -std=c++14 -Wall -Wextra -Werror -pedantic-errors \
    -I"$current/include/libdxfrw" -fsyntax-only "$here/legacy_adapter.cpp" >"$out/current-cxx14-errors.txt" 2>&1; then
    echo 'Expected current public C++14 headers to fail; reassess this evidence.' >&2
    exit 1
fi
clang++ -std=c++17 -Wall -Wextra -Werror -pedantic-errors \
    -I"$current/include/libdxfrw" "$here/legacy_adapter.cpp" -L"$current/lib" -ldxfrw \
    -Wl,-rpath,"$current/lib" -o "$out/current-consumer"
"$out/current-consumer" "$out/current.dxf"
clang++ -std=c++17 -Wall -Wextra -Werror -pedantic-errors -dynamiclib -fvisibility=hidden \
    -Wl,-exported_symbol,_dxf_line_write -Wl,-exported_symbol,_dxf_line_read \
    -I"$current/include/libdxfrw" "$here/bridge.cpp" -L"$current/lib" -ldxfrw \
    -Wl,-rpath,"$current/lib" -o "$out/libdxf_line_bridge.dylib"
clang++ -std=c++14 -Wall -Wextra -Werror -pedantic-errors -I"$here" "$here/consumer.cpp" \
    -L"$out" -ldxf_line_bridge -Wl,-rpath,"$out" -o "$out/cxx14-facade-consumer"
"$out/cxx14-facade-consumer" "$out/facade.dxf"
"$peer" -B "$here/peer_readback.py" "$out/old.dxf" "$out/current.dxf" "$out/facade.dxf"
nm -gU "$current/lib/libdxfrw.3.dylib" | sort > "$out/current-symbols-after.txt"
cmp "$out/current-symbols-before.txt" "$out/current-symbols-after.txt"
shasum -a 256 "$current/lib/libdxfrw.3.dylib" > "$out/current-dylib-after.sha256"
cmp "$out/current-dylib-before.sha256" "$out/current-dylib-after.sha256"
nm -gU "$out/libdxf_line_bridge.dylib" > "$out/facade-symbols.txt"
awk '$2 == "T" {print $3}' "$out/facade-symbols.txt" | sort > "$out/facade-symbol-names.txt"
printf '%s\n' _dxf_line_read _dxf_line_write > "$out/expected-facade-symbols.txt"
cmp "$out/facade-symbol-names.txt" "$out/expected-facade-symbols.txt"
otool -L "$out/libdxf_line_bridge.dylib" > "$out/facade-linkage.txt"
grep -F '@rpath/libdxfrw.3.dylib' "$out/facade-linkage.txt" >/dev/null
file "$out/old-consumer" "$out/current-consumer" "$out/cxx14-facade-consumer"
shasum -a 256 "$out"/*.dxf "$out"/*consumer "$out/libdxf_line_bridge.dylib"
echo 'PASS: selected local producer, source-compatibility and sidecar experiment; full C++14 and ABI gates remain open.'
