# R6.1 filter build-impact baseline, 2026-12-04

This closes `R6.1.s02` as a measured source-evidence slice. It selects a private extraction boundary for R6.2 and records matched clean and incremental behavior for the one affected filter translation unit in both provider configurations. It does not implement or qualify the extraction.

## Pinned inputs and build settings

- LibreCAD commit `4544d679e6e027da37da05aabf9e1a34fed95e53`, archive tree `3855110fd0ebd30f51b9d8d3adc5f30d3d4033a4`; selected filter blob `7a30419b66fa043bb16f46c3ad1f91c6c8467bca`, SHA-256 `ae598fb0c9d6ac9ed6d0bca3766bf4a2764972e5cbe4f35920509af1f8bf249b`.
- macOS arm64, AppleClang 21.0.0, CMake 4.5.1, Ninja 1.13.2, Qt 6.12, Release `-O0 -DNDEBUG -std=gnu++17`, four Ninja jobs.
- System provider: `LIBRECAD_USE_SYSTEM_LIBDXFRW=ON`, installed codec `01af58eb2087d89cdec3d86c2797169d27c2420c`; effective filter command SHA-256 `842db17006609f9ae03d13a2ca60cdc2fa9addf4ffdd87f810a697da7967bec1`.
- Bundled provider: `LIBRECAD_USE_SYSTEM_LIBDXFRW=OFF`, bundled codec tree `65953d8616e7b08efb7b90c8f608590b2cf9742f`; effective filter command SHA-256 `713807c7ade5fb658e9419c49729c99c4d5af5ac3cc6b9167822ffb1f5abee3f`.

## Fanout and affected target

The measured object belongs to `librecad_lib`. `ninja -t commands librecad_lib` enumerates 933 commands for the system-provider target and 969 for bundled. These are full target command inventories, not completed cold-build timings. The bundled count includes its in-tree codec compilation.

The shared `lc_dwgadvancedmetadata.h` has 19 direct source/header includers in the pinned archive. The provider Ninja dependency records list 210 dependent object records for system and 223 for bundled. These counts are build-specific records, not unique source files or a universal rebuild guarantee. The proposed private `.cpp` adds one object to `librecad_lib`; R6.2 must also add it to `librecad_filter_compile_check` and `librecad/src/src.pro`, as shown in the candidate patch.

| Provider | Clean affected-target pass | Incremental source-change pass | Clang frontend peak memory |
| --- | --- | --- | --- |
| System | 12.964 s; 2 actions: compile filter object, relink `liblibrecad_lib.a` | 13.941 s; 4 actions: two automoc checks, compile filter object, relink archive | 1,328,350,672 B clean; 1,329,825,232 B incremental |
| Bundled | 10.871 s; 2 actions: compile filter object, relink `liblibrecad_lib.a` | 12.377 s; 4 actions: two automoc checks, compile filter object, relink archive | 1,165,772,144 B clean; 1,166,951,768 B incremental |

For the clean pass, only the selected filter object and depfile were removed; the target rebuild compiled that object and relinked the static archive. For the incremental pass, the source timestamp was advanced beyond the output, with bytes unchanged, and the same target was rebuilt. The source timestamp was restored afterward, and both provider builds reported zero pending actions. The exact target logs and measurement JSON are in `/private/tmp/librecad-r61-measure-20261204/`.

Peak memory is the macOS `time -l` footprint of the single Clang `-cc1` process for that provider's exact Ninja-generated compile command. It is not an aggregate multi-process or full-library peak. Full-target cold-build wall time was not measured; the recorded clean/incremental times cover the affected object plus archive relink. No speedup claim is made from these single-host observations.

## Selected private boundary

Move only these metadata predicates to `lc_dwg_planar_source.cpp/.h` under `lc_dwg_planar_source`:

- `ac1024PlanarFramesMatch`: correlates the three retained AC1024 frames, unique source publications, selected LINE, typed deliveries and the two BLOCK_RECORD reachability records.
- `ac1024BlockSourceNamesMatch`: checks the two observed BLOCK_RECORD name forms, preserving exact `*Model_Space` / `*Paper_Space` spelling and the existing profile-specific byte/bit boundaries.

Keep live `RS_Graphic` appearance checks, callback admission and ordering, `DxfDwgMaterialPlan` ownership, writer borrowing, finalizer lifetime and output authorization with their existing owners. Preserve capability guards, unique-publication calls, failure behavior and test hooks. This boundary follows the already prepared [R6.2 patch](../patches/librecad-r6-ac1024-planar-source-private-2026-12-01.patch) (SHA-256 `7d9c21810c85df159b32f9fc46d25e314b28280656c408ca96c257b5bcd51e3a`); the patch remains unintegrated.

## Reproduction and limits

The pinned inputs, compile commands, include paths, feature definitions and dependency lists are in the [provider inventory](r61-filter-provider-inventory-2026-12-01.json). The affected-target runs used `ninja -C <pinned-provider-build> -v -j4 librecad_lib`; the selected object is `CMakeFiles/librecad_lib.dir/librecad/src/lib/filters/rs_filterdxfrw.cpp.o`. The compile-only memory measurement used the matching compiler frontend emitted by the build's `/usr/bin/c++ -###` invocation and `/usr/bin/time -l`.

R6.2 still needs the behavior-preserving source move, all build-manifest entries, exact system/bundled compile checks, focused consumer tests and the existing provider-specific controls. This baseline does not qualify current-provider runtime behavior, ABI, other platforms or a full clean application build.
