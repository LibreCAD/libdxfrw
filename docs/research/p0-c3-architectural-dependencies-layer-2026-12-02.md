# AC1024 architectural dependency and LAYER capture evidence

This is a local bounded interoperability observation, not complete drawing or native CAD qualification. The architectural DWG is a local sample with unknown producer, SHA-256 `52d14a7bdb946099d3cf16fd276d19bd8924348fd02b2ddd0003cd4f6b34cce7`; the mechanical comparison is SHA-256 `854c8ebed8726add72ba4a9a2a19ba0d010372f5cadefb40e648cdf881cad858`. Inputs are outside the repository. The authoritative ODA v5.4.1 §§20.4.53–54 and 20.4.65–66 guided the record walks. These objects are from libdxfrw-decompressed sections; decompression is not independently verified by those byte walks. LibreDWG 0.14 supplied independent object/graph observations.

The source APPID_CONTROL frame SHA-256 is `0524d1f5fdf89a2d35ae31ae1f9bbaefd2c13d15b7522bcc92a97733ed1a85f3`: it has 25 unique role-2 members, null role-4 owner and six terminal one bits. NOD frame is 535 bytes with 15 unique named role-2 members and null role-4 owner. LibreDWG reports each NOD target as DICTIONARY or DICTIONARYWDFLT owned by 0x0c, and each APPID as an APPID owned by 0x09; not all target owner bytes were independently walked. LAYER_CONTROL has seven unique role-2 members; seven CRC-checked LAYER frames have owner role-4 → 0x02 and material role-5 → 0x98. Physical membership and same-attempt publication, normalized unique names/handles, bounded source-frame spans, and typed owner/snapshot checks form the admitted graph; arbitrary count pairs alone do not confer identity. The pre-existing mechanical path retains precedence and its prior acceptance.

At the frozen production/test snapshot the following manually invoked test (fresh output directory required) passes ASCII and Binary strict export, both APPID_CONTROL cross-import swap directions (two separate architectural imports and architectural/mechanical), old mechanical with 4097 added unrelated dictionary rows, the generalized dictionary bound at 4096 and 4097 with restoration, and nine retained-source mutations (duplicate or missing LAYER, wrong LAYER owner, wrong material role, wrong material target, a five-byte material token with low-32-bit alias 0x98, control type, NOD type, extra APPID name) with source qualifier rejection, sentinel preservation, and corrected byte-identical same-adapter retry. The mutations modify retained decoded state, not the original DWG bytes. The wide-token mutation also violates the retained 16-bit material span and therefore does not isolate the full-width guard; swaps are APPID_CONTROL receipts, not whole-file or NOD swaps.

```
mkdir /tmp/architectural-check
BUILD/tests/libdxfrw_dwg2dxf_adapter_tests --ac1024-architectural-full-export-controls ARCHITECTURAL.dwg MECHANICAL.dwg /tmp/architectural-check
dwgread -O JSON -o /tmp/architectural-peer.json ARCHITECTURAL.dwg
python tools/research/pr106_architectural_peer_compare.py /tmp/architectural-peer.json /tmp/architectural-check/architectural-ascii.dxf /tmp/architectural-check/architectural-binary.dxf
```

Using ezdxf 1.4.5 both encodings independently reopen with zero audit errors/fixes. At 1e-6 rounding, 22 model-space LINE layer/endpoints and 12 INSERT layer, block target, insertion, scale, rotation and extrusion tuples match LibreDWG; 14 DIMENSION style, definition and extension points, text, rotation and measured value tuples match after one explicit layer rewrite. DIMENSION source layer handle 0x1B81 points to `*LayerNameForDynamicConstraint` (physical LAYER frame CRC 0x65D2, SHA-256 `10b2b129b6845f0ff81ad7938e2d21fb9a90d616caccd8f5669cf6fa17a58880`, bit-aligned UTF-16LE name starting bit 137 from frame offset); the existing writer maps DIMENSION references to `*ADSK_CONSTRAINTS`. Independent ezdxf inspection finds eight output LAYER rows: seven source names including the original legacy spelling, plus the added canonical spelling. All eight material pointers resolve to the unique Global MATERIAL 0x98 in each encoding. Native semantic equivalence of these names remains unverified, and other model/block/object content is not compared. The comparison script intentionally applies the known rewrite; it must not be presented as exact source-name preservation.

The optional source capture budget is at most 256 retained bodies of at most 1024 bytes (256 KiB payload); vectors and metadata are additional, and reader plus adapter copies can coexist. The frame length is preflighted before the frame body is allocated. Legacy non-handler facades disable optional capture. The non-installed internal `dwgReader` layout changes due to the flag; no compatibility claim for external subclasses of that internal header is made. Captures are fail-closed with respect to the optional facet, while ordinary parse behavior remains separate.

To reproduce generated-boundary controls, use ezdxf 1.4.5 to run `python tools/research/pr106_make_layer_capture_inputs.py /tmp/layer-inputs`, then ODAFileConverter 27.1 to convert `/tmp/layer-inputs/budget-in` and `large-in` to separate directories using ACAD2010 and DWG, nonrecursive, audit enabled. Recheck hashes for the producer run, since generated files may differ. Compile each C++ tool with C++17, `-Wall -Wextra -pedantic -Werror -I src -I tests` and the matching built static `libdxfrw.a`. Run `pr106_ac1024_layer_capture_budget` with 6, 7, 256, 257, oversized DWGs in that order; run `pr106_ac1024_layer_allocation` with the 7-layer DWG.

The equivalent local commands (use fresh directories, and the matching build) are:

```sh
python tools/research/pr106_make_layer_capture_inputs.py /tmp/layer-inputs
mkdir -p /tmp/layer-budget-out /tmp/layer-large-out
/Applications/ODAFileConverter.app/Contents/MacOS/ODAFileConverter /tmp/layer-inputs/budget-in /tmp/layer-budget-out ACAD2010 DWG 0 1
/Applications/ODAFileConverter.app/Contents/MacOS/ODAFileConverter /tmp/layer-inputs/large-in /tmp/layer-large-out ACAD2010 DWG 0 1
clang++ -std=c++17 -Wall -Wextra -pedantic -Werror -I src -I tests tools/research/pr106_ac1024_layer_capture_budget.cpp BUILD/libdxfrw.a -o /tmp/layer-budget-test
clang++ -std=c++17 -Wall -Wextra -pedantic -Werror -I src -I tests tools/research/pr106_ac1024_layer_allocation.cpp BUILD/libdxfrw.a -o /tmp/layer-allocation-test
/tmp/layer-budget-test /tmp/layer-budget-out/layer-6.dwg /tmp/layer-budget-out/layer-7.dwg /tmp/layer-budget-out/layer-256.dwg /tmp/layer-budget-out/layer-257.dwg /tmp/layer-large-out/oversized.dwg
/tmp/layer-allocation-test /tmp/layer-budget-out/layer-7.dwg
```

The observed receipts for 6/7/256/257/oversized are 6/7/256/0/0. Each includes a six-byte truncated read followed by same-reader legacy, handler and repeated handler reads; ordered LAYER handles and LINE callback counts agree, and the legacy facade retains zero optional records. This is not a LINE geometry comparison. Independent LibreDWG reports the oversized body as 3255 bytes; it is distinct from the six-byte truncated-input check. Allocation fault injection finds a 39-byte allocation failure whose observed effect is zero receipts, unchanged ordinary callback counts, then seven receipts on same-reader retry; it does not identify the allocation call site. Actual generated DWG hashes for the 6, 7, 256, 257, oversized controls respectively are `ee5f607b7ca36a3b929efffb682521bbf9653710ca563f0da70d47250fcde514`, `6de9496763997a6c1bd91ed260ede3010ac936d804d25368b6f4262b3f46eff7`, `4c3e7135a953d676382a0b6c8491363d53203567b1c4da2960227f1e35dc9677`, `fa96bb21dfed98364c1e6bdb9b1144fdfdb2669f7cfe57bfdcdfb299323d1b`, `0b9525f81ae40054da293f4b7b9202b92a9076229d74ce713558d389fae82c65`.

The completed exact-source inventories C1.2.remaining-after-ucs-control.s05.ac1024-clayer, P8-D6.input.s01.ac1032-helix-consumer-owners, R1.1.s01.ac1027-spline-bl-publication, R1.1.s02.ac1027-spline-imagedef-bl, R2.1.s01.ac1032-ltype-control-ac1024-dictionary, R2.4.s01.staged-raster-cursor-comparison, and R3.3.s01.ac1032-underlay-planned-image-lifecycle must be reopened pending exact integrated-source rebind or revalidated against those bytes and their named controls. R3.3.s02.ac1032-underlay-image-independent-readback is expressly pinned to an older candidate; retain it only as historical evidence and do not infer current output.

Frozen checked bytes (SHA-256):

| File | SHA-256 |
|---|---|
| `src/drw_objects.h` | `1b98bb1cf2cb85e15441e1d7f7c98b533506ad59e368a4cfe3d6a127ddcaa019` |
| `src/intern/dwgreader.cpp` | `14ed500013c934f93a0edeb48f33be71aca5572738f8eb1c11619e9d2f513fce` |
| `src/intern/dwgreader.h` | `d3b89c8b899f677cfe9d599cb8b807450c96d516a0e7a89e8fd92877a59e495f` |
| `src/libdwgr.cpp` | `221cb808fb75dc9bb6a2b1270b35ce8f8dd32156584dd0089b0b1d9512277f86` |
| `dwg2dxf/dx_iface.cpp` | `a84c3dcdd9df83c5e27017c94abbf37f551cc0e173fcc070807fe3168bdbc70a` |
| `dwg2dxf/dx_iface.h` | `ede1593ccad29560d6b935846c4d8a2055fe29f226cfa1bf256f8c7fbcf82b6e` |
| `dwg2dxf/dx_ac1024_aerial_appid_wire.h` | `97f9f518141ad58f27bb9c53f6d3d3e1349f3155fddb3a7e2760bec3be0c049a` |
| `dwg2dxf/dx_ac1024_mechanical_tile_wire.h` | `e75b204236dd9ebd6dd51a512b63f05736dd2800a1f5573321c88433a38be93b` |
| `tests/dwg2dxf_adapter_tests.cpp` | `e727789d1fc15f283bde83a446e1b556e61f4b11194499add7dc22bc88889fe8` |
| `tools/research/pr106_ac1024_layer_capture_budget.cpp` | `27b29294ec45cd4243dbdbfdea6d45eb69cd8c9ed39b8ffc293e45662d5f461d` |
| `tools/research/pr106_ac1024_layer_allocation.cpp` | `30c67e3a076d568dca65f6f543dee7899520dc6c1239715abdd28c0c2f0eed65` |
| `tools/research/pr106_architectural_peer_compare.py` | `f5be155104f03479056e65a8ec8d033842dd14aa26cd801ca230facd9980fd38` |
| `tools/research/pr106_make_layer_capture_inputs.py` | `74e0b50ee5a7ae62e83719f4f851d96f06909e4daf4b829022f03591aa3ecf33` |

The focused normal selector log at `/private/tmp/pr106-architectural-integrated-final2.log` has SHA-256 `65645fd12207ea1fa8972ba28d4d33721cbe45269e43d99d5a0e2b1fc8d9e546`; staged outputs hash to `6123a60181e9f5cd4e381591dc461c0498c682d0b25efb3ded6a63e5219eca8b` (ASCII) and `4faf4b6d3a48b5fce804b0bdf66d931c5b6773d7c77e8e595b3a85aa32c3e10b` (Binary). Local logs and generated outputs are not distributed fixtures. Final-source CLI invocations used `BUILD/dwg2dxf/dwg2dxf ARCHITECTURAL.dwg -y -v2010 ASCII.dxf` and the same command with `-b` for Binary; both succeed without bypassing downstream inspectors, as does the mechanical ASCII comparison. The corresponding log hashes are `592be64e70388fee9d86dfe6a4fe8858f1a1f18df2b61563a837ba46127c7ada`, `db8cb8d994add18ee09920b2a0400bef2fdf090861f928147b667323b0629e04` and `97f9c4556cc600ca4d42c239146f0a0e93240c06d2175bc31308da6109467062`. Fresh CLI ASCII and Binary files hash to `9a7145b54ad3b9d026588ae06384d4b0d0ec5ceb6b7b4cdc91a2c0251ab61932` and `8054711f3bd8448cc1d3aeab10a7d246537df0b3dd6224b26d59948a32b13c3d`.

Focused sanitizer and shared-library evidence (one platform):

```text
Environment: Darwin arm64, macOS 27.2.1, Apple clang 21.0.0 (clang-2100.3.34.2).
Scratch source: /private/tmp/libdxfrw-r1-generalized-d934, base d9347a0504e67fdd432ecf6ef9e875fcfcc8de56 plus eight production files copied byte-for-byte from /private/tmp/libdxfrw-p6e-next-6d5; all eight files and the test were cmp-equal to peer frozen snapshot after final runs. Adapter test SHA-256 e727789d1fc15f283bde83a446e1b556e61f4b11194499add7dc22bc88889fe8. Budget tool SHA-256 27b29294ec45cd4243dbdbfdea6d45eb69cd8c9ed39b8ffc293e45662d5f461d.

cmake -S /private/tmp/libdxfrw-r1-generalized-d934 -B /private/tmp/libdxfrw-architectural-asan -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DLIBDXFRW_BUILD_TESTS=ON -DLIBDXFRW_BUILD_DOC=OFF -DCMAKE_CXX_FLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer' -DCMAKE_EXE_LINKER_FLAGS='-fsanitize=address,undefined' -DCMAKE_SHARED_LINKER_FLAGS='-fsanitize=address,undefined' -DCMAKE_BUILD_TYPE=Debug
cmake --build /private/tmp/libdxfrw-architectural-asan --target libdxfrw_dwg2dxf_adapter_tests -j 2
cmake -S /private/tmp/libdxfrw-r1-generalized-d934 -B /private/tmp/libdxfrw-architectural-shared -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DLIBDXFRW_BUILD_TESTS=ON -DLIBDXFRW_BUILD_DOC=OFF -DBUILD_SHARED_LIBS=ON -DCMAKE_BUILD_TYPE=Debug
cmake --build /private/tmp/libdxfrw-architectural-shared --target libdxfrw_dwg2dxf_adapter_tests -j 2

For each build, using a fresh distinct output directory:
BUILD/tests/libdxfrw_dwg2dxf_adapter_tests --ac1024-architectural-full-export-controls /Users/dli/doc/dwg/architectural_example-imperial.dwg /Users/dli/doc/dwg/mechanical_example-imperial.dwg OUTPUT_DIRECTORY
Both PASS (nine decoded-source mutations, sentinel preservation and same-adapter corrected retry; cross-import APPID receipt swaps; 4096/4097 general dictionary boundaries; mechanical profile with 4097 unrelated entries). /private/tmp/pr106-asan-graph-e727.log and /private/tmp/pr106-shared-graph-e727.log, both SHA-256 65645fd12207ea1fa8972ba28d4d33721cbe45269e43d99d5a0e2b1fc8d9e546. ASan/UBSan log contains no sanitizer finding. otool -L confirms @rpath/libdxfrw.3.dylib for shared test executable. ASan binary SHA-256 53c3c48e765d1af984732cd1b547969e1949b0dec79125d0610873607e044eac; shared binary SHA-256 724ae4b382594229fae2984ba8cff0a43e434db4a0401ff45c0c474b6840de09.

From scratch source directory, compile capture test:
clang++ -std=c++17 -Wall -Wextra -pedantic -Werror -fsanitize=address,undefined -fno-omit-frame-pointer -I src -I tests tools/research/pr106_ac1024_layer_capture_budget.cpp /private/tmp/libdxfrw-architectural-asan/libdxfrw.a -o /private/tmp/pr106-layer-budget-asan
clang++ -std=c++17 -Wall -Wextra -pedantic -Werror -I src -I tests tools/research/pr106_ac1024_layer_capture_budget.cpp -L/private/tmp/libdxfrw-architectural-shared -ldxfrw -Wl,-rpath,/private/tmp/libdxfrw-architectural-shared -o /private/tmp/pr106-layer-budget-shared
For each TEST binary:
TEST /private/tmp/pr106-layer-budget/out/layer-6.dwg /private/tmp/pr106-layer-budget/out/layer-7.dwg /private/tmp/pr106-layer-budget/out/layer-256.dwg /private/tmp/pr106-layer-budget/out/layer-257.dwg /private/tmp/pr106-layer-large/out/oversized.dwg
Both PASS. For 6,7,256,257 LAYER controls, handler captured 6,7,256,0 receipts; oversized 3255-byte body control captured zero. Each includes 6-byte failed read, no-facet and handler same-reader retries with equal ordered layer handles and line callback counts. /private/tmp/pr106-layer-budget-asan.log and /private/tmp/pr106-layer-budget-shared.log both SHA-256 cf4cce425941e25fe9241d2f52e24f60a73c261e46467e22b71a3b95300b4c06. otool -L confirms shared linkage for shared capture test.

Limits: One arm64 macOS AppleClang setup; not general ABI, native application, cross-platform, physical-mutant DWG or memory-peak evidence. Wide-token mutation also conflicts with the captured 16-bit span and does not isolate the full-width guard. Allocation-failure test overrides global operator new and was not included in these sanitizer runs. Generated controls check line callback counts, not their geometry. Exact integrated commit source/test hash comparison remains required.
```
