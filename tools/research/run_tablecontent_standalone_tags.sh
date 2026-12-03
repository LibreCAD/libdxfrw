#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Reproduce only the generated standalone TABLECONTENT object experiment.
set -euo pipefail
if [ "$#" -ne 3 ]; then
    printf 'usage: %s BUILD_DIR SCRATCH_DIR EZDXF_PYTHON\n' "$0" >&2
    exit 2
fi
build_dir=$1
scratch_dir=$2
peer_python=$3
repo_root=$(cd "$(dirname "$0")/../.." && pwd)
mkdir -p "$build_dir" "$scratch_dir"
cmake -S "$repo_root" -B "$build_dir" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS_RELEASE='-O0 -DNDEBUG' \
    -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DBUILD_SHARED_LIBS=OFF \
    -DLIBDXFRW_BUILD_TESTS=ON -DLIBDXFRW_BUILD_DOC=OFF \
    -DLIBDXFRW_DEDUP_TEST_ADAPTER=ON
cmake --build "$build_dir" --target libdxfrw_tablecontent_objects_allocation_tests -j 4
ctest --test-dir "$build_dir" -R '^libdxfrw_tablecontent_objects_allocation_retry$' --output-on-failure
c++ -std=c++17 -Wall -Wextra -Werror \
    -I"$repo_root/src" -I"$repo_root/src/intern" -I"$repo_root/dwg2dxf" -I"$repo_root/tests" \
    "$repo_root/tools/research/tablecontent_standalone_tags_probe.cpp" \
    "$build_dir/tests/CMakeFiles/libdxfrw_test_adapter.dir/__/dwg2dxf/dx_iface.cpp.o" \
    "$build_dir/libdxfrw.a" -o "$scratch_dir/tablecontent_standalone_tags_probe"
"$scratch_dir/tablecontent_standalone_tags_probe" "$scratch_dir"
"$peer_python" "$repo_root/tools/research/verify_tablecontent_standalone_tags.py" \
    "$scratch_dir/tablecontent-name-ascii.dxf" "$scratch_dir/tablecontent-name-binary.dxf"
